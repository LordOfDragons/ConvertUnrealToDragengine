"""Creates the Drag[en]gine project files and directories."""

from .. import log, project_writer
from ..pipeline import ConversionContext, Step


class ProjectSkeletonStep(Step):
    name = "Create project"

    def run(self, context: ConversionContext) -> None:
        settings = context.settings
        project_writer.create_directories(settings)

        writers = (
            (project_writer.game_project_path(settings), project_writer.write_game_project),
            (project_writer.game_definition_path(settings), project_writer.write_game_definition),
            (project_writer.gitignore_path(settings), project_writer.write_gitignore),
        )
        for path, write in writers:
            if context.should_write(path):
                context.record_file(write(settings))
                log.info(f"Wrote {path}")
            else:
                log.info(f"Kept existing {path}")

        template_files = project_writer.apply_template(settings, should_write=context.should_write)
        for path in template_files:
            context.record_file(path)
        log.info(f"Applied DragonScript Basic template ({len(template_files)} files written)")
