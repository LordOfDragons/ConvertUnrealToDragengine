"""Conversion steps in execution order."""

from typing import List

from ..pipeline import Step
from .animations import AnimationConversionStep
from .animators import AnimatorConversionStep
from .asset_discovery import AssetDiscoveryStep
from .materials import MaterialConversionStep
from .meshes import SkeletalMeshConversionStep, StaticMeshConversionStep
from .pending import PendingConversionStep
from .project_skeleton import ProjectSkeletonStep
from .sounds import SoundConversionStep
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
        AnimationConversionStep(),
        AnimatorConversionStep(),
        PendingConversionStep("Convert montages and animation blueprints", "convert_animations",
                              ("AnimMontage", "AnimBlueprint")),
        SoundConversionStep(),
        PendingConversionStep("Convert levels", "convert_levels", ("World",)),
        PendingConversionStep("Convert blueprints", "convert_blueprints", ("Blueprint",)),
    ]
