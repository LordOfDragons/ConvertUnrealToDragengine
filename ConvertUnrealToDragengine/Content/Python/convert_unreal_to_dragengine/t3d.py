"""Parser for the text format Unreal uses for exported objects (T3D) and property values.

Used for the physics asset whose bodies and constraints are not exposed to Python, but are
exported completely when the asset is exported as text.
"""

import re
from dataclasses import dataclass, field
from typing import Any, Dict, List

_KEY_VALUE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*)\s*=")
_BEGIN_OBJECT = re.compile(r"^\s*Begin Object\b(.*)$")
_END_OBJECT = re.compile(r"^\s*End Object\b")
_ATTRIBUTE = re.compile(r'(\w+)=("([^"]*)"|\S+)')
_PROPERTY_LINE = re.compile(r"^\s*([A-Za-z_][A-Za-z0-9_]*(?:\(\d+\))?)=(.*)$")


def _split_top_level(text: str) -> List[str]:
    """Splits at commas outside of parentheses and quotes."""
    parts, depth, quote, start = [], 0, False, 0
    for index, char in enumerate(text):
        if char == '"':
            quote = not quote
        elif quote:
            continue
        elif char == "(":
            depth += 1
        elif char == ")":
            depth -= 1
        elif char == "," and depth == 0:
            parts.append(text[start:index])
            start = index + 1
    tail = text[start:]
    if tail.strip():
        parts.append(tail)
    return parts


def parse_value(text: str) -> Any:
    """Parses a property value into dict (struct), list, str, float, int or bool."""
    text = text.strip()
    if text.startswith("(") and text.endswith(")"):
        parts = _split_top_level(text[1:-1])
        if parts and all(_KEY_VALUE.match(p.strip()) for p in parts):
            result: Dict[str, Any] = {}
            for part in parts:
                key, _, value = part.strip().partition("=")
                result[key.strip()] = parse_value(value)
            return result
        return [parse_value(p) for p in parts]
    if len(text) >= 2 and text[0] == '"' and text[-1] == '"':
        return text[1:-1]
    lowered = text.lower()
    if lowered in ("true", "false"):
        return lowered == "true"
    try:
        return int(text)
    except ValueError:
        pass
    try:
        return float(text)
    except ValueError:
        return text


@dataclass
class T3DObject:
    class_name: str
    name: str
    props: Dict[str, Any] = field(default_factory=dict)


def parse_objects(text: str) -> List[T3DObject]:
    """All objects in the text, nested ones included. Objects declared and filled in separate
    Begin/End blocks are merged by name."""
    objects: Dict[str, T3DObject] = {}
    stack: List[T3DObject] = []

    for line in text.splitlines():
        begin = _BEGIN_OBJECT.match(line)
        if begin:
            attributes = {m.group(1): m.group(3) if m.group(3) is not None else m.group(2)
                          for m in _ATTRIBUTE.finditer(begin.group(1))}
            name = attributes.get("Name", "")
            obj = objects.get(name)
            if obj is None:
                obj = objects[name] = T3DObject(attributes.get("Class", "").split(".")[-1], name)
            elif "Class" in attributes and not obj.class_name:
                obj.class_name = attributes["Class"].split(".")[-1]
            stack.append(obj)
        elif _END_OBJECT.match(line):
            if stack:
                stack.pop()
        elif stack:
            prop = _PROPERTY_LINE.match(line)
            if prop and "(" not in prop.group(1):
                stack[-1].props[prop.group(1)] = parse_value(prop.group(2))
    return list(objects.values())
