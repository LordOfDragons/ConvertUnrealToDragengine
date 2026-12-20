"""Converts Unreal static meshes to Drag[en]gine models (.demodel) and skeletal meshes to models plus rigs (.derig)."""

from typing import Callable, List

from .. import asset_paths, log, mesh_model, rig_model, xml_writer
from ..pipeline import ConversionCancelled, ConversionContext, Step


class _MeshStep(Step):
    asset_classes: tuple = ()
    label = ""

    def run(self, context: ConversionContext) -> None:
        assets = context.assets_of_class(*self.asset_classes)
        if not assets:
            log.info(f"No {self.label} found.")
            return

        # imported late, these modules need the editor
        from .. import ue_compat, ue_meshes

        reader = ue_meshes.MeshReader()
        converted = 0
        try:
            with ue_compat.SlowTask(len(assets), f"Converting {self.label}") as task:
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
        finally:
            reader.close()
        log.info(f"Converted {converted} of {len(assets)} {self.label}.")

    def convert(self, context: ConversionContext, reader, package: str) -> bool:
        raise NotImplementedError

    @staticmethod
    def write_model(context: ConversionContext, package: str, levels: List[mesh_model.MeshData]) -> bool:
        base = levels[0]
        for message in base.warnings:
            context.warn(f"{package}: {message}")
        if not base.triangles:
            return False

        path = context.settings.data_path / (asset_paths.package_to_rel_path(package) + ".demodel")
        if context.should_write(path):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(mesh_model.build_demodel(levels))
            context.record_file(path)
            log.info(f"Wrote {path.relative_to(context.settings.data_path).as_posix()}"
                     f" with {len(levels)} LOD(s)")
        return True


class StaticMeshConversionStep(_MeshStep):
    name = "Convert static meshes"
    asset_classes = ("StaticMesh",)
    label = "static meshes"

    def enabled(self, settings) -> bool:
        return settings.convert_static_meshes

    def convert(self, context, reader, package: str) -> bool:
        data = reader.read_static(package)
        return data is not None and self.write_model(context, package, data)


class SkeletalMeshConversionStep(_MeshStep):
    name = "Convert skeletal meshes"
    asset_classes = ("SkeletalMesh",)
    label = "skeletal meshes"

    def enabled(self, settings) -> bool:
        return settings.convert_skeletal_meshes

    def convert(self, context, reader, package: str) -> bool:
        result = reader.read_skeletal(package)
        if result is None:
            return False
        data, physics_asset = result
        if not self.write_model(context, package, data):
            return False

        rig = build_rig(data[0].bones)
        if physics_asset is not None:
            text = reader.physics_asset_text(physics_asset)
            if text:
                rig_model.apply_physics_asset(rig, text)
            else:
                context.warn(f"{package}: physics asset could not be exported, rig has no collision shapes.")
        for message in rig.warnings:
            context.warn(f"{package}: {message}")

        path = context.settings.data_path / (asset_paths.package_to_rel_path(package) + ".derig")
        if rig.bones and context.should_write(path):
            xml_writer.write(rig_model.build_rig_xml(rig), path)
            context.record_file(path)
            log.info(f"Wrote {path.relative_to(context.settings.data_path).as_posix()}")
        return True


def build_rig(bones: List[mesh_model.BoneData]) -> rig_model.Rig:
    """Rig with the skeleton of a model, bones come ordered so parents precede their children."""
    rig = rig_model.Rig()
    for bone in bones:
        parent = bones[bone.parent].name if 0 <= bone.parent < len(bones) else ""
        rig.bones.append(rig_model.RigBone(bone.name, parent, bone.position, bone.euler))
    return rig
