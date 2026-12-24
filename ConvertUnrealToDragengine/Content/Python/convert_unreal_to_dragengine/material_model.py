"""Editor independent material model and its mapping to a Drag[en]gine skin.

ue_materials.py reads Unreal materials into a MaterialDesc. plan_skin() turns that into the properties
of a ".deskin" texture plus the image files they reference. Property names are the ones from the IGDE
texturePropertyList.xml. Nothing in here imports unreal so it can be unit tested.
"""

import copy
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, Iterator, List, Optional, Tuple

from . import asset_paths, xml_writer
from .xml_writer import Element, element

# Drag[en]gine treats color images and constants as gamma encoded (property color.gamma), Unreal
# materials work in linear space.
GAMMA = 2.2
DIELECTRIC_F0_FACTOR = 0.08  # Unreal "Specular" 0.5 equals a reflectance of 0.04

_COMPONENT_INDEX = {"r": 0, "g": 1, "b": 2, "a": 3}

# Unreal material properties handled, in the order they are reported.
SIGNAL_KEYS = ("base_color", "metallic", "specular", "roughness", "ambient_occlusion",
               "normal", "emissive", "opacity", "opacity_mask")


def _expand(values: Tuple[float, ...], count: int) -> Tuple[float, ...]:
    if len(values) == 1:
        return values * count
    if len(values) >= count:
        return values[:count]
    return values + (values[-1],) * (count - len(values))


def encode_gamma(value: float) -> float:
    return max(value, 0.0) ** (1.0 / GAMMA)


@dataclass(frozen=True)
class Const:
    """Constant factor. For vector values 'channel' selects the components that are used."""
    value: Tuple[float, ...]
    param: str = ""
    channel: str = "rgb"

    def components(self) -> Tuple[float, ...]:
        if self.channel in _COMPONENT_INDEX:
            return (self.value[min(_COMPONENT_INDEX[self.channel], len(self.value) - 1)],)
        return self.value[:3] if len(self.value) >= 3 else self.value


@dataclass(frozen=True)
class TextureRef:
    path: str  # package name of the texture asset
    param: str = ""  # name of the texture parameter in the material, empty if fixed
    srgb: bool = True
    layered: bool = False  # cube or volume texture, stored as .png3d and usable only unmodified


@dataclass
class Signal:
    """What feeds a material property: an optional texture channel multiplied with constants."""
    texture: Optional[TextureRef] = None
    channel: str = "rgb"  # channel(s) of the texture, rgb or one of r, g, b, a
    consts: List[Const] = field(default_factory=list)
    invert: bool = False  # one minus applied to the texture

    def scale(self, count: int) -> Tuple[float, ...]:
        result = (1.0,) * count
        for const in self.consts:
            result = tuple(a * b for a, b in zip(result, _expand(const.components(), count)))
        return result


@dataclass
class MaterialDesc:
    package: str
    blend_mode: str = "opaque"  # opaque, masked, translucent, additive, modulate
    tex_scale: Tuple[float, float] = (1.0, 1.0)
    signals: Dict[str, Signal] = field(default_factory=dict)
    warnings: List[str] = field(default_factory=list)

    def all_signals(self) -> Iterator[Signal]:
        return iter(self.signals.values())

    def copy(self) -> "MaterialDesc":
        return copy.deepcopy(self)


def apply_parameters(desc: MaterialDesc, scalars: Dict[str, float],
                     vectors: Dict[str, Tuple[float, ...]],
                     textures: Dict[str, Optional[TextureRef]]) -> None:
    """Applies the parameter overrides of a material instance to the signals of its parent."""
    for signal in desc.all_signals():
        if signal.texture and signal.texture.param in textures:
            new = textures[signal.texture.param]
            if new is not None:
                signal.texture = TextureRef(new.path, signal.texture.param, new.srgb, new.layered)
        for index, const in enumerate(signal.consts):
            if const.param in scalars:
                signal.consts[index] = Const((scalars[const.param],), const.param, const.channel)
            elif const.param in vectors:
                signal.consts[index] = Const(tuple(vectors[const.param]), const.param, const.channel)


# Skin plan

@dataclass(frozen=True)
class ImageJob:
    """Describes how to create one png file from exported Unreal textures."""
    rel_path: str  # relative to the data directory
    kind: str  # copy, channel, normal, color_mix, reflectivity
    texture: Optional[TextureRef] = None
    channel: str = "rgb"
    invert: bool = False
    scale: Tuple[float, ...] = (1.0,)
    base_const: Optional[Tuple[float, ...]] = None  # gamma encoded color used if texture is absent
    texture2: Optional[TextureRef] = None  # metallic texture
    channel2: str = "r"
    invert2: bool = False
    metal_const: float = 0.0  # metallic value if texture2 is absent
    f0: float = 0.23  # gamma encoded dielectric reflectivity


@dataclass
class Prop:
    kind: str  # value, color or image
    name: str
    value: Tuple[float, ...] = ()
    job: Optional[ImageJob] = None
    rel_path: str = ""  # image without a job, its file is written by another step

    def image_rel(self) -> str:
        return self.job.rel_path if self.job else self.rel_path


@dataclass
class SkinPlan:
    skin_path: str  # relative to the data directory
    properties: List[Prop] = field(default_factory=list)
    warnings: List[str] = field(default_factory=list)

    def jobs(self) -> List[ImageJob]:
        return [p.job for p in self.properties if p.job]

    def drop_jobs(self, rel_paths) -> None:
        """Removes properties whose image could not be created."""
        self.properties = [p for p in self.properties if not (p.job and p.job.rel_path in rel_paths)]

    def drop_unwritten(self, data_path: Path) -> List[str]:
        """Removes images without a job that were not written. Returns messages for the dropped ones."""
        messages = []
        kept = []
        for prop in self.properties:
            if prop.kind == "image" and prop.job is None and not (data_path / prop.rel_path).exists():
                messages.append(f"{prop.name}: image {prop.rel_path} was not converted, skipped.")
            else:
                kept.append(prop)
        self.properties = kept
        return messages


def _is_neutral(values: Tuple[float, ...], neutral: float = 1.0) -> bool:
    return all(abs(v - neutral) < 1e-4 for v in values)


def _scale_suffix(scale: Tuple[float, ...]) -> str:
    return "_x" + "_".join(f"{v:.3g}".replace(".", "p") for v in scale)


def _texture_rel(texture: TextureRef, suffix: str = "") -> str:
    extension = ".png3d" if texture.layered else ".png"
    return asset_paths.package_to_rel_path(texture.path) + suffix + extension


def _channel_job(signal: Signal, components: int, bake_scale: bool) -> ImageJob:
    """Image for a property. One component properties get their own grayscale image per channel."""
    texture = signal.texture
    scale = signal.scale(components) if bake_scale else (1.0,) * components
    suffix = ""
    if signal.channel != "rgb":
        suffix += "_" + signal.channel
    elif components == 1:
        suffix += "_gray"
    if signal.invert:
        suffix += "_inv"
    if not _is_neutral(scale):
        suffix += _scale_suffix(scale)

    plain = components == 3 and signal.channel == "rgb" and not signal.invert and _is_neutral(scale)
    return ImageJob(_texture_rel(texture, suffix), "copy" if plain else "channel", texture,
                    signal.channel, signal.invert, scale)


def _color_const(signal: Signal) -> Tuple[float, ...]:
    return tuple(encode_gamma(v) for v in signal.scale(3))


def _uses_layered(job: ImageJob) -> bool:
    return (job.texture is not None and job.texture.layered) or (job.texture2 is not None and job.texture2.layered)


class _Planner:
    def __init__(self, desc: MaterialDesc):
        self.desc = desc
        self.base_rel = asset_paths.package_to_rel_path(desc.package)
        self.plan = SkinPlan(self.base_rel + ".deskin", warnings=list(desc.warnings))

    def add(self, kind: str, name: str, value=(), job: Optional[ImageJob] = None) -> None:
        if job is not None and _uses_layered(job):
            # Cube and volume textures are written as .png3d and can only be used unmodified.
            if job.kind == "copy" and job.texture2 is None:
                self.plan.properties.append(Prop(kind, name, tuple(value), None, job.rel_path))
            else:
                self.plan.warnings.append(
                    f"{name}: cube or volume texture {job.texture.path} can only be used unmodified, skipped.")
            return
        self.plan.properties.append(Prop(kind, name, tuple(value), job))

    def run(self) -> SkinPlan:
        self.color_and_reflectivity()
        self.roughness()
        self.simple_image("ambient_occlusion", "ambient.occlusion")
        self.normal()
        self.emissive()
        self.transparency()
        if self.desc.tex_scale != (1.0, 1.0):
            self.add("color", "texcoord.scale", self.desc.tex_scale)
        return self.plan

    # color, metallic and specular

    def color_and_reflectivity(self) -> None:
        signals = self.desc.signals
        base, metal, spec = signals.get("base_color"), signals.get("metallic"), signals.get("specular")

        specular = 0.5
        if spec is not None:
            if spec.texture:
                self.plan.warnings.append("Specular texture not supported, using default specular.")
            else:
                specular = spec.scale(1)[0]
        f0 = encode_gamma(DIELECTRIC_F0_FACTOR * specular)

        metal_texture = metal if metal is not None and metal.texture else None
        metal_value = 0.0
        if metal is not None and not metal.texture:
            metal_value = min(max(metal.scale(1)[0], 0.0), 1.0)

        if base is not None and base.texture and not base.texture.srgb:
            self.add("color", "color.gamma", (1.0, 1.0, 1.0))

        if metal_texture is not None:
            self.mixed_color_and_reflectivity(base, metal_texture, f0)
            return

        tint = (1.0, 1.0, 1.0)
        if base is not None and base.texture:
            job = _channel_job(Signal(base.texture, base.channel, [], base.invert), 3, False)
            self.add("image", "color", job=job)
            tint = tuple(encode_gamma(v) for v in base.scale(3))
        elif base is not None:
            base_const = _color_const(base)
            if metal_value > 0:
                base_const = tuple(c * encode_gamma(1.0 - metal_value) for c in base_const)
            self.add("color", "color", base_const)

        if metal_value > 0 and base is not None and base.texture:
            tint = tuple(t * encode_gamma(1.0 - metal_value) for t in tint)
        if not _is_neutral(tint):
            self.add("color", "color.tint", tint)

        if metal_value <= 0:
            self.add("color", "reflectivity", (f0, f0, f0))
        elif base is not None and base.texture:
            self.add("image", "reflectivity", job=ImageJob(
                self.base_rel + "_reflectivity.png", "reflectivity", base.texture, base.channel,
                scale=base.scale(3), metal_const=metal_value, f0=f0))
        else:
            base_const = _color_const(base) if base is not None else (0.0, 0.0, 0.0)
            self.add("color", "reflectivity", tuple(
                f0 + (c - f0) * metal_value for c in base_const))

    def mixed_color_and_reflectivity(self, base: Optional[Signal], metal: Signal, f0: float) -> None:
        base_texture = base.texture if base is not None else None
        base_channel = base.channel if base is not None else "rgb"
        base_scale = base.scale(3) if base is not None else (1.0, 1.0, 1.0)
        base_const = None
        if base_texture is None:
            base_const = _color_const(base) if base is not None else (0.0, 0.0, 0.0)

        common = dict(texture=base_texture, channel=base_channel, scale=base_scale, base_const=base_const,
                      texture2=metal.texture, channel2=metal.channel if metal.channel != "rgb" else "r",
                      invert2=metal.invert, f0=f0)
        self.add("image", "color", job=ImageJob(self.base_rel + "_color.png", "color_mix", **common))
        self.add("image", "reflectivity",
                 job=ImageJob(self.base_rel + "_reflectivity.png", "reflectivity", **common))

    # one component properties

    def roughness(self) -> None:
        signal = self.desc.signals.get("roughness")
        if signal is None:
            self.add("value", "roughness", (0.5,))
        elif signal.texture:
            self.add("image", "roughness", job=_channel_job(signal, 1, True))
        else:
            self.add("value", "roughness", (min(max(signal.scale(1)[0], 0.0), 1.0),))

    def simple_image(self, key: str, name: str) -> None:
        signal = self.desc.signals.get(key)
        if signal is None:
            return
        if signal.texture:
            self.add("image", name, job=_channel_job(signal, 1, True))
        elif not _is_neutral(signal.scale(1)):
            self.add("value", name, signal.scale(1))

    # normal, emissive and transparency

    def normal(self) -> None:
        signal = self.desc.signals.get("normal")
        if signal is None or not signal.texture:
            return
        self.add("image", "normal", job=_channel_job(Signal(signal.texture, signal.channel), 3, False))

    def emissive(self) -> None:
        signal = self.desc.signals.get("emissive")
        if signal is None:
            return
        scale = signal.scale(3)
        intensity = max(scale)
        if intensity <= 0 and not signal.texture:
            return
        tint = tuple(v / intensity for v in scale) if intensity > 0 else (1.0, 1.0, 1.0)

        if signal.texture:
            job = _channel_job(Signal(signal.texture, signal.channel, [], signal.invert), 3, False)
            self.add("image", "emissivity", job=job)
            if not _is_neutral(tint):
                self.add("color", "emissivity.tint", tint)
        else:
            self.add("color", "emissivity", tint)
        self.add("value", "emissivity.intensity", (intensity,))

    def transparency(self) -> None:
        desc = self.desc
        if desc.blend_mode == "masked":
            signal = desc.signals.get("opacity_mask")
            if signal is None:
                return
            if signal.texture:
                self.add("image", "solidity", job=_channel_job(signal, 1, True))
                self.add("value", "solidity.masked", (1.0,))
            elif signal.scale(1)[0] < 0.5:
                self.add("value", "solidity", (0.0,))
        elif desc.blend_mode in ("translucent", "additive", "modulate"):
            if desc.blend_mode != "translucent":
                self.plan.warnings.append(f"Blend mode {desc.blend_mode} approximated as translucent.")
            signal = desc.signals.get("opacity")
            if signal is None:
                return
            if signal.texture:
                self.add("image", "transparency", job=_channel_job(signal, 1, True))
            else:
                self.add("value", "transparency", (min(max(signal.scale(1)[0], 0.0), 1.0),))


def plan_skin(desc: MaterialDesc) -> SkinPlan:
    return _Planner(desc).run()


# Skin xml

def _format(value: float) -> str:
    return f"{value:.6g}"


def build_skin_xml(plan: SkinPlan) -> Element:
    """The .deskin content. Image paths are written relative to the skin file."""
    root = element(None, "skin")
    texture = element(root, "texture", name="material")
    for prop in plan.properties:
        if prop.kind == "image" and prop.image_rel():
            element(texture, "image", asset_paths.relative_reference(plan.skin_path, prop.image_rel()),
                    property=prop.name)
        elif prop.kind == "value":
            element(texture, "value", _format(prop.value[0]), property=prop.name)
        elif prop.kind == "color":
            attributes = {"property": prop.name}
            for key, component in zip("rgba", prop.value):
                attributes[key] = _format(component)
            element(texture, "color", **attributes)
    return root
