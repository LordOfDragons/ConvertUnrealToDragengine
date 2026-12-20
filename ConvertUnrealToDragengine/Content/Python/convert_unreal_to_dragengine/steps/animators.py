"""Converts Unreal blend spaces to Drag[en]gine animators (.deanimator).

Each blend space becomes a parent animator with one controller per axis. Every sample is a
sub animator playing the clip's .deanim, blended in by a link. Two dimensional blend spaces are
converted as rows: one 1D animator per row of constant vertical value, blended along the vertical axis.
"""

from typing import Dict

from .. import animator_model, asset_paths, log, xml_writer
from ..pipeline import ConversionCancelled, ConversionContext, Step


class AnimatorConversionStep(Step):
    name = "Convert animators"

    def enabled(self, settings) -> bool:
        return settings.convert_animations

    def run(self, context: ConversionContext) -> None:
        spaces = context.assets_of_class("BlendSpace1D", "BlendSpace")
        if not spaces:
            log.info("No blend spaces found.")
            return

        # imported late, these modules need the editor
        from .. import ue_animators, ue_compat

        rigs = self._rigs_by_skeleton(context, ue_animators)
        converted = 0
        with ue_compat.SlowTask(len(spaces), "Converting animators") as task:
            for asset in spaces:
                if task.cancelled():
                    raise ConversionCancelled()
                task.advance(asset.asset_name)
                try:
                    if self.convert(context, ue_animators, rigs, asset.package_name):
                        converted += 1
                except ConversionCancelled:
                    raise
                except Exception as err:
                    context.fail(f"{asset.package_name}: {err!r}")
        log.info(f"Converted {converted} of {len(spaces)} blend spaces.")

    @staticmethod
    def _rigs_by_skeleton(context: ConversionContext, ue_animators) -> Dict[str, str]:
        """Data-root relative .derig path of the skeletal mesh owning each skeleton package."""
        rigs: Dict[str, str] = {}
        for mesh in context.assets_of_class("SkeletalMesh"):
            try:
                skeleton = ue_animators.skeleton_package(ue_animators.load_asset(mesh.package_name))
            except Exception as err:
                context.warn(f"{mesh.package_name}: skeleton not available ({err!r}).")
                continue
            if skeleton and skeleton not in rigs:
                rigs[skeleton] = asset_paths.package_to_rel_path(mesh.package_name) + ".derig"
        return rigs

    @staticmethod
    def convert(context: ConversionContext, ue_animators, rigs: Dict[str, str], package: str) -> bool:
        asset = ue_animators.load_asset(package)
        data, warnings = ue_animators.read_blend_space(asset)
        for message in warnings:
            context.warn(f"{package}: {message}")
        if data is None:
            return False

        rig_file = rigs.get(ue_animators.skeleton_package(asset) or "")
        if rig_file is None or not (context.settings.data_path / rig_file).exists():
            context.warn(f"{package}: no converted rig for the skeleton, skipped.")
            return False

        # rows of constant vertical value, each row holds (position, clip base, move name)
        rows: Dict[float, list] = {}
        for sample in data.samples:
            clip_base = asset_paths.package_to_rel_path(sample.animation_package)
            if not (context.settings.data_path / (clip_base + ".deanim")).exists():
                context.warn(f"{package}: clip {sample.animation_package} is not converted, sample skipped.")
                continue
            rows.setdefault(sample.value_y, []).append((sample.value, clip_base, sample.animation_name))
        if not rows:
            context.warn(f"{package}: no converted clips, skipped.")
            return False

        parent_base = asset_paths.package_to_rel_path(package)
        if data.y_axis_name is None:
            samples = rows[next(iter(rows))]
            (parent_file, parent), subs = animator_model.build_blend_space(
                parent_base, rig_file, asset.get_name(), data.axis_name,
                data.minimum, data.maximum, samples)
            outputs = [(parent_file, parent)] + subs
        else:
            ordered = [(y, rows[y]) for y in sorted(rows)]
            outputs = animator_model.build_blend_space_2d(
                parent_base, rig_file, asset.get_name(),
                (data.axis_name, data.minimum, data.maximum),
                (data.y_axis_name, data.y_minimum, data.y_maximum),
                ordered)

        # clip sub animators are shared between rows, write each file once
        written = set()
        for rel_file, animator in outputs:
            if rel_file in written:
                continue
            written.add(rel_file)
            AnimatorConversionStep._write(context, rel_file, animator)
        return True

    @staticmethod
    def _write(context: ConversionContext, rel_file: str, animator) -> None:
        path = context.settings.data_path / rel_file
        if not context.should_write(path):
            return
        path.parent.mkdir(parents=True, exist_ok=True)
        xml_writer.write(animator_model.build_animator(animator), path)
        context.record_file(path)
        log.info(f"Wrote {rel_file}")
