"""One translucent particle material including per-corner colour and depth fade."""
from pathlib import Path
import unreal as u

file=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data/RoadTextures/T_JDTyreClouds.png'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
task=u.AssetImportTask()
for k,v in dict(filename=str(file),destination_path='/Game/Art',automated=True,
                save=True,replace_existing=True).items():task.set_editor_property(k,v)
tools.import_asset_tasks([task])
tex=assets.load_asset('/Game/Art/'+file.stem)
assert tex
tex.set_editor_property('srgb',True)
tex.set_editor_property('never_stream',True)
assert assets.save_loaded_asset(tex,False)
name='M_JDTyreClouds'
if assets.does_asset_exist('/Game/Art/'+name):
    m=assets.load_asset('/Game/Art/'+name)
    lib.delete_all_material_expressions(m)
else:
    m=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided',True)
def node(kind,x,y,**attrs):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for key,value in attrs.items():n.set_editor_property(key,value)
    return n
vertex=node('VertexColor',-955,80)
bank=node('TextureSample',-955,-341,texture=tex)
rgba=[]
for i,ch in enumerate(['','A']):
    mul=node('Multiply',-555,-330+317*i)
    assert lib.connect_material_expressions(vertex,ch,mul,'A')
    assert lib.connect_material_expressions(bank,ch,mul,'B')
    rgba.append(mul)
fade=node('DepthFade',-279,18,fade_distance_default=26.0)
assert lib.connect_material_expressions(rgba[1],'',fade,'Opacity')
assert lib.connect_material_property(fade,'',u.MaterialProperty.MP_OPACITY)
assert lib.connect_material_property(rgba[0],'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert assets.save_loaded_asset(m,False)
u.log('JD tyre clouds ready')
