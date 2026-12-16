"""Rebuild the directional skyline and architectural and foliage materials."""
import unreal as u
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data/CityTextures'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def load(name):
    obj=assets.load_asset('/Game/Art/'+name)
    assert obj,name
    return obj
def make(name,instanced=False):
    if assets.does_asset_exist('/Game/Art/'+name):
        mat=load(name)
        lib.delete_all_material_expressions(mat)
    else:
        mat=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    if instanced:mat.set_editor_property('used_with_instanced_static_meshes',True)
    return mat
maps={}
for name in ['Horizon','Branch']+[n+suffix for n in ('Stone','Brick','Walk','Tile','Bark','Ridge') for suffix in ('','N')]:
    path=root/('T_JDS'+name+'.png')
    task=u.AssetImportTask()
    for k,v in dict(filename=str(path),destination_path='/Game/Art',automated=True,save=True,replace_existing=True).items():
        task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex=load(path.stem)
    normal=name.endswith('N')
    comp=u.TextureCompressionSettings
    tex.set_editor_property('compression_settings',comp.TC_NORMALMAP if normal else comp.TC_DEFAULT)
    tex.set_editor_property('srgb',not normal)
    tex.set_editor_property('never_stream',name in ['Branch','Horizon'])
    if name=='Horizon':
        tex.set_editor_property('max_texture_size',8192)
        tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
    assert assets.save_loaded_asset(tex,False)
    maps[name]=tex
def node(kind,x,y,**opts):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in opts.items():n.set_editor_property(k,v)
    return n
def connect(a,b,pin):
    a,channel=a if isinstance(a,tuple) else (a,'')
    assert lib.connect_material_expressions(a,channel,b,pin),pin
def op(k,a,b,x,y):
    n=node(k,x,y)
    connect(a,n,'A')
    if isinstance(b,float):n.set_editor_property('const_b',b)
    else:connect(b,n,'B')
    return n
def mul(*args):return op('Multiply',*args)
def add(*args):return op('Add',*args)
def out(a,key):
    a,c=a if isinstance(a,tuple) else (a,'')
    assert lib.connect_material_property(a,c,getattr(u.MaterialProperty,'MP_'+key)),key
def val(num,x,y):return node('Constant',x,y,r=num)
def colour(r,g,b,x,y):return node('Constant3Vector',x,y,constant=u.LinearColor(r,g,b,1))
def finish():
    assert assets.save_loaded_asset(m,False)
    u.log('JD scenery saved '+m.get_name())
for name in ['Stone','Brick','Walk','Tile','Bark','Ridge']:
    m=make('M_JDC'+name,name=='Bark')
    base=node('TextureSample',-1310,-260,texture=maps[name])
    normal=node('TextureSample',-1330,140,texture=maps[name+'N'],sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    if name=='Bark':
        uv=node('TextureCoordinate',-1590,-150,u_tiling=1.,v_tiling=2.6)
        connect(uv,base,'UVs');connect(uv,normal,'UVs')
    if name=='Ridge':
        tint=node('VectorParameter',-1000,-510,parameter_name='Color',default_value=u.LinearColor(.8,.9,1,1))
        out(mul(base,tint,-675,-220),'BASE_COLOR')
    else:out(base,'BASE_COLOR')
    out(add(mul((base,'A'),.75,-897,-60),.18,-591,-60),'ROUGHNESS')
    out(normal,'NORMAL')
    finish()
for name in ['Glass','Store','Sign']:
    m=make('M_JDC'+name)
    base=node('TextureSample',-1350,-518,texture=load('T_JDC'+name))
    out(base,'BASE_COLOR')
    out(val({'Glass':.21,'Store':.245,'Sign':.56}[name],-420,250),'ROUGHNESS')
    out(val({'Glass':.46,'Store':.21,'Sign':.08}[name],-204,459),'METALLIC')
    inside=mul(base,{'Glass':.042,'Store':.165,'Sign':.38}[name],-840,-70)
    if name!='Sign':
        environment=node('TextureSample',-1360,250,texture=load('modern_evening_street'),
            sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        connect(node('ReflectionVectorWS',-1690,248),environment,'UVs')
        fresnel=node('Fresnel',-1140,88,exponent=3.8,base_reflect_fraction=.084)
        glass=mul(mul(environment,fresnel,-801,191),.14 if name=='Store' else .195,-585,100)
        inside=add(inside,glass,-340,-40)
    out(inside,'EMISSIVE_COLOR')
    finish()
m=make('M_JDSBranch',True)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
m.set_editor_property('opacity_mask_clip_value',.37)
tex=node('TextureSample',-1350,-250,texture=maps['Branch'])
out((tex,'A'),'OPACITY_MASK')
tint=node('VectorParameter',-1350,108,parameter_name='Tint',default_value=u.LinearColor(1,1,1,1))
fol=mul(tex,tint,-905,-150)
out(fol,'BASE_COLOR')
out(mul(fol,colour(.69,.78,.52,-943,221),-635,181),'SUBSURFACE_COLOR')
out(mul(fol,.09,-590,-84),'EMISSIVE_COLOR')
out(val(.733,-340,456),'ROUGHNESS')
out(val(.256,-396,346),'SPECULAR')
finish()
m=make('M_JDSHorizon')
m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
tex=node('TextureSample',-690,-250,texture=maps['Horizon'])
out((tex,'A'),'OPACITY_MASK')
out(mul(tex,1.65,-300,83),'EMISSIVE_COLOR')
finish()
u.log('JD SCENERY MATERIALS READY')
