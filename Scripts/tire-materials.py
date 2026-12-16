"""Import one shared asphalt-dusted radial tire material for the whole fleet."""
from pathlib import Path
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'CarArt'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
textures=[]
for key in ('T_JDTireSurface','T_JDTireSurfaceN'):
    path=root/(key+'.png')
    assert path.is_file()
    task=u.AssetImportTask()
    for k,v in dict(filename=str(path),destination_path='/Game/Art',automated=True,
                    save=True,replace_existing=True).items():task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex=assets.load_asset('/Game/Art/'+key)
    normal=key.endswith('N')
    comp=u.TextureCompressionSettings
    tex.set_editor_property('compression_settings',comp.TC_NORMALMAP if normal else comp.TC_DEFAULT)
    tex.set_editor_property('srgb',not normal)
    tex.set_editor_property('max_texture_size',4096)
    tex.set_editor_property('never_stream',True)
    tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
    assert assets.save_loaded_asset(tex,False)
    textures.append(tex)
name='M_JDTire'
if assets.does_asset_exist('/Game/Art/'+name):
    m=assets.load_asset('/Game/Art/'+name)
    lib.delete_all_material_expressions(m)
else:
    m=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
def node(kind,x,y,**attrs):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in attrs.items():n.set_editor_property(k,v)
    return n
def wire(a,b,pin):
    assert lib.connect_material_expressions(a,'',b,pin)
def op(kind,a,b,x,y):
    n=node(kind,x,y)
    wire(a,n,'A')
    if isinstance(b,float):n.set_editor_property('const_b',b)
    else:wire(b,n,'B')
    return n
def out(a,key,s=''):
    assert lib.connect_material_property(a,s,getattr(u.MaterialProperty,'MP_'+key))

base=node('TextureSample',-680,-850,texture=textures[0])
normal=node('TextureSample',-680,477,texture=textures[1],sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
# Evaluate wheel-relative height every pixel. The contact and wheelhouse
# occlusion are independent of rolling angle and altitude on the mountain.
world=node('WorldPosition',-2370,-370)
centre=node('ObjectPositionWS',-2370,-120)
offset=op('Subtract',world,centre,-2080,-280)
z=node('ComponentMask',-1890,-260,r=False,g=False,b=True,a=False)
wire(offset,z,'')
radius=node('ScalarParameter',-1940,-35,parameter_name='RadiusCm',default_value=33.1)
height=op('Divide',z,radius,-1650,-210)
def darken(factor,bias,strength,y):
    value=op('Multiply',height,factor,-1410,y)
    mask=node('Saturate',-966,y)
    wire(op('Add',value,bias,-1190,y),mask,'')
    return op('Multiply',mask,strength,-761,y)
ground=darken(-4.55,-3.54,-.52,-330)
arch=darken(2.5,-1.49,-.33,15)
ambient=op('Add',op('Add',ground,arch,-551,-157),1.,-322,-103)
out(op('Multiply',base,ambient,-207,-460),'BASE_COLOR')
out(ambient,'AMBIENT_OCCLUSION')
out(base,'ROUGHNESS','A')
out(normal,'NORMAL')
out(node('Constant',-359,258,r=.327),'SPECULAR')
assert assets.save_loaded_asset(m,False)
u.log('JD saved M_JDTire street rubber')
