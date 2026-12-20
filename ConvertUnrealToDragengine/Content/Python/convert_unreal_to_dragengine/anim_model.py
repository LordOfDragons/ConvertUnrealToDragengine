"""Binary animation format (.deanim) version 2 written from sampled bone poses.

Keyframes hold absolute bone transforms relative to the parent bone (the animator applies them with
the overwrite blend mode), so the sampled local transforms are written as they are. Every bone gets
a keyframe for each frame of the move, with frame indices in the move's time base.
"""

import math
import struct
from dataclasses import dataclass, field
from typing import List, Sequence

from .coords import Vec3
from .mesh_model import _string8

SIGNATURE = b"Drag[en]gine Animation  "
VERSION = 2
MAX_FRAMES = 0xFFFF

# bone flags, few keyframes with all three channels stored as float
FLAG_HAS_VAR_POS = 0x1
FLAG_HAS_VAR_ROT = 0x2
FLAG_HAS_VAR_SCALE = 0x4
FLAG_HAS_FEW_KEYFRAMES = 0x8
FLAG_FORMAT_FLOAT = 0x20
BONE_FLAGS = FLAG_HAS_VAR_POS | FLAG_HAS_VAR_ROT | FLAG_HAS_VAR_SCALE | FLAG_HAS_FEW_KEYFRAMES | FLAG_FORMAT_FLOAT


@dataclass
class AnimKey:
    frame: int
    position: Vec3
    rotation: Vec3  # euler angles in radians, Drag[en]gine convention
    scale: Vec3


@dataclass
class AnimMove:
    name: str
    playtime: float  # seconds
    intervals: int  # number of frame steps, the sampled frames are 0..intervals
    bone_keys: List[List[AnimKey]] = field(default_factory=list)


def frame_intervals(length: float, fps: float) -> int:
    """Number of frame steps covering a sequence, at least one so the time factor is defined."""
    return max(1, round(length * fps))


def frame_time(move_playtime: float, intervals: int, frame: int) -> float:
    """Time in seconds of a frame, the loader uses playtime / intervals as time factor."""
    return move_playtime * frame / intervals


def build_deanim(bones: Sequence[str], moves: Sequence[AnimMove]) -> bytes:
    out = bytearray(SIGNATURE)
    out += struct.pack("<BB", VERSION, 0)

    out += struct.pack("<H", len(bones))
    for name in bones:
        out += _string8(name)

    out += struct.pack("<H", 0)  # vertex position sets, morph targets are not converted

    out += struct.pack("<H", len(moves))
    for move in moves:
        if len(move.bone_keys) != len(bones):
            raise ValueError(f"move '{move.name}' has keyframes for {len(move.bone_keys)} of {len(bones)} bones")
        if not 1 <= move.intervals <= MAX_FRAMES:
            raise ValueError(f"move '{move.name}' has {move.intervals} frames, the format allows {MAX_FRAMES}")
        if not math.isfinite(move.playtime) or move.playtime < 0.0:
            raise ValueError(f"move '{move.name}' has invalid playtime {move.playtime}")

        out += _string8(move.name)
        out += struct.pack("<f", move.playtime)
        out += struct.pack("<H", move.intervals)

        for keys in move.bone_keys:
            out += struct.pack("<B", BONE_FLAGS)
            out += struct.pack("<H", len(keys))
            for key in keys:
                out += struct.pack("<H", key.frame)
                out += struct.pack("<9f", *key.position, *key.rotation, *key.scale)

    return bytes(out)
