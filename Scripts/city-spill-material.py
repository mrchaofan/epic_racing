"""Far-road lighting for the low, non-colliding asphalt projection mesh."""
import unreal as u

lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
name='M_JDNightSpill'
if assets.does_asset_exist('/Game/Art/'+name):
    m=assets.load_asset('/Game/Art/'+name)
    lib.delete_all_material_expressions(m)
else:
    m=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
m.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided',True)
def node(kind,x,y,**attrs):
    n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in attrs.items():n.set_editor_property(k,v)
    return n
def wire(a,b,pin):
    assert lib.connect_material_expressions(a,'',b,pin),pin
def op(kind,a,b,x,y):
    n=node(kind,x,y)
    wire(a,n,'A')
    if isinstance(b,float):n.set_editor_property('const_b',b)
    else:wire(b,n,'B')
    return n
def mul(*args):return op('Multiply',*args)
def unary(kind,a,x,y):
    n=node(kind,x,y)
    wire(a,n,'')
    return n
def out(n,pin):
    assert lib.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+pin)),pin

# Real local lights dominate the near field. Fade the distant projection up
# where the real pool starts losing its fine surface and specular detail.
uv=op('Subtract',node('TextureCoordinate',-2250,-150),.5,-2040,-150)
rr=op('DotProduct',uv,uv,-1850,-150)
mask=unary('OneMinus',unary('Saturate',mul(rr,4.,-1640,-150),-1430,-150),-1220,-150)
profile=mul(mask,mask,-971,-150)
depth=op('Subtract',node('PixelDepth',-2033,269),2950.,-1846,269)
fade=unary('Saturate',mul(depth,.000189,-1635,269),-1432,269)
fade=op('Add',mul(fade,.82,-1211,269),.18,-979,269)
night=node('ScalarParameter',-700,411,parameter_name='CityNight',default_value=0.)
out(mul(mul(profile,fade,-688,54),night,-344,54),'OPACITY')
colour=node('VertexColor',-973,-441)
out(mul(colour,.048,-433,-437),'EMISSIVE_COLOR')
assert assets.save_loaded_asset(m,False)
u.log('JD CITY SPILL READY')
