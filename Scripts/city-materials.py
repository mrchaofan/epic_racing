import unreal as u
from pathlib import Path
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Data'/'CityTextures'
for suffix in ('Sign','Glass','Store','Stone','Tile','Brick','Walk'):
    name='T_JDC'+suffix
    if not assets.does_asset_exist('/Game/Art/'+name):
        task=u.AssetImportTask()
        task.set_editor_property('filename',str(root/(name+'.jpg')))
        task.set_editor_property('destination_path','/Game/Art')
        task.set_editor_property('automated',True)
        task.set_editor_property('save',True)
        tools.import_asset_tasks([task])
    tex=assets.load_asset('/Game/Art/'+name)
    assert tex
    name='M_JDC'+suffix
    if assets.does_asset_exist('/Game/Art/'+name): continue
    mat=tools.create_asset(name,'/Game/Art',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    sample=lib.create_material_expression(mat,u.MaterialExpressionTextureSample,-510,-110)
    sample.set_editor_property('texture',tex)
    assert lib.connect_material_property(sample,'',u.MaterialProperty.MP_BASE_COLOR)
    for n,k,f in [('roughness','MP_ROUGHNESS',.25 if suffix in ['Store','Glass'] else .72),('metal','MP_METALLIC',.27 if suffix in ['Store','Glass'] else .02)]:
        con=lib.create_material_expression(mat,u.MaterialExpressionConstant,-180,180 if n=='metal' else 300)
        con.set_editor_property('r',f)
        assert lib.connect_material_property(con,'',getattr(u.MaterialProperty,k))
    if suffix in ['Store','Sign','Glass']:
        mul=lib.create_material_expression(mat,u.MaterialExpressionMultiply,-210,50)
        mul.set_editor_property('const_b',.13 if suffix=='Sign' else .05)
        assert lib.connect_material_expressions(sample,'',mul,'A')
        assert lib.connect_material_property(mul,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    assets.save_loaded_asset(mat,False)
    u.log('JD city saved '+name)
