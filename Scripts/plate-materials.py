"""Force reimport of the existing civilian and patrol registration assets."""
from pathlib import Path
import unreal as u

base = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/"Data"
tools = u.AssetToolsHelpers.get_asset_tools()
labels = ["Registration", "Rival"] + [f"Plate{i:02d}" for i in range(2, 12)]
sources = [base/"CarArt"/f"T_JD{label}.png" for label in labels]
sources += [base/"Patrol"/f"T_JDPatrolPlate{unit}.png" for unit in range(1, 3)]
for source in sources:
    assert source.is_file(), str(source)
    task = u.AssetImportTask()
    for prop,value in dict(filename=str(source),destination_path="/Game/Art",
                           replace_existing=True,automated=True,save=True).items():
        task.set_editor_property(prop,value)
    tools.import_asset_tasks([task])
    tex = u.EditorAssetLibrary.load_asset("/Game/Art/"+source.stem)
    assert isinstance(tex,u.Texture2D), source.stem
    tex.set_editor_property("srgb",True)
    tex.set_editor_property("never_stream",True)
    tex.set_editor_property("mip_gen_settings",u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    assert u.EditorAssetLibrary.save_loaded_asset(tex,False), source.stem
    u.log("JD white registration imported "+source.stem)
u.log("JD WHITE PLATES READY (14)")
