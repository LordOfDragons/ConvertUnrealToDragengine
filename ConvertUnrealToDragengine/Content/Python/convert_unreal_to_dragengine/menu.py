"""Registers the Tools menu entry that opens the converter."""

import unreal

_MENU_NAME = "LevelEditor.MainMenu.Tools"
_SECTION = "ConvertUnrealToDragengine"
_ENTRY = "ConvertUnrealToDragengine.Open"

_tick_handle = None


def _register() -> None:
    menus = unreal.ToolMenus.get()
    menu = menus.find_menu(_MENU_NAME)
    if menu is None:
        raise RuntimeError(f"Menu {_MENU_NAME} not found")

    menu.add_section(_SECTION, "Drag[en]gine")
    entry = unreal.ToolMenuEntry(
        name=_ENTRY,
        type=unreal.MultiBlockType.MENU_ENTRY,
        insert_position=unreal.ToolMenuInsert("", unreal.ToolMenuInsertType.DEFAULT))
    entry.set_label("Convert To Drag[en]gine...")
    entry.set_tool_tip("Convert this Unreal project into a Drag[en]gine project")
    entry.set_string_command(
        unreal.ToolMenuStringCommandType.PYTHON, "",
        "import convert_unreal_to_dragengine; convert_unreal_to_dragengine.show_window()")
    menu.add_menu_entry(_SECTION, entry)
    menus.refresh_all_widgets()


def register_when_ready() -> None:
    """Adds the menu entry once the editor menus exist, which is after init_unreal.py ran."""
    global _tick_handle

    def on_tick(_delta: float) -> None:
        global _tick_handle
        menus = unreal.ToolMenus.get()
        if not menus.is_menu_registered(_MENU_NAME):
            return
        unreal.unregister_slate_post_tick_callback(_tick_handle)
        _tick_handle = None
        _register()

    _tick_handle = unreal.register_slate_post_tick_callback(on_tick)
