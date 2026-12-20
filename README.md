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
Z forward, meters). Only the highest quality LOD is converted. The `.derig` holds the skeleton and, from the physics
asset, the collision shapes, mass, dynamic state and constraints. The physics asset is read from its text export since
its bodies are not exposed to Python. Convex shapes become hulls (their vertices, transform baked in) and only the first
texture coordinate set is kept.

The converters for animations, sounds, levels and blueprints, and cube and volume textures, are
registered as placeholder steps in `steps/__init__.py` and report what they skip.

## Development

The code not depending on the editor is covered by unit tests:

    cd ConvertUnrealToDragengine
    python -m unittest discover -s Tests

To add a converter derive from `pipeline.Step`, add it to `steps.default_steps()` and write files below
`settings.data_path`. Keep `import unreal` out of modules the tests import (see `ue_compat.py`).
