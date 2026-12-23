"""Builds Drag[en]gine level resources: element classes (.deeclass), particle emitters (.depemit) and worlds (.deworld).

Unreal reading lives in ue_levels. Everything here works on values already in Drag[en]gine coordinates (meters,
Y up), see coords. Element classes are deduplicated by their behavior set, so actors of one Unreal class with
different components (for example StaticMeshActor with different meshes) get separate element classes.
"""

from dataclasses import dataclass
from typing import Dict, List, Optional, Sequence, Tuple

from . import xml_writer
from .xml_writer import element

Vec3 = Tuple[float, float, float]

DEFAULT_BASE_CLASS = "GenericBehaviorElement"
ACTOR_BASE_CLASS = "Actor"  # only for player and NPC actors, they get the BaseActorClass behaviors
GRAVITY: Vec3 = (0.0, -9.81, 0.0)
ELEMENT_PREFIX = "UE_"
WORLD_MARGIN = 50.0
WORLD_MIN_SIZE = 100.0

# sky used when a world has a SkyLight but no directional light, its cube map is not converted
DEFAULT_SKY = "/igde/skies/static.desky"
# skins of the project template sky, see Resources/Templates/dscriptBasic/content/skies/default
SKY_SKIN_BACKGROUND = "/content/skies/default/skymap.deskin"
SKY_SKIN_SUN = "/content/skies/default/sun.deskin"
SKY_BACKGROUND_INTENSITY = 20.0  # times the SkyLight intensity
SUN_LAYER_INTENSITY = 20.0
SUN_AMBIENT_INTENSITY = 4.0
SUN_BODY_SIZE = 12.0  # degrees
# Unreal directional light intensity (lux) to Drag[en]gine sun light intensity, approximate: 10 maps to 16 of the template
SUN_LIGHT_INTENSITY_SCALE = 1.6


@dataclass(frozen=True)
class Prop:
    """Behavior property. tag is the xml element name: string, float, boolean, vector or color."""

    tag: str
    name: str
    value: object


@dataclass(frozen=True)
class Behavior:
    type: str
    id: str
    props: Tuple[Prop, ...]


@dataclass(frozen=True)
class PlacedObject:
    element_class: str
    position: Vec3
    rotation: Optional[Vec3] = None  # Euler degrees
    scale: Optional[Vec3] = None


def element_base_name(unreal_class: str) -> str:
    """Element class name for an Unreal class, Blueprint generated class suffix removed."""
    name = unreal_class[:-2] if unreal_class.endswith("_C") else unreal_class
    return ELEMENT_PREFIX + name


def _is_zero(v: Vec3) -> bool:
    return all(abs(c) < 1e-9 for c in v)


def _offset_props(offset: Optional[Vec3]) -> List[Prop]:
    if offset is None or _is_zero(offset):
        return []
    return [Prop("vector", ".position", tuple(offset))]


def _behavior_id(prefix: str, index: int) -> str:
    """The first behavior of a type has no identifier, further ones need unique identifiers."""
    return "" if index == 0 else f"{prefix}{index}"


def _fmt(value: float) -> str:
    return repr(round(float(value), 6))


def shape_sphere(radius: float, position: Optional[Vec3] = None) -> str:
    """Shape list entry for a sphere, see encodeShapeList in CodecPropertyString.ds."""
    text = "sphere"
    if position is not None and not _is_zero(position):
        text += ":position," + ",".join(_fmt(c) for c in position)
    return text + f":radius,{_fmt(radius)}"


def shape_box(half_extents: Vec3, position: Optional[Vec3] = None) -> str:
    """Shape list entry for a box. half_extents are half the size of the box."""
    text = "box"
    if position is not None and not _is_zero(position):
        text += ":position," + ",".join(_fmt(c) for c in position)
    return text + ":extends," + ",".join(_fmt(c) for c in half_extents)


def shape_list(shapes: Sequence[str]) -> str:
    """Shapes are separated by spaces."""
    return " ".join(shapes)


def order_behaviors(behaviors: Sequence[Behavior]) -> Tuple[Behavior, ...]:
    """Colliders have to precede components, otherwise a component becomes a static volume."""
    colliders = [b for b in behaviors if b.type == "ECBehaviorCollider"]
    others = [b for b in behaviors if b.type != "ECBehaviorCollider"]
    return tuple(colliders + others)


def collider(physics_type: str, shape: str = "") -> Behavior:
    """physics_type is none, dynamic or kinematic. shape is a shape list string, see shape_list."""
    props = [Prop("string", ".physicsType", physics_type)]
    if shape:
        props.append(Prop("string", ".shape", shape))
    return Behavior("ECBehaviorCollider", "", tuple(props))


def component(index: int, model: str, skin: str = "", rig: str = "") -> Behavior:
    props = [Prop("string", ".model", model)]
    if skin:
        props.append(Prop("string", ".skin", skin))
    if rig:
        props.append(Prop("string", ".rig", rig))
    return Behavior("ECBehaviorComponent", _behavior_id("component", index), tuple(props))


def light(index: int, kind: str, color: Vec3, intensity: float, range_m: float,
          spot_angle: Optional[float] = None, offset: Optional[Vec3] = None) -> Behavior:
    """kind is point or spot. Spot angle is the outer cone in degrees."""
    props = [
        Prop("string", ".type", kind),
        Prop("color", ".color", tuple(color)),
        Prop("float", ".intensity", float(intensity)),
        Prop("float", ".range", float(range_m)),
    ]
    if spot_angle is not None:
        props.append(Prop("float", ".spotAngle", float(spot_angle)))
    props.extend(_offset_props(offset))
    return Behavior("ECBehaviorLight", _behavior_id("light", index), tuple(props))


def camera(index: int, fov: float, offset: Optional[Vec3] = None) -> Behavior:
    props = [Prop("float", ".fov", float(fov))]
    props.extend(_offset_props(offset))
    return Behavior("ECBehaviorCamera", _behavior_id("camera", index), tuple(props))


def sky(index: int, path: str) -> Behavior:
    """path is an absolute .desky path."""
    return Behavior("ECBehaviorSky", _behavior_id("sky", index), (Prop("string", ".path", path),))


def env_map_probe(index: int, radius_m: float, offset: Optional[Vec3] = None) -> Behavior:
    """Spherical reflection probe. Influence area and reflection shape are the same sphere."""
    shape = shape_sphere(radius_m)
    props = [
        Prop("string", ".influenceArea", shape),
        Prop("string", ".reflectionShape", shape),
    ]
    props.extend(_offset_props(offset))
    return Behavior("ECBehaviorEnvMapProbe", _behavior_id("envMapProbe", index), tuple(props))


def speaker(index: int, sound: str, volume: float, range_m: float, looping: bool, playing: bool,
            offset: Optional[Vec3] = None) -> Behavior:
    """sound is an absolute .ogg or .desynth path."""
    props = [
        Prop("string", ".sound", sound),
        Prop("float", ".volume", float(volume)),
        Prop("float", ".range", float(range_m)),
        Prop("boolean", ".looping", bool(looping)),
        Prop("boolean", ".playing", bool(playing)),
    ]
    props.extend(_offset_props(offset))
    return Behavior("ECBehaviorSpeaker", _behavior_id("speaker", index), tuple(props))


def emitter(index: int, path: str, offset: Optional[Vec3] = None) -> Behavior:
    """path is a project relative .depemit path."""
    props = [Prop("string", ".path", path)]
    props.extend(_offset_props(offset))
    return Behavior("ECBehaviorParticleEmitter", _behavior_id("emitter", index), tuple(props))


class ElementClassRegistry:
    """Assigns element class names to behavior sets. Equal sets of one Unreal class share a name."""

    def __init__(self):
        self._names: Dict[tuple, str] = {}
        self._counts: Dict[str, int] = {}
        self.classes: Dict[str, Tuple[str, Tuple[Behavior, ...]]] = {}

    def name_for(self, unreal_class: str, base: str, behaviors: Sequence[Behavior]) -> str:
        behaviors = order_behaviors(behaviors)
        key = (unreal_class, base, behaviors)
        if key in self._names:
            return self._names[key]
        base_name = element_base_name(unreal_class)
        count = self._counts.get(base_name, 0) + 1
        self._counts[base_name] = count
        name = base_name if count == 1 else f"{base_name}_{count}"
        self._names[key] = name
        self.classes[name] = (base, behaviors)
        return name


def build_deeclass(name: str, base: str, behaviors: Sequence[Behavior]):
    root = element(None, "elementClass", name=name, **{"class": base})
    for behavior in behaviors:
        # empty identifier is the default, so it is omitted
        attributes = {"id": behavior.id} if behavior.id else {}
        node = element(root, "behavior", type=behavior.type, **attributes)
        for prop in behavior.props:
            _write_prop(node, prop)
    return root


def _write_prop(parent, prop: Prop) -> None:
    if prop.tag == "string":
        element(parent, "string", str(prop.value), name=prop.name)
    elif prop.tag == "float":
        element(parent, "float", repr(float(prop.value)), name=prop.name)
    elif prop.tag == "boolean":
        element(parent, "boolean", "true" if prop.value else "false", name=prop.name)
    elif prop.tag == "vector":
        x, y, z = prop.value
        element(parent, "vector", name=prop.name, x=repr(float(x)), y=repr(float(y)), z=repr(float(z)))
    elif prop.tag == "color":
        r, g, b = prop.value
        element(parent, "color", name=prop.name, r=repr(float(r)), g=repr(float(g)), b=repr(float(b)))
    else:
        raise ValueError(f"Unknown property tag {prop.tag}")


@dataclass(frozen=True)
class EmitterParameter:
    """Particle parameter. Ids are the parameter names of Drag[en]gine particle emitter types."""

    id: str
    value: float
    spread: float = 0.0


def build_depemit(type_name: str, skin: str, parameters: Sequence[EmitterParameter]):
    root = element(None, "particleEmitter")
    emitter_type = element(root, "type")
    element(emitter_type, "name", type_name)
    element(emitter_type, "skin", skin)
    element(emitter_type, "simulationType", "particle")
    element(emitter_type, "intervalAsDistance", "false")
    for param in parameters:
        node = element(emitter_type, "parameter", id=param.id)
        element(node, "value", repr(float(param.value)))
        if param.spread > 1e-6:
            element(node, "spread", repr(float(param.spread)))
    return root


def world_size(positions: Sequence[Vec3]) -> Vec3:
    """World extent, centered on the origin. Covers all positions with a margin, at least WORLD_MIN_SIZE."""
    size = []
    for axis in range(3):
        half = max((abs(p[axis]) for p in positions), default=0.0)
        size.append(max(WORLD_MIN_SIZE, 2.0 * (half + WORLD_MARGIN)))
    return tuple(size)


def _vec_attrs(v: Vec3) -> Dict[str, str]:
    return {"x": repr(float(v[0])), "y": repr(float(v[1])), "z": repr(float(v[2]))}


def build_deworld(size: Vec3, objects: Sequence[PlacedObject]):
    root = element(None, "world")
    element(root, "size", **_vec_attrs(size))
    element(root, "gravity", **_vec_attrs(GRAVITY))
    element(root, "nextObjectID", format(len(objects) + 1, "X"))
    for index, obj in enumerate(objects, start=1):
        node = element(root, "object", id=format(index, "X"))
        element(node, "classname", obj.element_class)
        element(node, "position", **_vec_attrs(obj.position))
        if obj.rotation is not None and not _is_zero(obj.rotation):
            element(node, "rotation", **_vec_attrs(obj.rotation))
        if obj.scale is not None and any(abs(c - 1.0) > 1e-9 for c in obj.scale):
            element(node, "scaling", **_vec_attrs(obj.scale))
    return root


def write_deeclass(path, name: str, base: str, behaviors: Sequence[Behavior]) -> None:
    xml_writer.write(build_deeclass(name, base, behaviors), path)


@dataclass(frozen=True)
class Sun:
    """Directional light. orientation is the Euler degrees of the direction toward the sun, see coords."""

    orientation: Vec3
    color: Vec3
    intensity: float  # Unreal light intensity


@dataclass(frozen=True)
class SkyPlan:
    owner: int  # index of the actor receiving the sky behavior
    path: str  # absolute path of the sky the world uses
    desky: Optional[object] = None  # generated sky document, None when an existing sky is used


def build_desky(sun: Optional[Sun], background_intensity: Optional[float]):
    """Sky with an optional sun layer and an optional background layer."""
    root = element(None, "sky")
    element(root, "bgColor", r="0", g="0", b="0")
    if background_intensity is not None:
        layer = element(root, "layer")
        element(layer, "name", "Skymap")
        element(layer, "intensity", _fmt(background_intensity))
        element(layer, "skin", SKY_SKIN_BACKGROUND)
    if sun is not None:
        layer = element(root, "layer")
        element(layer, "name", "Sun")
        element(layer, "orientation", **_vec_attrs(sun.orientation))
        element(layer, "intensity", _fmt(SUN_LAYER_INTENSITY))
        element(layer, "lightOrientation", **_vec_attrs(sun.orientation))
        r, g, b = sun.color
        element(layer, "lightColor", r=_fmt(r), g=_fmt(g), b=_fmt(b))
        element(layer, "lightIntensity", _fmt(sun.intensity * SUN_LIGHT_INTENSITY_SCALE))
        element(layer, "ambientIntensity", _fmt(SUN_AMBIENT_INTENSITY))
        body = element(layer, "body")
        element(body, "size", x=_fmt(SUN_BODY_SIZE), y=_fmt(SUN_BODY_SIZE))
        element(body, "skin", SKY_SKIN_SUN)
    return root


def plan_sky(suns: Sequence[Tuple[int, Sun]], sky_lights: Sequence[Tuple[int, float]],
             desky_path: str) -> Optional[SkyPlan]:
    """Chooses the single sky of a world. suns and sky_lights hold (actor index, value) pairs.

    The first directional light gets a generated sky with its sun. Without one, a SkyLight gets the default sky.
    Further suns and sky lights are not used, the caller warns about them.
    """
    if suns:
        index, sun = suns[0]
        background = sky_lights[0][1] * SKY_BACKGROUND_INTENSITY if sky_lights else None
        return SkyPlan(index, desky_path, build_desky(sun, background))
    if sky_lights:
        return SkyPlan(sky_lights[0][0], DEFAULT_SKY)
    return None
