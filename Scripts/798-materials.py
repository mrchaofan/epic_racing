"""UE material import for the 798 brick factory, corrugated roof and signage."""
from pathlib import Path
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data/ArtDistrict'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
textures={}
for label in ('Brick','BrickN','Metal','MetalN','Print'):
    name='T_JD798'+label
    task=u.AssetImportTask()
    for key,value in dict(filename=str(root/(name+'.png')),destination_path='/Game/Art',automated=True,save=True,replace_existing=True).items():
        task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    tex=assets.load_asset('/Game/Art/'+name)
    assert tex
    normal=label.endswith('N')
    tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if normal else u.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property('srgb',not normal)
    if label=='Print':
        tex.set_editor_property('never_stream',True)
        tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_SHARPEN4)
    assert assets.save_loaded_asset(tex,False)
    textures[label]=tex

def node(kind,x,y,**kwargs):
    n=lib.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    for key,value in kwargs.items(): n.set_editor_property(key,value)
    return n
def out(n,pin,channel=''):
    assert lib.connect_material_property(n,channel,getattr(u.MaterialProperty,'MP_'+pin)),pin
for label in ('Brick','Metal','Print'):
    name='M_JD798'+label
    if assets.does_asset_exist('/Game/Art/'+name):
        mat=assets.load_asset('/Game/Art/'+name)
        lib.delete_all_material_expressions(mat)
    else:
        mat=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    albedo=node('TextureSample',-840,-183,texture=textures[label])
    out(albedo,'BASE_COLOR')
    out(node('Constant',-350,108,r=.62 if label=='Metal' else .025),'METALLIC')
    if label=='Print':
        out(node('Constant',-388,0,r=.53),'ROUGHNESS')
        neon=node('Multiply',-373,-116,const_b=.157)
        assert lib.connect_material_expressions(albedo,'',neon,'A')
        out(neon,'EMISSIVE_COLOR')
    else:
        out(albedo,'ROUGHNESS','A')
        normals=node('TextureSample',-677,204,texture=textures[label+'N'],sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        out(normals,'NORMAL')
    assert assets.save_loaded_asset(mat,False)
u.log('JD 798 MATERIALS READY')
