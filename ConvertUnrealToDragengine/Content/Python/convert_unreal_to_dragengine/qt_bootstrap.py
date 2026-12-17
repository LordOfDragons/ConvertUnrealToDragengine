"""Makes PySide6 available inside the editor and drives the Qt event loop from the Slate tick."""

import importlib
import subprocess
import sys
from pathlib import Path
from typing import Optional

import unreal

from . import log
from .settings import config_dir

# Essentials contains QtCore, QtGui and QtWidgets, which is all the plugin needs.
_PYSIDE_PACKAGE = "PySide6-Essentials"

_tick_handle = None


def site_packages_dir() -> Path:
    """Shared per-user install location, separate per Python version of the engine."""
    return config_dir() / f"site-packages-py{sys.version_info.major}{sys.version_info.minor}"


def _add_to_path() -> None:
    path = str(site_packages_dir())
    if path not in sys.path:
        sys.path.append(path)


def _try_import() -> bool:
    try:
        importlib.import_module("PySide6.QtWidgets")
        return True
    except ImportError:
        return False


def _interpreter() -> Optional[str]:
    # sys.executable is the editor itself when embedded, pip needs the real interpreter
    get_path = getattr(unreal, "get_interpreter_executable_path", None)
    path = get_path() if get_path else None
    return path if path and Path(path).exists() else None


def _install_pyside() -> bool:
    interpreter = _interpreter()
    if not interpreter:
        log.error("Could not locate the Python interpreter of the editor to run pip.")
        return False

    target = site_packages_dir()
    target.mkdir(parents=True, exist_ok=True)
    command = [interpreter, "-m", "pip", "install", "--upgrade", "--target", str(target), _PYSIDE_PACKAGE]
    log.info("Installing " + _PYSIDE_PACKAGE + ": " + " ".join(command))

    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    with unreal.ScopedSlowTask(1, f"Installing {_PYSIDE_PACKAGE} ...") as task:
        task.make_dialog(False)
        result = subprocess.run(command, capture_output=True, text=True, creationflags=flags)
    if result.returncode != 0:
        log.error(f"pip failed:\n{result.stdout}\n{result.stderr}")
        return False

    importlib.invalidate_caches()
    return True


def ensure_pyside() -> bool:
    """True if PySide6 can be imported, offering to install it on first use."""
    _add_to_path()
    if _try_import():
        return True

    answer = unreal.EditorDialog.show_message(
        unreal.Text("Convert To Drag[en]gine"),
        unreal.Text(
            "The user interface requires PySide6 (Qt for Python), which is not installed.\n\n"
            f"Download and install it now into\n{site_packages_dir()}?"),
        unreal.AppMsgType.YES_NO)
    if answer != unreal.AppReturnType.YES:
        return False

    if not _install_pyside() or not _try_import():
        unreal.EditorDialog.show_message(
            unreal.Text("Convert To Drag[en]gine"),
            unreal.Text("Installing PySide6 failed. See the Output Log for details."),
            unreal.AppMsgType.OK)
        return False
    return True


def application():
    """The shared QApplication, created on first use and pumped by the editor tick."""
    global _tick_handle
    from PySide6.QtWidgets import QApplication

    app = QApplication.instance() or QApplication(sys.argv[:1] or ["UnrealEditor"])
    if _tick_handle is None:
        _tick_handle = unreal.register_slate_post_tick_callback(lambda _delta: app.processEvents())
    return app


def parent_to_editor(widget) -> None:
    """Keeps the Qt window above the editor window and minimized with it."""
    try:
        unreal.parent_external_window_to_slate(int(widget.winId()))
    except Exception as err:  # not available on every platform/version, window still works
        log.warning(f"Could not parent window to the editor: {err}")
