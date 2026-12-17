"""Owns the single instance of the conversion window."""

from .. import qt_bootstrap

_window = None


def show() -> None:
    global _window
    if not qt_bootstrap.ensure_pyside():
        return

    app = qt_bootstrap.application()
    if _window is None:
        from .main_window import MainWindow
        _window = MainWindow()
        _window.closed.connect(_on_closed)
        _window.show()
        qt_bootstrap.parent_to_editor(_window)
    else:
        _window.show()
        _window.raise_()
        _window.activateWindow()
    app.processEvents()


def _on_closed() -> None:
    global _window
    _window = None
