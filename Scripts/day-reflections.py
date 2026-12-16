"""Rebuild vehicle coatings and lenses in dependency order."""
from pathlib import Path
import unreal
base=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))/'Scripts'
for key in ('carart-materials','e46-materials','carbody-materials'):
    path=base/(key+'.py')
    exec(compile(path.read_text(),str(path),'exec'),{'__name__':'__main__','__file__':str(path)})
unreal.log('JD REFLECTIONS DONE')
