"""Reads Unreal sounds: exports SoundWave assets to audio files and walks SoundCue graphs.

Only this module and the sound step touch the unreal module for sounds. Property names follow the
UE python reflection names and are read with fallbacks, unknown graph nodes become "unsupported".
"""

import re
import tempfile
from pathlib import Path
from typing import List, Optional

import unreal

from .sound_model import SoundNode

_EXTENSIONS = (".wav", ".ogg")


def load_asset(package: str):
    asset = unreal.EditorAssetLibrary.load_asset(package)
    if asset is None:
        raise RuntimeError(f"{package} could not be loaded")
    return asset


def _attr(obj, name: str):
    try:
        return obj.get_editor_property(name)
    except Exception:
        return None


def _float(obj, name: str) -> float:
    value = _attr(obj, name)
    return float(value) if value is not None else 1.0


def _package_of(obj) -> Optional[str]:
    if obj is None:
        return None
    path = obj.get_path_name()
    return path.split(".", 1)[0] if path else None


class SoundExporter:
    """Exports SoundWave assets to a temporary file, wav when possible, the source ogg otherwise."""

    def __init__(self):
        self._dir = tempfile.TemporaryDirectory(prefix="ConvertUnrealToDragengine_")

    def close(self) -> None:
        self._dir.cleanup()

    def export(self, package: str) -> Path:
        wave = load_asset(package)
        stem = re.sub(r"[^A-Za-z0-9_]", "_", package)
        for extension in _EXTENSIONS:
            target = Path(self._dir.name) / f"{stem}{extension}"
            if self._run_export(wave, target):
                return target
        raise RuntimeError(f"Could not export sound {package}")

    @staticmethod
    def _run_export(wave, path: Path) -> bool:
        task = unreal.AssetExportTask()
        task.set_editor_property("object", wave)
        task.set_editor_property("filename", str(path))
        task.set_editor_property("automated", True)
        task.set_editor_property("prompt", False)
        task.set_editor_property("replace_identical", True)
        try:
            return bool(unreal.Exporter.run_asset_export_task(task)) and path.exists()
        except Exception:
            return False


def read_cue(cue) -> Optional[SoundNode]:
    """Graph of a SoundCue starting at its first node, None when the cue has no nodes."""
    first = _attr(cue, "first_node")
    return _node(first) if first is not None else None


def _node(obj) -> SoundNode:
    cls = obj.get_class().get_name()
    children = [_node(child) for child in (_attr(obj, "child_nodes") or []) if child is not None]

    if cls == "SoundNodeWavePlayer":
        package = _package_of(_attr(obj, "sound_wave"))
        if package is None:
            return SoundNode("unsupported", label="wave player without wave")
        return SoundNode("wave", wave=package)
    if cls == "SoundNodeModulator":
        return SoundNode("modulator", children,
                         volume=(_float(obj, "volume_min"), _float(obj, "volume_max")),
                         pitch=(_float(obj, "pitch_min"), _float(obj, "pitch_max")))
    if cls == "SoundNodeMixer":
        return SoundNode("mixer", children)
    if cls == "SoundNodeLooping":
        return SoundNode("looping", children)
    return SoundNode("unsupported", children, label=cls)
