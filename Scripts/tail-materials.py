"""Import independent rear optics. Rebuild tail-textures.py outside the editor."""
from pathlib import Path
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
helper=root/'Scripts/night-reflection.py'
exec(compile(helper.read_text(),str(helper),'exec'))
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
maps={}
for key in ('Stop','StopN','Clear','ClearN','Fleet','FleetN','Ring','RingN','Skin'):
    name='T_JDTail'+key
    task=u.AssetImportTask()
    file=root/'Data/CarArt'/(name+'.png')
    for k,v in dict(filename=str(file),destination_path='/Game/Art',automated=True,
                    save=True,replace_existing=True).items():task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex=assets.load_asset('/Game/Art/'+name)
    assert tex,key
    comp=u.TextureCompressionSettings
    tex.set_editor_property('compression_settings',comp.TC_NORMALMAP if key.endswith('N') else comp.TC_MASKS)
    tex.set_editor_property('srgb',False)
    tex.set_editor_property('never_stream',True)
    if key.startswith(('Stop','Clear','Ring')):
        for prop in ('address_x','address_y'):
            tex.set_editor_property(prop,u.TextureAddress.TA_CLAMP)
    assert assets.save_loaded_asset(tex,False)
    maps[key]=tex

def material(key,model):
    name='M_JDTail'+key
    if assets.does_asset_exist('/Game/Art/'+name):
        obj=assets.load_asset('/Game/Art/'+name)
        lib.delete_all_material_expressions(obj)
    else:
        obj=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
    obj.set_editor_property('shading_model',model)
    return obj
def node(kind,x,y,**params):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in params.items():n.set_editor_property(k,v)
    return n
def link(a,b,pin):
    a,ch=a if isinstance(a,tuple) else (a,'')
    assert lib.connect_material_expressions(a,ch,b,pin),pin
def op(kind,a,b,x,y):
    n=node(kind,x,y)
    link(a,n,'A')
    if isinstance(b,float):n.set_editor_property('const_b',b)
    else:link(b,n,'B')
    return n
def mul(*args):return op('Multiply',*args)
def add(*args):return op('Add',*args)
def blend(a,b,t,x,y):
    n=op('LinearInterpolate',a,b,x,y)
    link(t,n,'Alpha')
    return n
def out(a,key):
    assert lib.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+key)),key
def scalar(key,v,x,y):return node('ScalarParameter',x,y,parameter_name=key,default_value=v)
def tint(key,c,x,y):return node('VectorParameter',x,y,parameter_name=key,default_value=u.LinearColor(*c,1))
sampler=u.MaterialSamplerType
m=material('Core',u.MaterialShadingModel.MSM_CLEAR_COAT)
surface=node('TextureSampleParameter2D',-2115,-407,parameter_name='Surface',texture=maps['Stop'],sampler_type=sampler.SAMPLERTYPE_MASKS)
normal=node('TextureSampleParameter2D',-1910,736,parameter_name='MicroNormal',texture=maps['StopN'],sampler_type=sampler.SAMPLERTYPE_NORMAL)
out(mul(tint('Reflector',(.502,.0074,.008),-1750,-675),(surface,'R'),-1041,-601),'BASE_COLOR')
out(scalar('Metallic',.17,-521,194),'METALLIC')
out(add(mul((surface,'B'),.22,-1162,202),.131,-849,174),'ROUGHNESS')
out(node('Constant',-420,331,r=.48),'CUSTOM_DATA0')
out(node('Constant',-421,460,r=.113),'CUSTOM_DATA1')
flat=node('Constant3Vector',-1521,599,constant=u.LinearColor(0.,0.,1.,1.))
out(blend(flat,normal,scalar('Relief',.26,-1555,859),-919,670),'NORMAL')
# Running intensity peaks below 1.8. Braking and reverse exceed 3.6.
power=scalar('Emission',0.,-2212,135)
brake=node('Saturate',-1546,33)
link(mul(add(power,-1.93,-2000,64),.672,-1770,73),brake,'')
field=blend((surface,'G'),(surface,'A'),brake,-1234,-258)
level=mul(mul(power,scalar('Flux',.89,-1663,321),-1328,9),field,-975,-147)
# Individual lamp output survives batching and changes only on impact.
level=mul(level,(node('VertexColor',-977,62),'B'),-726,-58)
out(mul(tint('Emitter',(1.,.013,.005),-948,-372),level,-584,-135),'EMISSIVE_COLOR')
assert assets.save_loaded_asset(m,False)

m=material('Glass',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided',False)
f=node('Fresnel',-1683,-348,exponent=4.15,base_reflect_fraction=.041)
skin=node('TextureSample',-1716,-107,texture=maps['Skin'],sampler_type=sampler.SAMPLERTYPE_MASKS)
min_density=add(mul((skin,'R'),.105,-1297,-263),.046,-1072,-334)
out(blend(min_density,node('Constant',-895,-546,r=.57),f,-498,-352),'OPACITY')
view=node('ReflectionVectorWS',-2409,209)
probe=node('TextureSampleParameterCube',-2146,211,parameter_name='StreetProbe',
    texture=assets.load_asset('/Game/Art/modern_evening_street'),sampler_type=sampler.SAMPLERTYPE_LINEAR_COLOR)
link(view,probe,'UVs')
reflected=reflect_at_night(m,probe,view,-1762,468)
tinting=node('VertexColor',-1414,130)
coating=add(mul(tinting,.58,-1150,61),.28,-899,16)
grain=add(mul((skin,'G'),.25,-1122,302),.395,-893,312)
out(mul(mul(reflected,coating,-640,177),grain,-352,174),'EMISSIVE_COLOR')
assert assets.save_loaded_asset(m,False)
u.log('JD TAIL OPTICS READY')
