"""Tests for the material conversion that do not need the editor."""

import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Content" / "Python"))

from convert_unreal_to_dragengine import asset_paths, image_ops, material_model as mm  # noqa: E402


def tex(path, param="", srgb=True):
    return mm.TextureRef(path, param, srgb)


def props(plan):
    return {p.name: p for p in plan.properties}


class AssetPathTests(unittest.TestCase):
    def test_game_content_keeps_project_local_path(self):
        self.assertEqual(asset_paths.package_to_rel_path("/Game/Env/Wall/M_Wall"), "content/Env/Wall/M_Wall")

    def test_plugin_content_keeps_mount_name(self):
        self.assertEqual(asset_paths.package_to_rel_path("/MyPlugin/Tex/T_A"), "content/MyPlugin/Tex/T_A")

    def test_relative_reference(self):
        self.assertEqual(asset_paths.relative_reference("content/A/M.deskin", "content/A/T.png"), "T.png")
        self.assertEqual(asset_paths.relative_reference("content/A/M.deskin", "content/B/T.png"), "../B/T.png")


class PlanTests(unittest.TestCase):
    def test_packed_orm_texture_is_split_into_grayscale_images(self):
        orm = tex("/Game/T/T_ORM", srgb=False)
        desc = mm.MaterialDesc("/Game/M/M_Wall", signals={
            "base_color": mm.Signal(tex("/Game/T/T_Color")),
            "normal": mm.Signal(tex("/Game/T/T_Normal", srgb=False)),
            "ambient_occlusion": mm.Signal(orm, "r"),
            "roughness": mm.Signal(orm, "g"),
            "metallic": mm.Signal(orm, "b"),
        })
        plan = mm.plan_skin(desc)
        p = props(plan)

        self.assertEqual(p["ambient.occlusion"].job.rel_path, "content/T/T_ORM_r.png")
        self.assertEqual(p["roughness"].job.rel_path, "content/T/T_ORM_g.png")
        self.assertEqual(p["ambient.occlusion"].job.kind, "channel")
        self.assertEqual(p["normal"].job.kind, "copy")
        self.assertEqual(p["color"].job.kind, "color_mix")
        self.assertEqual(p["reflectivity"].job.rel_path, "content/M/M_Wall_reflectivity.png")

        root = mm.build_skin_xml(plan)
        images = {n.get("property"): n.text for n in root.iter("image")}
        self.assertEqual(images["roughness"], "../T/T_ORM_g.png")
        self.assertEqual(images["normal"], "../T/T_Normal.png")

    def test_plain_textures_are_copied_and_tint_is_encoded(self):
        desc = mm.MaterialDesc("/Game/M_A", signals={
            "base_color": mm.Signal(tex("/Game/T_C", srgb=False), consts=[mm.Const((0.25, 0.25, 0.25))]),
            "roughness": mm.Signal(consts=[mm.Const((0.3,))]),
        })
        p = props(mm.plan_skin(desc))
        self.assertEqual(p["color"].job.kind, "copy")
        self.assertEqual(p["color.gamma"].value, (1.0, 1.0, 1.0))
        self.assertAlmostEqual(p["color.tint"].value[0], 0.25 ** (1 / 2.2))
        self.assertEqual(p["roughness"].value, (0.3,))
        self.assertAlmostEqual(p["reflectivity"].value[0], 0.04 ** (1 / 2.2))

    def test_constant_metal_blends_reflectivity(self):
        desc = mm.MaterialDesc("/Game/M_A", signals={
            "base_color": mm.Signal(consts=[mm.Const((1.0, 1.0, 1.0, 1.0))]),
            "metallic": mm.Signal(consts=[mm.Const((1.0,))]),
        })
        p = props(mm.plan_skin(desc))
        self.assertEqual(p["color"].value, (0.0, 0.0, 0.0))
        self.assertAlmostEqual(p["reflectivity"].value[0], 1.0)

    def test_blend_modes(self):
        opacity = mm.Signal(tex("/Game/T_O"), "a")
        masked = mm.plan_skin(mm.MaterialDesc("/Game/M_A", "masked", signals={"opacity_mask": opacity}))
        self.assertEqual(props(masked)["solidity"].job.rel_path, "content/T_O_a.png")
        self.assertEqual(props(masked)["solidity.masked"].value, (1.0,))

        translucent = mm.plan_skin(mm.MaterialDesc("/Game/M_A", "translucent", signals={"opacity": opacity}))
        self.assertIn("transparency", props(translucent))
        self.assertNotIn("solidity", props(translucent))

    def test_emissive_intensity_and_tiling(self):
        desc = mm.MaterialDesc("/Game/M_A", tex_scale=(4.0, 2.0), signals={
            "emissive": mm.Signal(consts=[mm.Const((2.0, 1.0, 0.0))])})
        p = props(mm.plan_skin(desc))
        self.assertEqual(p["emissivity.intensity"].value, (2.0,))
        self.assertEqual(p["emissivity"].value, (1.0, 0.5, 0.0))
        self.assertEqual(p["texcoord.scale"].value, (4.0, 2.0))

    def test_instance_parameters_override_parent(self):
        desc = mm.MaterialDesc("/Game/M_I", signals={
            "base_color": mm.Signal(tex("/Game/T_Old", "Albedo")),
            "roughness": mm.Signal(consts=[mm.Const((0.5,), "Rough")]),
        })
        mm.apply_parameters(desc, {"Rough": 0.9}, {}, {"Albedo": tex("/Game/T_New")})
        self.assertEqual(desc.signals["base_color"].texture.path, "/Game/T_New")
        self.assertEqual(desc.signals["roughness"].scale(1), (0.9,))

    def test_dropping_failed_images(self):
        desc = mm.MaterialDesc("/Game/M_A", signals={"base_color": mm.Signal(tex("/Game/T_C"))})
        plan = mm.plan_skin(desc)
        plan.drop_jobs({"content/T_C.png"})
        self.assertNotIn("color", props(plan))


@unittest.skipUnless(image_ops.pillow_available(), "Pillow not installed")
class ImageTests(unittest.TestCase):
    def setUp(self):
        from PIL import Image
        self.tmp = tempfile.TemporaryDirectory()
        root = Path(self.tmp.name)
        packed = Image.new("RGB", (2, 1))
        packed.putdata([(10, 100, 255), (20, 200, 0)])
        packed.save(root / "orm.png")
        Image.new("RGB", (2, 1), (200, 100, 50)).save(root / "base.png")
        self.files = {"/Game/orm": root / "orm.png", "/Game/base": root / "base.png"}
        self.session = image_ops.ImageSession(lambda ref: self.files[ref.path])
        self.out = root / "out"

    def tearDown(self):
        self.tmp.cleanup()

    def test_channel_extraction_and_invert(self):
        from PIL import Image
        job = mm.ImageJob("g.png", "channel", tex("/Game/orm"), "g", invert=True)
        self.session.run(job, self.out / "g.png")
        image = Image.open(self.out / "g.png")
        self.assertEqual((image.mode, list(image.getdata())), ("L", [155, 55]))

    def test_metallic_texture_mixes_color_and_reflectivity(self):
        from PIL import Image
        common = dict(texture=tex("/Game/base"), texture2=tex("/Game/orm"), channel2="b", f0=0.2)
        self.session.run(mm.ImageJob("r.png", "reflectivity", **common), self.out / "r.png")
        self.session.run(mm.ImageJob("c.png", "color_mix", **common), self.out / "c.png")
        reflectivity = list(Image.open(self.out / "r.png").getdata())
        color = list(Image.open(self.out / "c.png").getdata())
        self.assertEqual(reflectivity[0], (200, 100, 50))  # fully metallic
        self.assertEqual(reflectivity[1], (51, 51, 51))  # dielectric
        self.assertEqual(color[0], (0, 0, 0))
        self.assertEqual(color[1], (200, 100, 50))

    def test_copy_does_not_need_pillow_ops(self):
        self.session.run(mm.ImageJob("b.png", "copy", tex("/Game/base")), self.out / "b.png")
        self.assertTrue((self.out / "b.png").is_file())


class LayeredTextureTests(unittest.TestCase):
    def layered(self, path):
        return mm.TextureRef(path, "", True, layered=True)

    def test_unmodified_cube_texture_is_referenced_as_png3d(self):
        desc = mm.MaterialDesc("/Game/M_Sky", signals={"base_color": mm.Signal(self.layered("/Game/T/T_Cube"))})
        plan = mm.plan_skin(desc)
        prop = props(plan)["color"]

        self.assertEqual(prop.image_rel(), "content/T/T_Cube.png3d")
        self.assertIsNone(prop.job)
        images = {n.get("property"): n.text for n in mm.build_skin_xml(plan).iter("image")}
        self.assertEqual(images["color"], "T/T_Cube.png3d")

    def test_modified_layered_texture_is_skipped_with_warning(self):
        desc = mm.MaterialDesc("/Game/M_Vol", signals={
            "ambient_occlusion": mm.Signal(self.layered("/Game/T/T_Vol"), "r"),
        })
        plan = mm.plan_skin(desc)

        self.assertNotIn("ambient.occlusion", props(plan))
        self.assertTrue(any("T_Vol" in w for w in plan.warnings))

    def test_missing_layered_image_is_dropped_after_write(self):
        with tempfile.TemporaryDirectory() as tmp:
            data = Path(tmp)
            (data / "content" / "T").mkdir(parents=True)
            (data / "content" / "T" / "T_Cube.png3d").write_bytes(b"")
            plan = mm.SkinPlan("content/M/M.deskin", [
                mm.Prop("image", "color", rel_path="content/T/T_Cube.png3d"),
                mm.Prop("image", "emissivity", rel_path="content/T/T_Missing.png3d"),
            ])
            messages = plan.drop_unwritten(data)

        self.assertEqual([p.name for p in plan.properties], ["color"])
        self.assertTrue(any("T_Missing" in m for m in messages))


if __name__ == "__main__":
    unittest.main()
