import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Content" / "Python"))

from convert_unreal_to_dragengine import anim_model, coords  # noqa: E402
from convert_unreal_to_dragengine.anim_model import AnimKey, AnimMove  # noqa: E402


def _key(frame: int) -> AnimKey:
    return AnimKey(frame, (1.0, 2.0, 3.0), (0.1, 0.2, 0.3), (1.0, 1.0, 1.0))


def _read_string8(data: bytes, pos: int):
    length = data[pos]
    return data[pos + 1:pos + 1 + length].decode("utf-8"), pos + 1 + length


class DeAnimLayoutTests(unittest.TestCase):

    def test_header_bones_and_move_layout(self):
        move = AnimMove("Walk", 1.0, 2, [[_key(0), _key(1), _key(2)], [_key(0), _key(2)]])
        data = anim_model.build_deanim(["root", "hip"], [move])

        self.assertEqual(data[:24], b"Drag[en]gine Animation  ")
        self.assertEqual(data[24], 2)  # version
        self.assertEqual(struct.unpack_from("<H", data, 26)[0], 2)  # bone count
        name, pos = _read_string8(data, 28)
        self.assertEqual(name, "root")
        name, pos = _read_string8(data, pos)
        self.assertEqual(name, "hip")
        self.assertEqual(struct.unpack_from("<H", data, pos)[0], 0)  # no vertex position sets
        self.assertEqual(struct.unpack_from("<H", data, pos + 2)[0], 1)  # one move
        name, pos = _read_string8(data, pos + 4)
        self.assertEqual(name, "Walk")
        self.assertAlmostEqual(struct.unpack_from("<f", data, pos)[0], 1.0)
        self.assertEqual(struct.unpack_from("<H", data, pos + 4)[0], 2)  # playtime frames
        pos += 6

        self.assertEqual(data[pos], anim_model.BONE_FLAGS)
        self.assertEqual(struct.unpack_from("<H", data, pos + 1)[0], 3)  # keyframe count of the root
        self.assertEqual(struct.unpack_from("<H", data, pos + 3)[0], 0)  # first frame index
        values = struct.unpack_from("<9f", data, pos + 5)
        for actual, expected in zip(values, (1.0, 2.0, 3.0, 0.1, 0.2, 0.3, 1.0, 1.0, 1.0)):
            self.assertAlmostEqual(actual, expected, places=6)

    def test_mismatched_bone_keys_are_rejected(self):
        move = AnimMove("Idle", 0.0, 1, [[_key(0)]])
        with self.assertRaises(ValueError):
            anim_model.build_deanim(["root", "hip"], [move])

    def test_frame_intervals_cover_length_and_are_never_zero(self):
        self.assertEqual(anim_model.frame_intervals(2.0, 30.0), 60)
        self.assertEqual(anim_model.frame_intervals(0.0, 30.0), 1)
        self.assertAlmostEqual(anim_model.frame_time(2.0, 4, 1), 0.5)


class RestRebaseTests(unittest.TestCase):

    def test_delta_composed_with_rest_reproduces_absolute_pose(self):
        rest_rot = coords.rotation_to_de(coords.quaternion_to_matrix(0.1, 0.5, -0.2, 0.8))
        rest_rot = coords.mat_mul(rest_rot, coords.matrix_from_euler(0.3, -0.7, 1.1))
        rest_pos = (0.4, 1.2, -0.3)
        pose_rot = coords.matrix_from_euler(-0.2, 0.9, 0.5)
        pose_pos = (1.0, -2.0, 0.5)

        delta_rot, delta_pos = coords.rebase_to_rest(rest_rot, rest_pos, pose_rot, pose_pos)

        for point in ((0.0, 0.0, 0.0), (1.0, 2.0, 3.0), (-0.5, 0.25, 4.0)):
            delta_point = coords.mat_vec(delta_rot, point)
            delta_point = tuple(delta_point[i] + delta_pos[i] for i in range(3))
            rebased = tuple(coords.mat_vec(rest_rot, delta_point)[i] + rest_pos[i] for i in range(3))
            expected = tuple(coords.mat_vec(pose_rot, point)[i] + pose_pos[i] for i in range(3))
            for actual, wanted in zip(rebased, expected):
                self.assertAlmostEqual(actual, wanted, places=9)

    def test_pose_equal_to_rest_gives_identity_delta(self):
        rest_rot = coords.matrix_from_euler(0.3, -0.7, 1.1)
        delta_rot, delta_pos = coords.rebase_to_rest(rest_rot, (1.0, 2.0, 3.0), rest_rot, (1.0, 2.0, 3.0))
        for i in range(3):
            self.assertAlmostEqual(delta_pos[i], 0.0, places=9)
            for j in range(3):
                self.assertAlmostEqual(delta_rot[i][j], 1.0 if i == j else 0.0, places=9)


if __name__ == "__main__":
    unittest.main()
