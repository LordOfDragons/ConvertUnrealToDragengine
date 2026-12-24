"""Converts Unreal materials and material instances to Drag[en]gine skins (.deskin) and png images."""

from pathlib import Path
from typing import Set

from .. import image_ops, log, material_model, xml_writer
from ..pipeline import ConversionCancelled, ConversionContext, Step

MATERIAL_CLASSES = ("Material", "MaterialInstanceConstant")


class MaterialConversionStep(Step):
    name = "Convert materials"

    def enabled(self, settings) -> bool:
        return settings.convert_materials

    def run(self, context: ConversionContext) -> None:
        assets = context.assets_of_class(*MATERIAL_CLASSES)
        if not assets:
            log.info("No materials found.")
            return

        # imported late, these modules need the editor
        from .. import qt_bootstrap, ue_compat, ue_materials

        if not image_ops.pillow_available():
            qt_bootstrap.ensure_package("PIL", "Pillow", "Splitting and combining texture channels")
        if not image_ops.pillow_available():
            context.warn("Pillow is not available. Only materials using whole textures can be converted.")

        data_path = context.settings.data_path
        reader = ue_materials.MaterialReader()
        exporter = ue_materials.TextureExporter()
        session = image_ops.ImageSession(exporter.export)
        failed: Set[str] = set()
        done: Set[str] = set()
        converted = 0

        try:
            with ue_compat.SlowTask(len(assets), "Converting materials") as task:
                for asset in assets:
                    if task.cancelled():
                        raise ConversionCancelled()
                    task.advance(asset.asset_name)
                    if self._convert(context, reader, session, data_path, asset.package_name, done, failed):
                        converted += 1
        finally:
            exporter.close()

        log.info(f"Converted {converted} of {len(assets)} materials.")

    def _convert(self, context, reader, session, data_path: Path, package: str,
                 done: Set[str], failed: Set[str]) -> bool:
        try:
            desc = reader.read(package)
            if desc is None:
                context.warn(f"{package}: not convertible, skipped.")
                return False

            plan = material_model.plan_skin(desc)
            for message in plan.warnings:
                context.warn(f"{package}: {message}")

            for job in plan.jobs():
                if job.rel_path in done or job.rel_path in failed:
                    continue
                try:
                    target = data_path / job.rel_path
                    if context.should_write(target):
                        session.run(job, target)
                        context.record_file(target)
                    done.add(job.rel_path)
                except Exception as err:
                    failed.add(job.rel_path)
                    context.warn(f"{package}: could not create {job.rel_path}: {err}")
            plan.drop_jobs(failed)
            for message in plan.drop_unwritten(data_path):
                context.warn(f"{package}: {message}")
            for job in plan.jobs():
                for texture in (job.texture, job.texture2):
                    if texture is not None:
                        context.used_textures.add(texture.path)

            skin_file = data_path / plan.skin_path
            if not context.should_write(skin_file):
                return False
            xml_writer.write(material_model.build_skin_xml(plan), skin_file)
            context.record_file(skin_file)
            log.info(f"Wrote {plan.skin_path}")
            return True
        except ConversionCancelled:
            raise
        except Exception as err:
            context.fail(f"{package}: {err!r}")
            return False
