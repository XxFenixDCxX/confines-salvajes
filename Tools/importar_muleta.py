# Importa en /Game/Vesna/Props/Telescopica las dos piezas que exporta Tools/muleta_telescopica.py
# y les pone los materiales de la muleta original.
# Uso:
#   UnrealEditor-Cmd <ruta>/ConfinesSalvajes.uproject -run=pythonscript
#     -script=<ruta>/Tools/importar_muleta.py -unattended -nullrhi
import os
import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                      'VesnaModelo', 'export')
ROOT = '/Game/Vesna/Props/Telescopica'
library = unreal.EditorAssetLibrary


def log(*args):
    unreal.log_warning('VESNA ' + ' '.join(str(a) for a in args))


if library.does_directory_exist(ROOT):
    library.delete_directory(ROOT)

for part in ('MuletaBaja', 'MuletaAlta'):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SOURCE, 'SM_Vesna_%s.glb' % part)
    task.destination_path = '%s/%s' % (ROOT, part)
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    meshes = []
    for path in library.list_assets(task.destination_path, True, False):
        asset = library.load_asset(path)
        if isinstance(asset, unreal.StaticMesh):
            meshes.append((path, asset))
    for path, mesh in meshes:
        for slot, entry in enumerate(mesh.get_editor_property('static_materials')):
            name = str(entry.get_editor_property('material_slot_name'))
            for original in ('madera_reciclada', 'cuero_cuerda', 'metal_reciclado'):
                if original in name:
                    mesh.set_material(slot, library.load_asset('/Game/Vesna/Props/' + original))
        box = mesh.get_bounding_box()
        log(part, path, 'min', box.min, 'max', box.max)
        library.save_asset(path, False)
    # los materiales que trae el GLB ya no se usan
    for path in library.list_assets(task.destination_path, True, False):
        if isinstance(library.load_asset(path), unreal.MaterialInterface):
            library.delete_asset(path)

original = library.load_asset('/Game/Vesna/Props/SM_MuletaVesna').get_bounding_box()
log('original min', original.min, 'max', original.max)
