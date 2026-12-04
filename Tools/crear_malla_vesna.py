# Crea /Game/Vesna/Mesh/SKM_Vesna: copia del maniqui sin la pierna derecha por debajo de medio muslo.
#
# Uso (editor cerrado):
#   UnrealEditor-Cmd <ruta>/ConfinesSalvajes.uproject -run=pythonscript
#     -script=<ruta>/Tools/crear_malla_vesna.py -EnablePlugins=GeometryScripting -nullrhi -unattended
import math
import unreal

SRC = '/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple'
DST = '/Game/Vesna/Mesh/SKM_Vesna'
CUT_Z = 69.0     # cadera a 95.5 cm, rodilla a 49.8
ROUND_Z = 9.0    # altura de la zona que se redondea sobre el corte
ROUND_TIP = 0.45  # radio en la punta del munon respecto al original

G = unreal
Query = G.GeometryScript_MeshQueries


def log(*args):
    unreal.log('VESNA ' + ' '.join(str(a) for a in args))


def out(result, index):
    return result[index] if isinstance(result, tuple) else result


source = unreal.load_asset(SRC)
body = unreal.DynamicMesh()
G.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
    source, body, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
log('triangulos originales', Query.get_num_triangle_i_ds(body))

# Separa la pierna derecha (x negativa, bajo la entrepierna) para cortarla sin tocar la izquierda
box = unreal.Box(min=unreal.Vector(-34, -40, -10), max=unreal.Vector(-0.05, 45, CUT_Z + 11))
selection = out(G.GeometryScript_MeshSelection.select_mesh_elements_in_box(
    body, box, unreal.GeometryScriptMeshSelectionType.TRIANGLES, False, 1), 1)
leg = unreal.DynamicMesh()
G.GeometryScript_MeshDecomposition.copy_mesh_selection_to_mesh(body, leg, selection, False, False)
G.GeometryScript_MeshEdits.delete_selected_triangles_from_mesh(body, selection)
log('pierna', Query.get_mesh_bounding_box(leg))

# El plano elimina el lado hacia el que apunta su normal: aqui, hacia abajo
frame = unreal.Transform(location=[0, 0, CUT_Z], rotation=unreal.Rotator(roll=180, pitch=0, yaw=0), scale=[1, 1, 1])
cut = unreal.GeometryScriptMeshPlaneCutOptions()
cut.fill_holes = True
cut.fill_spans = True
G.GeometryScript_MeshBooleans.apply_mesh_plane_cut(leg, frame, cut)
log('pierna cortada', Query.get_mesh_bounding_box(leg))

# Redondea el extremo estrechando los vertices cercanos al corte hacia el eje del muslo
result = Query.get_all_vertex_positions(leg, False)
parts = result if isinstance(result, tuple) else (result,)
vector_list = next(x for x in parts if isinstance(x, unreal.GeometryScriptVectorList))
positions = G.GeometryScript_List.convert_vector_list_to_array(vector_list)
points = {}
for v, position in enumerate(positions):
    check = Query.is_valid_vertex_id(leg, v)
    if check:
        points[v] = position
ring = [p for p in points.values() if p.z < CUT_Z + 1.0]
cx = (min(p.x for p in ring) + max(p.x for p in ring)) * 0.5
cy = (min(p.y for p in ring) + max(p.y for p in ring)) * 0.5
log('eje del munon', round(cx, 1), round(cy, 1), 'vertices', len(points))
for v, p in points.items():
    height = (p.z - CUT_Z) / ROUND_Z
    if height < 1.0:
        t = 1.0 - max(height, 0.0)
        scale = ROUND_TIP + (1.0 - ROUND_TIP) * math.sqrt(max(1.0 - t * t, 0.0))
        z = p.z - (1.0 - min(math.hypot(p.x - cx, p.y - cy) * scale / 7.0, 1.0)) * 2.5 * t * t
        G.GeometryScript_MeshEdits.set_vertex_position(
            leg, v, unreal.Vector(cx + (p.x - cx) * scale, cy + (p.y - cy) * scale, z), True)

G.GeometryScript_MeshEdits.append_mesh(body, leg, unreal.Transform())
log('triangulos finales', Query.get_num_triangle_i_ds(body), 'caja', Query.get_mesh_bounding_box(body))

if unreal.EditorAssetLibrary.does_asset_exist(DST):
    target = unreal.load_asset(DST)
else:
    target = unreal.EditorAssetLibrary.duplicate_asset(SRC, DST)

materials = [m.material_interface for m in source.materials]
options = unreal.GeometryScriptCopyMeshToAssetOptions()
options.enable_recompute_tangents = True
options.replace_materials = False
result = G.GeometryScript_AssetUtils.copy_mesh_to_skeletal_mesh(body, target, options, unreal.GeometryScriptMeshWriteLOD())
log('escritura', result[1] if isinstance(result, tuple) else result)
log('materiales', [str(m.material_slot_name) for m in target.materials], len(materials))
unreal.EditorAssetLibrary.save_loaded_asset(target, False)
log('guardado', DST)
