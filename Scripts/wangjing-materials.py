"""Import the Wangjing wayfinding sheet and its slightly illuminated print."""
from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'CityTextures'
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
task=u.AssetImportTask()
for prop,value in dict(filename=str(root/'T_JDWangjing.png'),destination_path='/Game/Art',
                       replace_existing=True,automated=True,save=True).items():
    task.set_editor_property(prop,value)
tools.import_asset_tasks([task])
tex=assets.load_asset('/Game/Art/T_JDWangjing')
assert tex
if assets.does_asset_exist('/Game/Art/M_JDWangjing'):
    m=assets.load_asset('/Game/Art/M_JDWangjing')
    lib.delete_all_material_expressions(m)
else:
    m=tools.create_asset('M_JDWangjing','/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('two_sided',True)
sample=lib.create_material_expression(m,u.MaterialExpressionTextureSample,-818,-84)
sample.set_editor_property('texture',tex)
assert lib.connect_material_property(sample,'',u.MaterialProperty.MP_BASE_COLOR)
mul=lib.create_material_expression(m,u.MaterialExpressionMultiply,-344,-121)
mul.set_editor_property('const_b',.16)
assert lib.connect_material_expressions(sample,'',mul,'A')
assert lib.connect_material_property(mul,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert assets.save_loaded_asset(m,False)
u.log('JD WANGJING MATERIAL READY')
