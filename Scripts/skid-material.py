"""Unlit translucent carbon transfer. Contact strength comes from vertex alpha."""
import unreal as u
from pathlib import Path
path=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data/RoadTextures/T_JDSkid.png'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
task=u.AssetImportTask()
for key,val in dict(filename=str(path),destination_path='/Game/Art',automated=True,save=True,replace_existing=True).items():
    task.set_editor_property(key,val)
tools.import_asset_tasks([task])
tex=assets.load_asset('/Game/Art/T_JDSkid')
tex.set_editor_property('address_x',u.TextureAddress.TA_CLAMP)
tex.set_editor_property('never_stream',True)
assert assets.save_loaded_asset(tex,False)
if assets.does_asset_exist('/Game/Art/M_JDSkid'):
    m=assets.load_asset('/Game/Art/M_JDSkid')
    lib.delete_all_material_expressions(m)
else:m=tools.create_asset('M_JDSkid','/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided',True)
sample=lib.create_material_expression(m,u.MaterialExpressionTextureSample,-700,-330)
sample.set_editor_property('texture',tex)
vertex=lib.create_material_expression(m,u.MaterialExpressionVertexColor,-700,92)
opacity=lib.create_material_expression(m,u.MaterialExpressionMultiply,-304,-95)
assert lib.connect_material_expressions(sample,'A',opacity,'A')
assert lib.connect_material_expressions(vertex,'A',opacity,'B')
assert lib.connect_material_property(opacity,'',u.MaterialProperty.MP_OPACITY)
assert lib.connect_material_property(sample,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert assets.save_loaded_asset(m,False)
u.log('JD SKID MATERIAL READY')
