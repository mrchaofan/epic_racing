"""Regenerate the atmosphere, day/night skyline and reflection source after scenery-materials."""
from pathlib import Path
import unreal as u
library=u.EditorAssetLibrary
lib=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
scriptpath=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
folder=scriptpath.parent/'Data/Lighting'
exec(compile((scriptpath/'day-collection.py').read_text(),'day-collection.py','exec'),{})
def load(key):
    a=library.load_asset('/Game/Art/'+key)
    assert a,key
    return a
def import_asset(file):
    task=u.AssetImportTask()
    for k,v in dict(filename=str(folder/file),destination_path='/Game/Art',automated=True,replace_existing=True,save=True).items():task.set_editor_property(k,v)
    tools.import_asset_tasks([task])
    tex=load(Path(file).stem)
    if file.endswith('png'):
        tex.set_editor_property('never_stream',True)
        tex.set_editor_property('max_texture_size',8192)
        if 'Weather' in file:
            tex.set_editor_property('srgb',False)
            tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
        assert library.save_loaded_asset(tex,False)
    return tex
nightcube=import_asset('modern_buildings_night.hdr')
assert isinstance(nightcube,u.TextureCube)
sky=import_asset('T_JDWeather.png')
lights=import_asset('T_JDSkylineNight.png')
def make(name):
    if library.does_asset_exist('/Game/Art/'+name):
        mat=load(name)
        lib.delete_all_material_expressions(mat)
    else:mat=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    return mat
def node(kind,x,y,**kwargs):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in kwargs.items():n.set_editor_property(k,v)
    return n
def link(a,b,pin):assert lib.connect_material_expressions(a,'',b,pin),pin
def out(a,name='EMISSIVE_COLOR',chan=''):
    assert lib.connect_material_property(a,chan,getattr(u.MaterialProperty,'MP_'+name)),name
def custom(inputs,code,y=0,output=None):
    pins=[]
    for name in inputs:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    n=node('Custom',-360,y,inputs=pins,code=code,output_type=output or u.CustomMaterialOutputType.CMOT_FLOAT3)
    for name,source in inputs.items():link(source,n,name)
    return n
def night():
    return node('CollectionParameter',-1290,367,collection=load('MPC_JDTime'),parameter_name='Night')
m=make('M_JDSHorizon')
m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
base=node('TextureSample',-1250,-242,texture=load('T_JDSHorizon'))
lamps=node('TextureSample',-1240,82,texture=lights)
out(base,'OPACITY_MASK','A')
out(custom(dict(Blocks=base,Windows=lamps,Darkness=night()),'''
float3 nightAir = float3(.020,.033,.076) + Blocks * float3(.033,.055,.105);
float3 daylight = Blocks * float3(1.42,1.56,1.78);
return lerp(daylight,nightAir,Darkness) + Windows*1.2*Darkness;
'''))
assert library.save_loaded_asset(m,False)
m=make('M_JDSky')
m.set_editor_property('is_sky',True)
view=node('CameraVectorWS',-2320,-160)
coord=custom(dict(V=view),'return 0.5 - 0.493 * V.xy / (1.0 + abs(V.z));',-540,u.CustomMaterialOutputType.CMOT_FLOAT2)
coord.set_editor_property('material_expression_editor_x',-1920)
tex=node('TextureSample',-1190,-560,texture=sky,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
link(coord,tex,'UVs')
sun=node('VectorParameter',-1140,38,parameter_name='SunDir',default_value=u.LinearColor(-.42,.49,.76,1))
out(custom(dict(ViewToEye=view,Weather=tex,SunDir=sun,Darkness=night()),(scriptpath/'atmosphere.ush').read_text()))
assert library.save_loaded_asset(m,False)
u.log('JD DAY MATERIALS READY')
