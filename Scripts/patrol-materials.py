"""Import the independent patrol livery and optics for M_JDHero instances."""
from pathlib import Path
import unreal as u

base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'Patrol'
tools=u.AssetToolsHelpers.get_asset_tools()
for name in ('Body','Plate1','Plate2','LED','Lamp'):
    path=base/('T_JDPatrol'+name+'.png')
    assert path.is_file()
    task=u.AssetImportTask()
    options=dict(filename=str(path),destination_path='/Game/Art',automated=True,save=True,replace_existing=True)
    for key,value in options.items():
        task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    tex=u.EditorAssetLibrary.load_asset('/Game/Art/'+path.stem)
    assert isinstance(tex,u.Texture2D)
    tex.set_editor_property('srgb',True)
    tex.set_editor_property('never_stream',True)
    assert u.EditorAssetLibrary.save_loaded_asset(tex,False)
    u.log('JD patrol imported '+path.stem)
