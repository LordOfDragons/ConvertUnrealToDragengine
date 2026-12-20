"""Drag[en]gine rig (.derig) description, its xml output and the conversion of an Unreal physics asset.

The physics asset is read from its T3D text export (see t3d.py). Unreal defaults for values that are
absent in the export are applied here. Nothing in here imports unreal.
"""

import math
from dataclasses import dataclass, field
from typing import Any, Dict, List, Optional, Tuple

from . import coords, t3d
from .coords import Vec3
from .xml_writer import Element, element

# Constraint degrees of freedom of the rig, linear then angular.
_DOF_TAGS = ("linearX", "linearY", "linearZ", "angularX", "angularY", "angularZ")
DEFAULT_DENSITY = 1.0  # g/cm^3 of the default Unreal physical material


@dataclass
class RigShape:
    kind: str  # sphere, box, capsule or hull
    position: Vec3 = (0.0, 0.0, 0.0)
    rotation: Vec3 = (0.0, 0.0, 0.0)  # euler degrees
    radius: float = 0.0
    top_radius: float = 0.0
    bottom_radius: float = 0.0
    half_height: float = 0.0
    half_extends: Vec3 = (0.0, 0.0, 0.0)
    points: List[Vec3] = field(default_factory=list)  # convex hull vertices relative to the shape position


@dataclass
class RigConstraint:
    parent_bone: str
    position: Vec3 = (0.0, 0.0, 0.0)
    rotation: Vec3 = (0.0, 0.0, 0.0)
    # lower and upper limit per degree of freedom, angular ones in degrees. (1, 0) is free, (0, 0) locked
    limits: Dict[str, Tuple[float, float]] = field(default_factory=dict)


@dataclass
class RigBone:
    name: str
    parent: str = ""
    position: Vec3 = (0.0, 0.0, 0.0)
    rotation: Vec3 = (0.0, 0.0, 0.0)
    mass: Optional[float] = None
    dynamic: bool = False
    central_mass_point: Vec3 = (0.0, 0.0, 0.0)
    shapes: List[RigShape] = field(default_factory=list)
    constraints: List[RigConstraint] = field(default_factory=list)


@dataclass
class Rig:
    bones: List[RigBone] = field(default_factory=list)
    warnings: List[str] = field(default_factory=list)

    def bone(self, name: str) -> Optional[RigBone]:
        return next((b for b in self.bones if b.name == name), None)


# xml

def _vector(parent: Element, tag: str, value: Vec3) -> None:
    element(parent, tag, x=f"{value[0]:.6g}", y=f"{value[1]:.6g}", z=f"{value[2]:.6g}")


def _is_zero(value: Vec3) -> bool:
    return all(abs(v) < 1e-7 for v in value)


def _number(parent: Element, tag: str, value: float) -> None:
    element(parent, tag, f"{value:.6g}")


def _shape_xml(parent: Element, shape: RigShape) -> None:
    node = element(parent, shape.kind)
    if not _is_zero(shape.position):
        _vector(node, "position", shape.position)
    if not _is_zero(shape.rotation):
        _vector(node, "rotation", shape.rotation)
    if shape.kind == "sphere":
        _number(node, "radius", shape.radius)
    elif shape.kind == "box":
        _vector(node, "halfExtends", shape.half_extends)
    elif shape.kind == "hull":
        for point in shape.points:
            _vector(node, "point", point)
    else:
        _number(node, "halfHeight", shape.half_height)
        _number(node, "topRadius", shape.top_radius)
        _number(node, "bottomRadius", shape.bottom_radius)


def _constraint_xml(parent: Element, constraint: RigConstraint) -> None:
    node = element(parent, "constraint")
    element(node, "bone", constraint.parent_bone)
    if not _is_zero(constraint.position):
        _vector(node, "position", constraint.position)
    if not _is_zero(constraint.rotation):
        _vector(node, "rotation", constraint.rotation)
    for tag in _DOF_TAGS:
        lower, upper = constraint.limits.get(tag, (0.0, 0.0))
        if abs(lower) < 1e-7 and abs(upper) < 1e-7:
            continue
        dof = element(node, tag)
        if abs(lower) >= 1e-7:
            _number(dof, "limitLower", lower)
        if abs(upper) >= 1e-7:
            _number(dof, "limitUpper", upper)


def build_rig_xml(rig: Rig) -> Element:
    root = element(None, "rig")
    roots = [b for b in rig.bones if not b.parent]
    if roots:
        element(root, "rootBone", roots[0].name)

    for bone in rig.bones:
        node = element(root, "bone", name=bone.name)
        if bone.parent:
            element(node, "parent", bone.parent)
        if not _is_zero(bone.position):
            _vector(node, "position", bone.position)
        if not _is_zero(bone.rotation):
            _vector(node, "rotation", bone.rotation)
        if bone.mass is not None and abs(bone.mass - 1.0) > 1e-6:
            _number(node, "mass", bone.mass)
        if not _is_zero(bone.central_mass_point):
            _vector(node, "centralMassPoint", bone.central_mass_point)
        if bone.dynamic:
            element(node, "dynamic", "true")
        for shape in bone.shapes:
            _shape_xml(node, shape)
        for constraint in bone.constraints:
            _constraint_xml(node, constraint)
    return root


# physics asset

def _vec(value: Any, default: Vec3 = (0.0, 0.0, 0.0)) -> Vec3:
    if not isinstance(value, dict):
        return default
    return (float(value.get("X", default[0])), float(value.get("Y", default[1])),
            float(value.get("Z", default[2])))


def _rotation(value: Any) -> Vec3:
    """Euler degrees in Drag[en]gine space of an Unreal rotator struct."""
    if not isinstance(value, dict):
        return (0.0, 0.0, 0.0)
    return coords.rotator_to_de_euler(float(value.get("Pitch", 0.0)), float(value.get("Yaw", 0.0)),
                                      float(value.get("Roll", 0.0)))


def _elements(agg_geom: Dict[str, Any], key: str) -> List[Dict[str, Any]]:
    items = agg_geom.get(key, [])
    return [i for i in items if isinstance(i, dict)] if isinstance(items, list) else []


def _convex_points(elem: Dict[str, Any]) -> List[Vec3]:
    """Vertices of a convex element in bone space, in Unreal units."""
    vertices = elem.get("VertexData", [])
    if not isinstance(vertices, list):
        return []
    transform = elem.get("Transform")
    matrix = coords.IDENTITY
    offset: Vec3 = (0.0, 0.0, 0.0)
    scale: Vec3 = (1.0, 1.0, 1.0)
    if isinstance(transform, dict):
        rotation = transform.get("Rotation")
        if isinstance(rotation, dict):
            matrix = coords.quaternion_to_matrix(
                float(rotation.get("X", 0.0)), float(rotation.get("Y", 0.0)),
                float(rotation.get("Z", 0.0)), float(rotation.get("W", 1.0)))
        offset = _vec(transform.get("Translation"))
        scale = _vec(transform.get("Scale3D"), (1.0, 1.0, 1.0))

    points = []
    for vertex in vertices:
        p = coords.mat_vec(matrix, [c * s for c, s in zip(_vec(vertex), scale)])
        points.append(tuple(a + b for a, b in zip(p, offset)))
    return points


def _body_shapes(agg_geom: Dict[str, Any], warnings: List[str], bone: str) -> Tuple[List[RigShape], float]:
    """Shapes of a body and their volume in cubic centimeters."""
    shapes: List[RigShape] = []
    volume = 0.0

    for e in _elements(agg_geom, "SphereElems"):
        radius = float(e.get("Radius", 0.0))
        shapes.append(RigShape("sphere", coords.position(*_vec(e.get("Center"))), radius=coords.length(radius)))
        volume += 4.0 / 3.0 * math.pi * radius ** 3

    for e in _elements(agg_geom, "BoxElems"):
        x, y, z = float(e.get("X", 0.0)), float(e.get("Y", 0.0)), float(e.get("Z", 0.0))
        half = (coords.length(y) * 0.5, coords.length(z) * 0.5, coords.length(x) * 0.5)
        shapes.append(RigShape("box", coords.position(*_vec(e.get("Center"))), _rotation(e.get("Rotation")),
                               half_extends=half))
        volume += x * y * z

    for e in _elements(agg_geom, "SphylElems"):
        radius, extent = float(e.get("Radius", 0.0)), float(e.get("Length", 0.0))
        shapes.append(RigShape("capsule", coords.position(*_vec(e.get("Center"))), _rotation(e.get("Rotation")),
                               top_radius=coords.length(radius), bottom_radius=coords.length(radius),
                               half_height=coords.length(extent) * 0.5))
        volume += math.pi * radius ** 2 * extent + 4.0 / 3.0 * math.pi * radius ** 3

    for e in _elements(agg_geom, "TaperedCapsuleElems"):
        r0, r1, extent = float(e.get("Radius0", 0.0)), float(e.get("Radius1", 0.0)), float(e.get("Length", 0.0))
        shapes.append(RigShape("capsule", coords.position(*_vec(e.get("Center"))), _rotation(e.get("Rotation")),
                               top_radius=coords.length(r1), bottom_radius=coords.length(r0),
                               half_height=coords.length(extent) * 0.5))
        volume += math.pi * extent / 3.0 * (r0 * r0 + r0 * r1 + r1 * r1) + 2.0 / 3.0 * math.pi * (r0 ** 3 + r1 ** 3)

    for e in _elements(agg_geom, "ConvexElems"):
        points = _convex_points(e)
        if len(points) < 4:
            warnings.append(f"Convex shape of bone {bone} has too few vertices, skipped.")
            continue
        shapes.append(RigShape("hull", points=[coords.position(*p) for p in points]))
        extents = [max(p[i] for p in points) - min(p[i] for p in points) for i in range(3)]
        volume += extents[0] * extents[1] * extents[2] * 0.5  # rough estimate for the mass
    return shapes, volume


def _motion(value: Any, default: str) -> str:
    text = str(value) if value is not None else default
    return "free" if "Free" in text else "limited" if "Limited" in text else "locked"


def _linear_limits(profile: Dict[str, Any]) -> Dict[str, Tuple[float, float]]:
    linear = profile.get("LinearLimit", {})
    linear = linear if isinstance(linear, dict) else {}
    limit = coords.length(float(linear.get("Limit", 0.0)))
    limits: Dict[str, Tuple[float, float]] = {}
    # Unreal X, Y, Z become Drag[en]gine Z, X, Y
    for tag, key in (("linearZ", "XMotion"), ("linearX", "YMotion"), ("linearY", "ZMotion")):
        motion = _motion(linear.get(key), "LCM_Locked")
        limits[tag] = (1.0, 0.0) if motion == "free" else (-limit, limit) if motion == "limited" else (0.0, 0.0)
    return limits


def _angular_limits(profile: Dict[str, Any]) -> Dict[str, Tuple[float, float]]:
    cone = profile.get("ConeLimit", {})
    cone = cone if isinstance(cone, dict) else {}
    twist = profile.get("TwistLimit", {})
    twist = twist if isinstance(twist, dict) else {}
    # twist is about Unreal X (Drag[en]gine Z), swing 1 about Z (Y), swing 2 about Y (X)
    entries = (
        ("angularZ", twist.get("TwistMotion"), twist.get("TwistLimitDegrees", 45.0)),
        ("angularY", cone.get("Swing1Motion"), cone.get("Swing1LimitDegrees", 45.0)),
        ("angularX", cone.get("Swing2Motion"), cone.get("Swing2LimitDegrees", 45.0)),
    )
    limits: Dict[str, Tuple[float, float]] = {}
    for tag, motion_value, degrees in entries:
        motion = _motion(motion_value, "ACM_Free")
        degrees = float(degrees)
        limits[tag] = (1.0, 0.0) if motion == "free" else (-degrees, degrees) if motion == "limited" else (0.0, 0.0)
    return limits


def _constraint(instance: Dict[str, Any]) -> Optional[Tuple[str, RigConstraint]]:
    """Owning bone and rig constraint of an Unreal constraint instance."""
    child, parent = str(instance.get("ConstraintBone1", "")), str(instance.get("ConstraintBone2", ""))
    if not child or not parent or child == parent:
        return None

    frame = coords.orthonormal_basis(_vec(instance.get("PriAxis1"), (1.0, 0.0, 0.0)),
                                     _vec(instance.get("SecAxis1"), (0.0, 1.0, 0.0)))
    profile = instance.get("ProfileInstance", {})
    profile = profile if isinstance(profile, dict) else {}
    limits = {**_linear_limits(profile), **_angular_limits(profile)}
    return child, RigConstraint(parent, coords.position(*_vec(instance.get("Pos1"))),
                                coords.euler_from_matrix(coords.rotation_to_de(frame)), limits)


def apply_physics_asset(rig: Rig, t3d_text: str) -> None:
    """Adds shapes, mass, dynamic state and constraints from the text export of a physics asset."""
    objects = t3d.parse_objects(t3d_text)

    for obj in objects:
        if obj.class_name != "SkeletalBodySetup":
            continue
        bone = rig.bone(str(obj.props.get("BoneName", "")))
        if bone is None:
            rig.warnings.append(f"Physics body for unknown bone {obj.props.get('BoneName')} skipped.")
            continue

        agg_geom = obj.props.get("AggGeom", {})
        shapes, volume = _body_shapes(agg_geom if isinstance(agg_geom, dict) else {}, rig.warnings, bone.name)
        bone.shapes.extend(shapes)
        bone.dynamic = "Kinematic" not in str(obj.props.get("PhysicsType", "PhysType_Default"))

        instance = obj.props.get("DefaultInstance", {})
        instance = instance if isinstance(instance, dict) else {}
        if instance.get("bOverrideMass") and "MassInKgOverride" in instance:
            bone.mass = float(instance["MassInKgOverride"])
        elif volume > 0.0:
            bone.mass = volume * DEFAULT_DENSITY / 1000.0 * float(instance.get("MassScale", 1.0))
        if "COMNudge" in instance:
            bone.central_mass_point = coords.position(*_vec(instance["COMNudge"]))

    for obj in objects:
        if obj.class_name != "PhysicsConstraintTemplate":
            continue
        instance = obj.props.get("DefaultInstance")
        result = _constraint(instance) if isinstance(instance, dict) else None
        owner = rig.bone(result[0]) if result else None
        if result is None or owner is None or rig.bone(result[1].parent_bone) is None:
            rig.warnings.append(f"Constraint {obj.name} references unknown bones, skipped.")
            continue
        owner.constraints.append(result[1])
