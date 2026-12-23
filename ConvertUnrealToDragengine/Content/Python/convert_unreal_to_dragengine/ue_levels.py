"""Reads Unreal levels: placed actors and their components, mapped to Drag[en]gine element behaviors.

Only this module and the level step touch the unreal module for levels. Unmappable components are reported through
the warnings list and skipped. Blueprint actors are flattened: their instance already holds inherited components.
Niagara systems can't be read from python, they are mapped to a default particle emitter.
"""

from collections import Counter
from dataclasses import dataclass, field
from typing import List, Optional, Tuple

import unreal

from . import asset_paths, coords, level_model as lm

# actors that never become world elements
SKIPPED_ACTORS = ("WorldSettings", "Brush", "LevelScriptActor")
# components without a Drag[en]gine equivalent that are silently ignored
IGNORED_COMPONENTS = ("SceneComponent", "DefaultSceneRootComponent", "BillboardComponent", "ArrowComponent")
DEFAULT_CAMERA_FOV = 90.0
DEFAULT_PROBE_RADIUS_CM = 3000.0


@dataclass
class ActorRead:
    unreal_class: str
    base: str  # element base class, ACTOR_BASE_CLASS for pawns and characters
    position: lm.Vec3
    rotation: lm.Vec3
    scale: lm.Vec3
    behaviors: Tuple[lm.Behavior, ...]
    emitters: List[str] = field(default_factory=list)  # project relative Niagara paths, one .depemit each
    sun: Optional[lm.Sun] = None  # directional light, the world sky is built from it, see level_model.plan_sky
    sky_light_intensity: Optional[float] = None  # SkyLight, its cube map is not converted


def load_level(package: str) -> list:
    """Loads a map into the editor and returns the actors of its level."""
    unreal.EditorLoadingAndSavingUtils.load_map(package)
    return list(unreal.EditorLevelLibrary.get_all_level_actors())


def _attr(obj, name: str):
    try:
        return obj.get_editor_property(name)
    except Exception:
        return None


def _float(obj, name: str, default: float) -> float:
    value = _attr(obj, name)
    return float(value) if value is not None else default


def _light_rgb(comp) -> lm.Vec3:
    """Light color in range 0 to 1. Unreal stores light_color as 8-bit FColor (0 to 255)."""
    color = _attr(comp, "light_color")
    if color is None:
        return (1.0, 1.0, 1.0)
    return (color.r / 255.0, color.g / 255.0, color.b / 255.0)


def _rel(obj) -> Optional[str]:
    """Project relative path (without extension) of a referenced asset."""
    if obj is None:
        return None
    path = obj.get_path_name()
    if not path:
        return None
    return asset_paths.package_to_rel_path(path.split(".", 1)[0])


def _abs(obj) -> Optional[str]:
    """Absolute project path (leading slash, without extension) for properties, None without asset."""
    rel = _rel(obj)
    return "/" + rel if rel else None


def _material_skin(component) -> str:
    try:
        material = component.get_material(0)
    except Exception:
        material = None
    path = _abs(material)
    return path + ".deskin" if path else ""


def _vector(v) -> lm.Vec3:
    return coords.position(v.x, v.y, v.z)


def _offset(comp) -> Optional[lm.Vec3]:
    """Relative location of a component in Drag[en]gine coordinates, None when at the actor origin."""
    rel = _attr(comp, "relative_location")
    if rel is None or (abs(rel.x) < 1e-6 and abs(rel.y) < 1e-6 and abs(rel.z) < 1e-6):
        return None
    return _vector(rel)


def _box_shape(comp, mesh) -> Optional[str]:
    """Box shape of a mesh's bounds in component space, None when the bounds can't be read."""
    try:
        box = mesh.get_bounding_box()
        lo, hi = box.min, box.max
    except Exception:
        return None
    center = ((lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5, (lo.z + hi.z) * 0.5)
    half = ((hi.x - lo.x) * 0.5, (hi.y - lo.y) * 0.5, (hi.z - lo.z) * 0.5)
    return lm.shape_box(coords.position(*half), coords.position(*center))


def read_actor(actor, warn) -> Optional[ActorRead]:
    """Converts one placed actor. warn(message) is called for components that are ignored."""
    unreal_class = actor.get_class().get_name()
    if unreal_class in SKIPPED_ACTORS:
        return None

    location = actor.get_actor_location()
    rotation = actor.get_actor_rotation()
    scale = actor.get_actor_scale3d()
    base = lm.ACTOR_BASE_CLASS if isinstance(actor, (unreal.Pawn, unreal.Character)) else lm.DEFAULT_BASE_CLASS

    behaviors: List[lm.Behavior] = []
    emitters: List[str] = []
    counts: Counter = Counter()
    dynamic_shapes: List[str] = []
    dynamic = False
    sun: Optional[lm.Sun] = None
    sky_light_intensity: Optional[float] = None
    label = f"{actor.get_name()} ({unreal_class})"

    for comp in actor.get_components_by_class(unreal.SceneComponent):
        comp_class = comp.get_class().get_name()
        if comp_class in IGNORED_COMPONENTS:
            continue
        offset = _offset(comp)

        if comp_class in ("StaticMeshComponent", "SkeletalMeshComponent"):
            mesh = _attr(comp, "static_mesh" if comp_class == "StaticMeshComponent" else "skeletal_mesh")
            model = _abs(mesh)
            if model is None:
                continue
            if offset is not None:
                warn(f"{label}: mesh offset ignored, components have no position.")
            if _attr(comp, "simulate_physics"):
                dynamic = True
                shape = _box_shape(comp, mesh)
                if shape is None:
                    warn(f"{label}: mesh bounds unavailable, dynamic collider has no shape.")
                else:
                    dynamic_shapes.append(shape)
            rig = (model + ".derig") if comp_class == "SkeletalMeshComponent" else ""
            behaviors.append(lm.component(counts["component"], model + ".demodel", _material_skin(comp), rig))
            counts["component"] += 1

        elif comp_class in ("PointLightComponent", "SpotLightComponent"):
            spot = comp_class == "SpotLightComponent"
            behaviors.append(lm.light(
                counts["light"], "spot" if spot else "point", _light_rgb(comp),
                _float(comp, "intensity", 1.0),
                coords.length(_float(comp, "attenuation_radius", 1000.0)),
                spot_angle=_float(comp, "outer_cone_angle", 45.0) if spot else None,
                offset=offset))
            counts["light"] += 1

        elif comp_class == "DirectionalLightComponent":
            sun = lm.Sun(
                orientation=coords.directional_light_orientation(rotation.pitch, rotation.yaw, rotation.roll),
                color=_light_rgb(comp),
                intensity=_float(comp, "intensity", 1.0))

        elif comp_class == "SkyLightComponent":
            sky_light_intensity = _float(comp, "intensity", 1.0)

        elif comp_class == "SphereReflectionCaptureComponent":
            radius = coords.length(_float(comp, "influence_radius", DEFAULT_PROBE_RADIUS_CM))
            behaviors.append(lm.env_map_probe(counts["envMapProbe"], radius, offset=offset))
            counts["envMapProbe"] += 1

        elif comp_class == "CameraComponent":
            behaviors.append(lm.camera(counts["camera"], _float(comp, "field_of_view", DEFAULT_CAMERA_FOV),
                                       offset=offset))
            counts["camera"] += 1

        elif comp_class == "AudioComponent":
            sound = _attr(comp, "sound")
            path = _abs(sound)
            if path is None:
                continue
            sound_class = sound.get_class().get_name()
            if sound_class == "SoundCue":
                sound_file = path + ".desynth"
            elif sound_class == "SoundWave":
                sound_file = path + ".ogg"
            else:
                warn(f"{label}: sound class {sound_class} not supported, audio component ignored.")
                continue
            behaviors.append(lm.speaker(
                counts["speaker"], sound_file, _float(comp, "volume_multiplier", 1.0),
                range_m=10.0, looping=False, playing=bool(_attr(comp, "auto_activate")), offset=offset))
            counts["speaker"] += 1

        elif comp_class == "NiagaraComponent":
            system = _attr(comp, "asset")
            rel = _rel(system)
            if rel is None:
                continue
            warn(f"{label}: Niagara system {rel} mapped to a default particle emitter.")
            behaviors.append(lm.emitter(counts["emitter"], "/" + rel + ".depemit", offset=offset))
            counts["emitter"] += 1
            emitters.append(rel)

        else:
            warn(f"{label}: component {comp_class} has no Drag[en]gine equivalent, ignored.")

    if dynamic:
        behaviors.insert(0, lm.collider("dynamic", lm.shape_list(dynamic_shapes)))

    return ActorRead(
        unreal_class=unreal_class,
        base=base,
        position=_vector(location),
        rotation=coords.rotator_to_de_euler(rotation.pitch, rotation.yaw, rotation.roll),
        scale=coords.direction(scale.x, scale.y, scale.z),
        behaviors=tuple(behaviors),
        emitters=emitters,
        sun=sun,
        sky_light_intensity=sky_light_intensity,
    )
