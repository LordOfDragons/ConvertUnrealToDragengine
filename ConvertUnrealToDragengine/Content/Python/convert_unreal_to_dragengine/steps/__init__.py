"""Conversion steps in execution order."""

from typing import List

from ..pipeline import Step
from .asset_discovery import AssetDiscoveryStep
from .pending import PendingConversionStep
from .project_skeleton import ProjectSkeletonStep


def default_steps() -> List[Step]:
    return [
        ProjectSkeletonStep(),
        AssetDiscoveryStep(),
        PendingConversionStep("Convert textures", "convert_textures",
                              ("Texture2D", "TextureCube", "VolumeTexture", "TextureRenderTarget2D")),
        PendingConversionStep("Convert materials", "convert_materials",
                              ("Material", "MaterialInstanceConstant", "MaterialFunction")),
        PendingConversionStep("Convert static meshes", "convert_static_meshes", ("StaticMesh",)),
        PendingConversionStep("Convert skeletal meshes", "convert_skeletal_meshes",
                              ("SkeletalMesh", "Skeleton", "PhysicsAsset")),
        PendingConversionStep("Convert animations", "convert_animations",
                              ("AnimSequence", "AnimMontage", "BlendSpace", "AnimBlueprint")),
        PendingConversionStep("Convert sounds", "convert_sounds", ("SoundWave", "SoundCue")),
        PendingConversionStep("Convert levels", "convert_levels", ("World",)),
        PendingConversionStep("Convert blueprints", "convert_blueprints", ("Blueprint",)),
    ]
