"""Creates the Drag[en]gine project files and directories."""

from .. import log, project_writer
from ..pipeline import ConversionContext, FatalConversionError, Step


class ProjectSkeletonStep(Step):
    name = "Create project"

    def run(self, context: ConversionContext) -> None:
        settings = context.settings
        project_file = project_writer.game_project_path(settings)

        if project_file.exists() and not settings.overwrite_existing:
            raise FatalConversionError(
                f"{project_file} already exists. Enable overwrite or choose another directory.")

        project_writer.create_directories(settings)
        for path in (project_writer.write_game_project(settings),
                     project_writer.write_game_definition(settings),
                     project_writer.write_gitignore(settings)):
            context.record_file(path)
            log.info(f"Wrote {path}")

        template_files = project_writer.apply_template(settings)
        for path in template_files:
            context.record_file(path)
        log.info(f"Applied DragonScript Basic template ({len(template_files)} files)")
