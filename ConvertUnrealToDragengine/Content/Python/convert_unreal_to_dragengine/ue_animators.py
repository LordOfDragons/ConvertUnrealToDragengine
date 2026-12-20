"""Reads Unreal blend spaces and skeletons needed to build Drag[en]gine animators.

The blend space API is not verified for every engine version, so all lookups are defensive and
report problems as warnings instead of failing the conversion.
"""

from dataclasses import dataclass, field
from typing import Any, Dict, List, Optional, Tuple

import unreal


@dataclass
class BlendSample:
    value: float
    animation_package: str
    animation_name: str
    value_y: float = 0.0


@dataclass
class BlendSpaceData:
    axis_name: str
    minimum: float
    maximum: float
    samples: List[BlendSample] = field(default_factory=list)
    # Set only for two dimensional blend spaces.
    y_axis_name: Optional[str] = None
    y_minimum: float = 0.0
    y_maximum: float = 1.0


def load_asset(package: str):
    asset = unreal.EditorAssetLibrary.load_asset(package)
    if asset is None:
        raise RuntimeError(f"{package} could not be loaded")
    return asset


def _package_of(obj) -> Optional[str]:
    """Package name of an object reference, e.g. /Game/Foo/Bar for /Game/Foo/Bar.Bar."""
    if obj is None:
        return None
    path = obj.get_path_name()
    return path.split(".", 1)[0] if path else None


def _attr(obj, name: str, default=None):
    try:
        return obj.get_editor_property(name)
    except Exception:
        return getattr(obj, name, default)


def skeleton_package(asset) -> Optional[str]:
    """Package of the skeleton used by a skeletal mesh, animation sequence or blend space."""
    return _package_of(_attr(asset, "skeleton"))



def read_blend_space(asset) -> Tuple[Optional[BlendSpaceData], List[str]]:
    """Blend space with its samples, None when the axis layout is not supported.

    Two dimensional blend spaces also get their vertical axis and the value_y of each sample.
    """
    warnings: List[str] = []
    x_axis = _attr(asset, "x_axis")
    if x_axis is None:
        return None, ["blend space has no horizontal axis."]
    axis = BlendSpaceData(
        axis_name=str(_attr(x_axis, "display_name", "") or "Blend"),
        minimum=float(_attr(x_axis, "min", 0.0) or 0.0),
        maximum=float(_attr(x_axis, "max", 1.0) or 0.0),
    )
    if axis.maximum <= axis.minimum:
        return None, ["blend space axis has an empty range."]

    two_dimensional = not is_one_dimensional(asset)
    if two_dimensional:
        y_axis = _attr(asset, "y_axis")
        if y_axis is None:
            return None, ["blend space has no vertical axis."]
        axis.y_axis_name = str(_attr(y_axis, "display_name", "") or "Blend Y")
        axis.y_minimum = float(_attr(y_axis, "min", 0.0) or 0.0)
        axis.y_maximum = float(_attr(y_axis, "max", 1.0) or 0.0)
        if axis.y_maximum <= axis.y_minimum:
            return None, ["blend space vertical axis has an empty range."]

    samples: Dict[Tuple[float, float], BlendSample] = {}
    for sample in _attr(asset, "sample_data", None) or []:
        animation = _attr(sample, "animation")
        if animation is None:
            warnings.append("blend space sample without animation skipped.")
            continue
        value = _attr(sample, "sample_value")
        position = float(getattr(value, "x", value) or 0.0)
        vertical = float(getattr(value, "y", 0.0) or 0.0) if two_dimensional else 0.0
        key = (position, vertical)
        if key in samples:
            warnings.append(f"duplicate blend sample at {position:g}, {vertical:g} skipped.")
            continue
        samples[key] = BlendSample(position, _package_of(animation), animation.get_name(), vertical)

    if len(samples) < 1:
        return None, warnings + ["blend space has no usable samples."]
    axis.samples = [samples[key] for key in sorted(samples)]
    return axis, warnings


def is_one_dimensional(asset) -> bool:
    """True for BlendSpace1D assets, anything else is treated as a two dimensional blend space."""
    try:
        return asset.get_class().get_name() == "BlendSpace1D"
    except Exception:
        return False
