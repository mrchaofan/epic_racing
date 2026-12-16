"""Rebuild the environment probe and local occlusion layer from authoring data."""
from pathlib import Path
import unreal as u
dir=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'Lighting'
tools=u.AssetToolsHelpers.get_asset_tools()
library=u.EditorAssetLibrary
def source(name):
    key='/Game/Art/'+Path(name).stem
    if not library.does_asset_exist(key):
        task=u.AssetImportTask()
        for k,v in dict(filename=str(dir/name),destination_path='/Game/Art',automated=True,save=True).items():
            task.set_editor_property(k,v)
        tools.import_asset_tasks([task])
    asset=library.load_asset(key)
    u.log('JD lighting asset '+str(asset))
    return asset
cube=source('modern_evening_street.hdr')
assert isinstance(cube,u.TextureCube)
tex=source('T_JDContact.png')
lib=u.MaterialEditingLibrary
if library.does_asset_exist('/Game/Art/M_JDContact'):
    mat=library.load_asset('/Game/Art/M_JDContact')
    lib.delete_all_material_expressions(mat)
else:
    mat=tools.create_asset('M_JDContact','/Game/Art',u.Material,u.MaterialFactoryNew())
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
sample=lib.create_material_expression(mat,u.MaterialExpressionTextureSample,-400,0)
sample.set_editor_property('texture',tex)
assert lib.connect_material_property(sample,'A',u.MaterialProperty.MP_OPACITY)
library.save_loaded_asset(mat,False)
u.log('JD lighting ready')
sky=source('evening_road_01_puresky.hdr')
if library.does_asset_exist('/Game/Art/M_JDSky'):
    m=library.load_asset('/Game/Art/M_JDSky')
    lib.delete_all_material_expressions(m)
else:
    m=tools.create_asset('M_JDSky','/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided',True)
m.set_editor_property('is_sky',True)
def node(kind,x,y,**kwargs):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in kwargs.items():n.set_editor_property(k,v)
    return n
def link(a,b,s):assert lib.connect_material_expressions(a,'',b,s)
v=node('CameraVectorWS',-1220,-100)
axis=node('Constant3Vector',-1220,100,constant=u.LinearColor(-1,-1,-1.35,0))
flip=node('Multiply',-850,0)
link(v,flip,'A');link(axis,flip,'B')
sample=node('TextureSample',-620,0,texture=sky,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
link(flip,sample,'UVs')
glow=node('Multiply',-240,0,const_b=1.05)
link(sample,glow,'A')
assert lib.connect_material_property(glow,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
library.save_loaded_asset(m,False)
u.log('JD sky ready')
