"""Writes Drag[en]gine XML resource files."""

import xml.etree.ElementTree as ET
from pathlib import Path
from typing import Optional

Element = ET.Element


def element(parent: Optional[Element], tag: str, text: Optional[str] = None, **attributes: str) -> Element:
    node = ET.Element(tag, attributes) if parent is None else ET.SubElement(parent, tag, attributes)
    if text is not None:
        node.text = text
    return node


def to_bytes(root: Element) -> bytes:
    """Serialized document, tab indented with the declaration used by Drag[en]gine tools."""
    ET.indent(root, space="\t")
    return ET.tostring(root, encoding="UTF-8", xml_declaration=True) + b"\n"


def write(root: Element, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(to_bytes(root))
