"""Author the coated hero material and import source surface tiles with UE Python."""
from pathlib import Path
import unreal as u
_helper=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts/night-reflection.py'
exec(compile(_helper.read_text(),str(_helper),'exec'))
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'CarArt'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
for path in sorted(base.glob('T_JD*.png')):
    key='/Game/Art/'+path.stem
    if not assets.does_asset_exist(key):
        t=u.AssetImportTask()
        for k,v in dict(filename=str(path),destination_path='/Game/Art',automated=True,save=True,replace_existing=True).items():t.set_editor_property(k,v)
        tools.import_asset_tasks([t])
cube=assets.load_asset('/Game/Art/modern_evening_street')
plain=assets.load_asset('/Game/Art/T_JDPlain')
assert cube and plain
key='/Game/Art/M_JDHero'
if assets.does_asset_exist(key):
    m=assets.load_asset(key)
    lib.delete_all_material_expressions(m)
else:m=tools.create_asset('M_JDHero','/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
def node(kind,x,y,**kwargs):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in kwargs.items():n.set_editor_property(k,v)
    return n
def link(a,b,s): assert lib.connect_material_expressions(a,'',b,s)
def out(a,p):assert lib.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+p))
def op(kind,x,y,a,b):
    n=node(kind,x,y);link(a,n,'A');link(b,n,'B');return n
def param(name,x,y,v):return node('ScalarParameter',x,y,parameter_name=name,default_value=v)
color=node('VectorParameter',-1610,-490,parameter_name='Color',default_value=u.LinearColor(.15,.18,.22,1))
tile=node('TextureSampleParameter2D',-1610,-296,texture=plain,parameter_name='Surface')
albedo=op('Multiply',-1240,-380,color,tile)
out(albedo,'BASE_COLOR')
rough=param('Roughness',-960,-80,.24)
out(rough,'ROUGHNESS')
out(param('Metallic',-960,55,.37),'METALLIC')
out(param('Coat',-960,180,1.),'CUSTOM_DATA0')
out(param('CoatRoughness',-960,290,.087),'CUSTOM_DATA1')
sample=node('TextureSample',-1620,644,texture=cube,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
reflection=node('ReflectionVectorWS',-1910,650)
link(reflection,sample,'UVs')
sample=reflect_at_night(m,sample,reflection,-1574,1135)
fresnel=node('Fresnel',-1600,462,exponent=3.25,base_reflect_fraction=.155)
bias=param('SkyReflection',-1160,808,.12)
rim=op('Multiply',-1140,546,fresnel,sample)
env=op('Multiply',-871,570,rim,bias)
emission=param('Emission',-985,-212,0.)
bulb=op('Multiply',-637,-263,albedo,emission)
out(op('Add',-305,37,bulb,env),'EMISSIVE_COLOR')
assets.save_loaded_asset(m,False)
u.log('JDCAR COATING READY')
