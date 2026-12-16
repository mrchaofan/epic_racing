"""Unreal editor import for the 798 cafe. Run cafe-textures.py first."""
import unreal as u
from pathlib import Path

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'Cafe'
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
art='/Game/Art'
textures={}
for key in ('Brick','BrickN','Print'):
    name='T_JDCafe'+key
    task=u.AssetImportTask()
    for prop,value in dict(filename=str(root/(name+'.png')),destination_path=art,automated=True,
                           save=True,replace_existing=True).items():
        task.set_editor_property(prop,value)
    tools.import_asset_tasks([task])
    tex=assets.load_asset(art+'/'+name)
    assert tex,name
    tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if key=='BrickN' else u.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property('srgb',key!='BrickN')
    assert assets.save_loaded_asset(tex,False)
    textures[key]=tex

def make(key):
    name='M_JDCafe'+key
    if assets.does_asset_exist(art+'/'+name):
        material=assets.load_asset(art+'/'+name)
        lib.delete_all_material_expressions(material)
    else:
        material=tools.create_asset(name,art,u.Material,u.MaterialFactoryNew())
    return material

def node(kind,x,y,**props):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for prop,value in props.items():
        n.set_editor_property(prop,value)
    return n

def wire(a,b,pin):
    assert lib.connect_material_expressions(a,'',b,pin),pin

def out(node,pin):
    assert lib.connect_material_property(node,'',getattr(u.MaterialProperty,'MP_'+pin)),pin

def mul(a,b,x,y):
    n=node('Multiply',x,y)
    wire(a,n,'A')
    if isinstance(b,float): n.set_editor_property('const_b',b)
    else: wire(b,n,'B')
    return n

for key in ('Brick','Print'):
    m=make(key)
    m.set_editor_property('two_sided',True)
    colour=node('TextureSample',-970,-90,texture=textures[key])
    out(colour,'BASE_COLOR')
    if key=='Brick':
        detail=node('TextureSample',-782,256,texture=textures['BrickN'],
                    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        out(detail,'NORMAL')
    else:
        out(mul(colour,.324,-380,-190),'EMISSIVE_COLOR')
    out(node('Constant',-389,148,r=.782 if key=='Brick' else .488),'ROUGHNESS')
    assert assets.save_loaded_asset(m,False)

# Shallow reflection on a genuinely transparent outer skin. The emissive
# term is intentionally low so that the bar and bakery case stay visible.
m=make('Glass')
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided',True)
f=node('Fresnel',-1340,-440,exponent=4.2,base_reflect_fraction=.052)
opacity=node('LinearInterpolate',-711,-396)
wire(node('Constant',-991,-603,r=.176),opacity,'A')
wire(node('Constant',-991,-461,r=.69),opacity,'B')
wire(f,opacity,'Alpha')
out(opacity,'OPACITY')
cube=assets.load_asset(art+'/modern_evening_street')
assert cube
reflection=node('TextureSampleParameterCube',-1050,149,parameter_name='Neighbourhood',
                texture=cube,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
wire(node('ReflectionVectorWS',-1340,164),reflection,'UVs')
tint=node('Constant3Vector',-729,398,constant=u.LinearColor(.245,.336,.39,1.))
out(mul(reflection,tint,-320,283),'EMISSIVE_COLOR')
assert assets.save_loaded_asset(m,False)
u.log('JD CAFE MATERIALS READY')
