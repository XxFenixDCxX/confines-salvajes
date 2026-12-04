# Parte el concepto de la muleta (design/assets) en dos piezas rigidas de una muleta telescopica casera:
#   MuletaBaja: contera, fuste, collar de metal y cuna
#   MuletaAlta: travesano en T y el vastago que se esconde dentro del fuste, con su agarre de cuerda
# Uso, desde la raiz del proyecto:
#   /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup
#     --python-exit-code 1 --python Tools/muleta_telescopica.py -- Saved/VesnaModelo/export
# Metros, Z arriba. El agarre de la mano queda a 0.90 y la contera a -0.043 (VesnaStanceComponent::PlantCrutch)
import bpy, os, sys, math

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.abspath(sys.argv[sys.argv.index('--') + 1])
SPLIT_Z = 0.886   # de aqui arriba es el travesano
AXIS_X = 0.01     # eje del fuste, que viene algo torcido: el vastago cabe dentro en todo su recorrido

verts, faces, material = [], [], None
for line in open(os.path.join(ROOT, 'design', 'assets', 'muleta-vesna-concept.obj')):
    p = line.split()
    if not p:
        continue
    if p[0] == 'v':
        verts.append(tuple(map(float, p[1:4])))
    elif p[0] == 'usemtl':
        material = p[1]
    elif p[0] == 'f':
        faces.append(([int(a.split('/')[0]) - 1 for a in p[1:]], material))

COLOURS = {'madera_reciclada': (0.47, 0.33, 0.19), 'cuero_cuerda': (0.62, 0.49, 0.30), 'metal_reciclado': (0.55, 0.55, 0.58)}


def mat(name):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.diffuse_color = (*COLOURS[name], 1)
    return m


def prism(z0, z1, radius, name, x=AXIS_X, y=0.0, sides=8):
    """Barra de seccion octogonal con tapas."""
    v = [(x + radius * math.cos(2 * math.pi * i / sides), y + radius * math.sin(2 * math.pi * i / sides), z)
         for z in (z0, z1) for i in range(sides)]
    f = [[i, (i + 1) % sides, sides + (i + 1) % sides, sides + i] for i in range(sides)]
    f += [list(range(sides))[::-1], list(range(sides, 2 * sides))]
    return v, f, name


def block(centre, size, name):
    v = [tuple(c + s / 2 * k for c, s, k in zip(centre, size, (i, j, l))) for i in (-1, 1) for j in (-1, 1) for l in (-1, 1)]
    f = [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]]
    return v, f, name


def export(part, concept, extra):
    all_verts, all_faces = list(verts), [(f, m) for f, m in concept]
    for v, f, name in extra:
        base = len(all_verts)
        all_verts += v
        all_faces += [([base + i for i in face], name) for face in f]
    used = sorted({i for f, _ in all_faces for i in f})
    index = {old: new for new, old in enumerate(used)}
    mesh = bpy.data.meshes.new(part)
    mesh.from_pydata([all_verts[i] for i in used], [], [[index[i] for i in f] for f, _ in all_faces])
    names = list(COLOURS)
    for name in names:
        mesh.materials.append(mat(name))
    for polygon, (_, name) in zip(mesh.polygons, all_faces):
        polygon.material_index = names.index(name)
    mesh.uv_layers.new(name='UVMap')
    obj = bpy.data.objects.new(part, mesh)
    bpy.context.scene.collection.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, 'SM_Vesna_%s.glb' % part), export_format='GLB',
                              use_selection=True)
    zs = [v.co.z for v in mesh.vertices]
    print('INFO', part, len(mesh.polygons), 'caras, z', round(min(zs), 3), round(max(zs), 3))


bpy.ops.wm.read_factory_settings(use_empty=True)
os.makedirs(OUT, exist_ok=True)
top = [(f, m) for f, m in faces if min(verts[i][2] for i in f) >= SPLIT_Z]
bottom = [(f, m) for f, m in faces if min(verts[i][2] for i in f) < SPLIT_Z]
export('MuletaBaja', bottom, [
    prism(0.855, 0.892, 0.0235, 'metal_reciclado'),
    # la cuna que fija el vastago
    block((AXIS_X, 0.03, 0.872), (0.012, 0.022, 0.016), 'madera_reciclada'),
    block((AXIS_X, 0.043, 0.872), (0.018, 0.007, 0.024), 'cuero_cuerda'),
])
export('MuletaAlta', top, [
    prism(0.10, 0.895, 0.0125, 'madera_reciclada'),
    # agarre de la mano izquierda: sale del fuste al alargar la muleta
    prism(0.405, 0.525, 0.0155, 'cuero_cuerda'),
    prism(0.40, 0.408, 0.0155, 'metal_reciclado'),
    prism(0.522, 0.53, 0.0155, 'metal_reciclado'),
])
