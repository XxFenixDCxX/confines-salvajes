# Crea (o rehace) /Game/Pruebas/Lvl_Pruebas: suelo, luz, salida, blancos de pruebas, un muro, un poste que golpea,
# una madriguera con su Hurgador (la punta hacia la salida) y un punto de control de camino a ella.
# No toca ningún otro nivel. Uso:
#   UnrealEditor-Cmd <ruta>/ConfinesSalvajes.uproject -run=pythonscript
#     -script=<ruta>/Tools/crear_nivel_pruebas.py -unattended -nullrhi
import unreal

PATH = '/Game/Pruebas/Lvl_Pruebas'
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
library = unreal.EditorAssetLibrary


def log(*args):
    unreal.log_warning('PRUEBAS ' + ' '.join(str(a) for a in args))


if library.does_asset_exist(PATH):
    assert levels.load_level(PATH)
    actors.destroy_actors(actors.get_all_level_actors())
else:
    assert levels.new_level(PATH)


def spawn(kind, at, yaw=0.0, pitch=0.0, label=None):
    actor = actors.spawn_actor_from_class(kind, unreal.Vector(*at), unreal.Rotator(0.0, pitch, yaw))
    if label:
        actor.set_actor_label(label)
    return actor


def block(label, at, size, material):
    actor = spawn(unreal.StaticMeshActor, at, label=label)
    mesh = actor.static_mesh_component
    mesh.set_static_mesh(library.load_asset('/Game/LevelPrototyping/Meshes/SM_Cube'))
    mesh.set_material(0, library.load_asset('/Game/LevelPrototyping/Materials/' + material))
    box = mesh.static_mesh.get_bounding_box()
    full = box.max - box.min
    actor.set_actor_scale3d(unreal.Vector(size[0] / full.x, size[1] / full.y, size[2] / full.z))
    # el cubo no tiene el origen en el centro: se recoloca por sus límites
    middle, _ = actor.get_actor_bounds(False)
    actor.set_actor_location(unreal.Vector(*at) * 2.0 - middle, False, False)
    return actor


block('Suelo', (0, 0, -50), (4000, 4000, 100), 'MI_PrototypeGrid_Gray')
block('Muro', (150, 920, 110), (300, 40, 220), 'MI_PrototypeGrid_TopDark')
dummy = unreal.load_class(None, '/Script/ConfinesSalvajes.CSTrainingDummy')
spawn(dummy, (250, 0, 0), label='Blanco')
spawn(dummy, (700, -250, 0), label='BlancoLejos')
# de cara a la salida; avisa y barre a quien se ponga delante
post = unreal.load_class(None, '/Script/ConfinesSalvajes.CSStrikingPost')
spawn(post, (150, -650, 0), yaw=90.0, label='PosteQueGolpea')
# el Hurgador, con los surcos hacia la salida; el punto de control mira hacia él
hurgador = unreal.load_class(None, '/Script/ConfinesSalvajes.CSHurgador')
spawn(hurgador, (-700, 200, 0), label='Hurgador')
checkpoint = unreal.load_class(None, '/Script/ConfinesSalvajes.CSCheckpoint')
spawn(checkpoint, (-420, 80, 90), yaw=165.0, label='PuntoDeControl')
spawn(unreal.PlayerStart, (0, 0, 100), label='Salida')
sun = spawn(unreal.DirectionalLight, (0, 0, 800), yaw=35.0, pitch=-48.0, label='Sol')
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_editor_property('atmosphere_sun_light', True)
spawn(unreal.SkyAtmosphere, (0, 0, 0), label='Cielo')
sky = spawn(unreal.SkyLight, (0, 0, 600), label='LuzCielo')
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property('real_time_capture', True)
assert levels.save_current_level()
log('guardado', PATH, len(actors.get_all_level_actors()))
