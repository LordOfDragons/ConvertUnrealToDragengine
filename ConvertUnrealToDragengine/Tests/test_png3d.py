import io
import struct
import sys
import tarfile
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Content" / "Python"))

from PIL import Image  # noqa: E402

from convert_unreal_to_dragengine import png3d_model  # noqa: E402


def _dds_bgra(colors, width, height, caps2=0, mips=1):
    """Builds an uncompressed BGRA8 DDS. colors has one solid (r, g, b) per layer, each layer stores all its mips."""
    buf = bytearray(128)
    buf[0:4] = b"DDS "
    struct.pack_into("<I", buf, 4, 124)
    struct.pack_into("<I", buf, 8, 0x1 | 0x2 | 0x4 | 0x1000 | (0x20000 if mips > 1 else 0))
    struct.pack_into("<2I", buf, 12, height, width)
    struct.pack_into("<I", buf, 24, len(colors) if caps2 == 0x200000 else 1)
    struct.pack_into("<I", buf, 28, mips)
    struct.pack_into("<8I", buf, 76, 32, 0x41, 0, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    struct.pack_into("<I", buf, 112, caps2)
    body = bytearray()
    for color in colors:
        for level in range(mips):
            pixels = max(1, width >> level) * max(1, height >> level)
            body += bytes([color[2], color[1], color[0], 255]) * pixels
    return bytes(buf + body)


class Png3dWriteTest(unittest.TestCase):
    def test_slices_are_tar_entries_in_z_order(self):
        colors = [(255, 0, 0), (0, 255, 0), (0, 0, 255)]
        slices = [Image.new("RGB", (2, 2), c) for c in colors]
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "volume.png3d"
            png3d_model.write_png3d(path, slices)
            with tarfile.open(path) as tar:
                self.assertEqual(tar.getnames(), ["z0.png", "z1.png", "z2.png"])
                for z, color in enumerate(colors):
                    image = Image.open(io.BytesIO(tar.extractfile(f"z{z}.png").read())).convert("RGB")
                    self.assertEqual(image.getpixel((0, 0)), color)

    def test_cube_has_six_slices(self):
        slices = [Image.new("L", (1, 1), z * 40) for z in range(6)]
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "cube.png3d"
            png3d_model.write_png3d(path, slices)
            with tarfile.open(path) as tar:
                self.assertEqual(len(tar.getnames()), 6)
                self.assertEqual(tar.getnames()[5], "z5.png")

    def test_empty_slice_list_is_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                png3d_model.write_png3d(Path(tmp) / "empty.png3d", [])


class DdsReadTest(unittest.TestCase):
    def test_cube_faces_keep_dds_order_with_mips(self):
        colors = [(10 * i, 0, 0) for i in range(6)]
        kind, layers = png3d_model.read_dds(_dds_bgra(colors, 4, 4, caps2=0x200, mips=3))
        self.assertEqual(kind, "cube")
        self.assertEqual(len(layers), 6)
        for layer, color in zip(layers, colors):
            self.assertEqual(layer.size, (4, 4))
            self.assertEqual(layer.convert("RGB").getpixel((3, 3)), color)

    def test_volume_slices_are_read_in_order(self):
        colors = [(0, 0, 50), (0, 0, 100), (0, 0, 150)]
        kind, layers = png3d_model.read_dds(_dds_bgra(colors, 2, 2, caps2=0x200000))
        self.assertEqual(kind, "volume")
        self.assertEqual([l.convert("RGB").getpixel((0, 0)) for l in layers], colors)

    def test_compressed_dds_is_rejected(self):
        data = bytearray(_dds_bgra([(0, 0, 0)], 4, 4))
        struct.pack_into("<2I", data, 80, 0x4, 0x31545844)  # DDPF_FOURCC, DXT1
        with self.assertRaises(ValueError):
            png3d_model.read_dds(bytes(data))


if __name__ == "__main__":
    unittest.main()
