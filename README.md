# ConvertUnrealToDragengine

Unreal Editor Python plugin converting an Unreal Engine project (5.x, developed against 5.7) into a
[Drag[en]gine](https://github.com/LordOfDragons/dragengine) project.

## Installation

1. Copy the [ConvertUnrealToDragengine](ConvertUnrealToDragengine) directory into the `Plugins` directory of your
   Unreal project (or into `Engine/Plugins`).
2. Open the project. The plugin enables *Python Editor Script Plugin* and *Editor Scripting Utilities*
   automatically; restart the editor if asked.
3. Choose **Tools > Convert To Drag[en]gine...**

The window is built with PySide6, which Unreal does not ship. On first use the plugin offers to install
`PySide6-Essentials` with the editor's pip into `%LOCALAPPDATA%\ConvertUnrealToDragengine`
(`~/.config/ConvertUnrealToDragengine` on Linux/macOS). Settings are stored there too.

## Usage

Select the directory to create the project in, the Drag[en]gine version and the content to convert, then press
**Convert**. Progress and problems are shown in the window and in the Output Log.

## Status

Implemented: UI, settings, conversion pipeline, scanning of the Unreal project, and creation of the Drag[en]gine
project skeleton (`.degp`, `.degd`, `.gitignore`, data and cache directories) populated from the IGDE
"DragonScript: Basic Project" template, a copy of which is bundled in `Resources/Templates/dscriptBasic`.

Materials and material instances are converted to `.deskin` files. Assets keep their project local path below
`<data>/content` (`/Game/Env/M_Wall` becomes `content/Env/M_Wall.deskin`). Textures they use are exported as `.png`
next to the original path and referenced with relative paths. Combined textures (for example ORM) are split into one
grayscale image per property (`T_ORM_r.png`, `T_ORM_g.png`, ...). The material graph is read with
`MaterialEditingLibrary`: texture samples, constants, parameters, multiply, one minus and component masks are
understood, other nodes are reported as warnings. Metallic is converted to color and reflectivity. Splitting channels
needs Pillow, which is offered for installation like PySide6. Textures no skin references are converted whole to
`.png` at their original path.

Static meshes become `.demodel` files and skeletal meshes `.demodel` plus `.derig` files, again at their original
project local path. The mesh is read with the Geometry Script plugin (enabled by the plugin): positions, triangles,
corner normals and texture coordinates (UV channel 0), material slots as model textures, and for skeletal meshes the
bones and skin weights. Unreal (X forward, Y right, Z up, centimeters) is converted to Drag[en]gine (X right, Y up,
Z forward, meters). All LOD levels are converted into the `.demodel`. The `.derig` holds the skeleton and, from the physics
asset, the collision shapes, mass, dynamic state and constraints. The physics asset is read from its text export since
its bodies are not exposed to Python. Convex shapes become hulls (their vertices, transform baked in) and only the first
texture coordinate set is kept.

Animation sequences become `.deanim` files at their original project local path, with keys made relative to the
rig rest pose as Drag[en]gine expects. Blend spaces become `.deanimator` files. Each blend sample is a sub animator
pointing at the clip's `.deanim`, and the blend is a chain of links whose curves ramp between neighbouring samples. The
input controller is named after the blend space axis. 2D blend spaces are converted as rows: each row of constant
vertical value is a 1D animator, and the parent blends the rows along the vertical controller. Grid layouts are
interpolated exactly, uneven layouts only approximately. Montages and animation blueprints are not converted and are
reported as skipped.

Sound waves are exported from Unreal and encoded to Ogg Vorbis `.ogg` files with `soundfile`, which the plugin
installs per user on first use. Every wave is stored as audio, including pure tones. Sound cues become `.desynth`
synthesizers: modulators multiply their volume and pitch ranges down the graph, mixer inputs become additive sources,
and looping nodes set looping on their sources. Nodes without a Drag[en]gine equivalent (for example random or delay)
skip the cue with a warning.

Levels become `.deworld` files. Each placed actor is an object of an element class named `UE_<ActorClass>`. Generic
elements use base class `GenericBehaviorElement`, and only Pawn and Character actors use `Actor`. Actors of one class
with different components get separate element classes (`_2`, `_3`, ...). Element classes are written as `.deeclass`
to `content/models/elements`, which the template scans. Static and skeletal meshes, point and spot lights, audio
components, cameras, reflection captures and Niagara systems are mapped to behaviors. Niagara systems become `.depemit`
with default parameters and no skin. A DirectionalLight and a SkyLight both become the world's single sky: the first
DirectionalLight gets a generated `.desky` with a sun layer (and the SkyLight intensity as background), otherwise the
first SkyLight uses the default sky. Further lights of these kinds are skipped with a warning. Unmappable components are
skipped with a warning, BSP brushes are ignored, and Blueprints are flattened through their instance components.
Cube and volume textures become `.png3d` archives at their original path, one png per layer (the six cube faces in
+X, -X, +Y, -Y, +Z, -Z order, or the volume slices). They are read from a DDS export, so only uncompressed layouts are
converted and compressed ones are reported as warnings. A material uses a cube or volume texture only when it is used
unmodified as a plain color, normal, or emissive input. Other uses are skipped with a warning. Blueprints and render
targets are registered as placeholder steps in `steps/__init__.py`.

## Development

The code not depending on the editor is covered by unit tests:

    cd ConvertUnrealToDragengine
    python -m unittest discover -s Tests

To add a converter derive from `pipeline.Step`, add it to `steps.default_steps()` and write files below
`settings.data_path`. Keep `import unreal` out of modules the tests import (see `ue_compat.py`).
