"""Converts Unreal animation sequences to Drag[en]gine animations (.deanim)."""

from .. import anim_model, asset_paths, log
from ..pipeline import ConversionCancelled, ConversionContext, Step


class AnimationConversionStep(Step):
    name = "Convert animations"

    def enabled(self, settings) -> bool:
        return settings.convert_animations

    def run(self, context: ConversionContext) -> None:
        assets = context.assets_of_class("AnimSequence")
        if not assets:
            log.info("No animation sequences found.")
            return

        # imported late, these modules need the editor
        from .. import ue_compat, ue_animations

        reader = ue_animations.AnimationReader()
        converted = 0
        with ue_compat.SlowTask(len(assets), "Converting animations") as task:
            for asset in assets:
                if task.cancelled():
                    raise ConversionCancelled()
                task.advance(asset.asset_name)
                try:
                    if self.convert(context, reader, asset.package_name):
                        converted += 1
                except ConversionCancelled:
                    raise
                except Exception as err:
                    context.fail(f"{asset.package_name}: {err!r}")
        log.info(f"Converted {converted} of {len(assets)} animation sequences.")

    @staticmethod
    def convert(context: ConversionContext, reader, package: str) -> bool:
        result = reader.read(package)
        if result is None:
            context.warn(f"{package}: animation has no bones, skipped.")
            return False
        bones, move, warnings = result
        for message in warnings:
            context.warn(f"{package}: {message}")

        path = context.settings.data_path / (asset_paths.package_to_rel_path(package) + ".deanim")
        if context.should_write(path):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(anim_model.build_deanim(bones, [move]))
            context.record_file(path)
            log.info(f"Wrote {path.relative_to(context.settings.data_path).as_posix()}"
                     f" with {move.intervals} frame step(s)")
        return True
