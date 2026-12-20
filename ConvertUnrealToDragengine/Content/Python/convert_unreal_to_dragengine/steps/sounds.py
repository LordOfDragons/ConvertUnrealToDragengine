"""Converts Unreal sound waves to OGG Vorbis (.ogg) and dynamic sound cues to synthesizers (.desynth).

Every SoundWave becomes an .ogg file. A SoundCue becomes a .desynth with one sourceSound per wave player, see
sound_model. Encoding uses soundfile (libsndfile), installed on demand into the plugin site packages.
"""

import shutil
from pathlib import Path
from typing import Dict

from .. import asset_paths, log, sound_model, xml_writer
from ..pipeline import ConversionCancelled, ConversionContext, Step


class SoundConversionStep(Step):
    name = "Convert sounds"

    def enabled(self, settings) -> bool:
        return settings.convert_sounds

    def run(self, context: ConversionContext) -> None:
        waves = context.assets_of_class("SoundWave")
        cues = context.assets_of_class("SoundCue")
        if not waves and not cues:
            log.info("No sounds found.")
            return

        # imported late, these modules need the editor
        from .. import ue_compat, ue_sounds
        from ..qt_bootstrap import ensure_package

        if not ensure_package("soundfile", "soundfile", "Converting sounds to OGG"):
            context.warn("Sounds skipped, soundfile is required.")
            return

        converted: Dict[str, sound_model.WaveFile] = {}
        exporter = ue_sounds.SoundExporter()
        try:
            with ue_compat.SlowTask(len(waves), "Converting sound waves") as task:
                for asset in waves:
                    if task.cancelled():
                        raise ConversionCancelled()
                    task.advance(asset.asset_name)
                    try:
                        wave = self.convert_wave(context, exporter, asset.package_name)
                        if wave is not None:
                            converted[asset.package_name] = wave
                    except ConversionCancelled:
                        raise
                    except Exception as err:
                        context.fail(f"{asset.package_name}: {err!r}")
        finally:
            exporter.close()

        synths = 0
        with ue_compat.SlowTask(len(cues), "Converting sound cues") as task:
            for asset in cues:
                if task.cancelled():
                    raise ConversionCancelled()
                task.advance(asset.asset_name)
                try:
                    if self.convert_cue(context, ue_sounds, converted, asset.package_name):
                        synths += 1
                except ConversionCancelled:
                    raise
                except Exception as err:
                    context.fail(f"{asset.package_name}: {err!r}")
        log.info(f"Converted {len(converted)} of {len(waves)} sound waves and {synths} of {len(cues)} sound cues.")

    @staticmethod
    def convert_wave(context: ConversionContext, exporter, package: str):
        """Writes a sound wave as .ogg and returns its layout."""
        import soundfile

        source = exporter.export(package)
        info = soundfile.info(str(source))
        audio = sound_model.AudioInfo(channels=info.channels, sample_rate=info.samplerate, frames=info.frames)

        rel_file = asset_paths.package_to_rel_path(package) + ".ogg"
        path = context.settings.data_path / rel_file
        if context.should_write(path):
            path.parent.mkdir(parents=True, exist_ok=True)
            _encode_ogg(source, path)
            context.record_file(path)
            log.info(f"Wrote {rel_file}")
        return sound_model.WaveFile(rel_file, audio)

    @staticmethod
    def convert_cue(context: ConversionContext, ue_sounds, waves: Dict[str, sound_model.WaveFile],
                    package: str) -> bool:
        cue = ue_sounds.load_asset(package)
        node = ue_sounds.read_cue(cue)
        if node is None:
            context.warn(f"{package}: cue has no nodes, skipped.")
            return False

        try:
            sources = sound_model.flatten(node, waves)
        except sound_model.UnsupportedNode as err:
            context.warn(f"{package}: unsupported sound node {err}, cue skipped.")
            return False
        if not sources:
            context.warn(f"{package}: cue has no playable sounds, skipped.")
            return False

        rel_file = asset_paths.package_to_rel_path(package) + ".desynth"
        path = context.settings.data_path / rel_file
        if not context.should_write(path):
            return True
        path.parent.mkdir(parents=True, exist_ok=True)
        xml_writer.write(sound_model.build_desynth(rel_file, sources), path)
        context.record_file(path)
        log.info(f"Wrote {rel_file}")
        return True


def _encode_ogg(source: Path, target: Path) -> None:
    """Copies an exported ogg, otherwise encodes the wav export as Vorbis."""
    if source.suffix.lower() == ".ogg":
        shutil.copyfile(source, target)
        return
    import soundfile

    data, rate = soundfile.read(str(source), dtype="float32", always_2d=True)
    soundfile.write(str(target), data, rate, format="OGG", subtype="VORBIS")
