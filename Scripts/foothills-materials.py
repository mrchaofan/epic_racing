"""Rock/grass photo tiling with independent macro variation for approaches to the pass."""
from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data/Scenery'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
task=u.AssetImportTask()
for k,v in dict(filename=str(root/'aerial_grass_rock_Diffuse.jpg'),destination_name='T_JDMeadow',
    destination_path='/Game/Art',automated=True,save=True,replace_existing=True).items():
    task.set_editor_property(k,v)
tools.import_asset_tasks([task])
ground=assets.load_asset('/Game/Art/T_JDMeadow')
normal=assets.load_asset('/Game/Art/T_JDSRidgeN')
assert normal and ground
name='M_JDMeadow'
if assets.does_asset_exist('/Game/Art/'+name):
    m=assets.load_asset('/Game/Art/'+name)
    lib.delete_all_material_expressions(m)
else:m=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('used_with_instanced_static_meshes',True)
def node(kind,x,y,**opts):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in opts.items():n.set_editor_property(k,v)
    return n
def wire(a,b,pin):assert lib.connect_material_expressions(a,'',b,pin)
def op(k,a,b,x,y):
    n=node(k,x,y)
    wire(a,n,'A')
    if isinstance(b,float):n.set_editor_property('const_b',b)
    else:wire(b,n,'B')
    return n
def mul(*args):return op('Multiply',*args)
def sample(tex,uv,x,y):
    n=node('TextureSample',x,y,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL if tex==normal else u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    wire(uv,n,'UVs')
    return n
def out(n,key):assert lib.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+key))
world=node('WorldPosition',-2140,0)
plane=node('ComponentMask',-1910,0,r=True,g=True,b=False,a=False)
wire(world,plane,'')
uv=mul(plane,1./872.,-1640,0)
macro=mul(plane,1./6140.,-1640,-400)
small=sample(ground,uv,-1370,0)
patch=sample(ground,macro,-1370,-433)
hill=op('Add',mul(patch,1.7,-1040,-412),.57,-814,-390)
tone=node('Constant3Vector',-937,-68,constant=u.LinearColor(.405,.525,.605,1.))
out(mul(mul(small,hill,-640,-282),tone,-390,-98),'BASE_COLOR')
out(sample(normal,uv,-925,290),'NORMAL')
out(node('Constant',-340,127,r=.873),'ROUGHNESS')
assert assets.save_loaded_asset(m,False)
u.log('JD MEADOW MATERIAL READY')
