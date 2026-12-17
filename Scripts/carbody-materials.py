"""Rebuild panel materials. Set PANEL_DUST_ONLY to leave other textures in place."""
from pathlib import Path
import unreal as u
_helper=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts/night-reflection.py'
exec(compile(_helper.read_text(),str(_helper),'exec'))

folder = '/Game/Art'
source = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Data' / 'CarArt'
lib = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
sampler = u.MaterialSamplerType

def load(name):
    asset = assets.load_asset(folder+'/'+name)
    assert asset, name
    return asset

def import_linear(name):
    task = u.AssetImportTask()
    for k,v in dict(filename=str(source/(name+'.png')),destination_path=folder,
                    automated=True,replace_existing=True,save=True).items():
        task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex = load(name)
    compression = u.TextureCompressionSettings
    tex.set_editor_property('compression_settings',compression.TC_NORMALMAP if name.endswith('N') else compression.TC_MASKS)
    tex.set_editor_property('srgb',False)
    tex.set_editor_property('never_stream',True)
    assert assets.save_loaded_asset(tex,False)
    return tex

dust = import_linear('T_JDPanelDust')
if globals().get('PANEL_DUST_ONLY', False):
    scuffs = load('T_JDPanelScuff')
else:
    scuffs = import_linear('T_JDPanelScuff')
    for finish in ('Bowl','Lens','Signal'):
        for suffix in ('','N'):
            import_linear('T_JDOptic'+finish+suffix)

def node(kind,x,y,**params):
    n = lib.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    for key,val in params.items():
        n.set_editor_property(key,val)
    return n

def link(src,dest,pin):
    src,channel = src if isinstance(src,tuple) else (src,'')
    assert lib.connect_material_expressions(src,channel,dest,pin),(src,channel,dest,pin)

def out(src,key):
    src,channel = src if isinstance(src,tuple) else (src,'')
    assert lib.connect_material_property(src,channel,getattr(u.MaterialProperty,'MP_'+key)),key

def op(kind,a,b,x,y):
    n = node(kind,x,y)
    link(a,n,'A')
    if isinstance(b,float): n.set_editor_property('const_b',b)
    else: link(b,n,'B')
    return n

def mul(a,b,x,y):return op('Multiply',a,b,x,y)
def add(a,b,x,y):return op('Add',a,b,x,y)
def lerp(a,b,t,x,y):
    n = node('LinearInterpolate',x,y)
    link(a,n,'A')
    link(b,n,'B')
    link(t,n,'Alpha')
    return n

def param(key,value,x,y):
    return node('ScalarParameter',x,y,parameter_name=key,default_value=value)

def colour(key,rgb,x,y):
    return node('VectorParameter',x,y,parameter_name=key,default_value=u.LinearColor(*rgb,1.))

for e46 in (False,True):
    name = 'M_JDE46Panel' if e46 else 'M_JDFleetPanel'
    if assets.does_asset_exist(folder+'/'+name):
        mat = load(name)
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
    # Untinted vertices are white. R is the optional baked self-occlusion,
    # G is visibility through the loose particulate layer and B is remaining
    # clear coat. A white vertex preserves the original finish exactly.
    attr = node('VertexColor',-2520,-950)
    ao = (attr,'R')
    local_uv = node('TextureCoordinate',-2330,-630,coordinate_index=2)
    film = node('TextureSample',-2100,-620,texture=dust,sampler_type=sampler.SAMPLERTYPE_MASKS)
    link(local_uv,film,'UVs')
    profile = node('OneMinus',-2240,-905)
    link((attr,'G'),profile,'')
    accumulation = mul(profile,(film,'G'),-1750,-744)
    coverage = mul(accumulation,param('RoadFilm',.57,-1550,-1000),-1320,-774)
    clean = node('OneMinus',-1090,-781)
    link(coverage,clean,'')
    pigment = colour('Color',(.525,.575,.645),-2470,-234)
    surface = node('TextureSampleParameter2D',-2440,10,parameter_name='Surface',
                   texture=load('T_JDE46Paint' if e46 else 'T_JDPlain'),
                   sampler_type=sampler.SAMPLERTYPE_MASKS if e46 else sampler.SAMPLERTYPE_COLOR)
    albedo = mul(pigment,(surface,'R') if e46 else surface,-1960,-223)
    rough = param('Roughness',.26,-1850,126)
    if e46:
        micro = mul(add((surface,'G'),-.5,-2040,270),.186,-1800,275)
        rough = add(rough,micro,-1550,182)
        bump = node('TextureSampleParameter2D',-2050,862,parameter_name='MicroNormal',
                    texture=load('T_JDE46PaintN'),sampler_type=sampler.SAMPLERTYPE_NORMAL)
        flat = node('Constant3Vector',-1850,680,constant=u.LinearColor(0.,0.,1.,1.))
        normal = lerp(flat,bump,param('Relief',.074,-1690,1050),-1260,755)
        out(normal,'NORMAL')
        out(ao,'AMBIENT_OCCLUSION')
    road = colour('RoadColor',(.269,.211,.154),-1510,-563)
    silt = node('Constant3Vector',-1500,-425,constant=u.LinearColor(.093,.066,.049,1.))
    deposit = lerp(road,silt,(film,'R'),-1130,-472)
    albedo = lerp(albedo,deposit,coverage,-640,-431)
    # UV1 follows the original body in centimetres, independent of the UV0
    # patrol livery, road film and flake maps. A crease can cross material seams.
    marks = node('TextureSample',-1944,-1580,texture=scuffs,sampler_type=sampler.SAMPLERTYPE_MASKS)
    link(node('TextureCoordinate',-2242,-1580,coordinate_index=1),marks,'UVs')
    wear = node('OneMinus',-1870,-1200)
    link((attr,'B'),wear,'')
    haze, gouge, edge = [mul((marks,ch),wear,-1424,-1630+i*197) for i,ch in enumerate('RGB')]
    albedo = lerp(albedo,colour('Abrasion',(.392,.395,.386),-1171,-1515),
                  mul(haze,.60,-952,-1328),-698,-1413)
    albedo = lerp(albedo,colour('Primer',(.058,.050,.045),-1176,-1072),gouge,-482,-1186)
    albedo = lerp(albedo,colour('ExposedEdge',(.717,.683,.624),-903,-952),edge,-268,-1009)
    out(mul(albedo,ao,-182,-340) if e46 else albedo,'BASE_COLOR')
    varnish = node('OneMinus',-812,719)
    link(haze,varnish,'')
    intact = mul(clean,varnish,-493,721)
    metal = mul(param('Metallic',.68,-984,-193),intact,-470,-137)
    out(lerp(metal,node('Constant',-443,-281,r=.78),edge,-211,-156),'METALLIC')
    rough = add(rough,mul(coverage,.77,-827,45),-409,83)
    out(lerp(rough,node('Constant',-484,29,r=.68),haze,-211,87),'ROUGHNESS')
    out(mul(param('Coat',1.,-1030,286),intact,-427,258),'CUSTOM_DATA0')
    coat = add(param('CoatRoughness',.094,-1142,444),mul(coverage,1.14,-810,517),-426,478)
    out(add(coat,mul(haze,.31,-468,598),-218,487),'CUSTOM_DATA1')
    cube = node('TextureSampleParameterCube',-1945,1421,parameter_name='StreetProbe',
                texture=load('modern_evening_street'),sampler_type=sampler.SAMPLERTYPE_LINEAR_COLOR)
    incident=node('ReflectionVectorWS',-2240,1490)
    link(incident,cube,'UVs')
    cube=reflect_at_night(mat,cube,incident,-1670,1900)
    fresnel = node('Fresnel',-1890,1259,exponent=4.4 if e46 else 3.25,
                   base_reflect_fraction=.115 if e46 else .155)
    refl = mul(cube,fresnel,-1520,1309)
    refl = mul(refl,param('SkyReflection',.163,-1390,1541),-1130,1290)
    if e46: refl = mul(refl,ao,-850,1210)
    out(mul(refl,intact,-484,1160),'EMISSIVE_COLOR')
    assert assets.save_loaded_asset(mat,False)

u.log('JD CAR BODY MATERIALS READY')
