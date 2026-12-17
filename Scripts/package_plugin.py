"""Creates the distribution zip of the plugin: python Scripts/package_plugin.py [output_dir]"""

import json
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PLUGIN_DIR = ROOT / "ConvertUnrealToDragengine"
EXCLUDED_DIRS = {"__pycache__", "Tests", "Binaries", "Intermediate", "Saved"}
EXCLUDED_SUFFIXES = {".pyc", ".pyo"}


def main() -> int:
    descriptor = json.loads((PLUGIN_DIR / "ConvertUnrealToDragengine.uplugin").read_text(encoding="utf-8"))
    output_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "dist"
    output_dir.mkdir(parents=True, exist_ok=True)
    archive = output_dir / f"ConvertUnrealToDragengine-{descriptor['VersionName']}.zip"

    files = [
        path for path in sorted(PLUGIN_DIR.rglob("*"))
        if path.is_file()
        and not EXCLUDED_DIRS.intersection(path.relative_to(PLUGIN_DIR).parts)
        and path.suffix not in EXCLUDED_SUFFIXES
    ]
    # Archive root is the plugin directory so it can be extracted straight into a Plugins folder.
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as zip_file:
        for path in files:
            zip_file.write(path, Path(PLUGIN_DIR.name) / path.relative_to(PLUGIN_DIR))
        zip_file.write(ROOT / "LICENSE", Path(PLUGIN_DIR.name) / "LICENSE")

    print(f"Created {archive} ({len(files) + 1} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
