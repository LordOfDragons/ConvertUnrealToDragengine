"""Convert an Unreal Engine project into a Drag[en]gine project."""

__version__ = "0.1.0"


def show_window():
    """Open the conversion window. Imported lazily so the package stays cheap to import."""
    from .ui import window_host
    window_host.show()
