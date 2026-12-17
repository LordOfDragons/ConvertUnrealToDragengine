"""User configurable conversion settings, persisted between editor sessions."""

import dataclasses
import json
import os
from dataclasses import dataclass, field
from pathlib import Path
from typing import ClassVar, List

from . import versions


def config_dir() -> Path:
    """Per-user directory for settings and downloaded dependencies."""
    if os.name == "nt":
        base = Path(os.environ.get("LOCALAPPDATA", Path.home() / "AppData" / "Local"))
    else:
        base = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
    return base / "ConvertUnrealToDragengine"


def _settings_file() -> Path:
    return config_dir() / "settings.json"


@dataclass
class ConversionSettings:
    # target project
    output_dir: str = ""
    project_name: str = ""
    project_description: str = ""
    de_version: str = versions.DEFAULT_VERSION

    # fixed by the "DragonScript Basic" IGDE template the project is created from
    script_module: ClassVar[str] = "DragonScript"
    base_game_definition: ClassVar[str] = "DragonScript Basic"
    data_dir: ClassVar[str] = "data"
    cache_dir: ClassVar[str] = "cache"

    # source content
    content_roots: List[str] = field(default_factory=lambda: ["/Game"])

    # what to convert
    convert_textures: bool = True
    convert_materials: bool = True
    convert_static_meshes: bool = True
    convert_skeletal_meshes: bool = True
    convert_animations: bool = True
    convert_sounds: bool = True
    convert_levels: bool = True
    convert_blueprints: bool = True

    overwrite_existing: bool = False

    def validate(self) -> List[str]:
        """Problems that prevent a conversion from starting, empty if the settings are usable."""
        problems = []
        if not self.output_dir.strip():
            problems.append("Output directory is not set.")
        elif Path(self.output_dir).exists() and not Path(self.output_dir).is_dir():
            problems.append("Output path exists but is not a directory.")
        if not self.project_name.strip():
            problems.append("Project name is not set.")
        if not versions.is_valid_version(self.de_version):
            problems.append(f"Drag[en]gine version '{self.de_version}' is not valid (expected e.g. 1.35).")
        if not self.content_roots or any(not r.startswith("/") for r in self.content_roots):
            problems.append("Content roots must be asset paths like /Game.")
        return problems

    @property
    def project_dir(self) -> Path:
        return Path(self.output_dir)

    @property
    def data_path(self) -> Path:
        return self.project_dir / self.data_dir

    @property
    def cache_path(self) -> Path:
        return self.project_dir / self.cache_dir

    def save(self) -> None:
        path = _settings_file()
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(dataclasses.asdict(self), indent=2), encoding="utf-8")

    @classmethod
    def load(cls) -> "ConversionSettings":
        """Stored settings, ignoring unknown or broken entries so old files never block startup."""
        settings = cls()
        try:
            stored = json.loads(_settings_file().read_text(encoding="utf-8"))
        except (OSError, ValueError):
            return settings
        if not isinstance(stored, dict):
            return settings

        for f in dataclasses.fields(cls):
            if f.name in stored and isinstance(stored[f.name], type(getattr(settings, f.name))):
                setattr(settings, f.name, stored[f.name])
        return settings
