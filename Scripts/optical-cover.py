"""UE import and material graph for transparent polycarbonate lamp covers."""
from pathlib import Path
import unreal as u
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
helper=base/'Scripts/night-reflection.py'
exec(compile(helper.read_text(),str(helper),'exec'))
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder='/Game/Art'
source=base/'Data/CarArt/T_JDOpticalCover.png'
task=u.AssetImportTask()
for k,v in dict(filename=str(source),destination_path=folder,automated=True,
                replace_existing=True,save=True).items():task.set_editor_property(k,v)
tools.import_asset_tasks([task])
tex=assets.load_asset(folder+'/'+source.stem)
assert isinstance(tex,u.Texture2D)
tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
tex.set_editor_property('srgb',False)
tex.set_editor_property('never_stream',True)
for axis in ('address_x','address_y'):tex.set_editor_property(axis,u.TextureAddress.TA_CLAMP)
assert assets.save_loaded_asset(tex,False)
name='M_JDOpticalCover'
if assets.does_asset_exist(folder+'/'+name):
    m=assets.load_asset(folder+'/'+name)
    lib.delete_all_material_expressions(m)
else:m=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided',False)

def node(kind,x,y,**kw):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in kw.items():n.set_editor_property(k,v)
    return n
def link(a,b,pin):assert lib.connect_material_expressions(a,'',b,pin),pin
def scalar(name,value,x,y):return node('ScalarParameter',x,y,parameter_name=name,default_value=value)
def custom(x,y,inputs,code,one=False):
    pins=[]
    for key in inputs:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',key)
        pins.append(pin)
    n=node('Custom',x,y,inputs=pins,code=code,output_type=(
        u.CustomMaterialOutputType.CMOT_FLOAT1 if one else u.CustomMaterialOutputType.CMOT_FLOAT3))
    for key,src in inputs.items():link(src,n,key)
    return n

mask=node('TextureSample',-2350,-400,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
detail=scalar('Detail',1.,-2360,-610)
edge=scalar('EdgeTint',1.,-1690,-630)
density=scalar('TintDensity',.105,-1120,-720)
reflectance=node('VectorParameter',-786,806,parameter_name='Reflectance',default_value=u.LinearColor(.735,.80,.865,1.))
v=node('CameraVectorWS',-2360,192)
r=node('ReflectionVectorWS',-2360,340)
f=node('Fresnel',-1660,-406,exponent=4.6,base_reflect_fraction=.048)
direction=custom(-1930,180,dict(V=v,R=r,Mask=mask,Amt=detail),"""
// Derive a stable, upright surface basis, independent of imported mesh tangents.
float3 N=normalize(V+R+float3(0.00001,0.0,0.0));
float3 T=normalize(cross(abs(N.z)<.97 ? float3(0,0,1) : float3(0,1,0),N));
float3 B=cross(N,T);
float2 slope=(Mask.rg-0.5)*(.145*Amt);
return reflect(-V,normalize(N+slope.x*T+slope.y*B));
""")
cube=node('TextureSampleParameterCube',-1580,176,parameter_name='StreetProbe',
          texture=assets.load_asset(folder+'/modern_evening_street'),
          sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
link(direction,cube,'UVs')
env=reflect_at_night(m,cube,direction,-1530,478)
alpha=custom(-490,-561,dict(D=density,F=f,Mask=mask,Edge=edge,Amt=detail),"""
float rim=saturate(Mask.b*Amt);
return saturate(lerp(D,.89,F)+rim*Edge*(.28-.18*F));
""",True)
lit=custom(-245,255,dict(Sky=env,Tint=reflectance,Mask=mask,Edge=edge,Amt=detail,F=f),"""
float scatter=saturate(Mask.b*Amt)*Edge;
return Tint*(Sky*(.48+.45*F+.12*scatter)+scatter*.18);
""")
assert lib.connect_material_property(alpha,'',u.MaterialProperty.MP_OPACITY)
assert lib.connect_material_property(lit,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
assert assets.save_loaded_asset(m,False)
u.log('JD OPTICAL COVER READY')
