"""Connect authored nighttime reflections without dimming brake/indicator emission."""
import unreal as u
def reflect_at_night(m,n,view,x,y):
    assets=u.EditorAssetLibrary
    lib=u.MaterialEditingLibrary
    if not assets.does_asset_exist('/Game/Art/MPC_JDTime'):return n
    def node(kind,x,y,**params):
        a=lib.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
        for key,value in params.items():a.set_editor_property(key,value)
        return a
    def wire(a,b,pin):assert lib.connect_material_expressions(a,'',b,pin),pin
    strength=node('CollectionParameter',x-230,y+570,collection=assets.load_asset('/Game/Art/MPC_JDTime'),parameter_name='Night')
    sample=node('TextureSample',x-275,y+113,texture=assets.load_asset('/Game/Art/modern_buildings_night'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    wire(view,sample,'UVs')
    scaled=node('Multiply',x+70,y+148,const_b=.30)
    wire(sample,scaled,'A')
    blend=node('LinearInterpolate',x+301,y+58)
    wire(n,blend,'A');wire(scaled,blend,'B');wire(strength,blend,'Alpha')
    return blend
