"""Shared light level for the fixed vehicle probes."""
import unreal as u
lib=u.EditorAssetLibrary
key='/Game/Art/MPC_JDTime'
if not lib.does_asset_exist(key):
    asset=u.AssetToolsHelpers.get_asset_tools().create_asset('MPC_JDTime','/Game/Art',u.MaterialParameterCollection,u.MaterialParameterCollectionFactoryNew())
else:asset=lib.load_asset(key)
if not asset.get_editor_property('scalar_parameters'):
    param=u.CollectionScalarParameter()
    param.set_editor_property('parameter_name','Night')
    param.set_editor_property('default_value',0.)
    asset.set_editor_property('scalar_parameters',[param])
    assert lib.save_loaded_asset(asset,False)
u.log('JD TIME READY '+str(asset.get_editor_property('scalar_parameters')))
