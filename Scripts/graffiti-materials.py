"""Import an original alpha atlas. UV1 continues the existing wall's cast-concrete pattern."""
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

for name in ('T_JDWallArt','T_JDWallSlab','T_JDWallSlabN'):
    task=u.AssetImportTask()
    for key,value in dict(filename=str(root/(name+'.png')),destination_path='/Game/Art',
                          automated=True,save=True,replace_existing=True).items():
        task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    tex=load(name)
    normal=name.endswith('N')
    comp=u.TextureCompressionSettings
    tex.set_editor_property('compression_settings',comp.TC_NORMALMAP if normal else comp.TC_DEFAULT)
    tex.set_editor_property('srgb',not normal)
    tex.set_editor_property('max_texture_size',4096)
    if name=='T_JDWallArt':
        tex.set_editor_property('address_x',u.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
    assert assets.save_loaded_asset(tex,False)
paint=load('T_JDWallArt')
name='M_JDWallArt'
if assets.does_asset_exist('/Game/Art/'+name):
    m=load(name)
    lib.delete_all_material_expressions(m)
else:
    m=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('two_sided',True)
def node(kind,x,y,**opts):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in opts.items():
        n.set_editor_property(k,v)
    return n
def wire(a,b,pin):
    a,c=a if isinstance(a,tuple) else (a,'')
    assert lib.connect_material_expressions(a,c,b,pin)
def op(kind,a,b,x,y):
    n=node(kind,x,y)
    wire(a,n,'A')
    if isinstance(b,float):
        n.set_editor_property('const_b',b)
    else:
        wire(b,n,'B')
    return n
def mul(*a):return op('Multiply',*a)
def add(*a):return op('Add',*a)
def out(n,key):assert lib.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+key))

uv=node('TextureCoordinate',-1760,-270,coordinate_index=1)
base=node('TextureSample',-1510,-416,texture=load('T_JDWallSlab'))
norm=node('TextureSample',-1470,330,texture=load('T_JDWallSlabN'),
          sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
wire(uv,base,'UVs')
wire(uv,norm,'UVs')
art=node('TextureSample',-1460,-798,texture=paint)
# The dark recesses let more of the underlying cement show through.
alpha=mul((art,'A'),add(mul((base,'R'),.68,-1150,-379),.79,-939,-305),-711,-355)
coverage=node('Saturate',-503,-338)
wire(alpha,coverage,'')
tinted=mul(art,add(mul(base,1.26,-1070,-610),.657,-853,-635),-612,-720)
colour=node('LinearInterpolate',-234,-501)
wire(base,colour,'A')
wire(tinted,colour,'B')
wire(coverage,colour,'Alpha')
out(colour,'BASE_COLOR')
rough=add(mul((base,'A'),.75,-1075,39),.18,-825,79)
out(add(rough,mul(coverage,-.115,-458,-139),-230,43),'ROUGHNESS')
out(norm,'NORMAL')
assert assets.save_loaded_asset(m,False)
u.log('JD saved M_JDWallArt with continuous substrate UVs')
