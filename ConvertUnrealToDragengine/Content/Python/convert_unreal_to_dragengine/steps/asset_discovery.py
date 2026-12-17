"""Collects the assets of the Unreal project the later steps convert."""

from collections import Counter

from .. import log
from ..pipeline import ConversionContext, Step


class AssetDiscoveryStep(Step):
    name = "Scan Unreal project"

    def run(self, context: ConversionContext) -> None:
        from .. import ue_compat  # needs the editor, imported late to keep the module testable

        context.assets = ue_compat.list_assets(context.settings.content_roots)
        log.info(f"Found {len(context.assets)} assets in {', '.join(context.settings.content_roots)}")
        for class_name, count in sorted(Counter(a.class_name for a in context.assets).items()):
            log.info(f"  {class_name}: {count}")
