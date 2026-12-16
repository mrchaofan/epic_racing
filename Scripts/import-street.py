"""Run the three independent street commandlets in one editor session."""
from pathlib import Path
import unreal
scripts=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))/'Scripts'
for script in ['798-materials.py','cafe-materials.py','scenery-materials.py']:
    path=scripts/script
    exec(compile(path.read_text(),str(path),'exec'),{'__file__':str(path),'__name__':'__main__'})
