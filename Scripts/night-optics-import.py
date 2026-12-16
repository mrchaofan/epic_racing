"""Rebuild final illumination materials after the daytime and nighttime environments."""
from pathlib import Path
import unreal
base=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))/'Scripts'
for key in ('plate-materials','tarmac-normal','optical-cover','headlamp-materials','tail-materials'):
    path=base/(key+'.py')
    exec(compile(path.read_text(),str(path),'exec'),{'__name__':'__main__','__file__':str(path)})
unreal.log('JD NIGHT OPTICS DONE')
