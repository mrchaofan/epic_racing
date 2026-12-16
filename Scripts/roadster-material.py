"""Thin, two-sided windshield for open-top vehicles. No opaque backing plane."""
import unreal as u
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
key='/Game/Art/M_JDRoadsterGlass'
if assets.does_asset_exist(key):
    m=assets.load_asset(key)
    lib.delete_all_material_expressions(m)
else:
    m=tools.create_asset('M_JDRoadsterGlass','/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided',True)
def node(kind,x,y,**kwargs):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in kwargs.items():n.set_editor_property(k,v)
    return n
def link(a,b,s): assert lib.connect_material_expressions(a,'',b,s)
def out(a,p):assert lib.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+p))
def op(kind,x,y,a,b):
    n=node(kind,x,y);link(a,n,'A');link(b,n,'B');return n
def scalar(v,x,y):return node('Constant',x,y,r=v)
cube=assets.load_asset('/Game/Art/modern_evening_street')
sample=node('TextureSample',-1250,644,texture=cube,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
link(node('ReflectionVectorWS',-1550,650),sample,'UVs')
fresnel=node('Fresnel',-1320,126,exponent=3.7,base_reflect_fraction=.23)
opacity=op('Multiply',-850,126,fresnel,scalar(.88,-1110,244))
tint=node('Constant3Vector',-1190,960,constant=u.LinearColor(.15,.206,.228,1))
out(op('Multiply',-667,582,sample,tint),'EMISSIVE_COLOR')
out(opacity,'OPACITY')
assets.save_loaded_asset(m,False)
u.log('JD ROADSTER GLASS READY')

# Keep stop and reverse independently addressable on the same curved lens.
from pathlib import Path
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data/CarArt'
for tex in ('T_JDNALens','T_JDNAMask'):
    t=u.AssetImportTask()
    for k,v in dict(filename=str(base/(tex+'.png')),destination_path='/Game/Art',automated=True,save=True,replace_existing=True).items():t.set_editor_property(k,v)
    tools.import_asset_tasks([t])
key='/Game/Art/M_JDNAOptic'
if assets.does_asset_exist(key):
    m=assets.load_asset(key)
    lib.delete_all_material_expressions(m)
else:
    m=tools.create_asset('M_JDNAOptic','/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
lens=node('TextureSample',-970,-440,texture=assets.load_asset('/Game/Art/T_JDNALens'))
mask=node('TextureSample',-1480,24,texture=assets.load_asset('/Game/Art/T_JDNAMask'))
out(lens,'BASE_COLOR')
out(scalar(.245,-680,-240),'ROUGHNESS')
out(scalar(.19,-680,-115),'METALLIC')
out(scalar(1,-680,20),'CUSTOM_DATA0')
out(scalar(.094,-680,156),'CUSTOM_DATA1')
def bulb(channel,name,color,y):
    split=node('ComponentMask',-1190,y,r=channel==0,g=channel==1,b=False,a=False)
    link(mask,split,'')
    tint=node('Constant3Vector',-1180,y+130,constant=u.LinearColor(*color,1))
    lamp=op('Multiply',-949,y,split,tint)
    level=node('ScalarParameter',-948,y+130,parameter_name=name,default_value=0.)
    return op('Multiply',-645,y,lamp,level)
brake=bulb(0,'BrakeGlow',(1,.008,.004),340)
back=bulb(1,'ReverseGlow',(1.,.93,.81),620)
sample=node('TextureSample',-1210,980,texture=cube,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
link(node('ReflectionVectorWS',-1540,970),sample,'UVs')
fresnel=node('Fresnel',-1210,1280,exponent=3.4,base_reflect_fraction=.14)
env=op('Multiply',-613,973,op('Multiply',-931,960,fresnel,sample),scalar(.08,-860,1190))
power=node('ComponentMask',-928,845,r=False,g=False,b=True,a=False)
link(node('VertexColor',-1216,845),power,'')
lamps=op('Multiply',-442,795,op('Add',-483,476,brake,back),power)
out(op('Add',-219,467,lamps,env),'EMISSIVE_COLOR')
assets.save_loaded_asset(m,False)
u.log('JD ROADSTER OPTICS READY')

# Dynamic procedural meshes have no baked streaming UV density. Keep the
# small registration and optical maps resident so swaps never show a low mip.
for label in ['NALens','NAMask','Registration','Rival','Signature','Roundel']+['Plate%02d'%k for k in range(2,12)]:
    tex=assets.load_asset('/Game/Art/T_JD'+label)
    tex.set_editor_property('never_stream',True)
    tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_SHARPEN4)
    assert assets.save_loaded_asset(tex,False)
u.log('JD VEHICLE DETAIL TEXTURES READY')
