import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Content" / "Python"))

from convert_unreal_to_dragengine import animator_model  # noqa: E402
from convert_unreal_to_dragengine.animator_model import Controller  # noqa: E402


def _blend(curve, value):
    """Evaluates a linear curve with the points sorted by x, clamped at the ends."""
    if value <= curve[0][0]:
        return curve[0][1]
    for (x0, y0), (x1, y1) in zip(curve, curve[1:]):
        if x0 <= value <= x1:
            return y0 + (y1 - y0) * (value - x0) / (x1 - x0)
    return curve[-1][1]


class ChainCurveTests(unittest.TestCase):

    def test_first_sample_is_always_fully_applied(self):
        positions = [0.0, 0.5, 1.0]
        self.assertEqual(animator_model.chain_curve(positions, 0), [(0.0, 1.0), (1.0, 1.0)])

    def test_ramp_between_neighbouring_samples(self):
        positions = [0.0, 0.5, 1.0]
        self.assertEqual(animator_model.chain_curve(positions, 1), [(0.0, 0.0), (0.5, 1.0), (1.0, 1.0)])

    def test_sequential_blend_gives_linear_interpolation(self):
        # Applying samples in order, the last one whose factor is above zero decides the mix.
        # Verifies the ramps of the three samples reproduce linear interpolation between values.
        positions = [0.0, 0.25, 1.0]
        values = [0.0, 10.0, 20.0]
        for x in [0.0, 0.1, 0.25, 0.6, 1.0]:
            out = 0.0
            for index, value in enumerate(values):
                factor = _blend(animator_model.chain_curve(positions, index), x)
                out = out * (1 - factor) + value * factor
            expected = None
            for (p0, v0), (p1, v1) in zip(zip(positions, values), zip(positions[1:], values[1:])):
                if p0 <= x <= p1:
                    expected = v0 + (v1 - v0) * (x - p0) / (p1 - p0)
            self.assertAlmostEqual(out, expected, places=6)


class BlendSpaceAnimatorTests(unittest.TestCase):

    def test_parent_and_clip_references_are_relative(self):
        parent, subs = animator_model.build_blend_space(
            "content/Locomotion/BS_Move", "content/Mesh/SK_Hero.derig", "BS_Move", "Speed",
            0.0, 600.0,
            [(0.0, "content/Anim/Idle", "Idle"), (600.0, "content/Anim/Run/Jog", "Jog")])
        parent_file, parent_animator = parent
        self.assertEqual(parent_file, "content/Locomotion/BS_Move.deanimator")
        self.assertEqual(parent_animator.rig, "../Mesh/SK_Hero.derig")
        self.assertEqual(parent_animator.controllers, [Controller("Speed", 0.0, 600.0)])
        self.assertEqual([link.controller for link in parent_animator.links], [0, 0])

        sub_files = {file: sub for file, sub in subs}
        self.assertEqual(set(sub_files), {"content/Anim/Idle.deanimator", "content/Anim/Run/Jog.deanimator"})
        jog = sub_files["content/Anim/Run/Jog.deanimator"]
        self.assertEqual(jog.rig, "../../Mesh/SK_Hero.derig")
        self.assertEqual(jog.animation, "Jog.deanim")
        self.assertEqual(jog.rules[0].move_name, "Jog")

    def test_group_references_each_sample_through_its_link(self):
        (_, parent), _ = animator_model.build_blend_space(
            "content/BS", "content/SK.derig", "BS", "Speed", 0.0, 1.0,
            [(0.0, "content/A", "A"), (0.5, "content/B", "B"), (1.0, "content/A", "A")])
        group = parent.rules[0]
        self.assertEqual([rule.path for rule in group.rules],
                         ["A.deanimator", "B.deanimator", "A.deanimator"])
        self.assertEqual([rule.blend_links for rule in group.rules], [[0], [1], [2]])
        self.assertEqual([link.name for link in parent.links], ["A", "B", "A"])

    def test_clip_shared_by_samples_is_written_once(self):
        _, subs = animator_model.build_blend_space(
            "content/BS", "content/SK.derig", "BS", "Speed", 0.0, 1.0,
            [(0.0, "content/A", "A"), (1.0, "content/A", "A")])
        self.assertEqual(len(subs), 1)


class BlendSpace2DAnimatorTests(unittest.TestCase):

    def _build(self):
        return animator_model.build_blend_space_2d(
            "content/BS2", "content/SK.derig", "BS2", ("Speed", 0.0, 600.0), ("Lean", -1.0, 1.0),
            [(-1.0, [(0.0, "content/A", "A"), (600.0, "content/B", "B")]),
             (1.0, [(0.0, "content/C", "C"), (600.0, "content/B", "B")])])

    def test_parent_comes_first_with_two_controllers(self):
        outputs = self._build()
        parent_file, parent = outputs[0]
        self.assertEqual(parent_file, "content/BS2.deanimator")
        self.assertEqual([c.name for c in parent.controllers], ["Speed", "Lean"])
        self.assertEqual(outputs[1][0], "content/BS2_row0.deanimator")
        self.assertEqual(outputs[1][1].controllers, [Controller("Speed", 0.0, 600.0)])

    def test_rows_are_blended_along_vertical_controller_with_one_link_each(self):
        _, parent = self._build()[0]
        self.assertEqual([(link.name, link.controller) for link in parent.links],
                         [("row0", 1), ("row1", 1)])
        self.assertEqual(parent.links[0].curve, [(0.0, 1.0), (1.0, 1.0)])
        self.assertEqual(parent.links[1].curve, [(0.0, 0.0), (1.0, 1.0)])
        group = parent.rules[0]
        self.assertEqual([rule.path for rule in group.rules],
                         ["BS2_row0.deanimator", "BS2_row1.deanimator"])

    def test_row_clip_subs_are_written_for_each_row(self):
        paths = [file for file, _ in self._build()]
        self.assertIn("content/A.deanimator", paths)
        self.assertIn("content/C.deanimator", paths)
        self.assertIn("content/B.deanimator", paths)


class AnimatorXmlTests(unittest.TestCase):

    def test_xml_contains_controllers_links_and_group(self):
        (_, parent), _ = animator_model.build_blend_space(
            "content/BS", "content/SK.derig", "BS", "Speed", 0.0, 600.0,
            [(0.0, "content/Idle", "Idle"), (600.0, "content/Run", "Run")])
        root = animator_model.build_animator(parent)
        self.assertEqual(root.find("rig").text, "SK.derig")
        self.assertEqual(root.find("controller/name").text, "Speed")
        limits = root.find("controller/limits")
        self.assertEqual((limits.get("min"), limits.get("max")), ("0", "600"))
        self.assertEqual(len(root.findall("link")), 2)
        self.assertEqual(root.find("ruleGroup/ruleSubAnimator/pathAnimator").text, "Idle.deanimator")
        self.assertEqual(root.find("ruleGroup/ruleSubAnimator/target/link").text, "0")


if __name__ == "__main__":
    unittest.main()
