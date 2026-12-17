"""Converts the Unreal textures no converted skin references to png images, keeping them whole."""

import shutil

from .. import asset_paths, log
from ..pipeline import ConversionCancelled, ConversionContext, Step

TEXTURE_CLASSES = ("Texture2D",)


class TextureConversionStep(Step):
    name = "Convert textures"

    def enabled(self, settings) -> bool:
        return settings.convert_textures

    def run(self, context: ConversionContext) -> None:
        assets = [a for a in context.assets_of_class(*TEXTURE_CLASSES)
                  if a.package_name not in context.used_textures]
        if not assets:
            log.info("No unused textures found.")
            return

        # imported late, these modules need the editor
        from .. import ue_compat, ue_materials
        from ..material_model import TextureRef

        data_path = context.settings.data_path
        exporter = ue_materials.TextureExporter()
        converted = 0
        try:
            with ue_compat.SlowTask(len(assets), "Converting textures") as task:
                for asset in assets:
                    if task.cancelled():
                        raise ConversionCancelled()
                    task.advance(asset.asset_name)
                    rel_path = asset_paths.package_to_rel_path(asset.package_name) + ".png"
                    target = data_path / rel_path
                    if not context.should_write(target):
                        continue
                    try:
                        source = exporter.export(TextureRef(asset.package_name))
                        target.parent.mkdir(parents=True, exist_ok=True)
                        shutil.copyfile(source, target)
                        context.record_file(target)
                        converted += 1
                    except Exception as err:
                        context.warn(f"{asset.package_name}: could not convert texture: {err}")
        finally:
            exporter.close()

        log.info(f"Converted {converted} of {len(assets)} unused textures.")
