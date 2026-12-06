# Importa en /Game/Hurgador/Modelo las piezas que exporta Tools/modelar_hurgador.py (opcion "exportar").
# Uso:
#   UnrealEditor-Cmd <ruta>/ConfinesSalvajes.uproject -run=pythonscript
#     -script=<ruta>/Tools/importar_hurgador.py -unattended -nullrhi
import os
import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                      'Hurgador', 'export')
ROOT = '/Game/Hurgador/Modelo'
library = unreal.EditorAssetLibrary


def log(*args):
    unreal.log_warning('HURGADOR ' + ' '.join(str(a) for a in args))


if library.does_directory_exist(ROOT):
    library.delete_directory(ROOT)

for part in ('Brazo', 'Antebrazo', 'Garfio', 'Pinza', 'Cabeza', 'Mandibula', 'Cuello', 'Madriguera', 'Terron'):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SOURCE, 'SM_Hurgador_%s.glb' % part)
    task.destination_path = '%s/%s' % (ROOT, part)
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    for path in library.list_assets(task.destination_path, True, False):
        asset = library.load_asset(path)
        if isinstance(asset, unreal.StaticMesh):
            box = asset.get_bounding_box()
            log(part, path, 'min', box.min, 'max', box.max)
            if part not in ('Madriguera', 'Terron'):
                # Las armas chocan con la forma exacta de la pieza
                asset.get_editor_property('body_setup').set_editor_property(
                    'collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                library.save_loaded_asset(asset, False)
    library.save_directory(task.destination_path, False, True)


def hole():
    """La boca necesita un material sin reflejos: con el del GLB el cielo la aclara y no parece un agujero."""
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'M_Hurgador_Hueco', ROOT, unreal.Material, unreal.MaterialFactoryNew())
    edit = unreal.MaterialEditingLibrary
    for value, kind, y in ((None, unreal.MaterialProperty.MP_BASE_COLOR, 0),
                           (1.0, unreal.MaterialProperty.MP_ROUGHNESS, 200),
                           (0.0, unreal.MaterialProperty.MP_SPECULAR, 300)):
        if value is None:
            node = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -300, y)
            node.set_editor_property('parameter_name', 'Color')
            node.set_editor_property('default_value', unreal.LinearColor(0.0015, 0.001, 0.0007, 1.0))
        else:
            node = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -300, y)
            node.set_editor_property('r', value)
        edit.connect_material_property(node, '', kind)
    edit.recompile_material(material)
    library.save_loaded_asset(material)
    return material


dark = hole()
den = library.load_asset(ROOT + '/Madriguera/SM_Hurgador_Madriguera/StaticMeshes/SM_Hurgador_Madriguera')
for slot, entry in enumerate(den.get_editor_property('static_materials')):
    name = str(entry.get_editor_property('material_slot_name'))
    if 'h_0d0906' in name or 'h_2a1e15' in name:
        den.set_material(slot, dark)
        log('boca', name)
library.save_loaded_asset(den)
