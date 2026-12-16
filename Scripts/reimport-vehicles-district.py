"""Refresh the patrol livery and 798 surface atlases in one UE session."""
from pathlib import Path
import unreal
scripts=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))/'Scripts'
for script in ['798-materials.py','patrol-materials.py']:
    path=scripts/script
    exec(compile(path.read_text(),str(path),'exec'),{'__file__':str(path),'__name__':'__main__'})
