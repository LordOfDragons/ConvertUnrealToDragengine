"""Converts cube and volume textures to .png3d archives, one png per layer (cube faces or volume slices)."""

from .. import asset_paths, log
from ..pipeline import ConversionCancelled, ConversionContext, Step

VOLUME_TEXTURE_CLASSES = ("TextureCube", "VolumeTexture")


class VolumeTextureConversionStep(Step):
    name = "Convert cube and volume textures"

    def enabled(self, settings) -> bool:
        return settings.convert_textures

    def run(self, context: ConversionContext) -> None:
        assets = context.assets_of_class(*VOLUME_TEXTURE_CLASSES)
        if not assets:
            return

        # imported late, these modules need the editor
        from .. import ue_compat, ue_materials
        from ..png3d_model import read_dds, write_png3d

        data_path = context.settings.data_path
        exporter = ue_materials.TextureExporter()
        converted = 0
        try:
            with ue_compat.SlowTask(len(assets), "Converting cube and volume textures") as task:
                for asset in assets:
                    if task.cancelled():
                        raise ConversionCancelled()
                    task.advance(asset.asset_name)
                    rel_path = asset_paths.package_to_rel_path(asset.package_name) + ".png3d"
                    target = data_path / rel_path
                    if not context.should_write(target):
                        continue
                    try:
                        kind, layers = read_dds(exporter.export_dds(asset.package_name).read_bytes())
                        if kind == "2d":
                            raise ValueError("texture exported without layers")
                        write_png3d(target, layers)
                        context.record_file(target)
                        converted += 1
                    except Exception as err:
                        context.warn(f"{asset.package_name}: could not convert texture: {err}")
        finally:
            exporter.close()

        log.info(f"Converted {converted} of {len(assets)} cube and volume textures.")
