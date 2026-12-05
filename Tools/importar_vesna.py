# Importa en /Game/Vesna/Modelo las piezas que exporta Tools/adaptar_vesna.py (opcion "exportar").
# Uso:
#   UnrealEditor-Cmd <ruta>/ConfinesSalvajes.uproject -run=pythonscript
#     -script=<ruta>/Tools/importar_vesna.py -EnablePlugins=SkeletalMeshModelingTools -unattended -nullrhi
import os
import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                      'VesnaModelo', 'export')
ROOT = '/Game/Vesna/Modelo'


def log(*args):
    unreal.log_warning('VESNA ' + ' '.join(str(a) for a in args))


library = unreal.EditorAssetLibrary
if library.does_directory_exist(ROOT):
    library.delete_directory(ROOT)

RIGID = ('Espada', 'Ballesta', 'Virote', 'Cuerda', 'BotaSuelta')
for part in ('Cuerpo', 'Huertos', 'Mercader', 'Bota', 'Pie') + RIGID:
    task = unreal.AssetImportTask()
    prefix = 'SM' if part in RIGID else 'SKM'
    task.filename = os.path.join(SOURCE, '%s_Vesna_%s.glb' % (prefix, part))
    task.destination_path = '%s/%s' % (ROOT, part)
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    unreal.InterchangeManager.get_interchange_manager_scripted().wait_until_all_tasks_done(False) \
        if hasattr(unreal.InterchangeManager.get_interchange_manager_scripted(), 'wait_until_all_tasks_done') else None
    for path in library.list_assets(task.destination_path, True, False):
        asset = library.load_asset(path)
        if isinstance(asset, (unreal.SkeletalMesh, unreal.StaticMesh, unreal.Skeleton)):
            log(part, asset.get_class().get_name(), path)
        if isinstance(asset, unreal.SkeletalMesh) and part == 'Cuerpo':
            modifier = unreal.SkeletonModifier()
            modifier.set_skeletal_mesh(asset)
            log('huesos', [str(n) for n in modifier.get_all_bone_names()][:12])
            for bone in ('root', 'pelvis', 'thigh_l', 'calf_l', 'foot_l', 'upperarm_r', 'hand_r', 'middle_01_r',
                         'index_01_r', 'pinky_01_r', 'Head'):
                t = modifier.get_bone_transform(bone, True)
                p, s = t.translation, t.scale3d
                log(bone, round(p.x, 2), round(p.y, 2), round(p.z, 2), 'escala', round(s.x, 3))
    library.save_directory(task.destination_path, False, True)
