"""Editor independent model of converted sounds.

Sound waves become .ogg files. Dynamic sounds (SoundCue graphs) become synthesizers (.desynth) with one sourceSound
per wave player. Modulator volume and pitch ranges are multiplied down the graph and mapped to the source volume and
speed ranges. Mixer inputs become additional sources in add mode (per input volumes are not mapped). Looping is passed
down to the wave players. Nodes without an equivalent raise UnsupportedNode.
"""

from dataclasses import dataclass, field
from typing import Dict, List, Tuple

from . import asset_paths, xml_writer

Range = Tuple[float, float]
_UNITY: Range = (1.0, 1.0)
_BYTES_PER_SAMPLE = 2


class UnsupportedNode(Exception):
    """Raised for graph nodes without a Drag[en]gine equivalent."""


@dataclass
class AudioInfo:
    channels: int
    sample_rate: int
    frames: int


@dataclass
class WaveFile:
    """A converted sound wave: data-root relative .ogg file and its audio layout."""
    file: str
    audio: AudioInfo


@dataclass
class SoundNode:
    """One node of a SoundCue graph, reduced to what the conversion needs.

    kind is "wave" (wave is the UE package name), "modulator", "mixer", "looping" or "unsupported" (label is the
    UE class name).
    """
    kind: str
    children: List["SoundNode"] = field(default_factory=list)
    wave: str = ""
    volume: Range = _UNITY
    pitch: Range = _UNITY
    label: str = ""


@dataclass
class SoundSource:
    """A leaf sound source: data-root relative audio file with its volume, speed and looping."""
    file: str
    volume: Range
    speed: Range
    looping: bool
    audio: AudioInfo


def _multiply(a: Range, b: Range) -> Range:
    return (a[0] * b[0], a[1] * b[1])


def flatten(node: SoundNode, waves: Dict[str, WaveFile],
            volume: Range = _UNITY, speed: Range = _UNITY, looping: bool = False) -> List[SoundSource]:
    """Leaf sound sources of a cue graph with the volume, speed and looping inherited from its parents."""
    if node.kind == "wave":
        wave = waves.get(node.wave)
        if wave is None:
            raise UnsupportedNode(f"wave {node.wave} is not converted")
        return [SoundSource(wave.file, volume, speed, looping, wave.audio)]

    if node.kind == "modulator":
        volume = _multiply(volume, node.volume)
        speed = _multiply(speed, node.pitch)
    elif node.kind == "looping":
        looping = True
    elif node.kind != "mixer":
        raise UnsupportedNode(node.label or node.kind)

    sources: List[SoundSource] = []
    for child in node.children:
        sources.extend(flatten(child, waves, volume, speed, looping))
    return sources


def _num(value: float) -> str:
    text = f"{value:.6f}".rstrip("0").rstrip(".")
    return text if text not in ("", "-0") else "0"


def _source(root, synth_file: str, index: int, source: SoundSource) -> None:
    node = xml_writer.element(root, "sourceSound")
    xml_writer.element(node, "name", f"source{index}")
    xml_writer.element(node, "enabled", "true")
    xml_writer.element(node, "mixMode", "add")
    if source.volume != _UNITY:
        xml_writer.element(node, "minVolume", _num(source.volume[0]))
        xml_writer.element(node, "maxVolume", _num(source.volume[1]))
    xml_writer.element(node, "sound", asset_paths.relative_reference(synth_file, source.file))
    if source.speed != _UNITY:
        xml_writer.element(node, "minSpeed", _num(source.speed[0]))
        xml_writer.element(node, "maxSpeed", _num(source.speed[1]))
    if source.looping:
        xml_writer.element(node, "looping", "true")


def build_desynth(synth_file: str, sources: List[SoundSource]):
    """Root element of the .desynth document. synth_file is the data-root relative path of the document.

    Output format is taken from the first source, the sample count is the longest source.
    """
    first = sources[0].audio
    root = xml_writer.element(None, "synthesizer")
    for index, source in enumerate(sources):
        _source(root, synth_file, index, source)
    xml_writer.element(root, "channels", str(first.channels))
    xml_writer.element(root, "sampleRate", str(first.sample_rate))
    xml_writer.element(root, "bytesPerSample", str(_BYTES_PER_SAMPLE))
    xml_writer.element(root, "sampleCount", str(max(s.audio.frames for s in sources)))
    return root
