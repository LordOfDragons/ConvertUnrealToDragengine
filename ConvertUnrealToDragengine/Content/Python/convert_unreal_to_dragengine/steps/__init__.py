"""Conversion steps in execution order."""

from typing import List

from ..pipeline import Step
from .asset_discovery import AssetDiscoveryStep
from .materials import MaterialConversionStep
from .meshes import SkeletalMeshConversionStep, StaticMeshConversionStep
from .pending import PendingConversionStep
from .project_skeleton import ProjectSkeletonStep
from .textures import TextureConversionStep


def default_steps() -> List[Step]:
    return [
        ProjectSkeletonStep(),
        AssetDiscoveryStep(),
        MaterialConversionStep(),
        TextureConversionStep(),
        PendingConversionStep("Convert cube and volume textures", "convert_textures",
                              ("TextureCube", "VolumeTexture", "TextureRenderTarget2D")),
        StaticMeshConversionStep(),
        SkeletalMeshConversionStep(),
        PendingConversionStep("Convert animations", "convert_animations",
                              ("AnimSequence", "AnimMontage", "BlendSpace", "AnimBlueprint")),
        PendingConversionStep("Convert sounds", "convert_sounds", ("SoundWave", "SoundCue")),
        PendingConversionStep("Convert levels", "convert_levels", ("World",)),
        PendingConversionStep("Convert blueprints", "convert_blueprints", ("Blueprint",)),
    ]
