"""Rule based animators (.deanimator) built from controllers, links and rules.

Controllers map an input range to 0..1, links map a controller through a curve to 0..1 and rules
consume links as blend factors. Sub animators reference another animator file, their controllers
are mapped by name to the controllers of the parent animator.
"""

from dataclasses import dataclass, field
from typing import List, Optional, Sequence, Tuple, Union

from . import asset_paths, xml_writer

Point = Tuple[float, float]


@dataclass
class Controller:
    name: str
    minimum: float = 0.0
    maximum: float = 1.0
    clamp: bool = True


@dataclass
class Link:
    name: str
    controller: int
    # Linear curve points in 0..1 space. None means the identity mapping 0..1.
    curve: Optional[List[Point]] = None


@dataclass
class AnimationRule:
    name: str
    move_name: str
    blend_links: List[int] = field(default_factory=list)


@dataclass
class SubAnimatorRule:
    name: str
    # Path of the sub animator relative to the file of the parent animator.
    path: str
    blend_links: List[int] = field(default_factory=list)


@dataclass
class GroupRule:
    name: str
    rules: List["Rule"] = field(default_factory=list)
    blend_links: List[int] = field(default_factory=list)


Rule = Union[AnimationRule, SubAnimatorRule, GroupRule]


@dataclass
class Animator:
    # Paths relative to the animator file.
    rig: str
    animation: Optional[str] = None
    controllers: List[Controller] = field(default_factory=list)
    links: List[Link] = field(default_factory=list)
    rules: List[Rule] = field(default_factory=list)


def chain_curve(positions: Sequence[float], index: int) -> List[Point]:
    """Blend factor of sample `index` for sequentially applied sub animators.

    Rules are applied in order, each one blends its result over the previous one. Sample k takes
    over fully once the input reaches positions[k] and stays there, so the last sample passed wins
    and the next sample is mixed in with a linear ramp. This gives exact linear interpolation
    between neighbouring samples. Positions are normalized 0..1 and strictly increasing.
    """
    if index == 0:
        return [(0.0, 1.0), (1.0, 1.0)]
    points: List[Point] = [(positions[index - 1], 0.0), (positions[index], 1.0)]
    if positions[index] < 1.0:
        points.append((1.0, 1.0))
    return points


def _num(value: float) -> str:
    text = f"{value:.6f}".rstrip("0").rstrip(".")
    return text if text not in ("", "-0") else "0"


def _target(parent, name: str, links: List[int]) -> None:
    if not links:
        return
    target = xml_writer.element(parent, "target", name=name)
    for link in links:
        xml_writer.element(target, "link", str(link))


def _rule(parent, rule: Rule) -> None:
    if isinstance(rule, AnimationRule):
        node = xml_writer.element(parent, "ruleAnimation")
        xml_writer.element(node, "name", rule.name)
        xml_writer.element(node, "moveName", rule.move_name)
    elif isinstance(rule, SubAnimatorRule):
        node = xml_writer.element(parent, "ruleSubAnimator")
        xml_writer.element(node, "name", rule.name)
        xml_writer.element(node, "pathAnimator", rule.path)
    else:
        node = xml_writer.element(parent, "ruleGroup")
        xml_writer.element(node, "name", rule.name)
        for child in rule.rules:
            _rule(node, child)
    _target(node, "blendFactor", rule.blend_links)


def build_animator(animator: Animator):
    """Root element of the .deanimator document."""
    root = xml_writer.element(None, "animator")
    xml_writer.element(root, "rig", animator.rig)
    if animator.animation:
        xml_writer.element(root, "animation", animator.animation)

    for controller in animator.controllers:
        node = xml_writer.element(root, "controller")
        xml_writer.element(node, "name", controller.name)
        xml_writer.element(node, "limits", min=_num(controller.minimum), max=_num(controller.maximum))
        if not controller.clamp:
            xml_writer.element(node, "clamp", "false")

    for link in animator.links:
        node = xml_writer.element(root, "link")
        xml_writer.element(node, "name", link.name)
        xml_writer.element(node, "controller", str(link.controller))
        if link.curve is not None:
            curve = xml_writer.element(node, "curve")
            xml_writer.element(curve, "interpolation", "linear")
            for x, y in link.curve:
                point = xml_writer.element(curve, "point")
                xml_writer.element(point, "coordinates", x=_num(x), y=_num(y))

    for rule in animator.rules:
        _rule(root, rule)
    return root


# One sample of a one dimensional blend space: position on the axis, data-root relative clip path
# without extension and the move name stored in the clip's .deanim file.
ClipSample = Tuple[float, str, str]


def build_blend_space(parent_base: str, rig_file: str, name: str, axis_name: str,
                      minimum: float, maximum: float, samples: Sequence[ClipSample]):
    """Parent animator and one sub animator per clip for a one dimensional blend space.

    All paths are data-root relative. parent_base and the clip bases are paths without extension,
    the animator files are written next to them. Returns (parent, [(file path, sub animator)]) with
    file paths relative to the data root. Samples must be sorted with strictly increasing positions.
    """
    from . import asset_paths

    span = maximum - minimum
    normalized = [min(1.0, max(0.0, (position - minimum) / span)) for position, _, _ in samples]
    parent_file = parent_base + ".deanimator"

    parent = Animator(
        rig=asset_paths.relative_reference(parent_file, rig_file),
        controllers=[Controller(name=axis_name, minimum=minimum, maximum=maximum)],
    )
    group = GroupRule(name=name)
    subs: List[Tuple[str, Animator]] = []
    seen = set()
    for index, (_, clip_base, move_name) in enumerate(samples):
        sub_file = clip_base + ".deanimator"
        parent.links.append(Link(name=move_name, controller=0, curve=chain_curve(normalized, index)))
        group.rules.append(SubAnimatorRule(
            name=move_name,
            path=asset_paths.relative_reference(parent_file, sub_file),
            blend_links=[index],
        ))
        if clip_base not in seen:
            seen.add(clip_base)
            sub = Animator(
                rig=asset_paths.relative_reference(sub_file, rig_file),
                animation=asset_paths.relative_reference(sub_file, clip_base + ".deanim"),
                rules=[AnimationRule(name=move_name, move_name=move_name)],
            )
            subs.append((sub_file, sub))
    parent.rules.append(group)
    return (parent_file, parent), subs


Axis = Tuple[str, float, float]
# One row of a two dimensional blend space: position on the vertical axis and its samples.
BlendRow = Tuple[float, Sequence[ClipSample]]


def build_blend_space_2d(parent_base: str, rig_file: str, name: str, x_axis: Axis, y_axis: Axis,
                         rows: Sequence[BlendRow]) -> List[Tuple[str, Animator]]:
    """Animators for a two dimensional blend space built from one 1D blend space per row.

    Every row is a one dimensional blend space over the horizontal axis (see build_blend_space).
    The parent animator blends the rows along the vertical axis with a link per row, which gives
    bilinear interpolation for grid layouts. Rows must be sorted with strictly increasing vertical
    positions. Returns the parent animator first, followed by all row and clip animators.
    """
    from . import asset_paths

    parent_file = parent_base + ".deanimator"
    y_name, y_min, y_max = y_axis
    span = y_max - y_min
    normalized = [min(1.0, max(0.0, (position - y_min) / span)) for position, _ in rows]

    parent = Animator(
        rig=asset_paths.relative_reference(parent_file, rig_file),
        controllers=[
            Controller(name=x_axis[0], minimum=x_axis[1], maximum=x_axis[2]),
            Controller(name=y_name, minimum=y_min, maximum=y_max),
        ],
    )
    group = GroupRule(name=name)
    outputs: List[Tuple[str, Animator]] = [(parent_file, parent)]
    for index, (_, samples) in enumerate(rows):
        (row_file, row), subs = build_blend_space(
            f"{parent_base}_row{index}", rig_file, f"{name} row {index}", x_axis[0], x_axis[1], x_axis[2],
            samples)
        outputs.append((row_file, row))
        outputs.extend(subs)
        parent.links.append(Link(name=f"row{index}", controller=1, curve=chain_curve(normalized, index)))
        group.rules.append(SubAnimatorRule(
            name=f"row{index}",
            path=asset_paths.relative_reference(parent_file, row_file),
            blend_links=[index],
        ))
    parent.rules.append(group)
    return outputs

