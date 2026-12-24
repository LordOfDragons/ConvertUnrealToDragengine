"""Reads Unreal materials into the editor independent MaterialDesc and exports their textures.

Uses unreal.MaterialEditingLibrary to walk the material graph. Only simple graphs are understood:
texture samples, constants and parameters combined by multiply, one minus, component masks and
pass-through nodes. Anything else is reported as warning and the property is left at its default.
"""

import re
import tempfile
from pathlib import Path
from typing import Dict, Optional, Tuple

import unreal

from .material_model import (
    SIGNAL_KEYS, Const, MaterialDesc, Signal, TextureRef, apply_parameters)

_PROPERTY_ENUMS = {
    "base_color": "MP_BASE_COLOR",
    "metallic": "MP_METALLIC",
    "specular": "MP_SPECULAR",
    "roughness": "MP_ROUGHNESS",
    "ambient_occlusion": "MP_AMBIENT_OCCLUSION",
    "normal": "MP_NORMAL",
    "emissive": "MP_EMISSIVE_COLOR",
    "opacity": "MP_OPACITY",
    "opacity_mask": "MP_OPACITY_MASK",
}

_PASS_THROUGH = {
    "MaterialExpressionSaturate", "MaterialExpressionClamp", "MaterialExpressionReroute",
    "MaterialExpressionAbs", "MaterialExpressionFloor", "MaterialExpressionCeil",
}
_TEXTURE_SAMPLES = {
    "MaterialExpressionTextureSample": False,
    "MaterialExpressionTextureSampleParameter2D": True,
    "MaterialExpressionTextureSampleParameter": True,
}
_MAX_DEPTH = 32


def _prop(obj, name: str, default=None):
    try:
        return obj.get_editor_property(name)
    except Exception:
        return default


def _package_of(obj) -> str:
    return obj.get_path_name().split(".")[0]


def _color_tuple(color) -> Tuple[float, ...]:
    return (float(color.r), float(color.g), float(color.b), float(color.a))


def _channel_from_output(name: str) -> str:
    name = str(name).strip().lower()
    return name if name in ("r", "g", "b", "a") else "rgb"


def _enum_name(value) -> str:
    return str(getattr(value, "name", value)).upper()


class _Trace:
    """Follows the graph of one material, collecting problems in desc.warnings."""

    def __init__(self, material, desc: MaterialDesc):
        self.material = material
        self.desc = desc
        self.lib = unreal.MaterialEditingLibrary
        self._warned = set()

    def warn(self, message: str) -> None:
        if message not in self._warned:
            self._warned.add(message)
            self.desc.warnings.append(message)

    def property_signal(self, key: str) -> Optional[Signal]:
        prop = getattr(unreal.MaterialProperty, _PROPERTY_ENUMS[key])
        node = self.lib.get_material_property_input_node(self.material, prop)
        if node is None:
            return None
        out_name = self.lib.get_material_property_input_node_output_name(self.material, prop)
        signal = self.follow(node, str(out_name), 0)
        if signal is None:
            self.warn(f"Could not convert the graph connected to {key}.")
        return signal

    def input(self, node, name: str, index: int):
        """Node and output name connected to an input of node, None if unconnected."""
        try:
            source = self.lib.get_input_node(self.material, node, name)
            out_name = self.lib.get_input_node_output_name(self.material, node, name)
            return source, str(out_name)
        except Exception:
            pass
        try:
            inputs = self.lib.get_inputs_for_material_expression(self.material, node)
            return (inputs[index] if index < len(inputs) else None), ""
        except Exception:
            return None, ""

    def follow(self, node, out_name: str, depth: int) -> Optional[Signal]:
        if node is None or depth > _MAX_DEPTH:
            return None
        cls = node.get_class().get_name()

        if cls in _TEXTURE_SAMPLES:
            return self.texture_sample(node, out_name, _TEXTURE_SAMPLES[cls])
        if cls == "MaterialExpressionConstant":
            return Signal(consts=[Const((float(_prop(node, "r", 0.0)),))])
        if cls == "MaterialExpressionConstant2Vector":
            return Signal(consts=[Const((float(_prop(node, "r", 0.0)), float(_prop(node, "g", 0.0))))])
        if cls in ("MaterialExpressionConstant3Vector", "MaterialExpressionConstant4Vector"):
            return Signal(consts=[Const(_color_tuple(_prop(node, "constant")), "", _channel_from_output(out_name))])
        if cls == "MaterialExpressionScalarParameter":
            return Signal(consts=[Const((float(_prop(node, "default_value", 0.0)),),
                                        str(_prop(node, "parameter_name", "")))])
        if cls == "MaterialExpressionVectorParameter":
            return Signal(consts=[Const(_color_tuple(_prop(node, "default_value")),
                                        str(_prop(node, "parameter_name", "")),
                                        _channel_from_output(out_name))])
        if cls == "MaterialExpressionMultiply":
            return self.multiply(node, depth)
        if cls == "MaterialExpressionOneMinus":
            return self.one_minus(node, depth)
        if cls == "MaterialExpressionComponentMask":
            return self.component_mask(node, depth)
        if cls in _PASS_THROUGH:
            source, source_out = self.input(node, "Input", 0)
            return self.follow(source, source_out, depth + 1)

        self.warn(f"Material node {cls} is not supported.")
        return None

    def texture_sample(self, node, out_name: str, is_parameter: bool) -> Optional[Signal]:
        texture = _prop(node, "texture")
        param = str(_prop(node, "parameter_name", "")) if is_parameter else ""
        ref = texture_ref(texture, param, self.warn)
        if ref is None:
            return None

        coordinates, _ = self.input(node, "Coordinates", 0)
        if coordinates is not None:
            if coordinates.get_class().get_name() == "MaterialExpressionTextureCoordinate":
                tiling = (float(_prop(coordinates, "u_tiling", 1.0)), float(_prop(coordinates, "v_tiling", 1.0)))
                if self.desc.tex_scale == (1.0, 1.0):
                    self.desc.tex_scale = tiling
            else:
                self.warn("Custom texture coordinates are not supported.")
        return Signal(texture=ref, channel=_channel_from_output(out_name))

    def multiply(self, node, depth: int) -> Optional[Signal]:
        operands = []
        for index, name in enumerate(("A", "B")):
            source, source_out = self.input(node, name, index)
            if source is None:
                value = _prop(node, "const_a" if index == 0 else "const_b", None)
                operands.append(Signal(consts=[Const((float(value),))]) if value is not None else None)
            else:
                operands.append(self.follow(source, source_out, depth + 1))
        a, b = operands
        if a is None or b is None:
            return a or b
        if a.texture and b.texture:
            self.warn("Multiplying two textures is not supported, using the first one.")
            return a
        main, other = (a, b) if a.texture else (b, a)
        main.consts.extend(other.consts)
        return main

    def one_minus(self, node, depth: int) -> Optional[Signal]:
        source, source_out = self.input(node, "Input", 0)
        signal = self.follow(source, source_out, depth + 1)
        if signal is None:
            return None
        if signal.texture:
            signal.invert = not signal.invert
        else:
            signal.consts = [Const(tuple(1.0 - v for v in signal.scale(3)))]
        return signal

    def component_mask(self, node, depth: int) -> Optional[Signal]:
        source, source_out = self.input(node, "Input", 0)
        signal = self.follow(source, source_out, depth + 1)
        if signal is None:
            return None
        enabled = [c for c in "rgba" if _prop(node, c, False)]
        if len(enabled) == 1 and signal.texture and signal.channel == "rgb":
            signal.channel = enabled[0]
        elif len(enabled) == 1 and not signal.texture:
            signal.consts = [Const(c.value, c.param, enabled[0]) for c in signal.consts]
        return signal


def texture_ref(texture, param: str, warn) -> Optional[TextureRef]:
    if texture is None:
        return None
    if isinstance(texture, (unreal.TextureCube, unreal.VolumeTexture)):
        return TextureRef(_package_of(texture), param, bool(_prop(texture, "srgb", True)), layered=True)
    if not isinstance(texture, unreal.Texture2D):
        warn(f"Texture {texture.get_name()} is not a 2D, cube or volume texture and is skipped.")
        return None
    return TextureRef(_package_of(texture), param, bool(_prop(texture, "srgb", True)))


class MaterialReader:
    """Converts material assets to MaterialDesc, resolving material instances through their parents."""

    def __init__(self):
        self._cache: Dict[str, Optional[MaterialDesc]] = {}

    def read(self, package: str) -> Optional[MaterialDesc]:
        if package not in self._cache:
            asset = unreal.EditorAssetLibrary.load_asset(package)
            self._cache[package] = self._read_object(asset, package) if asset else None
        desc = self._cache[package]
        return desc.copy() if desc else None

    def _read_object(self, asset, package: str) -> Optional[MaterialDesc]:
        if isinstance(asset, unreal.MaterialInstanceConstant):
            return self._read_instance(asset, package)
        if isinstance(asset, unreal.Material):
            return self._read_material(asset, package)
        return None

    def _read_material(self, material, package: str) -> Optional[MaterialDesc]:
        desc = MaterialDesc(package)
        domain = _enum_name(_prop(material, "material_domain", "MD_SURFACE"))
        if "SURFACE" not in domain:
            desc.warnings.append(f"Material domain {domain} is not supported, skipped.")
            return None

        blend = _enum_name(_prop(material, "blend_mode", "BLEND_OPAQUE"))
        for name in ("MASKED", "TRANSLUCENT", "ADDITIVE", "MODULATE"):
            if name in blend:
                desc.blend_mode = name.lower()
        if "ALPHA" in blend:
            desc.blend_mode = "translucent"

        trace = _Trace(material, desc)
        for key in SIGNAL_KEYS:
            signal = trace.property_signal(key)
            if signal is not None:
                desc.signals[key] = signal
        return desc

    def _read_instance(self, instance, package: str) -> Optional[MaterialDesc]:
        parent = _prop(instance, "parent")
        if parent is None:
            return None
        parent_package = _package_of(parent)
        if parent_package not in self._cache:
            self._cache[parent_package] = self._read_object(parent, parent_package)
        parent_desc = self._cache[parent_package]
        if parent_desc is None:
            return None

        desc = parent_desc.copy()
        desc.package = package
        scalars, vectors, textures = {}, {}, {}
        for entry in _prop(instance, "scalar_parameter_values", []) or []:
            scalars[_parameter_name(entry)] = float(_prop(entry, "parameter_value", 0.0))
        for entry in _prop(instance, "vector_parameter_values", []) or []:
            vectors[_parameter_name(entry)] = _color_tuple(_prop(entry, "parameter_value"))
        for entry in _prop(instance, "texture_parameter_values", []) or []:
            textures[_parameter_name(entry)] = texture_ref(
                _prop(entry, "parameter_value"), _parameter_name(entry), desc.warnings.append)
        apply_parameters(desc, scalars, vectors, textures)

        overrides = _prop(instance, "base_property_overrides")
        if overrides is not None and _prop(overrides, "override_blend_mode", False):
            blend = _enum_name(_prop(overrides, "blend_mode", "BLEND_OPAQUE"))
            desc.blend_mode = next((n.lower() for n in ("MASKED", "TRANSLUCENT", "ADDITIVE", "MODULATE")
                                    if n in blend), "opaque")
        return desc


def _parameter_name(entry) -> str:
    info = _prop(entry, "parameter_info")
    return str(_prop(info, "name", "")) if info is not None else ""


class TextureExporter:
    """Exports Unreal textures to png files in a temporary directory."""

    def __init__(self):
        self._dir = tempfile.TemporaryDirectory(prefix="ConvertUnrealToDragengine_")

    def close(self) -> None:
        self._dir.cleanup()

    def _load(self, package_path: str):
        texture = unreal.EditorAssetLibrary.load_asset(package_path)
        if texture is None:
            raise RuntimeError(f"Texture {package_path} not found")
        return texture

    def _temp_path(self, package_path: str, suffix: str) -> Path:
        stem = re.sub(r"[^A-Za-z0-9_]", "_", package_path)
        return Path(self._dir.name) / f"{stem}{suffix}"

    def export(self, ref: TextureRef) -> Path:
        texture = self._load(ref.path)
        png = self._temp_path(ref.path, ".png")
        if self._run_export(texture, png):
            return png

        # some formats have no png exporter, tga exporters exist for all source formats
        tga = png.with_suffix(".tga")
        if self._run_export(texture, tga):
            from PIL import Image
            Image.open(tga).save(png, "PNG")
            return png
        raise RuntimeError(f"Could not export texture {ref.path}")

    def export_dds(self, package_path: str) -> Path:
        """Exports cube and volume textures, which have no png form, as dds with all their layers."""
        dds = self._temp_path(package_path, ".dds")
        if self._run_export(self._load(package_path), dds):
            return dds
        raise RuntimeError(f"Could not export texture {package_path} as dds")

    @staticmethod
    def _run_export(texture, path: Path) -> bool:
        task = unreal.AssetExportTask()
        task.set_editor_property("object", texture)
        task.set_editor_property("filename", str(path))
        task.set_editor_property("automated", True)
        task.set_editor_property("prompt", False)
        task.set_editor_property("replace_identical", True)
        try:
            return bool(unreal.Exporter.run_asset_export_task(task)) and path.exists()
        except Exception:
            return False
