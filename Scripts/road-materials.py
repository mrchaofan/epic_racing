"""Build foliage and world-scaled asphalt. Source maps and attribution in References/Asphalt."""
import unreal as u
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'RoadTextures'
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def load(name): return assets.load_asset('/Game/Art/'+name)
def texture(name,replace=False):
    if replace or not assets.does_asset_exist('/Game/Art/'+name):
        task=u.AssetImportTask()
        task.set_editor_property('filename',str(root/(name+'.png')))
        task.set_editor_property('destination_path','/Game/Art')
        task.set_editor_property('automated',True)
        task.set_editor_property('save',True)
        task.set_editor_property('replace_existing',replace)
        tools.import_asset_tasks([task])
    tex=load(name)
    assert tex and tex.is_a(u.Texture2D) if hasattr(tex,'is_a') else isinstance(tex,u.Texture2D)
    return tex
def foliage(name,texName):
    tex=texture(texName)
    if assets.does_asset_exist('/Game/Art/'+name):
        m=load(name)
        lib.delete_all_material_expressions(m)
    else:
        m=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
    m.set_editor_property('used_with_instanced_static_meshes',True)
    m.set_editor_property('two_sided',True)
    def node(t,x,y,**attrs):
        n=lib.create_material_expression(m,t,x,y)
        for k,v in attrs.items(): n.set_editor_property(k,v)
        return n
    def join(a,b,pin): assert lib.connect_material_expressions(a,'',b,pin)
    sample=node(u.MaterialExpressionTextureSample,-470,-100,texture=tex)
    m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
    m.set_editor_property('opacity_mask_clip_value',.48)
    assert lib.connect_material_property(sample,'A',u.MaterialProperty.MP_OPACITY_MASK)
    tint=node(u.MaterialExpressionVectorParameter,-450,260,parameter_name='Tint',default_value=u.LinearColor(1,1,1,1))
    mul=node(u.MaterialExpressionMultiply,-200,50)
    join(sample,mul,'A')
    join(tint,mul,'B')
    colour=mul
    rough=node(u.MaterialExpressionConstant,-200,390,r=.79)
    assert lib.connect_material_property(colour,'',u.MaterialProperty.MP_BASE_COLOR)
    assert lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    assets.save_loaded_asset(m,False)
    u.log('JD successfully saved '+name)
if not assets.does_asset_exist('/Game/Art/M_JDFoliage'):
    foliage('M_JDFoliage','T_JDCanopy')

def asphalt(paint=False):
    # The normal maps use BC5. Albedo alpha stores linear roughness.
    maps={}
    masks=('LaneWear','SanlitunRoad','PaintPits','RoadWeather')
    for key in ('Tarmac','TarmacN','Fracture','FractureN',*masks):
        if paint:
            maps[key]=load('T_JD'+key)
            continue
        tex=texture('T_JD'+key,replace=key=='RoadWeather')
        normal=key.endswith('N')
        mask=key in masks
        comp=u.TextureCompressionSettings
        tex.set_editor_property('compression_settings',comp.TC_NORMALMAP if normal else comp.TC_MASKS if mask else comp.TC_DEFAULT)
        tex.set_editor_property('srgb',not (normal or mask))
        tex.set_editor_property('never_stream',True)
        if key in ('SanlitunRoad','RoadWeather'):
            # Both geographic masks have a neutral border and are valid only at their site.
            tex.set_editor_property('address_x',u.TextureAddress.TA_CLAMP)
            tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
        assert assets.save_loaded_asset(tex,False)
        maps[key]=tex
    name='M_JDRoadPaint' if paint else 'M_JDRoad'
    if assets.does_asset_exist('/Game/Art/'+name):
        m=load(name)
        lib.delete_all_material_expressions(m)
    else:
        m=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
    m.set_editor_property('used_with_instanced_static_meshes',True)
    def new(t,x,y,**args):
        n=lib.create_material_expression(m,t,x,y)
        for k,v in args.items():n.set_editor_property(k,v)
        return n
    def wire(src,dest,target):
        src,out=src if isinstance(src,tuple) else (src,'')
        assert lib.connect_material_expressions(src,out,dest,target),(src,out,dest,target)
    def mult(a,b,x,y):
        n=new(u.MaterialExpressionMultiply,x,y)
        wire(a,n,'A')
        if isinstance(b,float):n.set_editor_property('const_b',b)
        else:wire(b,n,'B')
        return n
    def add(a,b,x,y):
        n=new(u.MaterialExpressionAdd,x,y)
        wire(a,n,'A')
        if isinstance(b,float):n.set_editor_property('const_b',b)
        else:wire(b,n,'B')
        return n
    def blend(a,b,alpha,x,y):
        n=new(u.MaterialExpressionLinearInterpolate,x,y)
        wire(a,n,'A');wire(b,n,'B');wire(alpha,n,'Alpha')
        return n
    def sample(key,uv,x,y):
        sampler=u.MaterialSamplerType
        kind=sampler.SAMPLERTYPE_NORMAL if key.endswith('N') else sampler.SAMPLERTYPE_MASKS if key in masks else sampler.SAMPLERTYPE_COLOR
        n=new(u.MaterialExpressionTextureSample,x,y,texture=maps[key],sampler_type=kind)
        wire(uv,n,'UVs')
        return n
    world=new(u.MaterialExpressionWorldPosition,-3080,-250)
    xy=new(u.MaterialExpressionComponentMask,-2830,-250,r=True,g=True,b=False,a=False)
    wire(world,xy,'')
    # Centimetres in UE. World coordinates keep junctions and adjacent strips seamless.
    micro=mult(xy,1./200.,-2440,-650)
    def project(size_m,origin_m,y):
        projection=new(u.MaterialExpressionAppendVector,-1830,y+90)
        for i,pin in enumerate(('A','B')):
            row=y+i*185
            size=size_m[i]
            axis=new(u.MaterialExpressionComponentMask,-2640,row,r=i==0,g=i==1,b=False,a=False)
            wire(xy,axis,'')
            wire(add(mult(axis,.01/size,-2370,row),-origin_m[i]/size,-2120,row),projection,pin)
        return projection
    # World bounds in metres, shared with road_detail.py and road-weathering.py.
    site=sample('SanlitunRoad',project((64.,256.),(-32.,-228.),-1860),-1540,-1820)
    weather=sample('RoadWeather',project((2048.,3456.),(-1024.,-2880.),-2480),-1540,-2440)
    if paint:
        # Fractional coverage gives flaking without alpha-test shimmer at speed.
        # Use the same aggregate and site polish as the exposed tarmac.
        tint=new(u.MaterialExpressionVectorParameter,-1270,240,parameter_name='Color',
                 default_value=u.LinearColor(.75,.72,.64,1))
        grit=sample('Tarmac',micro,-1800,-460)
        normal=sample('TarmacN',micro,-1800,670)
        pits=sample('PaintPits',mult(xy,1./400.,-2220,-1070),-1830,-1070)
        worn=add(mult((pits,'B'),-.43,-1450,-940),.97,-1220,-940)
        traffic=add(mult((site,'B'),-.42,-1350,-1430),1.,-1080,-1430)
        cover=mult(mult((pits,'R'),worn,-880,-850),traffic,-640,-860)
        soil=add(mult((weather,'R'),.18,-1220,-2600),mult((weather,'G'),.16,-1220,-2415),-980,-2510)
        cover=mult(cover,add(mult(soil,-1.,-740,-2510),1.,-540,-2500),-310,-880)
        color=blend(grit,tint,cover,-390,-370)
        finish=add(mult((pits,'G'),.23,-1230,-620),.51,-1010,-620)
        rough=blend((grit,'A'),finish,cover,-390,90)
        smooth=new(u.MaterialExpressionConstant3Vector,-1340,950,constant=u.LinearColor(0,0,1,1))
        norm=new(u.MaterialExpressionNormalize,-460,640)
        wire(blend(normal,smooth,mult(cover,.53,-1010,390),-740,630),norm,'')
        assert lib.connect_material_property(color,'',u.MaterialProperty.MP_BASE_COLOR)
        assert lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
        assert lib.connect_material_property(norm,'',u.MaterialProperty.MP_NORMAL)
        assert assets.save_loaded_asset(m,False)
        u.log('JD successfully saved '+name+' PBR')
        return
    # Rotate fracture directions across the lane axis. A shorter mask
    # suppresses neighbouring parallel fissures.
    medium=mult(xy,1./300.,-2670,780)
    mx=new(u.MaterialExpressionComponentMask,-2480,760,r=True,g=False,b=False,a=False)
    my=new(u.MaterialExpressionComponentMask,-2480,920,r=False,g=True,b=False,a=False)
    wire(medium,mx,'')
    wire(medium,my,'')
    shifted=new(u.MaterialExpressionAppendVector,-1770,780)
    wire(add(mult(mx,.963,-2270,600),mult(my,.269,-2270,760),-2030,680),shifted,'A')
    wire(add(mult(my,.963,-2270,920),mult(mx,-.269,-2270,1080),-2030,1000),shifted,'B')
    medium=shifted
    local=sample('LaneWear',mult(xy,1./1584.,-2360,-1220),-2130,-1220)
    macro=mult(xy,1./5120.,-2440,-260)
    far=mult(xy,1./11075.,-2440,80)
    wear=sample('LaneWear',macro,-2190,-260)
    broad=sample('LaneWear',far,-2190,80)
    # Two incommensurate masks, one local, one district scale. Slightly bend
    # the fissures and blend them into newer sections of pavement.
    warp=mult((broad,'B'),.086,-1920,430)
    medium=add(medium,warp,-1680,430)
    a=sample('Tarmac',micro,-1620,-690)
    b=sample('Fracture',medium,-1370,-400)
    na=sample('TarmacN',micro,-1290,560)
    nb=sample('FractureN',medium,-1290,870)
    alpha=mult((wear,'B'),add(mult((broad,'B'),.39,-1810,75),.59,-1620,75),-1350,100)
    cut=mult((local,'B'),(local,'B'),-1670,-1120)
    alpha=mult(alpha,add(mult(cut,.81,-1480,-1160),.14,-1280,-1160),-1120,-110)
    rgb=blend(a,b,alpha,-1000,-450)
    normals=blend(na,nb,alpha,-860,630)
    norm=new(u.MaterialExpressionNormalize,-510,620)
    wire(normals,norm,'')
    value=add(mult((broad,'R'),.68,-1130,-960),1.52,-900,-960)
    level=mult((wear,'R'),value,-720,-900)
    variation=add(mult((local,'R'),.68,-1230,-1450),.7,-970,-1450)
    color=mult(rgb,mult(level,variation,-520,-815),-300,-425)
    rough=blend((a,'A'),(b,'A'),alpha,-900,70)
    finish=add(mult((wear,'G'),.88,-900,320),.43,-660,330)
    rough=mult(rough,finish,-420,125)
    # Dark asphalt binder at seams, lighter sand near kerbs. Change the
    # specular lobe with traffic and dirt without painting in a highlight.
    dust=new(u.MaterialExpressionConstant3Vector,-260,-1610,constant=u.LinearColor(.71,.56,.38,1))
    shade=add(mult((site,'R'),-.72,-870,-1270),1.,-640,-1260)
    gain=add(mult((site,'G'),dust,-40,-1590),shade,160,-1320)
    color=mult(color,gain,430,-430)
    polish=add(mult((site,'B'),-.29,-590,-1840),1.,-340,-1860)
    finish=add(polish,mult((site,'G'),.21,-340,-2130),-70,-1930)
    rough=mult(rough,finish,440,140)
    # Break up the geographic shoulders with existing texture noise. Damp grit
    # and rubber darken the binder, while dry mineral dust warms the aggregate.
    dry=mult((weather,'R'),add(mult((local,'R'),.88,-1130,-2810),.47,-880,-2790),-620,-2780)
    damp=mult((weather,'G'),add(mult((local,'B'),.82,-1140,-2450),.42,-890,-2450),-630,-2440)
    rubber=mult((weather,'B'),add(mult((local,'R'),.68,-1140,-2120),.54,-890,-2120),-630,-2180)
    shade=add(mult(damp,-.61,-390,-2450),mult(rubber,-.47,-390,-2220),-130,-2330)
    earth=new(u.MaterialExpressionConstant3Vector,-350,-2780,constant=u.LinearColor(.158,.114,.064,1))
    dust=mult(dry,earth,170,-2520)
    color=add(mult(color,add(shade,1.,200,-2180),670,-460),dust,920,-440)
    drySurface=new(u.MaterialExpressionConstant,150,-1730,r=.91)
    oilySurface=new(u.MaterialExpressionConstant,150,-1390,r=.48)
    rough=blend(rough,drySurface,mult(dry,.68,430,-1640),700,140)
    rough=blend(rough,oilySurface,mult(damp,.42,420,-1330),920,140)
    assert lib.connect_material_property(color,'',u.MaterialProperty.MP_BASE_COLOR)
    assert lib.connect_material_property(norm,'',u.MaterialProperty.MP_NORMAL)
    assert lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    assert assets.save_loaded_asset(m,False)
    u.log('JD successfully saved '+name+' PBR')
asphalt()
asphalt(paint=True)
