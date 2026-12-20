"""Tests for the mesh and rig conversion that do not need the editor."""

import math
import struct
import sys
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Content" / "Python"))

from convert_unreal_to_dragengine import coords, mesh_model, rig_model, t3d  # noqa: E402
from convert_unreal_to_dragengine.steps.meshes import build_rig  # noqa: E402


class Reader:
    """Reads the subset of the version 6 .demodel format the converter writes, like deModelModule does."""

    def __init__(self, data: bytes):
        self.data, self.pos = data, 0

    def read(self, fmt):
        values = struct.unpack_from("<" + fmt, self.data, self.pos)
        self.pos += struct.calcsize("<" + fmt)
        return values if len(values) > 1 else values[0]

    def string8(self):
        length = self.read("B")
        text = self.data[self.pos:self.pos + length].decode()
        self.pos += length
        return text


def load_model(data: bytes):
    """Base level of the model with the header data, all levels are in the 'levels' key."""
    reader = Reader(data)
    assert reader.data[:18] == b"Drag[en]gine Model"
    reader.pos = 18
    version, _flags, bones, textures, tcsets, vpsets, lods = reader.read("HHHHHHH")
    assert (version, vpsets) == (6, 0)
    header = {"bones": [], "textures": []}
    for _ in range(bones):
        header["bones"].append((reader.string8(), reader.read("3f"), reader.read("3f"), reader.read("H") - 1))
    for _ in range(textures):
        header["textures"].append((reader.string8(), reader.read("HHH")))
    header["tcsets"] = [reader.string8() for _ in range(tcsets)]

    levels = [read_level(reader) for _ in range(lods)]
    assert reader.pos == len(data)
    return {**header, **levels[0], "levels": levels, "lods": lods}


def read_level(reader: Reader) -> dict:
    flags = reader.read("B")
    large = bool(flags & mesh_model.FLAG_LARGE_MODEL)
    fmt = "i" if large else "H"
    normals, tangents, weights, vertices, faces, quads = (reader.read(fmt) for _ in range(6))
    model = {"large": large, "normals": normals, "tangents": tangents, "quads": quads}

    model["weight_sets"] = []
    for _ in range(weights):
        count = reader.read("B")
        model["weight_sets"].append([reader.read("HH") for _ in range(count)])
    model["vertices"] = [(reader.read(fmt), reader.read("3f")) for _ in range(vertices)]
    texcoords = reader.read(fmt)
    model["texcoords"] = [reader.read("2f") for _ in range(texcoords)]
    model["faces"] = []
    for _ in range(faces):
        texture = reader.read("H")
        corners = [tuple(reader.read(fmt) for _ in range(3)) for _ in range(4)]
        model["faces"].append((texture, *corners))
    return model



def quad_mesh(**overrides) -> mesh_model.MeshData:
    """Two triangles forming a square, the shared edge is hard shaded when corner normals are given."""
    mesh = mesh_model.MeshData(
        positions=[(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)],
        triangles=[(0, 1, 2), (0, 2, 3)],
        triangle_materials=[0, 1],
        corner_normals=[((0, 0, 1),) * 3, ((0, 1, 0),) * 3],
        corner_uvs=[(0, 1, 2), (0, 2, 3)],
        uvs=[(0, 0), (1, 0), (1, 1), (0, 1)],
        texture_names=["wall", "wall", ""],
    )
    for key, value in overrides.items():
        setattr(mesh, key, value)
    return mesh


class CoordinateTests(unittest.TestCase):
    def test_axes_and_scale(self):
        self.assertEqual(coords.position(100, 200, 300), (2.0, 3.0, 1.0))  # right, up, forward in meters

    def test_euler_round_trip_matches_engine_convention(self):
        for angles in ((10, 20, 30), (-45, 70, 120), (0, 0, 0), (80, -10, 5)):
            matrix = coords.matrix_from_euler(*(math.radians(a) for a in angles))
            for expected, actual in zip(angles, coords.euler_from_matrix(matrix)):
                self.assertAlmostEqual(expected, actual, places=4)

    def test_unreal_yaw_turns_forward_to_right(self):
        matrix = coords.rotation_to_de(coords.quaternion_to_matrix(*coords.rotator_to_quaternion(0, 90, 0)))
        forward = coords.mat_vec(matrix, (0, 0, 1))
        for expected, actual in zip((1, 0, 0), forward):
            self.assertAlmostEqual(expected, actual)

    def test_rotator_to_euler_is_identity_for_zero(self):
        self.assertEqual(coords.rotator_to_de_euler(0, 0, 0), (0.0, 0.0, 0.0))


class ModelTests(unittest.TestCase):
    def test_static_model_round_trip(self):
        model = load_model(mesh_model.build_demodel([quad_mesh()]))

        self.assertEqual([t[0] for t in model["textures"]], ["wall", "wall_1", "material"])
        self.assertEqual(model["tcsets"], [""])
        self.assertEqual(len(model["vertices"]), 4)
        self.assertEqual(model["vertices"][2][1], (1.0, 1.0, 0.0))
        self.assertEqual(model["texcoords"][2], (1.0, 1.0))
        (t0, verts0, normals0, tangents0, uvs0), (t1, verts1, normals1, _, uvs1) = model["faces"]
        self.assertEqual((t0, t1, verts0, verts1), (0, 1, (0, 2, 1), (0, 3, 2)))
        # vertices 0 and 2 are shared by both faces with different normals so they get one group per face
        self.assertEqual(len(set(normals0) & set(normals1)), 0)
        self.assertEqual(model["normals"], 6)
        self.assertEqual(uvs0, (0, 2, 1))

    def test_without_normals_faces_are_smoothed_per_vertex(self):
        model = load_model(mesh_model.build_demodel([quad_mesh(corner_normals=None)]))
        self.assertEqual(model["normals"], 4)

    def test_without_uvs_a_single_coordinate_is_written(self):
        model = load_model(mesh_model.build_demodel([quad_mesh(corner_uvs=None, uvs=[])]))
        self.assertEqual(model["texcoords"], [(0.0, 0.0)])
        self.assertEqual(model["faces"][0][4], (0, 0, 0))

    def test_faces_are_written_with_reversed_winding(self):
        model = load_model(mesh_model.build_demodel([quad_mesh()]))
        (_, verts0, _, _, uvs0), _ = model["faces"]
        # corners 1 and 2 swap places in vertex and uv indices
        self.assertEqual(verts0, (0, 2, 1))
        self.assertEqual(uvs0, (0, 2, 1))

    def test_skinning_bones_and_weight_sets(self):
        bones = [mesh_model.BoneData("root"), mesh_model.BoneData("arm", 0, (0, 1, 0), (0, 90, 0))]
        weights = [[(0, 1.0)], [(0, 0.5), (1, 0.5)], [(1, 1.0)], [(0, 0.5), (1, 0.5)]]
        model = load_model(mesh_model.build_demodel([quad_mesh(bones=bones, weights=weights)]))

        self.assertEqual([(b[0], b[3]) for b in model["bones"]], [("root", -1), ("arm", 0)])
        self.assertEqual(model["bones"][1][2], (0.0, 90.0, 0.0))
        self.assertEqual(len(model["weight_sets"]), 3)  # the two identical sets are shared
        self.assertEqual(model["weight_sets"][1], [(0, 500), (1, 500)])
        self.assertEqual([v[0] for v in model["vertices"]], [1, 2, 3, 2])

    def test_large_model_uses_integer_indices(self):
        original = mesh_model.LARGE_THRESHOLD
        mesh_model.LARGE_THRESHOLD = 3
        try:
            model = load_model(mesh_model.build_demodel([quad_mesh()]))
        finally:
            mesh_model.LARGE_THRESHOLD = original
        self.assertTrue(model["large"])
        self.assertEqual(model["faces"][1][1], (0, 3, 2))

    def test_lod_levels_are_written_in_order(self):
        lod = mesh_model.MeshData(
            positions=[(0, 0, 0), (1, 0, 0), (1, 1, 0)],
            triangles=[(0, 1, 2)],
            triangle_materials=[0],
            corner_normals=[((0, 0, 1),) * 3],
            corner_uvs=[(0, 1, 2)],
            uvs=[(0, 0), (1, 0), (1, 1)],
            texture_names=["wall"],
        )
        model = load_model(mesh_model.build_demodel([quad_mesh(), lod]))

        self.assertEqual(model["lods"], 2)
        base, reduced = model["levels"]
        self.assertEqual(len(base["faces"]), 2)
        self.assertEqual(len(reduced["faces"]), 1)
        self.assertEqual(reduced["vertices"][1][1], (1.0, 0.0, 0.0))
        self.assertEqual(reduced["faces"][0][1], (0, 2, 1))

    def test_large_flag_is_per_level(self):
        original = mesh_model.LARGE_THRESHOLD
        mesh_model.LARGE_THRESHOLD = 3
        try:
            lod = quad_mesh(positions=[(0, 0, 0), (1, 0, 0), (1, 1, 0)], triangles=[(0, 1, 2)],
                            triangle_materials=[0], corner_normals=[((0, 0, 1),) * 3], corner_uvs=[(0, 1, 2)],
                            uvs=[(0, 0), (1, 0), (1, 1)])
            model = load_model(mesh_model.build_demodel([quad_mesh(), lod]))
        finally:
            mesh_model.LARGE_THRESHOLD = original
        base, reduced = model["levels"]
        self.assertTrue(base["large"])
        self.assertFalse(reduced["large"])


T3D_SAMPLE = """
Begin Object Class=/Script/Engine.PhysicsAsset Name="PA_Test" ExportPath="/Script/Engine.PhysicsAsset'/Game/PA_Test.PA_Test'"
   Begin Object Class=/Script/Engine.SkeletalBodySetup Name="SkeletalBodySetup_0" ExportPath="x"
   End Object
   Begin Object Class=/Script/Engine.SkeletalBodySetup Name="SkeletalBodySetup_1" ExportPath="y"
   End Object
   Begin Object Class=/Script/Engine.PhysicsConstraintTemplate Name="PhysicsConstraintTemplate_0" ExportPath="z"
   End Object
   Begin Object Name="SkeletalBodySetup_0" ExportPath="x"
      BoneName="root"
      AggGeom=(SphereElems=((Center=(X=0.000000,Y=0.000000,Z=10.000000),Radius=20.000000)),BoxElems=((Center=(X=0.0,Y=0.0,Z=0.0),Rotation=(Pitch=0.0,Yaw=0.0,Roll=0.0),X=100.0,Y=50.0,Z=20.0)))
      PhysicsType=PhysType_Kinematic
   End Object
   Begin Object Name="SkeletalBodySetup_1" ExportPath="y"
      BoneName="arm"
      AggGeom=(SphylElems=((Center=(X=0.0,Y=0.0,Z=0.0),Radius=10.0,Length=40.0)),ConvexElems=((VertexData=((X=-10.0,Y=-20.0,Z=-30.0),(X=10.0,Y=20.0,Z=30.0),(X=10.0,Y=-20.0,Z=30.0),(X=-10.0,Y=20.0,Z=-30.0)),Transform=(Rotation=(X=0.0,Y=0.0,Z=0.0,W=1.0),Translation=(X=0.0,Y=0.0,Z=100.0),      Scale3D=(X=1.0,Y=1.0,Z=1.0)))))
      DefaultInstance=(bOverrideMass=True,MassInKgOverride=5.000000,COMNudge=(X=0.0,Y=0.0,Z=50.0))
   End Object
   Begin Object Name="PhysicsConstraintTemplate_0" ExportPath="z"
      DefaultInstance=(ConstraintBone1="arm",ConstraintBone2="root",Pos1=(X=0.0,Y=0.0,Z=100.0),ProfileInstance=(LinearLimit=(Limit=10.0,XMotion=LCM_Limited,YMotion=LCM_Free),ConeLimit=(Swing1Motion=ACM_Limited,Swing1LimitDegrees=30.0,Swing2Motion=ACM_Locked),TwistLimit=(TwistMotion=ACM_Limited,TwistLimitDegrees=60.0)))
   End Object
   SkeletalBodySetups(0)=SkeletalBodySetup'"SkeletalBodySetup_0"'
End Object
"""


class T3DTests(unittest.TestCase):
    def test_values(self):
        value = t3d.parse_value('(A=1,B=(X=1.5,Y="a,b"),C=((X=1),(X=2)),D=True,E=Enum_Value)')
        self.assertEqual(value, {"A": 1, "B": {"X": 1.5, "Y": "a,b"}, "C": [{"X": 1}, {"X": 2}], "D": True,
                                 "E": "Enum_Value"})
        self.assertEqual(t3d.parse_value("()"), [])

    def test_objects_are_merged_by_name(self):
        objects = {o.name: o for o in t3d.parse_objects(T3D_SAMPLE)}
        body = objects["SkeletalBodySetup_0"]
        self.assertEqual((body.class_name, body.props["BoneName"]), ("SkeletalBodySetup", "root"))
        self.assertEqual(objects["PhysicsConstraintTemplate_0"].class_name, "PhysicsConstraintTemplate")


class RigTests(unittest.TestCase):
    def make_rig(self) -> rig_model.Rig:
        bones = [mesh_model.BoneData("root"), mesh_model.BoneData("arm", 0, (0, 1, 0), (0, 90, 0))]
        rig = build_rig(bones)
        rig_model.apply_physics_asset(rig, T3D_SAMPLE)
        return rig

    def test_bodies(self):
        root, arm = self.make_rig().bones
        self.assertFalse(root.dynamic)
        self.assertEqual([s.kind for s in root.shapes], ["sphere", "box"])
        sphere, box = root.shapes
        self.assertEqual(sphere.position, (0.0, 0.1, 0.0))  # Unreal Z is up
        self.assertAlmostEqual(sphere.radius, 0.2)
        self.assertEqual(tuple(round(v, 6) for v in box.half_extends), (0.25, 0.1, 0.5))
        self.assertAlmostEqual(root.mass, (4 / 3 * math.pi * 20 ** 3 + 100 * 50 * 20) / 1000)

        self.assertTrue(arm.dynamic)
        self.assertEqual(arm.mass, 5.0)
        self.assertEqual(arm.central_mass_point, (0.0, 0.5, 0.0))
        capsule, hull = arm.shapes
        self.assertEqual((capsule.kind, capsule.half_height, capsule.top_radius), ("capsule", 0.2, 0.1))
        self.assertEqual(hull.kind, "hull")
        self.assertEqual(hull.position, (0.0, 0.0, 0.0))
        self.assertEqual(len(hull.points), 4)
        self.assertEqual(tuple(round(v, 6) for v in hull.points[0]), (-0.2, 0.7, -0.1))  # transform included

    def test_constraint_limits(self):
        constraint = self.make_rig().bones[1].constraints[0]
        self.assertEqual(constraint.parent_bone, "root")
        self.assertEqual(constraint.position, (0.0, 1.0, 0.0))
        self.assertEqual(constraint.limits["linearZ"], (-0.1, 0.1))  # Unreal X limited
        self.assertEqual(constraint.limits["linearX"], (1.0, 0.0))  # Unreal Y free
        self.assertEqual(constraint.limits["linearY"], (0.0, 0.0))  # Unreal Z locked by default
        self.assertEqual(constraint.limits["angularZ"], (-60.0, 60.0))  # twist
        self.assertEqual(constraint.limits["angularY"], (-30.0, 30.0))  # swing 1
        self.assertEqual(constraint.limits["angularX"], (0.0, 0.0))  # swing 2 locked

    def test_xml(self):
        root = ET.fromstring(ET.tostring(rig_model.build_rig_xml(self.make_rig())))
        self.assertEqual(root.findtext("rootBone"), "root")
        arm = root.findall("bone")[1]
        self.assertEqual(arm.findtext("parent"), "root")
        self.assertEqual(arm.find("rotation").get("y"), "90")
        self.assertEqual(arm.findtext("dynamic"), "true")
        self.assertEqual(arm.findtext("mass"), "5")
        points = arm.find("hull").findall("point")
        self.assertEqual(len(points), 4)
        self.assertEqual(points[0].get("y"), "0.7")
        constraint = arm.find("constraint")
        self.assertEqual(constraint.findtext("bone"), "root")
        self.assertEqual(constraint.find("linearX").findtext("limitLower"), "1")
        self.assertIsNone(constraint.find("linearY"))
        self.assertEqual(constraint.find("angularZ").findtext("limitUpper"), "60")

    def test_unknown_bones_are_reported(self):
        rig = build_rig([mesh_model.BoneData("root")])
        rig_model.apply_physics_asset(rig, T3D_SAMPLE)
        self.assertTrue(any("unknown" in w for w in rig.warnings))
        self.assertEqual(rig.bones[0].constraints, [])


if __name__ == "__main__":
    unittest.main()
