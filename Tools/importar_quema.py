# Importa en /Game/Hurgador/Quema las piezas que exporta Tools/modelar_quema.py (opcion "exportar").
# Uso:
#   UnrealEditor-Cmd <ruta>/ConfinesSalvajes.uproject -run=pythonscript
#     -script=<ruta>/Tools/importar_quema.py -unattended -nullrhi
import os
import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                      'Quema', 'export')
ROOT = '/Game/Hurgador/Quema'
library = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary


def log(*args):
    unreal.log_warning('QUEMA ' + ' '.join(str(a) for a in args))


def linear(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return unreal.LinearColor(*[((v + 0.055) / 1.055) ** 2.4 if v > 0.04045 else v / 12.92 for v in c], 1.0)


if library.does_directory_exist(ROOT):
    library.delete_directory(ROOT)


def material(name, colour, glow=0.0, opacity=None):
    """Fuego: sin sombreado y con luz propia. Humo: translucido."""
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided', True)
    node = edit.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, 0)
    node.set_editor_property('parameter_name', 'Color')
    node.set_editor_property('default_value', linear(colour))
    strength = edit.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 220)
    strength.set_editor_property('parameter_name', 'Brillo')
    strength.set_editor_property('default_value', glow)
    times = edit.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 60)
    edit.connect_material_expressions(node, '', times, 'A')
    edit.connect_material_expressions(strength, '', times, 'B')
    edit.connect_material_property(times, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if opacity is not None:
        m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
        alpha = edit.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 380)
        alpha.set_editor_property('parameter_name', 'Opacidad')
        alpha.set_editor_property('default_value', opacity)
        edit.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
    edit.recompile_material(m)
    library.save_loaded_asset(m)
    return m


flames = {'Brasas': material('M_Quema_Brasa', 'ff5a10', 5.0),
          'Llama': material('M_Quema_Llama', 'ff6a0c', 4.0),
          'LlamaCorta': None,
          'LlamaDentro': material('M_Quema_Dentro', 'ffae1e', 6.0),
          'Chispa': material('M_Quema_Chispa', 'fff0b0', 20.0),
          'Humo': material('M_Quema_Humo', '6e6964', 0.35, 0.4)}
flames['LlamaCorta'] = flames['Llama']

for part in ('Hato', 'Cabo', 'Brasas', 'Pedernal', 'Eslabon', 'Llama', 'LlamaCorta', 'LlamaDentro', 'Chispa', 'Humo'):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SOURCE, 'SM_Quema_%s.glb' % part)
    task.destination_path = '%s/%s' % (ROOT, part)
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    for path in library.list_assets(task.destination_path, True, False):
        asset = library.load_asset(path)
        if isinstance(asset, unreal.StaticMesh):
            if part in flames:
                for slot in range(len(asset.get_editor_property('static_materials'))):
                    asset.set_material(slot, flames[part])
            box = asset.get_bounding_box()
            log(part, path, 'min', box.min, 'max', box.max)
    library.save_directory(task.destination_path, False, True)
