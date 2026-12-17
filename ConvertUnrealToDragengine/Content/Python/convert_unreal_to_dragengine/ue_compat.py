"""Thin wrappers over the Unreal Python API hiding differences between engine versions (5.0+)."""

from dataclasses import dataclass
from typing import Dict, List

import unreal


def engine_version() -> str:
    """Engine version like 5.7.1."""
    return unreal.SystemLibrary.get_engine_version().split("-")[0]


def project_name() -> str:
    return unreal.SystemLibrary.get_game_name() or "UnrealProject"


def project_dir() -> str:
    return unreal.SystemLibrary.get_project_directory()


@dataclass(frozen=True)
class AssetInfo:
    package_name: str
    asset_name: str
    class_name: str


def _class_name(asset_data) -> str:
    # asset_class_path was introduced in 5.1, asset_class was removed with it
    path = getattr(asset_data, "asset_class_path", None)
    if path is not None:
        return str(path.asset_name)
    return str(asset_data.asset_class)


def _package_name(asset_data) -> str:
    # package_name is a property in 5.x
    return str(asset_data.package_name)


def list_assets(content_roots: List[str]) -> List[AssetInfo]:
    """All assets below the content roots, without loading them."""
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.wait_for_completion()

    assets: Dict[str, AssetInfo] = {}
    for root in content_roots:
        for data in registry.get_assets_by_path(root, recursive=True):
            package = _package_name(data)
            assets[f"{package}.{data.asset_name}"] = AssetInfo(
                package, str(data.asset_name), _class_name(data))
    return sorted(assets.values(), key=lambda a: (a.package_name, a.asset_name))


class SlowTask:
    """Editor progress dialog with cancel support, usable as context manager."""

    def __init__(self, total_steps: int, title: str):
        self._task = unreal.ScopedSlowTask(total_steps, title)

    def __enter__(self) -> "SlowTask":
        self._task.__enter__()
        self._task.make_dialog(True)
        return self

    def __exit__(self, *exc) -> None:
        self._task.__exit__(*exc)

    def advance(self, message: str = "") -> None:
        self._task.enter_progress_frame(1, message)

    def cancelled(self) -> bool:
        return self._task.should_cancel()
