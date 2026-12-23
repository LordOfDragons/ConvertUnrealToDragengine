"""Converts Unreal levels (World assets) to Drag[en]gine worlds (.deworld) and their element classes (.deeclass).

Each placed actor becomes an object of a shared element class. Element classes are written to a subdirectory of
the content models directory, which the template scans for element classes. Niagara systems are written as
.depemit files with default parameters.
"""

from dataclasses import replace
from pathlib import Path
from typing import List, Set

from .. import asset_paths, level_model as lm, log, xml_writer
from ..pipeline import ConversionCancelled, ConversionContext, Step

# directory below the data path scanned by the template for .deeclass files (configuration xmlElementClassDirectories)
ELEMENT_CLASS_DIR = "content/models/elements"

# default particle parameters, Niagara systems are not read, see ue_levels
DEFAULT_EMITTER_PARAMETERS = (
    lm.EmitterParameter("timeToLive", 2.0),
    lm.EmitterParameter("interval", 0.05),
    lm.EmitterParameter("particleCount", 100.0),
    lm.EmitterParameter("size", 0.1),
    lm.EmitterParameter("red", 1.0),
    lm.EmitterParameter("green", 1.0),
    lm.EmitterParameter("blue", 1.0),
)


class LevelConversionStep(Step):
    name = "Convert levels"

    def enabled(self, settings) -> bool:
        return settings.convert_levels

    def run(self, context: ConversionContext) -> None:
        worlds = context.assets_of_class("World")
        if not worlds:
            log.info("No levels found.")
            return

        # imported late, these modules need the editor
        from .. import ue_compat, ue_levels

        registry = lm.ElementClassRegistry()
        emitters: Set[str] = set()
        converted = 0
        with ue_compat.SlowTask(len(worlds), "Converting levels") as task:
            for asset in worlds:
                if task.cancelled():
                    raise ConversionCancelled()
                task.advance(asset.asset_name)
                try:
                    if self.convert_level(context, ue_levels, registry, asset.package_name, emitters):
                        converted += 1
                except ConversionCancelled:
                    raise
                except Exception as err:
                    context.fail(f"{asset.package_name}: {err!r}")

        self.write_emitters(context, emitters)
        self.write_element_classes(context, registry)
        log.info(f"Converted {converted} of {len(worlds)} levels, {len(registry.classes)} element classes.")

    @staticmethod
    def convert_level(context: ConversionContext, ue_levels, registry: lm.ElementClassRegistry,
                      package: str, emitters: Set[str]) -> bool:
        actors = ue_levels.load_level(package)
        reads: List[ue_levels.ActorRead] = []
        brushes = 0
        for actor in actors:
            if actor.get_class().get_name() == "Brush":
                brushes += 1
            read = ue_levels.read_actor(actor, lambda message: context.warn(f"{package}: {message}"))
            if read is not None:
                reads.append(read)

        if brushes:
            context.warn(f"{package}: {brushes} BSP brush(es) ignored, geometry has to be modeled as meshes.")

        rel = asset_paths.package_to_rel_path(package)
        suns = [(i, r.sun) for i, r in enumerate(reads) if r.sun is not None]
        sky_lights = [(i, r.sky_light_intensity) for i, r in enumerate(reads) if r.sky_light_intensity is not None]
        if len(suns) > 1:
            context.warn(f"{package}: {len(suns) - 1} extra directional light(s) ignored, a world uses one sky.")
        if len(sky_lights) > 1:
            context.warn(f"{package}: {len(sky_lights) - 1} extra sky light(s) ignored, a world uses one sky.")
        if sky_lights:
            context.warn(f"{package}: sky light cube map not converted, a default sky skin is used.")
        sky = lm.plan_sky(suns, sky_lights, "/" + rel + "_sky.desky")
        if sky is not None:
            owner = reads[sky.owner]
            reads[sky.owner] = replace(owner, behaviors=owner.behaviors + (lm.sky(0, sky.path),))
            if sky.desky is not None:
                LevelConversionStep.write_sky(context, rel + "_sky.desky", sky.desky)

        objects: List[lm.PlacedObject] = []
        for read in reads:
            element_class = registry.name_for(read.unreal_class, read.base, read.behaviors)
            objects.append(lm.PlacedObject(element_class, read.position, read.rotation, read.scale))
            emitters.update(read.emitters)

        rel_file = rel + ".deworld"
        path = context.settings.data_path / rel_file
        if not context.should_write(path):
            return True
        size = lm.world_size([obj.position for obj in objects])
        path.parent.mkdir(parents=True, exist_ok=True)
        xml_writer.write(lm.build_deworld(size, objects), path)
        context.record_file(path)
        log.info(f"Wrote {rel_file} with {len(objects)} objects")
        return True

    @staticmethod
    def write_sky(context: ConversionContext, rel_file: str, desky) -> None:
        path = context.settings.data_path / rel_file
        if not context.should_write(path):
            return
        path.parent.mkdir(parents=True, exist_ok=True)
        xml_writer.write(desky, path)
        context.record_file(path)
        log.info(f"Wrote {rel_file}")

    @staticmethod
    def write_emitters(context: ConversionContext, emitters: Set[str]) -> None:
        for rel in sorted(emitters):
            path = context.settings.data_path / (rel + ".depemit")
            if not context.should_write(path):
                continue
            # no skin can be derived from a Niagara system, the particle skin has to be set in the particle editor
            context.warn(f"{rel}.depemit has no skin, set one in the particle editor.")
            path.parent.mkdir(parents=True, exist_ok=True)
            xml_writer.write(lm.build_depemit(Path(rel).name, "", DEFAULT_EMITTER_PARAMETERS), path)
            context.record_file(path)
            log.info(f"Wrote {rel}.depemit")

    @staticmethod
    def write_element_classes(context: ConversionContext, registry: lm.ElementClassRegistry) -> None:
        directory: Path = context.settings.data_path / ELEMENT_CLASS_DIR
        for name, (base, behaviors) in registry.classes.items():
            path = directory / (name + ".deeclass")
            if not context.should_write(path):
                continue
            directory.mkdir(parents=True, exist_ok=True)
            lm.write_deeclass(path, name, base, behaviors)
            context.record_file(path)
