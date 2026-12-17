"""Drag[en]gine versions the converted project can target."""

# Newest first. The DragonScript module is versioned together with the engine, so the
# selected engine version is also written as script module version into the project.
SUPPORTED_VERSIONS = [
    "1.35", "1.34", "1.33", "1.32", "1.31", "1.30", "1.29", "1.28",
    "1.27", "1.26", "1.25", "1.24", "1.23", "1.22", "1.21",
]

DEFAULT_VERSION = SUPPORTED_VERSIONS[0]


def is_valid_version(version: str) -> bool:
    """Accepts "major.minor" with an optional ".patch" so unlisted releases can be typed in."""
    parts = version.strip().split(".")
    return 2 <= len(parts) <= 3 and all(p.isdigit() for p in parts)


def script_module_version(version: str) -> str:
    """Script module version for an engine version (major.minor, patch releases share it)."""
    return ".".join(version.strip().split(".")[:2])
