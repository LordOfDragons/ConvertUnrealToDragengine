"""Main window of the converter."""

from PySide6.QtCore import Qt, Signal
from PySide6.QtGui import QColor, QTextCharFormat
from PySide6.QtWidgets import (
    QApplication, QCheckBox, QComboBox, QFileDialog, QFormLayout, QGroupBox, QHBoxLayout, QLabel,
    QLineEdit, QMessageBox, QPlainTextEdit, QProgressBar, QPushButton, QVBoxLayout, QWidget)

from .. import log, versions
from ..pipeline import default_pipeline
from ..settings import ConversionSettings

_CONVERT_OPTIONS = (
    ("convert_textures", "Textures"),
    ("convert_materials", "Materials (skins)"),
    ("convert_static_meshes", "Static meshes (models)"),
    ("convert_skeletal_meshes", "Skeletal meshes (models, rigs)"),
    ("convert_animations", "Animations and animators"),
    ("convert_sounds", "Sounds"),
    ("convert_levels", "Levels (worlds)"),
    ("convert_blueprints", "Blueprints (element classes)"),
)

_LOG_COLORS = {log.Level.WARNING: QColor("#b8860b"), log.Level.ERROR: QColor("#c0392b")}


class MainWindow(QWidget):
    closed = Signal()

    def __init__(self):
        super().__init__()
        self.setWindowTitle("Convert Unreal Project to Drag[en]gine")
        self.setMinimumSize(640, 720)
        self._running = False
        self._cancel_requested = False

        self._build_ui()
        self._load_settings(ConversionSettings.load())
        log.add_listener(self._on_log)

    # UI construction

    def _build_ui(self) -> None:
        layout = QVBoxLayout(self)
        layout.addWidget(self._build_project_group())
        layout.addWidget(self._build_content_group())
        layout.addWidget(self._build_options_group())

        self._log_view = QPlainTextEdit()
        self._log_view.setReadOnly(True)
        self._log_view.setMaximumBlockCount(5000)
        layout.addWidget(self._log_view, 1)

        self._progress = QProgressBar()
        self._progress.setTextVisible(True)
        self._progress.setFormat("%v / %m")
        layout.addWidget(self._progress)

        buttons = QHBoxLayout()
        buttons.addStretch(1)
        self._convert_button = QPushButton("Convert")
        self._convert_button.setDefault(True)
        self._convert_button.clicked.connect(self._on_convert)
        self._cancel_button = QPushButton("Cancel")
        self._cancel_button.setEnabled(False)
        self._cancel_button.clicked.connect(self._on_cancel)
        close_button = QPushButton("Close")
        close_button.clicked.connect(self.close)
        for button in (self._convert_button, self._cancel_button, close_button):
            buttons.addWidget(button)
        layout.addLayout(buttons)

    def _build_project_group(self) -> QGroupBox:
        group = QGroupBox("Drag[en]gine project")
        form = QFormLayout(group)

        self._output_dir = QLineEdit()
        self._output_dir.setPlaceholderText("Directory to create the new project in")
        browse = QPushButton("Browse...")
        browse.clicked.connect(self._on_browse)
        row = QHBoxLayout()
        row.addWidget(self._output_dir, 1)
        row.addWidget(browse)
        form.addRow("Project directory:", row)

        self._project_name = QLineEdit()
        form.addRow("Project name:", self._project_name)

        self._project_description = QLineEdit()
        form.addRow("Description:", self._project_description)

        self._de_version = QComboBox()
        self._de_version.setEditable(True)
        self._de_version.addItems(versions.SUPPORTED_VERSIONS)
        form.addRow("Drag[en]gine version:", self._de_version)
        return group

    def _build_content_group(self) -> QGroupBox:
        group = QGroupBox("Unreal project")
        form = QFormLayout(group)

        self._source_label = QLabel()
        self._source_label.setTextInteractionFlags(Qt.TextSelectableByMouse)
        form.addRow("Source project:", self._source_label)

        self._content_roots = QLineEdit()
        self._content_roots.setToolTip("Comma separated asset paths to convert, for example /Game, /MyPlugin")
        form.addRow("Content roots:", self._content_roots)
        return group

    def _build_options_group(self) -> QGroupBox:
        group = QGroupBox("Convert")
        layout = QVBoxLayout(group)

        self._option_boxes = {}
        grid = QHBoxLayout()
        columns = (QVBoxLayout(), QVBoxLayout())
        for index, (name, label) in enumerate(_CONVERT_OPTIONS):
            box = QCheckBox(label)
            self._option_boxes[name] = box
            columns[index % 2].addWidget(box)
        for column in columns:
            grid.addLayout(column)
        layout.addLayout(grid)

        self._overwrite = QCheckBox("Overwrite existing files")
        self._overwrite.setToolTip("If off, files that already exist in the project directory are kept and only missing ones are converted")
        layout.addWidget(self._overwrite)
        return group

    # Settings

    def _load_settings(self, settings: ConversionSettings) -> None:
        source_name, source_dir = _source_project()
        self._source_label.setText(f"{source_name}  ({source_dir})" if source_dir else source_name)

        self._output_dir.setText(settings.output_dir)
        self._project_name.setText(settings.project_name or source_name)
        self._project_description.setText(settings.project_description)
        self._de_version.setCurrentText(settings.de_version)
        self._content_roots.setText(", ".join(settings.content_roots))
        for name, box in self._option_boxes.items():
            box.setChecked(getattr(settings, name))
        self._overwrite.setChecked(settings.overwrite_existing)

    def _collect_settings(self) -> ConversionSettings:
        settings = ConversionSettings(
            output_dir=self._output_dir.text().strip(),
            project_name=self._project_name.text().strip(),
            project_description=self._project_description.text().strip(),
            de_version=self._de_version.currentText().strip(),
            content_roots=[r.strip() for r in self._content_roots.text().split(",") if r.strip()],
            overwrite_existing=self._overwrite.isChecked(),
        )
        for name, box in self._option_boxes.items():
            setattr(settings, name, box.isChecked())
        return settings

    # Actions

    def _on_browse(self) -> None:
        directory = QFileDialog.getExistingDirectory(
            self, "Select directory for the new Drag[en]gine project", self._output_dir.text())
        if directory:
            self._output_dir.setText(directory)

    def _on_convert(self) -> None:
        settings = self._collect_settings()
        problems = settings.validate()
        if problems:
            QMessageBox.warning(self, "Invalid settings", "\n".join(problems))
            return

        settings.save()
        self._log_view.clear()
        self._set_running(True)
        try:
            result = default_pipeline().run(settings, self._on_progress, lambda: self._cancel_requested)
        finally:
            self._set_running(False)

        summary = f"Finished with {result.errors} error(s) and {result.warnings} warning(s)."
        if result.skipped_files:
            summary += f" Kept {result.skipped_files} existing file(s)."
        log.log(log.Level.ERROR if result.errors else log.Level.INFO, summary)
        if result.success:
            QMessageBox.information(self, "Conversion finished", summary + f"\n\n{settings.project_dir}")

    def _on_cancel(self) -> None:
        self._cancel_requested = True
        self._cancel_button.setEnabled(False)

    def _on_progress(self, step: int, total: int, name: str) -> None:
        self._progress.setMaximum(max(total, 1))
        self._progress.setValue(step)
        self._progress.setFormat(f"%v / %m  {name}")
        QApplication.processEvents()

    def _set_running(self, running: bool) -> None:
        self._running = running
        self._cancel_requested = False
        self._convert_button.setEnabled(not running)
        self._cancel_button.setEnabled(running)
        for child in self.findChildren(QGroupBox):
            child.setEnabled(not running)
        if not running:
            self._progress.setValue(0)
            self._progress.setFormat("%v / %m")
        QApplication.processEvents()

    def _on_log(self, level: log.Level, message: str) -> None:
        fmt = QTextCharFormat()
        if level in _LOG_COLORS:
            fmt.setForeground(_LOG_COLORS[level])
        cursor = self._log_view.textCursor()
        cursor.movePosition(cursor.MoveOperation.End)
        cursor.insertText(message + "\n", fmt)
        self._log_view.ensureCursorVisible()

    def closeEvent(self, event) -> None:
        if self._running:
            self._on_cancel()
            event.ignore()
            return
        log.remove_listener(self._on_log)
        self.closed.emit()
        super().closeEvent(event)


def _source_project():
    """Name and directory of the open Unreal project, empty outside the editor."""
    try:
        from .. import ue_compat
        return ue_compat.project_name(), ue_compat.project_dir()
    except ImportError:
        return "UnrealProject", ""
