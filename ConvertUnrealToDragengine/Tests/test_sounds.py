import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Content" / "Python"))

from convert_unreal_to_dragengine import sound_model  # noqa: E402
from convert_unreal_to_dragengine.sound_model import AudioInfo, SoundNode, WaveFile  # noqa: E402

AUDIO = AudioInfo(channels=1, sample_rate=44100, frames=44100)
WAVES = {"/Game/Snd/Hit": WaveFile("Snd/Hit.ogg", AUDIO)}


def _wave(package="/Game/Snd/Hit"):
    return SoundNode("wave", wave=package)


class FlattenTests(unittest.TestCase):

    def test_modulator_ranges_are_multiplied_down_the_graph(self):
        inner = SoundNode("modulator", [_wave()], volume=(0.5, 0.8), pitch=(0.9, 1.1))
        outer = SoundNode("modulator", [inner], volume=(2.0, 2.0), pitch=(1.0, 1.0))
        (source,) = sound_model.flatten(outer, WAVES)
        self.assertEqual(source.volume, (1.0, 1.6))
        self.assertEqual(source.speed, (0.9, 1.1))

    def test_mixer_turns_each_input_into_a_source(self):
        mixer = SoundNode("mixer", [_wave(), SoundNode("looping", [_wave()])])
        sources = sound_model.flatten(mixer, WAVES)
        self.assertEqual([s.looping for s in sources], [False, True])

    def test_unsupported_node_raises(self):
        with self.assertRaises(sound_model.UnsupportedNode):
            sound_model.flatten(SoundNode("unsupported", [_wave()], label="SoundNodeRandom"), WAVES)

    def test_unconverted_wave_raises(self):
        with self.assertRaises(sound_model.UnsupportedNode):
            sound_model.flatten(_wave("/Game/Snd/Missing"), WAVES)


class DesynthTests(unittest.TestCase):

    def test_document_omits_default_values_and_uses_relative_sound_paths(self):
        sources = [sound_model.SoundSource("Snd/Hit.ogg", (1.0, 1.0), (1.0, 1.0), False, AUDIO),
                   sound_model.SoundSource("Snd/Loop.ogg", (0.5, 1.0), (0.9, 1.1), True,
                                           AudioInfo(1, 44100, 88200))]
        root = sound_model.build_desynth("Synth/Cue.desynth", sources)

        first, second = root.findall("sourceSound")
        self.assertEqual(first.find("sound").text, "../Snd/Hit.ogg")
        self.assertIsNone(first.find("minVolume"))
        self.assertIsNone(first.find("looping"))
        self.assertEqual(second.find("minVolume").text, "0.5")
        self.assertEqual(second.find("minSpeed").text, "0.9")
        self.assertEqual(second.find("looping").text, "true")
        self.assertEqual(root.find("sampleCount").text, "88200")
        self.assertEqual(root.find("sampleRate").text, "44100")


if __name__ == "__main__":
    unittest.main()
