"""Maps Unreal asset paths to paths inside the Drag[en]gine data directory."""

import posixpath
import re

# Directory below the data directory holding the converted assets, matching the IGDE project template.
CONTENT_DIR = "content"

_INVALID_CHARS = re.compile(r'[<>:"\\|?*\x00-\x1f]')


def package_to_rel_path(package_name: str) -> str:
    """Path without extension relative to the data directory, e.g. /Game/Foo/M_Bar -> content/Foo/M_Bar.

    The /Game mount is the project content root so it is dropped; other mount points (plugins) keep
    their name as first directory to stay unique.
    """
    parts = [p for p in package_name.split(".")[0].split("/") if p]
    if parts and parts[0] == "Game":
        parts = parts[1:]
    parts = [_INVALID_CHARS.sub("_", p) for p in parts]
    return posixpath.join(CONTENT_DIR, *parts)


def relative_reference(from_file: str, to_file: str) -> str:
    """Path of to_file relative to the directory of from_file, both relative to the same root."""
    return posixpath.relpath(to_file, posixpath.dirname(from_file) or ".")
