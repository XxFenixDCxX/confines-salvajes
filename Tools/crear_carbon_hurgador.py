# Crea /Game/Hurgador/Modelo/M_Hurgador_Carbon: un material simple y mate cuyo color se cambia por codigo
# para chamuscar al Hurgador al morir (Color y Rugosidad son los parametros).
# Uso: UnrealEditor-Cmd <ruta>/ConfinesSalvajes.uproject -run=pythonscript -script=<ruta>/Tools/crear_carbon_hurgador.py -unattended -nullrhi
import unreal

ROOT = '/Game/Hurgador/Modelo'
lib = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary
if lib.does_asset_exist(ROOT + '/M_Hurgador_Carbon'):
    lib.delete_asset(ROOT + '/M_Hurgador_Carbon')
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_Hurgador_Carbon', ROOT, unreal.Material, unreal.MaterialFactoryNew())
colour = edit.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -400, 0)
colour.set_editor_property('parameter_name', 'Color')
colour.set_editor_property('default_value', unreal.LinearColor(0.02, 0.015, 0.012, 1.0))
rough = edit.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -400, 200)
rough.set_editor_property('parameter_name', 'Rugosidad')
rough.set_editor_property('default_value', 0.9)
spec = edit.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 300)
spec.set_editor_property('r', 0.1)
edit.connect_material_property(colour, '', unreal.MaterialProperty.MP_BASE_COLOR)
edit.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
edit.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)
edit.recompile_material(m)
lib.save_loaded_asset(m)
unreal.log_warning('CARBON creado')
