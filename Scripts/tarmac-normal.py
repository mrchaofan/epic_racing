"""Reimport the corrected shared base asphalt normal, leaving other maps intact."""
from pathlib import Path
import unreal as u

base = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source = base/"Data/RoadTextures/T_JDTarmacN.png"
key = "/Game/Art/T_JDTarmacN"
assert source.is_file(), str(source)
assert u.EditorAssetLibrary.does_asset_exist(key), key
task = u.AssetImportTask()
for name,value in dict(filename=str(source),destination_path="/Game/Art",
                       replace_existing=True,automated=True,save=True).items():
    task.set_editor_property(name,value)
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
tex = u.EditorAssetLibrary.load_asset(key)
assert isinstance(tex,u.Texture2D)
tex.set_editor_property("srgb",False)
tex.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_NORMALMAP)
tex.set_editor_property("never_stream",True)
assert u.EditorAssetLibrary.save_loaded_asset(tex,False)
u.log("JD TARMAC NORMAL READY "+key)
