"""Generate the original parametric paint shader once with UnrealEditor -run=pythonscript."""
import unreal as u
path = '/Game/Art/M_JDCar'
if not u.EditorAssetLibrary.does_asset_exist(path):
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset('M_JDCar','/Game/Art',u.Material,u.MaterialFactoryNew())
    lib = u.MaterialEditingLibrary
    def param(name,default,y):
        expression = u.MaterialExpressionVectorParameter if name=='Color' else u.MaterialExpressionScalarParameter
        node = lib.create_material_expression(mat,expression,-570,y)
        node.set_editor_property('parameter_name',name)
        node.set_editor_property('default_value',default)
        return node
    c=param('Color',u.LinearColor(.15,.18,.22,1),-300)
    r=param('Roughness',.65,30)
    m=param('Metallic',0.0,200)
    e=param('Emission',0.0,400)
    mul=lib.create_material_expression(mat,u.MaterialExpressionMultiply,-230,370)
    assert lib.connect_material_expressions(c,'',mul,'A')
    assert lib.connect_material_expressions(e,'',mul,'B')
    for n,k in ((c,'BASE_COLOR'),(r,'ROUGHNESS'),(m,'METALLIC'),(mul,'EMISSIVE_COLOR')):
        assert lib.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+k))
    u.EditorAssetLibrary.save_loaded_asset(mat,False)
mat=u.EditorAssetLibrary.load_asset(path)
mat.set_editor_property('used_with_instanced_static_meshes',True)
u.EditorAssetLibrary.save_loaded_asset(mat,False)
u.log('JingDrive material ready')
