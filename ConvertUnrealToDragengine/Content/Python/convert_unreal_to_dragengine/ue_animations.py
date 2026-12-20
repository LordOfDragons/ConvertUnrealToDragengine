"""Reads Unreal animation sequences as sampled local bone poses.

Poses come from the animation library per bone and time. Unreal positions are centimeters with X
forward, Drag[en]gine positions are meters, see coords.
"""

import math
from dataclasses import dataclass
from typing import Any, List, Optional, Tuple

import unreal

from . import coords
from .anim_model import AnimKey, AnimMove, frame_intervals, frame_time
from .ue_meshes import _function, _new_dynamic_mesh, _results

DEFAULT_FPS = 30.0


@dataclass
class RestPose:
    """Rig bone rest transform in Drag[en]gine space, rotation as a matrix like coords.rotation_to_de."""

    position: coords.Vec3
    rotation: coords.Matrix3
    scale: coords.Vec3


def _bone_rest_poses(asset) -> Tuple[List[str], List[RestPose]]:
    """Names and rest transforms of all skeleton bones, in skeleton order (parents precede children).

    Geometry Script copies the skeleton into an editable mesh, the same way skeletal meshes are read.
    """
    skeleton = asset.get_editor_property("skeleton")
    if skeleton is None:
        raise RuntimeError("animation has no skeleton")
    mesh = _new_dynamic_mesh()
    _results(_function(unreal.GeometryScript_BoneWeights, "copy_bones_from_skeleton")(skeleton, mesh))
    infos = _results(_function(unreal.GeometryScript_BoneWeights, "get_all_bones_info")(mesh))
    infos = sorted(infos[-1] if len(infos) > 1 else [], key=lambda info: int(info.index))
    if not infos:
        raise RuntimeError("skeleton has no bones")
    names = [str(info.name) for info in infos]
    rests = [_rest_pose(info.local_transform) for info in infos]
    return names, rests


def _rest_pose(transform: Any) -> RestPose:
    t, q, s = transform.translation, transform.rotation, transform.scale3d
    return RestPose(
        position=coords.position(t.x, t.y, t.z),
        rotation=coords.rotation_to_de(coords.quaternion_to_matrix(q.x, q.y, q.z, q.w)),
        scale=coords.direction(s.x, s.y, s.z),
    )


def _sequence_length(asset) -> float:
    return float(_results(_function(unreal.AnimationLibrary, "get_sequence_length")(asset))[-1])


def _frame_rate(asset) -> Optional[float]:
    for name in ("get_frame_rate", "get_sequence_frame_rate"):
        function = getattr(unreal.AnimationLibrary, name, None)
        if function is None:
            continue
        rate = _results(function(asset))[-1]
        numerator = getattr(rate, "numerator", None)
        denominator = getattr(rate, "denominator", None)
        if numerator and denominator:
            return float(numerator) / float(denominator)
        if isinstance(rate, (int, float)) and rate > 0:
            return float(rate)
    return None


def _bone_transform(asset, bone: str, time: float) -> Any:
    get_pose = _function(unreal.AnimationLibrary, "get_bone_pose_for_time")
    result = _results(get_pose(asset, bone, time, False))
    return result[-1]


class AnimationReader:
    """Converts animation sequences to sampled moves, warnings are collected per sequence."""

    def read(self, package: str) -> Optional[Tuple[List[str], AnimMove, List[str]]]:
        asset = unreal.EditorAssetLibrary.load_asset(package)
        if asset is None:
            raise RuntimeError("asset could not be loaded")

        warnings: List[str] = []
        bones, rests = _bone_rest_poses(asset)

        length = _sequence_length(asset)
        fps = _frame_rate(asset)
        if fps is None:
            fps = DEFAULT_FPS
            warnings.append(f"frame rate not available, assuming {DEFAULT_FPS:g} fps.")
        intervals = frame_intervals(length, fps)

        move = AnimMove(name=asset.get_name(), playtime=length, intervals=intervals)
        for bone, rest in zip(bones, rests):
            keys = []
            for frame in range(intervals + 1):
                transform = _bone_transform(asset, bone, frame_time(length, intervals, frame))
                keys.append(self._key(frame, transform, rest))
            move.bone_keys.append(keys)
        return bones, move, warnings

    @staticmethod
    def _key(frame: int, transform: Any, rest: RestPose) -> AnimKey:
        """Keyframe as delta to the rig rest pose, the animator applies it on top of the rest transform."""
        t, q, s = transform.translation, transform.rotation, transform.scale3d
        rotation, position = coords.rebase_to_rest(
            rest.rotation,
            rest.position,
            coords.rotation_to_de(coords.quaternion_to_matrix(q.x, q.y, q.z, q.w)),
            coords.position(t.x, t.y, t.z),
        )
        scale = coords.direction(s.x, s.y, s.z)
        euler = [math.radians(angle) for angle in coords.euler_from_matrix(rotation)]
        return AnimKey(
            frame=frame,
            position=position,
            rotation=tuple(euler),
            scale=tuple(scale[i] / rest.scale[i] for i in range(3)),
        )
