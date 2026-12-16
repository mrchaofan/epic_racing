"""Author E46 clear coat and thin exterior glazing. Invoke via carart-materials.sh."""
from pathlib import Path
import unreal as u
_helper=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts/night-reflection.py'
exec(compile(_helper.read_text(),str(_helper),'exec'))

directory='/Game/Art'
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data/CarArt'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def load(name):
    obj=assets.load_asset(directory+'/'+name)
    assert obj, name
    return obj
def make(name,model):
    if assets.does_asset_exist(directory+'/'+name):
        mat=load(name)
        lib.delete_all_material_expressions(mat)
    else:
        mat=tools.create_asset(name,directory,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('shading_model',model)
    return mat

maps={}
for path in sorted(base.glob('T_JDE46*.png')):
    task=u.AssetImportTask()
    for key,value in dict(filename=str(path),destination_path=directory,automated=True,save=True,replace_existing=True).items():
        task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    label=path.stem[len('T_JDE46'):]
    tex=load(path.stem)
    maps[label]=tex
    comp=u.TextureCompressionSettings
    tex.set_editor_property('compression_settings',comp.TC_NORMALMAP if label.endswith('N') else comp.TC_MASKS)
    tex.set_editor_property('srgb',False)
    tex.set_editor_property('never_stream',True)
    assert assets.save_loaded_asset(tex,False)
assert set(maps)=={k+s for k in ['Stop','Clear','Prism','Paint','Rubber','Disc'] for s in ['', 'N']}
cube=load('modern_evening_street')
def node(kind,x,y,**kw):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in kw.items(): n.set_editor_property(k,v)
    return n
def link(src,dst,pin):
    src,channel=src if isinstance(src,tuple) else (src,'')
    assert lib.connect_material_expressions(src,channel,dst,pin),(src,channel,dst,pin)
def op(kind,a,b,x,y):
    n=node(kind,x,y)
    link(a,n,'A')
    if isinstance(b,float): n.set_editor_property('const_b',b)
    else: link(b,n,'B')
    return n
def mul(a,b,x,y):return op('Multiply',a,b,x,y)
def add(a,b,x,y):return op('Add',a,b,x,y)
def out(src,p):
    src,channel=src if isinstance(src,tuple) else (src,'')
    assert lib.connect_material_property(src,channel,getattr(u.MaterialProperty,'MP_'+p)),p
def scalar(name,value,x,y):return node('ScalarParameter',x,y,parameter_name=name,default_value=value)
def vector(name,value,x,y):return node('VectorParameter',x,y,parameter_name=name,default_value=u.LinearColor(*value,1))
def env(x,y):
    n=node('TextureSampleParameterCube',x,y,parameter_name='StreetProbe',texture=cube,
           sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    incident=node('ReflectionVectorWS',x-280,y)
    link(incident,n,'UVs')
    return reflect_at_night(m,n,incident,x+50,y+458)

m=make('M_JDE46Finish',u.MaterialShadingModel.MSM_CLEAR_COAT)
mask=node('TextureSampleParameter2D',-1970,-500,parameter_name='Surface',texture=maps['Paint'],
          sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
bump=node('TextureSampleParameter2D',-1910,240,parameter_name='MicroNormal',texture=maps['PaintN'],
          sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
attr=node('VertexColor',-1490,-750)
ao=(attr,'R')
colour=vector('Color',(.52,.59,.64),-1950,-760)
albedo=mul(colour,(mask,'R'),-1470,-510)
out(mul(albedo,ao,-950,-550),'BASE_COLOR')
out(ao,'AMBIENT_OCCLUSION')
out(scalar('Metallic',.7,-685,-419),'METALLIC')
roughness=scalar('Roughness',.255,-1520,-127)
micro=mul(add((mask,'G'),-.5,-1480,-269),.186,-1250,-263)
out(add(roughness,micro,-850,-224),'ROUGHNESS')
out(scalar('Coat',1.,-732,-43),'CUSTOM_DATA0')
out(scalar('CoatRoughness',.094,-749,108),'CUSTOM_DATA1')
flat=node('Constant3Vector',-1560,248,constant=u.LinearColor(0.,0.,1.,1.))
relief=node('LinearInterpolate',-918,342)
link(flat,relief,'A')
link(bump,relief,'B')
link(scalar('Relief',.106,-1410,478),relief,'Alpha')
out(relief,'NORMAL')
fresnel=node('Fresnel',-1890,742,exponent=4.4,base_reflect_fraction=.115)
reflection=mul(env(-1900,971),fresnel,-1500,762)
reflection=mul(reflection,scalar('SkyReflection',.172,-1360,969),-1040,766)
reflection=mul(reflection,ao,-727,704)
bulb=mul(mul(colour,(mask,'B'),-1234,0),scalar('Emission',0.,-1234,124),-1036,0)
# The left and right assemblies share one MID. Vertex B carries intact
# filament output so damage on one side never erases the glass reflection.
bulb=mul(bulb,(attr,'B'),-788,3)
out(add(reflection,bulb,-404,422),'EMISSIVE_COLOR')
assert assets.save_loaded_asset(m,False)

# The source panels have a single outward-facing skin. Preserve unobstructed
# sight through the opposite side of the cabin, without stacking backfaces.
m=make('M_JDE46Glass',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided',False)
fresnel=node('Fresnel',-1650,-98,exponent=3.8,base_reflect_fraction=.05)
alpha=node('LinearInterpolate',-843,-140)
link(scalar('TintDensity',.51,-1290,-370),alpha,'A')
link(node('Constant',-1272,-230,r=.935),alpha,'B')
link(fresnel,alpha,'Alpha')
out(alpha,'OPACITY')
reflection=mul(env(-1610,284),vector('Reflectance',(.26,.325,.35),-1530,601),-1070,383)
gain=add(mul(fresnel,.69,-1231,0),.46,-918,0)
out(mul(reflection,gain,-404,254),'EMISSIVE_COLOR')
assert assets.save_loaded_asset(m,False)
u.log('JD E46 MATERIALS READY')
