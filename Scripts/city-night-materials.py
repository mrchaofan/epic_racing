"""Rebuild six day/night facade materials. Run after the original city imports."""
from pathlib import Path
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data/CityTextures'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def load(name):
    obj=assets.load_asset('/Game/Art/'+name)
    assert obj,name
    return obj

# Validate dependencies before touching an existing material.
facades={'Glass':(.042,.21,.46,2.38),'Store':(.165,.245,.21,1.45),'Sign':(.38,.56,.08,2.88)}
prints={'Wangjing':(.16,.5,0.,1.16),'798Print':(.157,.53,.025,.89),'CafePrint':(.324,.488,0.,.95)}
catalog={'C'+k:v for k,v in facades.items()}
catalog.update(prints)
for name in catalog:
    load('M_JD'+name);load('T_JD'+name)
cube=load('modern_evening_street')
atlases={}
for key in facades:
    file=root/('T_JDN'+key+'.png')
    assert file.is_file(),file
    task=u.AssetImportTask()
    for k,v in dict(filename=str(file),destination_path='/Game/Art',automated=True,save=True,
                    replace_existing=True).items():task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex=load(file.stem)
    tex.set_editor_property('srgb',True)
    tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
    tex.set_editor_property('never_stream',True)
    assert assets.save_loaded_asset(tex,False)
    atlases['C'+key]=tex

def node(kind,x,y,**options):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in options.items():n.set_editor_property(k,v)
    return n
def wire(a,b,pin):
    assert lib.connect_material_expressions(a,'',b,pin),pin
def op(kind,a,b,x,y):
    n=node(kind,x,y)
    wire(a,n,'A')
    if isinstance(b,float):n.set_editor_property('const_b',b)
    else:wire(b,n,'B')
    return n
def mul(*args):return op('Multiply',*args)
def add(*args):return op('Add',*args)
def blend(a,b,f,x,y):
    n=op('LinearInterpolate',a,b,x,y)
    wire(f,n,'Alpha')
    return n
def out(a,key):
    assert lib.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+key)),key

for name,(day,rough,metal,power) in catalog.items():
    m=load('M_JD'+name)
    lib.delete_all_material_expressions(m)
    m.set_editor_property('two_sided',True)
    base=node('TextureSample',-1730,-570,texture=load('T_JD'+name))
    out(base,'BASE_COLOR')
    out(node('Constant',-232,360,r=rough),'ROUGHNESS')
    out(node('Constant',-232,514,r=metal),'METALLIC')
    factor=node('ScalarParameter',-1248,233,parameter_name='CityNight',default_value=0.)
    daytime=mul(base,day,-1331,-464)
    illuminated=base
    if name in atlases:
        illuminated=node('TextureSample',-1730,-133,texture=atlases[name])
        if name=='CGlass':
            # One brightness per room bank or tower section, never per frame.
            illuminated=mul(illuminated,node('VertexColor',-1755,217),-1411,-135)
    nighttime=mul(illuminated,power,-1093,-139)
    emission=blend(daytime,nighttime,factor,-790,-315)
    if name in ('CGlass','CStore'):
        # Reproduce the original day shader exactly, then let the dark street
        # contribute a much fainter reflection over the lit interior at night.
        env=node('TextureSample',-1717,666,texture=cube,
                 sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        wire(node('ReflectionVectorWS',-1974,654),env,'UVs')
        fresnel=node('Fresnel',-1360,488,exponent=3.8,base_reflect_fraction=.084)
        normal=.14 if name=='CStore' else .195
        gain=blend(node('Constant',-1092,511,r=normal),
                   node('Constant',-1092,683,r=.026),factor,-837,433)
        reflection=mul(mul(env,fresnel,-1063,904),gain,-603,259)
        emission=add(emission,reflection,-373,-143)
    out(emission,'EMISSIVE_COLOR')
    assert assets.save_loaded_asset(m,False)
    u.log('JD night saved '+m.get_name())
u.log('JD CITY NIGHT MATERIALS READY')
