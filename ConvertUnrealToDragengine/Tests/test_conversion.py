"""Unit tests for the editor independent parts. Run: python -m unittest discover -s Tests"""

import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Content" / "Python"))

from convert_unreal_to_dragengine import project_writer, versions  # noqa: E402
from convert_unreal_to_dragengine.pipeline import (  # noqa: E402
    ConversionContext, ConversionPipeline, FatalConversionError, Step)
from convert_unreal_to_dragengine.settings import ConversionSettings  # noqa: E402
from convert_unreal_to_dragengine.steps.pending import PendingConversionStep  # noqa: E402
from convert_unreal_to_dragengine.steps.project_skeleton import ProjectSkeletonStep  # noqa: E402


def make_settings(root: str, **overrides) -> ConversionSettings:
    values = dict(output_dir=str(Path(root) / "Game"), project_name="My: Game", de_version="1.35")
    values.update(overrides)
    return ConversionSettings(**values)


class VersionTests(unittest.TestCase):
    def test_validity(self):
        self.assertTrue(versions.is_valid_version("1.35"))
        self.assertTrue(versions.is_valid_version("1.35.1"))
        self.assertFalse(versions.is_valid_version("1"))
        self.assertFalse(versions.is_valid_version("1.x"))

    def test_script_module_version_drops_patch(self):
        self.assertEqual(versions.script_module_version("1.35.1"), "1.35")


class SettingsTests(unittest.TestCase):
    def test_valid(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.assertEqual(make_settings(tmp).validate(), [])

    def test_problems(self):
        settings = ConversionSettings(de_version="abc", content_roots=["Game"])
        self.assertEqual(len(settings.validate()), 4)


class ProjectWriterTests(unittest.TestCase):
    def test_skeleton_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            settings = make_settings(tmp, project_description="a & b")
            project_writer.create_directories(settings)
            degp = ET.parse(project_writer.write_game_project(settings)).getroot()
            degd = ET.parse(project_writer.write_game_definition(settings)).getroot()

            self.assertEqual(project_writer.game_project_path(settings).name, "My_ Game.degp")
            self.assertEqual(degp.findtext("description"), "a & b")
            self.assertEqual(degp.findtext("projectGameDefinition"), "My_ Game.degd")
            self.assertEqual(degp.find("scriptModule").get("version"), "1.35")
            self.assertEqual(degd.findtext("identifier"), "My: Game")
            self.assertEqual(Path(degd.findtext("basePath")), settings.data_path.resolve())
            self.assertTrue(settings.cache_path.is_dir())


class TemplateTests(unittest.TestCase):
    def test_dscript_basic_template_applied(self):
        with tempfile.TemporaryDirectory() as tmp:
            settings = make_settings(tmp, project_name="My Game", project_description="line1\nA & B")
            project_writer.apply_template(settings)

            self.assertTrue((settings.data_path / "scripts" / "GameApp.ds").is_file())
            self.assertTrue((settings.data_path / "content" / "materials" / "floor" / "floor.deskin").is_file())
            self.assertTrue((settings.project_dir / "project.code-workspace").is_file())
            self.assertIn("data/scripts", (settings.project_dir / ".vscode" / "settings.json").read_text())

            project_xml = ET.parse(settings.project_dir / "project.xml").getroot()
            release = project_xml.findall("profile")[1]
            self.assertEqual(release.findtext("title"), "My Game")
            self.assertEqual(release.findtext("aliasIdentifier"), "mygame")
            self.assertRegex(release.findtext("identifier"),
                             r"^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$")
            self.assertIn("<gameDescription>line1<br/>A &amp; B</gameDescription>",
                          (settings.project_dir / "project.xml").read_text())
            self.assertEqual(release.findtext("delgaPath"), "distribute/My Game.delga")
            self.assertNotIn("%{", (settings.project_dir / "project.xml").read_text())


class PipelineTests(unittest.TestCase):
    def test_skeleton_keeps_existing_files_unless_overwrite_enabled(self):
        with tempfile.TemporaryDirectory() as tmp:
            settings = make_settings(tmp)
            first = ConversionPipeline([ProjectSkeletonStep()]).run(settings)
            self.assertTrue(first.success)
            self.assertGreater(len(first.written_files), 3)

            first_count = len(first.written_files)
            project_file = project_writer.game_project_path(settings)
            project_file.write_text("edited")
            (settings.data_path / "scripts" / "GameApp.ds").unlink()

            second = ConversionPipeline([ProjectSkeletonStep()]).run(settings)
            self.assertTrue(second.success)
            self.assertEqual(project_file.read_text(), "edited")
            self.assertEqual(second.skipped_files, first_count - 1)  # everything but the deleted script
            self.assertEqual(second.written_files, ["data/scripts/GameApp.ds"])

            settings.overwrite_existing = True
            third = ConversionPipeline([ProjectSkeletonStep()]).run(settings)
            self.assertTrue(third.success)
            self.assertNotEqual(project_file.read_text(), "edited")

    def test_failing_step_does_not_stop_others_but_fatal_does(self):
        ran = []

        class Boom(Step):
            name = "boom"
            def run(self, context): raise ValueError("x")

        class Fatal(Step):
            name = "fatal"
            def run(self, context): raise FatalConversionError("stop")

        class Mark(Step):
            name = "mark"
            def run(self, context): ran.append(1)

        result = ConversionPipeline([Boom(), Mark(), Fatal(), Mark()]).run(ConversionSettings())
        self.assertEqual((len(ran), result.errors, result.success), (1, 2, False))

    def test_cancel_and_progress(self):
        calls = []
        result = ConversionPipeline([PendingConversionStep("a", "convert_sounds", ())]).run(
            ConversionSettings(), lambda i, n, name: calls.append((i, n)), lambda: True)
        self.assertTrue(result.cancelled)
        self.assertEqual(calls, [(0, 1)])

    def test_disabled_pending_step_is_skipped(self):
        settings = ConversionSettings(convert_sounds=False)
        step = PendingConversionStep("a", "convert_sounds", ("SoundWave",))
        self.assertFalse(step.enabled(settings))


if __name__ == "__main__":
    unittest.main()
