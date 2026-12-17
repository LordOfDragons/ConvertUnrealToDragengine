"""Logging that goes to the Unreal output log and to any registered listener (the UI)."""

import enum
from typing import Callable, List

try:
    import unreal
except ImportError:  # running outside the editor, e.g. unit tests
    unreal = None


class Level(enum.IntEnum):
    INFO = 0
    WARNING = 1
    ERROR = 2


Listener = Callable[[Level, str], None]

_listeners: List[Listener] = []


def add_listener(listener: Listener) -> None:
    if listener not in _listeners:
        _listeners.append(listener)


def remove_listener(listener: Listener) -> None:
    if listener in _listeners:
        _listeners.remove(listener)


def log(level: Level, message: str) -> None:
    text = f"ConvertUnrealToDragengine: {message}"
    if unreal is None:
        print(f"[{level.name}] {text}")
    elif level == Level.ERROR:
        unreal.log_error(text)
    elif level == Level.WARNING:
        unreal.log_warning(text)
    else:
        unreal.log(text)

    for listener in list(_listeners):
        listener(level, message)


def info(message: str) -> None:
    log(Level.INFO, message)


def warning(message: str) -> None:
    log(Level.WARNING, message)


def error(message: str) -> None:
    log(Level.ERROR, message)
