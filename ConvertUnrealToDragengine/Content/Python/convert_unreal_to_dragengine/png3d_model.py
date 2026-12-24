"""Writes Drag[en]gine .png3d images (tar archives with one png per z slice) and reads uncompressed DDS layers.

Needs Pillow. Cube maps have 6 layers in the DDS face order +X, -X, +Y, -Y, +Z, -Z, which is also the z order the
engine uses for depth 6 images.
"""

import io
import struct
import tarfile
import time
from pathlib import Path
from typing import List, Sequence, Tuple

_DDS_MAGIC = b"DDS "
_DATA_OFFSET = 128  # magic plus the 124 byte header
_DDPF_ALPHAPIXELS = 0x1
_DDPF_FOURCC = 0x4
_DDPF_RGB = 0x40
_DDPF_LUMINANCE = 0x20000
_DDSCAPS2_CUBEMAP = 0x200
_DDSCAPS2_VOLUME = 0x200000
_CUBE_FACES = 6


def slice_name(z: int) -> str:
    """Tar entry name of a slice. The engine reads the number between the leading z and the .png extension."""
    return f"z{z}.png"


def write_png3d(path: Path, slices: Sequence) -> None:
    """Writes PIL images as slices z=0..n-1. All slices must have the same size and mode."""
    if not slices:
        raise ValueError("a png3d needs at least one slice")
    path.parent.mkdir(parents=True, exist_ok=True)
    mtime = int(time.time())
    with tarfile.open(path, "w", format=tarfile.USTAR_FORMAT) as tar:
        for z, image in enumerate(slices):
            buffer = io.BytesIO()
            image.save(buffer, "PNG")
            data = buffer.getvalue()
            info = tarfile.TarInfo(slice_name(z))
            info.size = len(data)
            info.mode = 0o600
            info.mtime = mtime
            tar.addfile(info, io.BytesIO(data))


def _channel_order(masks: dict) -> str:
    """Channel letters of an uncompressed format ordered by byte position, for example 'BGRA'."""
    order = []
    for name, mask in masks.items():
        if not mask:
            continue
        shift = (mask & -mask).bit_length() - 1
        if mask != (0xFF << shift):
            raise ValueError("only 8 bit channels are supported")
        order.append((shift, name))
    return "".join(name for _, name in sorted(order))


def read_dds(data: bytes) -> Tuple[str, List]:
    """Reads an uncompressed DDS file. Returns the kind ('2d', 'cube' or 'volume') and its layers as PIL images.

    Only the first mip level is used. Compressed formats raise ValueError.
    """
    from PIL import Image

    if len(data) < _DATA_OFFSET or data[:4] != _DDS_MAGIC:
        raise ValueError("not a DDS file")
    height, width = struct.unpack_from("<2I", data, 12)
    depth = max(1, struct.unpack_from("<I", data, 24)[0])
    mips = max(1, struct.unpack_from("<I", data, 28)[0])
    pf_flags, fourcc, bit_count, r_mask, g_mask, b_mask, a_mask = struct.unpack_from("<7I", data, 80)
    caps2 = struct.unpack_from("<I", data, 112)[0]

    if pf_flags & _DDPF_FOURCC:
        raise ValueError("compressed DDS formats are not supported")
    if pf_flags & _DDPF_LUMINANCE and bit_count == 8:
        mode, raw_mode = "L", "L"
    elif pf_flags & _DDPF_RGB:
        raw_mode = _channel_order({"R": r_mask, "G": g_mask, "B": b_mask, "A": a_mask})
        if len(raw_mode) * 8 != bit_count:
            raise ValueError(f"unsupported DDS channel layout '{raw_mode}' with {bit_count} bits")
        mode = "RGBA" if "A" in raw_mode else "RGB"
    else:
        raise ValueError("unsupported DDS pixel format")
    bytes_per_pixel = bit_count // 8

    face_bytes = width * height * bytes_per_pixel
    if caps2 & _DDSCAPS2_CUBEMAP:
        kind = "cube"
        # each face stores all its mip levels, the faces follow each other
        mip_pixels = sum(max(1, width >> i) * max(1, height >> i) for i in range(mips))
        face_stride = mip_pixels * bytes_per_pixel
        offsets = [_DATA_OFFSET + f * face_stride for f in range(_CUBE_FACES)]
    elif caps2 & _DDSCAPS2_VOLUME:
        kind = "volume"
        offsets = [_DATA_OFFSET + z * face_bytes for z in range(depth)]
    else:
        kind = "2d"
        offsets = [_DATA_OFFSET]

    if len(data) < offsets[-1] + face_bytes:
        raise ValueError("DDS file is truncated")
    layers = [Image.frombytes(mode, (width, height), data[o:o + face_bytes], "raw", raw_mode) for o in offsets]
    return kind, layers
