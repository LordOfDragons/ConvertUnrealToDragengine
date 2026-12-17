"""Placeholder for asset conversions that are not implemented yet."""

from typing import Tuple

from ..pipeline import ConversionContext, Step
from ..settings import ConversionSettings


class PendingConversionStep(Step):
    """Reports how many assets a future converter will handle. Replace with a real step per asset type."""

    def __init__(self, name: str, setting: str, class_names: Tuple[str, ...]):
        self.name = name
        self._setting = setting
        self._class_names = class_names

    def enabled(self, settings: ConversionSettings) -> bool:
        return getattr(settings, self._setting)

    def run(self, context: ConversionContext) -> None:
        count = len(context.assets_of_class(*self._class_names))
        if count:
            context.warn(f"{self.name}: not implemented yet, skipped {count} asset(s).")
