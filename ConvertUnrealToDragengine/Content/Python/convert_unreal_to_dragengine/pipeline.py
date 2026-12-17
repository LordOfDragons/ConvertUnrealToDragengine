"""Conversion pipeline: an ordered list of steps run against a shared context."""

import abc
import traceback
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable, List, Optional, Set

from . import log
from .settings import ConversionSettings

ProgressCallback = Callable[[int, int, str], None]


class ConversionCancelled(Exception):
    pass


class FatalConversionError(Exception):
    """Raised by a step when the remaining steps cannot sensibly run."""


@dataclass
class ConversionContext:
    """State shared by all steps of one conversion run."""
    settings: ConversionSettings
    # Assets found in the Unreal project, filled by the discovery step.
    assets: list = field(default_factory=list)
    # Files written below the project directory, relative paths with forward slashes.
    written_files: List[str] = field(default_factory=list)
    # Package names of textures a converted skin references, filled by the material step.
    used_textures: Set[str] = field(default_factory=set)
    errors: int = 0
    warnings: int = 0
    skipped_files: int = 0
    is_cancelled: Callable[[], bool] = lambda: False

    def check_cancelled(self) -> None:
        if self.is_cancelled():
            raise ConversionCancelled()

    def warn(self, message: str) -> None:
        self.warnings += 1
        log.warning(message)

    def fail(self, message: str) -> None:
        self.errors += 1
        log.error(message)

    def record_file(self, path: Path) -> None:
        try:
            relative = path.relative_to(self.settings.project_dir)
        except ValueError:
            relative = path
        self.written_files.append(relative.as_posix())

    def should_write(self, path: Path) -> bool:
        """False if the file exists and overwriting is disabled, so it is kept as it is."""
        if self.settings.overwrite_existing or not path.exists():
            return True
        self.skipped_files += 1
        return False

    def assets_of_class(self, *class_names: str) -> list:
        return [a for a in self.assets if a.class_name in class_names]


class Step(abc.ABC):
    """One unit of work of the conversion, for example converting all textures."""

    name: str = ""

    def enabled(self, settings: ConversionSettings) -> bool:
        return True

    @abc.abstractmethod
    def run(self, context: ConversionContext) -> None:
        ...


@dataclass
class ConversionResult:
    success: bool
    cancelled: bool
    errors: int
    warnings: int
    written_files: List[str]
    skipped_files: int = 0


class ConversionPipeline:
    def __init__(self, steps: List[Step]):
        self._steps = steps

    def run(self, settings: ConversionSettings, progress: Optional[ProgressCallback] = None,
            is_cancelled: Optional[Callable[[], bool]] = None) -> ConversionResult:
        context = ConversionContext(settings=settings)
        if is_cancelled:
            context.is_cancelled = is_cancelled

        steps = [s for s in self._steps if s.enabled(settings)]
        cancelled = False
        for index, step in enumerate(steps):
            if progress:
                progress(index, len(steps), step.name)
            log.info(f"== {step.name}")
            try:
                context.check_cancelled()
                step.run(context)
            except ConversionCancelled:
                cancelled = True
                log.warning("Conversion cancelled.")
                break
            except FatalConversionError as err:
                context.fail(str(err))
                break
            except Exception as err:  # a failing step must not abort the remaining ones
                context.fail(f"{step.name} failed: {err!r}")
                log.error(traceback.format_exc())

        if progress and not cancelled:
            progress(len(steps), len(steps), "Done")

        return ConversionResult(
            success=not cancelled and context.errors == 0,
            cancelled=cancelled,
            errors=context.errors,
            warnings=context.warnings,
            written_files=context.written_files,
            skipped_files=context.skipped_files,
        )


def default_pipeline() -> ConversionPipeline:
    from .steps import default_steps
    return ConversionPipeline(default_steps())
