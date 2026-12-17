"""Creates the png files of ImageJobs from exported Unreal textures. Needs Pillow except for plain copies."""

import shutil
from pathlib import Path
from typing import Callable, Dict, Tuple

from .material_model import ImageJob, TextureRef

_CHANNEL_INDEX = {"r": 0, "g": 1, "b": 2, "a": 3}
_CACHE_SIZE = 6  # decoded textures kept in memory, 4k textures are big

ExportFunc = Callable[[TextureRef], Path]


def pillow_available() -> bool:
    try:
        import PIL.Image  # noqa: F401
        return True
    except ImportError:
        return False


class ImageSession:
    """Runs image jobs. export converts a texture to a png file on disk, the result is cached."""

    def __init__(self, export: ExportFunc):
        self._export = export
        self._paths: Dict[str, Path] = {}
        self._images: Dict[str, object] = {}

    def _exported_path(self, texture: TextureRef) -> Path:
        if texture.path not in self._paths:
            self._paths[texture.path] = self._export(texture)
        return self._paths[texture.path]

    def _load(self, texture: TextureRef):
        from PIL import Image

        if texture.path not in self._images:
            if len(self._images) >= _CACHE_SIZE:
                self._images.pop(next(iter(self._images)))
            image = Image.open(self._exported_path(texture))
            image.load()
            self._images[texture.path] = image
        return self._images[texture.path]

    def run(self, job: ImageJob, target: Path) -> None:
        target.parent.mkdir(parents=True, exist_ok=True)
        if job.kind == "copy":
            shutil.copyfile(self._exported_path(job.texture), target)
            return
        if not pillow_available():
            raise RuntimeError("Pillow is required to split or combine texture channels")

        image = {
            "channel": self._channel_image,
            "color_mix": self._mix_image,
            "reflectivity": self._mix_image,
        }[job.kind](job)
        image.save(target, "PNG")

    # image operations

    @staticmethod
    def _to_8bit(image):
        # 16 bit grayscale is loaded as an integer mode
        if image.mode.startswith("I"):
            return image.point(lambda v: v * (1 / 256)).convert("L")
        return image

    @staticmethod
    def _scaled(image, scale: Tuple[float, ...]):
        from PIL import Image

        if all(abs(s - 1.0) < 1e-4 for s in scale):
            return image
        bands = image.split()
        if len(scale) == 1:
            scale = scale * len(bands)
        return Image.merge(image.mode, [
            band.point(lambda v, s=s: min(255, int(v * s + 0.5))) for band, s in zip(bands, scale)])

    def _channel_image(self, job: ImageJob):
        from PIL import ImageOps

        image = self._to_8bit(self._load(job.texture))
        if job.channel == "rgb":
            image = image.convert("L") if len(job.scale) == 1 else image.convert("RGB")
        else:
            image = image.convert("RGBA").split()[_CHANNEL_INDEX[job.channel]]
        image = self._scaled(image, job.scale)
        return ImageOps.invert(image) if job.invert else image

    def _base_image(self, job: ImageJob, size: Tuple[int, int]):
        from PIL import Image

        if job.texture is None:
            return Image.new("RGB", size, tuple(int(c * 255 + 0.5) for c in job.base_const[:3]))
        base = self._to_8bit(self._load(job.texture))
        if job.channel == "rgb":
            base = base.convert("RGB")
        else:
            base = base.convert("RGBA").split()[_CHANNEL_INDEX[job.channel]].convert("RGB")
        base = self._scaled(base, job.scale)
        return base if base.size == size else base.resize(size)

    def _mix_image(self, job: ImageJob):
        """Metallic workflow to Drag[en]gine: color is base*(1-metallic), reflectivity lerps f0 to base."""
        from PIL import Image, ImageChops, ImageOps

        if job.texture2 is not None:
            metal = self._to_8bit(self._load(job.texture2)).convert("RGBA").split()[_CHANNEL_INDEX[job.channel2]]
            if job.invert2:
                metal = ImageOps.invert(metal)
            size = metal.size
        else:
            size = self._to_8bit(self._load(job.texture)).size
            metal = Image.new("L", size, int(min(max(job.metal_const, 0.0), 1.0) * 255 + 0.5))

        base = self._base_image(job, size)
        if job.kind == "color_mix":
            return ImageChops.multiply(base, ImageOps.invert(metal).convert("RGB"))
        f0 = int(job.f0 * 255 + 0.5)
        return Image.composite(base, Image.new("RGB", size, (f0, f0, f0)), metal)
