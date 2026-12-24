"""Conversion steps in execution order."""

from typing import List

from ..pipeline import Step
from .animations import AnimationConversionStep
from .animators import AnimatorConversionStep
from .asset_discovery import AssetDiscoveryStep
from .levels import LevelConversionStep
from .materials import MaterialConversionStep
from .meshes import SkeletalMeshConversionStep, StaticMeshConversionStep
from .pending import PendingConversionStep
from .project_skeleton import ProjectSkeletonStep
from .sounds import SoundConversionStep
from .textures import TextureConversionStep
from .volume_textures import VolumeTextureConversionStep


def default_steps() -> List[Step]:
    return [
        ProjectSkeletonStep(),
        AssetDiscoveryStep(),
        VolumeTextureConversionStep(),
        MaterialConversionStep(),
        TextureConversionStep(),
        PendingConversionStep("Convert render targets", "convert_textures", ("TextureRenderTarget2D",)),
        StaticMeshConversionStep(),
        SkeletalMeshConversionStep(),
        AnimationConversionStep(),
        AnimatorConversionStep(),
        PendingConversionStep("Convert montages and animation blueprints", "convert_animations",
                              ("AnimMontage", "AnimBlueprint")),
        SoundConversionStep(),
        LevelConversionStep(),
        PendingConversionStep("Convert blueprints", "convert_blueprints", ("Blueprint",)),
    ]
