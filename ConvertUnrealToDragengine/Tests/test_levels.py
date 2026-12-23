import math
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Content" / "Python"))

from convert_unreal_to_dragengine import coords  # noqa: E402
from convert_unreal_to_dragengine import level_model as lm  # noqa: E402
from convert_unreal_to_dragengine import xml_writer  # noqa: E402


class CollisionOrderTest(unittest.TestCase):
    def test_collider_precedes_component(self):
        behaviors = [lm.component(0, "content/a.demodel"), lm.collider("dynamic")]
        ordered = lm.order_behaviors(behaviors)
        self.assertEqual([b.type for b in ordered], ["ECBehaviorCollider", "ECBehaviorComponent"])


class BehaviorIdentifierTest(unittest.TestCase):
    def test_first_behavior_of_type_has_no_identifier(self):
        self.assertEqual(lm.camera(0, 60.0).id, "")
        self.assertEqual(lm.sky(0, "/igde/skies/static.desky").id, "")

    def test_additional_behavior_of_type_gets_identifier(self):
        first = lm.camera(0, 60.0)
        second = lm.camera(1, 60.0)
        self.assertNotEqual(second.id, "")
        self.assertNotEqual(second.id, first.id)


class ShapeListTest(unittest.TestCase):
    def test_sphere_and_box_entries(self):
        text = lm.shape_list([
            lm.shape_sphere(2.0),
            lm.shape_box((1.0, 0.5, 0.25), (0.0, 1.0, 0.0)),
        ])
        self.assertEqual(text, "sphere:radius,2.0 box:position,0.0,1.0,0.0:extends,1.0,0.5,0.25")

    def test_collider_shape_property(self):
        behavior = lm.collider("static", lm.shape_sphere(1.0))
        shape = [p for p in behavior.props if p.name == ".shape"]
        self.assertEqual(len(shape), 1)
        self.assertEqual(shape[0].value, "sphere:radius,1.0")


class ElementClassTest(unittest.TestCase):
    def test_blueprint_suffix_removed(self):
        self.assertEqual(lm.element_base_name("BP_Door_C"), "UE_BP_Door")
        self.assertEqual(lm.element_base_name("StaticMeshActor"), "UE_StaticMeshActor")

    def test_equal_behaviors_share_class_different_ones_get_suffix(self):
        registry = lm.ElementClassRegistry()
        a = [lm.component(0, "content/a.demodel")]
        b = [lm.component(0, "content/b.demodel")]
        self.assertEqual(registry.name_for("StaticMeshActor", "Actor", a), "UE_StaticMeshActor")
        self.assertEqual(registry.name_for("StaticMeshActor", "Actor", a), "UE_StaticMeshActor")
        self.assertEqual(registry.name_for("StaticMeshActor", "Actor", b), "UE_StaticMeshActor_2")

    def test_property_names_and_types(self):
        root = lm.build_deeclass("UE_Lamp", "Actor", [
            lm.light(0, "spot", (1.0, 0.5, 0.0), 2.0, 3.0, spot_angle=45.0, offset=(0.0, 1.0, 0.0)),
        ])
        behavior = root.find("behavior")
        self.assertEqual(root.get("class"), "Actor")
        self.assertEqual(behavior.get("type"), "ECBehaviorLight")
        self.assertEqual(behavior.find("string").get("name"), ".type")
        self.assertEqual(behavior.find("string").text, "spot")
        color = behavior.find("color")
        self.assertEqual((color.get("r"), color.get("g"), color.get("b")), ("1.0", "0.5", "0.0"))
        self.assertEqual(behavior.find("vector").get("name"), ".position")
        self.assertIsNotNone(behavior.find("float[@name='.spotAngle']"))

    def test_empty_identifier_is_omitted(self):
        root = lm.build_deeclass("UE_Lamp", "Actor", [
            lm.light(0, "point", (1.0, 1.0, 1.0), 2.0, 3.0),
            lm.component(1, "content/a.demodel"),
        ])
        behaviors = root.findall("behavior")
        self.assertNotIn("id", behaviors[0].attrib)
        self.assertEqual(behaviors[1].get("id"), "component1")

    def test_zero_offset_is_omitted(self):
        behavior = lm.emitter(0, "content/fx/Spark.depemit", offset=(0.0, 0.0, 0.0))
        self.assertEqual(len(behavior.props), 1)

    def test_speaker_boolean_values(self):
        behavior = lm.speaker(0, "content/snd/a.ogg", 1.0, 10.0, looping=True, playing=False)
        booleans = {p.name: p.value for p in behavior.props if p.tag == "boolean"}
        self.assertEqual(booleans, {".looping": True, ".playing": False})


class EmitterTest(unittest.TestCase):
    def test_parameters_use_id_and_value_child(self):
        root = lm.build_depemit("Spark", "content/fx/spark.deskin", [
            lm.EmitterParameter("timeToLive", 1.5),
            lm.EmitterParameter("size", 0.2, spread=0.05),
        ])
        params = root.findall("type/parameter")
        self.assertEqual([p.get("id") for p in params], ["timeToLive", "size"])
        self.assertEqual(params[0].find("value").text, "1.5")
        self.assertEqual(params[1].find("spread").text, "0.05")


class WorldTest(unittest.TestCase):
    def test_world_size_has_minimum(self):
        self.assertEqual(lm.world_size([(0.0, 0.0, 0.0)]), (100.0, 100.0, 100.0))

    def test_world_size_covers_positions(self):
        size = lm.world_size([(300.0, 0.0, -20.0)])
        self.assertEqual(size, (700.0, 100.0, 140.0))

    def test_object_ids_and_optional_transforms(self):
        objects = [
            lm.PlacedObject("UE_A", (1.0, 2.0, 3.0)),
            lm.PlacedObject("UE_B", (0.0, 0.0, 0.0), rotation=(0.0, 90.0, 0.0), scale=(2.0, 1.0, 1.0)),
        ]
        root = lm.build_deworld((100.0, 100.0, 100.0), objects)
        self.assertEqual(root.find("nextObjectID").text, "3")
        nodes = root.findall("object")
        self.assertEqual([n.get("id") for n in nodes], ["1", "2"])
        self.assertIsNone(nodes[0].find("rotation"))
        self.assertIsNone(nodes[0].find("scaling"))
        self.assertEqual(nodes[1].find("rotation").get("y"), "90.0")
        self.assertEqual(nodes[1].find("classname").text, "UE_B")

    def test_serialized_document_has_declaration(self):
        data = xml_writer.to_bytes(lm.build_deworld((100.0, 100.0, 100.0), []))
        self.assertTrue(data.startswith(b"<?xml"))


class DirectionalLightTest(unittest.TestCase):
    def toward_sun(self, pitch: float, yaw: float) -> tuple:
        """Direction toward the sun in Drag[en]gine: third column of the matrix built from the sun orientation."""
        euler = [math.radians(v) for v in coords.directional_light_orientation(pitch, yaw, 0.0)]
        m = coords.matrix_from_euler(*euler)
        return tuple(m[i][2] for i in range(3))

    def assertVector(self, actual, expected):
        for a, e in zip(actual, expected):
            self.assertAlmostEqual(a, e, places=5)

    def test_pitch_lifts_sun_above_horizon(self):
        self.assertVector(self.toward_sun(-50.0, 0.0), (0.0, math.sin(math.radians(50)), -math.cos(math.radians(50))))

    def test_yaw_turns_sun_direction(self):
        self.assertVector(self.toward_sun(-30.0, 90.0), (-math.cos(math.radians(30)), 0.5, 0.0))


class SkyPlanTest(unittest.TestCase):
    PATH = "/content/Maps/L_A_sky.desky"

    def test_sun_gets_generated_sky_with_skylight_background(self):
        sun = lm.Sun((61.0, 62.0, 0.0), (1.0, 1.0, 1.0), 10.0)
        plan = lm.plan_sky([(3, sun)], [(5, 2.0)], self.PATH)
        self.assertEqual((plan.owner, plan.path), (3, self.PATH))
        layers = plan.desky.findall("layer")
        self.assertEqual([layer.find("name").text for layer in layers], ["Skymap", "Sun"])
        self.assertEqual(layers[0].find("intensity").text, "40.0")
        self.assertEqual(layers[1].find("lightIntensity").text, "16.0")
        self.assertEqual(layers[1].find("lightOrientation").get("x"), "61.0")

    def test_sun_light_color_uses_zero_to_one_components(self):
        sun = lm.Sun((0.0, 0.0, 0.0), (1.0, 0.5, 0.0), 10.0)
        light_color = lm.build_desky(sun, None).find("layer").find("lightColor")
        self.assertEqual((light_color.get("r"), light_color.get("g"), light_color.get("b")), ("1.0", "0.5", "0.0"))

    def test_sun_without_skylight_has_no_background(self):
        plan = lm.plan_sky([(0, lm.Sun((0.0, 0.0, 0.0), (1.0, 1.0, 1.0), 10.0))], [], self.PATH)
        self.assertEqual([layer.find("name").text for layer in plan.desky.findall("layer")], ["Sun"])

    def test_sky_light_alone_uses_default_sky(self):
        plan = lm.plan_sky([], [(2, 1.0)], self.PATH)
        self.assertEqual((plan.owner, plan.path, plan.desky), (2, lm.DEFAULT_SKY, None))

    def test_no_light_no_sky(self):
        self.assertIsNone(lm.plan_sky([], [], self.PATH))


if __name__ == "__main__":
    unittest.main()
