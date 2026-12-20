"""Creates the Drag[en]gine project: game project, game definition, ignore files and IGDE template files."""

import re
import uuid
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from fnmatch import fnmatch
from pathlib import Path
from typing import Callable, Dict, List, Optional
from xml.sax.saxutils import escape

from . import versions, xml_writer
from .xml_writer import element
from .settings import ConversionSettings

_INVALID_FILENAME_CHARS = re.compile(r'[<>:"/\\|?*\x00-\x1f]')

# Same content the IGDE "new project" dialog writes.
_GITIGNORE_LINES = ["local", "{cache}", "distribute", "testRun*.log", "*.kdev*", "*.blend[1-9]", "*.delga"]

# Copy of the IGDE template "DragonScript: Basic Project". The plugin root is four levels up:
# <plugin>/Content/Python/<package>/project_writer.py
TEMPLATE_DIR = Path(__file__).resolve().parents[3] / "Resources" / "Templates" / "dscriptBasic"


@dataclass
class _Replace:
    token: str
    value: str
    format: str


@dataclass
class _TemplateFile:
    path: str
    pattern: str = ""
    path_rename: str = ""
    directory: str = "data"
    replacements: List[_Replace] = field(default_factory=list)


def game_alias_id(project_name: str) -> str:
    """Lower case project name reduced to letters, digits, underscore and dash."""
    return "".join(c.lower() for c in project_name if (c.isascii() and c.isalnum()) or c in "_-")


def _escape_xml(text: str) -> str:
    return escape(text, {'"': "&quot;", "'": "&apos;"})


_FORMATTERS: Dict[str, Callable[[str], str]] = {
    "text": lambda text: text,
    "stringc": lambda text: text.replace('"', '\\"').replace("'", "\\'"),
    "xml": _escape_xml,
    "xmlmultiline": lambda text: _escape_xml(text).replace("\n", "<br/>"),
}


def _parse_template(template_xml: Path) -> List[_TemplateFile]:
    files = []
    for node in ET.parse(template_xml).getroot().findall("file"):
        entry = _TemplateFile(
            path=node.findtext("path", ""),
            pattern=node.findtext("pattern", ""),
            path_rename=node.findtext("pathRename", ""),
            directory=node.findtext("directory", "data"),
        )
        for rep in node.findall("replace"):
            entry.replacements.append(_Replace(
                rep.findtext("token", ""), rep.findtext("value", ""), rep.findtext("format", "text")))
        files.append(entry)
    return files


def apply_template(settings: ConversionSettings, template_dir: Optional[Path] = None,
                   should_write: Callable[[Path], bool] = lambda path: True) -> List[Path]:
    """Creates the template files like the IGDE new project dialog does, returns the written paths.

    Files for which should_write returns False are left alone.
    """
    root = template_dir or TEMPLATE_DIR
    project_dir = settings.project_dir.resolve()
    data_path = settings.data_path.resolve()
    game_id = str(uuid.uuid4())
    alias_id = game_alias_id(settings.project_name)

    values = {
        "projectPath": str(project_dir),
        "projectPathDirectory": project_dir.name,
        "dataPath": str(data_path),
        "dataDirectory": settings.data_dir,
        "projectName": settings.project_name,
        "projectDescription": settings.project_description,
        "gameId": game_id,
        "gameAliasId": alias_id,
    }
    rename_tokens = {
        "{projectPathDirectory}": project_dir.name,
        "{projectName}": settings.project_name,
        "{gameId}": game_id,
        "{gameAliasId}": alias_id,
    }
    targets = {"data": data_path, "project": project_dir}

    written: List[Path] = []
    for entry in _parse_template(root / "template.xml"):
        if entry.directory not in targets:
            raise ValueError(f"Unsupported template directory '{entry.directory}'")

        if entry.pattern:
            base = root / entry.path
            sources = sorted(p for p in base.rglob("*") if p.is_file() and fnmatch(p.name, entry.pattern))
            destinations = [p.relative_to(root) for p in sources]
        else:
            rename = entry.path_rename
            for token, value in rename_tokens.items():
                rename = rename.replace(token, value)
            sources = [root / entry.path]
            destinations = [Path(rename or entry.path)]

        for source, relative in zip(sources, destinations):
            target = targets[entry.directory] / relative
            if not should_write(target):
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            if entry.replacements:
                content = source.read_text(encoding="utf-8")
                for rep in entry.replacements:
                    formatter = _FORMATTERS.get(rep.format.lower(), _FORMATTERS["text"])
                    content = content.replace(rep.token, formatter(values.get(rep.value, rep.value)))
                target.write_text(content, encoding="utf-8", newline="")
            else:
                target.write_bytes(source.read_bytes())
            written.append(target)
    return written


def file_stem(settings: ConversionSettings) -> str:
    """Project name usable as file name."""
    stem = _INVALID_FILENAME_CHARS.sub("_", settings.project_name.strip()).strip(". ")
    return stem or "project"


def game_project_path(settings: ConversionSettings) -> Path:
    return settings.project_dir / f"{file_stem(settings)}.degp"


def game_definition_path(settings: ConversionSettings) -> Path:
    return settings.project_dir / f"{file_stem(settings)}.degd"


def write_game_project(settings: ConversionSettings) -> Path:
    root = element(None, "gameProject")
    element(root, "name", settings.project_name)
    element(root, "description", settings.project_description or settings.project_name)
    element(root, "dataDirectory", settings.data_dir)
    element(root, "cacheDirectory", settings.cache_dir)
    element(root, "baseGameDefinition", settings.base_game_definition)
    element(root, "projectGameDefinition", game_definition_path(settings).name)
    element(root, "scriptModule", settings.script_module,
            version=versions.script_module_version(settings.de_version))

    path = game_project_path(settings)
    xml_writer.write(root, path)
    return path


def write_game_definition(settings: ConversionSettings) -> Path:
    root = element(None, "gameDefinition")
    element(root, "identifier", settings.project_name)
    element(root, "description", f"Game project {settings.project_name}.")
    element(root, "basePath", str(settings.data_path.resolve()))
    element(root, "scriptModule", settings.script_module)

    categories = element(root, "categories")
    for group, description, folder in (
            ("classes", "Project models.", "models"),
            ("skins", "Project materials.", "materials"),
            ("skies", "Project skies.", "skies")):
        category = element(element(categories, group), "category")
        element(category, "name", "Project")
        element(category, "description", description)
        element(category, "autoCategorize", f"/content/{folder}/*")

    element(root, "findPathClasses", "/content/models")
    element(root, "findPathSkins", "/content/materials")
    element(root, "findPathSkies", "/content/skies")
    element(root, "defaultClass", "IGDEElement")
    element(root, "defaultSkin", "/igde/materials/stoneFloor/material.deskin")
    element(root, "defaultSky", "/igde/skies/static.desky")

    path = game_definition_path(settings)
    xml_writer.write(root, path)
    return path


def gitignore_path(settings: ConversionSettings) -> Path:
    return settings.project_dir / ".gitignore"


def write_gitignore(settings: ConversionSettings) -> Path:
    lines: List[str] = [line.format(cache=settings.cache_dir) for line in _GITIGNORE_LINES]
    path = gitignore_path(settings)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return path


def create_directories(settings: ConversionSettings) -> None:
    for path in (settings.project_dir, settings.data_path, settings.cache_path):
        path.mkdir(parents=True, exist_ok=True)
