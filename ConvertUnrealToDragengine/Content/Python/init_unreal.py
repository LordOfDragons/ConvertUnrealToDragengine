"""Plugin entry point, run by the Python Editor Script Plugin on editor start."""

import unreal

from convert_unreal_to_dragengine import menu

menu.register_when_ready()
unreal.log("ConvertUnrealToDragengine: loaded, see Tools > Convert To Drag[en]gine")
