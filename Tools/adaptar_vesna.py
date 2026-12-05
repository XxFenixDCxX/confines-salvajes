# Monta a Vesna en Blender a partir de las piezas CC0 de Quaternius (Standard) y
# renderiza sus dos aspectos. Uso, desde la raiz del proyecto:
#   /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup
#     --python-exit-code 1 --python Tools/adaptar_vesna.py -- Saved/Terceros Saved/VesnaModelo
# Ejes: Z arriba, delante -Y, derecha de Vesna -X. Unidades en metros.
import bpy, bmesh, sys, os, math
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC, OUT = (os.path.abspath(p) for p in sys.argv[sys.argv.index('--') + 1:][:2])
EXPORT = 'exportar' in sys.argv   # en vez de renderizar, escribe las piezas para Unreal
BASE = os.path.join(SRC, 'q-base', 'Universal Base Characters[Standard]')
OUTFIT = os.path.join(SRC, 'q-trajes', 'Modular Character Outfits - Fantasy[Standard]',
                      'Exports', 'glTF (Godot-Unreal)', 'Outfits', 'Female_Ranger.gltf')
HAIR = os.path.join(BASE, 'Hairstyles', 'Rigged to Head Bone', 'glTF (Godot -Unreal)')
BODY = os.path.join(BASE, 'Base Characters', 'Godot - UE', 'Superhero_Female_FullBody.gltf')

STUMP_Z = 0.70   # extremo del munon (rodilla a 0.535)
HEM_Z = 0.80     # bajo de la tunica
BELT_Z = 1.075

TUNIC = '8c7350'
TROUSER = '57483a'
LEATHER = '4a3222'
BOOT = '5a3c28'
WRAP = 'a08a68'
BLANKET = '6f6a55'
PACK = '6e5236'
RUST = '99452e'
METAL = '8d9092'
WOOD = '6b4a2b'
BOOK = '5b2f22'
CORD = 'c2a76d'
APRON = 'a39a78'


def rgb(h):
    return np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)], dtype=np.float32)


def linear(h):
    return tuple(float(((c + 0.055) / 1.055) ** 2.4 if c > 0.04045 else c / 12.92) for c in rgb(h)) + (1.0,)


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def load(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    for o in [o for o in new if o.type == 'MESH' and o.name.startswith('Icosphere')]:
        new.remove(o)
        bpy.data.objects.remove(o)
    return new


body_set = load(BODY)
RIG = next(o for o in body_set if o.type == 'ARMATURE')
outfit_set = load(OUTFIT)
hair_set = load(os.path.join(HAIR, 'Hair_Long.gltf'))
brow_set = load(os.path.join(HAIR, 'Eyebrows_Female.gltf'))


def adopt(objects):
    """Cuelga las mallas del esqueleto principal y borra los repetidos."""
    meshes = [o for o in objects if o.type == 'MESH']
    for o in meshes:
        world = o.matrix_world.copy()
        o.parent = RIG
        o.matrix_world = world
        for m in o.modifiers:
            if m.type == 'ARMATURE':
                m.object = RIG
    for o in objects:
        if o.type != 'MESH' and o != RIG:
            bpy.data.objects.remove(o)
    return meshes


body_meshes = adopt(body_set)
outfit = {o.name: o for o in adopt(outfit_set)}
hair = adopt(hair_set)
brows = adopt(brow_set)


def find(prefix):
    return next(o for n, o in outfit.items() if n == prefix)


for o in [o for o in body_meshes if o.name.startswith('Eyebrows')]:
    body_meshes.remove(o)
    bpy.data.objects.remove(o)
for name in ('Female_Ranger_Head_Hood', 'Female_Ranger_Acc_Pauldrons'):
    bpy.data.objects.remove(outfit.pop(name))

skin_mesh = next(o for o in body_meshes if o.name.startswith('Superhero'))


# ---------------------------------------------------------------- texturas

def pixels(image):
    a = np.empty(image.size[0] * image.size[1] * 4, dtype=np.float32)
    image.pixels.foreach_get(a)
    return a.reshape(image.size[1], image.size[0], 4)


def base_node(material):
    return next(n for n in material.node_tree.nodes
                if n.type == 'TEX_IMAGE' and n.image
                and ('BaseColor' in n.image.name or n.image.name.startswith('vesna_')))


def retexture(obj, func, tag, slot=0, size=2048):
    """Copia material y textura de la pieza para tenirla sin afectar a las demas."""
    mat = obj.material_slots[slot].material.copy()
    obj.material_slots[slot].material = mat
    node = base_node(mat)
    src = node.image.copy()
    if src.size[0] > size:
        src.scale(size, size)
    a = pixels(src)
    out = np.clip(func(a[..., :3]), 0, 1)
    orm = next((n.image for n in mat.node_tree.nodes
                if n.type == 'TEX_IMAGE' and n.image and 'ORM' in n.image.name), None)
    if orm:
        m = orm.copy()
        m.scale(src.size[0], src.size[1])
        metal = pixels(m)[..., 2] > 0.5
        bpy.data.images.remove(m)
        grey = np.clip(luma(a[..., :3]) * 0.85, 0, 1)[..., None] * np.array([0.93, 0.95, 0.97], dtype=np.float32)
        out = np.where(metal[..., None], grey, out)
    a[..., :3] = out
    img = bpy.data.images.new(tag, src.size[0], src.size[1], alpha=True)
    img.pixels.foreach_set(a.ravel())
    img.filepath_raw = os.path.join(OUT, 'texturas', tag + '.png')
    img.file_format = 'PNG'
    img.save()
    node.image = img
    bpy.data.images.remove(src)
    return mat


def luma(c):
    return c[..., 0] * 0.3 + c[..., 1] * 0.59 + c[..., 2] * 0.11


def tinted(c, colour, mask=None, contrast=1.0):
    """Pinta con 'colour' conservando el sombreado dibujado en la textura."""
    l = luma(c)
    sel = l[mask] if mask is not None else l
    ref = float(np.median(sel)) if sel.size else 0.5
    shade = np.clip(1 + (l / max(ref, 0.02) - 1) * 0.55 * contrast, 0.45, 1.6)
    return rgb(colour)[None, None, :] * shade[..., None]


def cloth(green_to, brown_to):
    def f(c):
        r, g, b = c[..., 0], c[..., 1], c[..., 2]
        spread = c.max(axis=2) - c.min(axis=2)
        green = (g >= r * 1.04) & (g > b)
        metal = (spread < 0.17) & (luma(c) > 0.32) & ~green
        out = tinted(c, brown_to, ~green & ~metal)
        out = np.where(green[..., None], tinted(c, green_to, green), out)
        grey = luma(c)[..., None] * np.array([0.92, 0.94, 0.96], dtype=np.float32)
        return np.where(metal[..., None], grey, out)
    return f


retexture(find('Female_Ranger_Body'), cloth(TUNIC, LEATHER), 'vesna_tunica')
retexture(find('Female_Ranger_Legs'), cloth(TROUSER, LEATHER), 'vesna_pantalon')
retexture(find('Female_Ranger_Feet'), cloth(WRAP, BOOT), 'vesna_botas')
for n in ('Female_Ranger_Body_Belt_1', 'Female_Ranger_Body_Belt_2', 'Female_Ranger_Arms_Bracer'):
    retexture(find(n), cloth(TUNIC, LEATHER), 'vesna_' + n[-7:].lower(), size=1024)
bpy.data.objects.remove(outfit.pop('Female_Ranger_Arms'))


def skin_tone(c):
    # sube la piel muy oscura del original a un moreno curtido
    mean = np.median(c.reshape(-1, 3), axis=0)
    gain = rgb('b0805f') / np.maximum(mean, 0.05)
    return c * (1 + (gain - 1) * 0.85)


skin_mat = retexture(skin_mesh, skin_tone, 'vesna_piel')
hair_mat = retexture(hair[0], lambda c: tinted(c, '452c1d', contrast=1.1), 'vesna_pelo', size=1024)
for o in brows:
    retexture(o, lambda c: tinted(c, '35221a'), 'vesna_cejas', size=512)


def paint_scar():
    """Cicatriz fina en el pomulo izquierdo, dibujada sobre la textura de la piel."""
    me = skin_mesh.data
    tree = BVHTree.FromPolygons([skin_mesh.matrix_world @ v.co for v in me.vertices],
                                [list(p.vertices) for p in me.polygons])
    uvs = me.uv_layers.active.data

    def uv_at(x, z):
        hit, _, index, _ = tree.ray_cast(Vector((x, -1, z)), Vector((0, 1, 0)))
        poly = me.polygons[index]
        pts = [skin_mesh.matrix_world @ me.vertices[i].co for i in poly.vertices]
        w = np.array([1 / max((hit - p).length, 1e-5) ** 2 for p in pts])
        w /= w.sum()
        return sum((uvs[li].uv * float(k) for li, k in zip(poly.loop_indices, w)), Vector((0, 0)))

    img = base_node(skin_mat).image
    a = pixels(img)
    h, w = a.shape[:2]
    path = [(0.026, 1.631), (0.037, 1.626), (0.043, 1.619), (0.051, 1.616)]
    for (x0, z0), (x1, z1) in zip(path, path[1:]):
        for t in np.linspace(0, 1, 40):
            uv = uv_at(x0 + (x1 - x0) * t, z0 + (z1 - z0) * t)
            cx, cy = int(uv.x % 1 * w), int((1 - (1 - uv.y)) % 1 * h)
            ys, xs = slice(max(cy - 3, 0), cy + 4), slice(max(cx - 3, 0), cx + 4)
            a[ys, xs, :3] = a[ys, xs, :3] * 0.2 + rgb('e0a594') * 0.8
    img.pixels.foreach_set(a.ravel())
    img.save()


paint_scar()


# ---------------------------------------------------------------- cuerpo

def keep_groups(obj, wanted, threshold=0.5):
    idx = {g.index for g in obj.vertex_groups if wanted(g.name)}
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    layer = bm.verts.layers.deform.active
    drop = [v for v in bm.verts if sum(w for i, w in v[layer].items() if i in idx) < threshold]
    bmesh.ops.delete(bm, geom=drop, context='VERTS')
    bm.to_mesh(obj.data)
    bm.free()


ARM = ('upperarm', 'lowerarm', 'hand', 'index', 'middle', 'ring', 'pinky', 'thumb')
arms = skin_mesh.copy()
arms.data = skin_mesh.data.copy()
arms.name = 'Vesna_brazos'
scene.collection.objects.link(arms)
keep_groups(arms, lambda n: n.startswith(ARM), 0.35)
# la pierna izquierda desnuda, de bajo la rodilla al pie: solo se ve cuando se descalza
BARE_Z = 0.50
bare = skin_mesh.copy()
bare.data = skin_mesh.data.copy()
bare.name = 'Vesna_pie'
scene.collection.objects.link(bare)
keep_groups(bare, lambda n: n in ('thigh_l', 'calf_l', 'calf_twist_01_l', 'foot_l', 'ball_l'))
bm = bmesh.new()
bm.from_mesh(bare.data)
mw = bare.matrix_world
bmesh.ops.delete(bm, geom=[v for v in bm.verts if (mw @ v.co).x < 0 or (mw @ v.co).z > BARE_Z], context='VERTS')
bm.to_mesh(bare.data)
bm.free()
keep_groups(skin_mesh, lambda n: n in ('Head', 'neck_01'))
skin_mesh.name = 'Vesna_cabeza'


def edit(obj, func):
    inv = obj.matrix_world.inverted()
    for v in obj.data.vertices:
        v.co = inv @ func(obj.matrix_world @ v.co)


def smooth(a, b, x):
    t = min(max((x - a) / (b - a), 0), 1)
    return t * t * (3 - 2 * t)


def slim(p):
    """Menuda y fibrosa: cadera y muslos mas estrechos y menos pecho."""
    p = p.copy()
    hips = smooth(0.62, 0.86, p.z) * (1 - smooth(1.02, 1.16, p.z))
    p.x *= 1 - 0.09 * hips
    p.y = 0.045 + (p.y - 0.045) * (1 - 0.10 * hips)
    bust = smooth(1.19, 1.29, p.z) * (1 - smooth(1.34, 1.43, p.z))
    if p.y < -0.04 and abs(p.x) < 0.17:
        p.y += (-0.04 - p.y) * 0.45 * bust
    return p


for n, o in outfit.items():
    if 'Arms' not in n:
        edit(o, slim)


# El faldon del chaleco original sobra bajo el cinturon: sin el, la cintura queda cenida
vest = find('Female_Ranger_Body')
bm = bmesh.new()
bm.from_mesh(vest.data)
bmesh.ops.delete(bm, geom=[v for v in bm.verts if (vest.matrix_world @ v.co).z < BELT_Z - 0.035], context='VERTS')
bm.to_mesh(vest.data)
bm.free()


def amputate():
    # fuera la bota derecha entera
    feet = find('Female_Ranger_Feet')
    bm = bmesh.new()
    bm.from_mesh(feet.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if (feet.matrix_world @ v.co).x < 0], context='VERTS')
    bm.to_mesh(feet.data)
    bm.free()
    # y el pantalon derecho cortado por encima de la rodilla
    legs = find('Female_Ranger_Legs')
    mw, inv = legs.matrix_world, legs.matrix_world.inverted()
    bm = bmesh.new()
    bm.from_mesh(legs.data)
    side = [f for f in bm.faces if (mw @ f.calc_center_median()).x < -0.012
            and (mw @ f.calc_center_median()).z < 0.86]
    geom = list({e for f in side for e in f.edges}) + list({v for f in side for v in f.verts}) + side
    res = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=inv @ Vector((0, 0, STUMP_Z)),
                                 plane_no=(inv.to_3x3() @ Vector((0, 0, 1))).normalized(), clear_inner=True)
    edges = [e for e in res['geom_cut'] if isinstance(e, bmesh.types.BMEdge)]
    ring = {v for e in edges for v in e.verts}
    pts = [mw @ v.co for v in ring]
    centre = sum(pts, Vector()) / len(pts)
    radius = sum((p - centre).length for p in pts) / len(pts)
    # cierra el extremo en cupula: la pernera doblada hacia dentro
    current = edges
    for scale, drop in ((0.86, 0.022), (0.58, 0.038), (0.22, 0.045)):
        new = bmesh.ops.extrude_edge_only(bm, edges=current)
        verts = [g for g in new['geom'] if isinstance(g, bmesh.types.BMVert)]
        for v in verts:
            p = mw @ v.co
            base = Vector((centre.x + (p.x - centre.x), centre.y + (p.y - centre.y), 0))
            d = Vector((base.x - centre.x, base.y - centre.y, 0))
            if d.length > 1e-6:
                d = d.normalized() * radius * scale
            v.co = inv @ Vector((centre.x + d.x, centre.y + d.y, STUMP_Z - drop))
        current = [g for g in new['geom'] if isinstance(g, bmesh.types.BMEdge)]
    bmesh.ops.contextual_create(bm, geom=current)
    bm.to_mesh(legs.data)
    bm.free()
    return centre, radius


stump, stump_r = amputate()

# Manga corta ajustada: una segunda piel sobre el hombro, con borde doblado
sleeve = arms.copy()
sleeve.data = arms.data.copy()
sleeve.name = 'Vesna_mangas'
scene.collection.objects.link(sleeve)
bm = bmesh.new()
bm.from_mesh(sleeve.data)
mw = sleeve.matrix_world
bmesh.ops.delete(bm, geom=[v for v in bm.verts if abs((mw @ v.co).x) > 0.285], context='VERTS')
bm.normal_update()
for v in bm.verts:
    v.co += v.normal * (0.009 / mw.to_scale().x)
bm.to_mesh(sleeve.data)
bm.free()


# ---------------------------------------------------------------- piezas propias

def material(name, colour, rough=0.85, metal=0.0):
    m = bpy.data.materials.get(name)
    if m:
        return m
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    s = m.node_tree.nodes['Principled BSDF']
    s.inputs['Base Color'].default_value = linear(colour)
    s.inputs['Roughness'].default_value = rough
    s.inputs['Metallic'].default_value = metal
    return m


COLLECTIONS = {}
for key in ('comun', 'huertos', 'mercader', 'bota', 'pie'):
    COLLECTIONS[key] = bpy.data.collections.new(key)
    scene.collection.children.link(COLLECTIONS[key])


def make(name, verts, faces, colour, group='comun', metal=0.0, bevel=0.0, soft=False):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    me.update()
    o = bpy.data.objects.new(name, me)
    COLLECTIONS[group].objects.link(o)
    me.materials.append(material('V_' + colour + ('_m' if metal else ''), colour, 0.45 if metal else 0.85, metal))
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    if bevel:
        m = o.modifiers.new('b', 'BEVEL')
        m.width, m.segments = bevel, 2
    if soft:
        for p in me.polygons:
            p.use_smooth = True
    return o


def box(name, centre, size, colour, group='comun', rot=None, **kw):
    c, s = Vector(centre), Vector(size) * 0.5
    r = rot or Matrix.Identity(3)
    v = [c + r @ Vector((s.x * i, s.y * j, s.z * k)) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)]
    f = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    return make(name, v, f, colour, group, **kw)


def tube(name, path, radius, colour, group='comun', sides=8, closed=False, **kw):
    path = [Vector(p) for p in path]
    radii = radius if isinstance(radius, (list, tuple)) else [radius] * len(path)
    verts, faces, normal = [], [], None
    n = len(path)
    for i, p in enumerate(path):
        a = path[(i - 1) % n] if closed or i else p
        b = path[(i + 1) % n] if closed or i < n - 1 else p
        t = (b - a).normalized()
        if normal is None:
            normal = t.orthogonal().normalized()
        normal = (normal - t * normal.dot(t)).normalized()
        side = t.cross(normal)
        for k in range(sides):
            q = 2 * math.pi * k / sides
            verts.append(p + (normal * math.cos(q) + side * math.sin(q)) * radii[i])
    for i in range(n if closed else n - 1):
        j = (i + 1) % n
        for k in range(sides):
            l = (k + 1) % sides
            faces.append((i * sides + k, i * sides + l, j * sides + l, j * sides + k))
    if not closed:
        faces.append(tuple(range(sides))[::-1])
        faces.append(tuple((n - 1) * sides + k for k in range(sides)))
    return make(name, verts, faces, colour, group, soft=sides > 6, **kw)


def weigh(obj, func):
    """Pesos de la pieza: func(punto) -> {hueso: peso}."""
    groups = {}
    for v in obj.data.vertices:
        for bone, w in func(obj.matrix_world @ v.co).items():
            if w > 0:
                if bone not in groups:
                    groups[bone] = obj.vertex_groups.new(name=bone)
                groups[bone].add([v.index], w, 'REPLACE')
    m = obj.modifiers.new('rig', 'ARMATURE')
    m.object = RIG
    obj.parent = RIG


def rigid(bone):
    return lambda p: {bone: 1.0}


sleeve.data.materials.clear()
sleeve.data.materials.append(material('V_' + TUNIC, TUNIC))
for poly in sleeve.data.polygons:
    poly.material_index = 0

# La bota izquierda y la pierna desnuda van en piezas aparte: el juego ensena una u otra
def move_to(obj, key):
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    COLLECTIONS[key].objects.link(obj)


boot = find('Female_Ranger_Feet')
move_to(boot, 'bota')
move_to(bare, 'pie')


def bare_cuff(z=0.452, sides=32):
    """La pernera remangada sobre la pantorrilla: sin la bota, cierra el hueco entre pantalon y pierna."""
    def tree(o):
        return BVHTree.FromPolygons([o.matrix_world @ v.co for v in o.data.vertices],
                                    [list(f.vertices) for f in o.data.polygons])
    skin, trousers = tree(bare), tree(find('Female_Ranger_Legs'))
    near = [bare.matrix_world @ v.co for v in bare.data.vertices]
    near = [p for p in near if abs(p.z - z) < 0.025]
    centre = Vector(((min(p.x for p in near) + max(p.x for p in near)) / 2,
                     (min(p.y for p in near) + max(p.y for p in near)) / 2, z))
    inner, outer = [], []
    for k in range(sides):
        q = 2 * math.pi * k / sides
        d = Vector((math.cos(q), math.sin(q), 0))
        hit = skin.ray_cast(centre, d)[0]
        r_skin = (hit - centre).length if hit else 0.05
        hit = trousers.ray_cast(centre + d * 0.14, -d, 0.14)[0]
        r_cloth = (hit - centre).length if hit else r_skin + 0.012
        r_cloth = min(max(r_cloth, r_skin + 0.006), r_skin + 0.03)
        inner.append(centre + d * (r_skin - 0.002))
        outer.append(centre + d * r_cloth)
    for k, dz in enumerate((0.0, 0.016)):
        weigh(tube('vuelta%d' % k, [p + Vector((0, 0, dz + 0.002 * math.sin(i * 0.9 + k * 2))) for i, p in enumerate(outer)],
                   0.0095, '4d3f32', group='pie', closed=True, sides=8), rigid('calf_l'))
    verts = [p + Vector((0, 0, 0.004)) for p in inner] + [p + Vector((0, 0, 0.004)) for p in outer]
    faces = [(i, (i + 1) % sides, sides + (i + 1) % sides, sides + i) for i in range(sides)]
    weigh(make('boca', verts, faces, '4d3f32', group='pie'), rigid('calf_l'))


def trim_trousers(z=0.45):
    """Recorta la pernera izquierda donde se remanga; lo de debajo quedaba escondido dentro de la bota."""
    legs = find('Female_Ranger_Legs')
    mw, inv = legs.matrix_world, legs.matrix_world.inverted()
    bm = bmesh.new()
    bm.from_mesh(legs.data)
    side = [f for f in bm.faces if (mw @ f.calc_center_median()).x > 0.012
            and (mw @ f.calc_center_median()).z < 0.56]
    geom = list({e for f in side for e in f.edges}) + list({v for f in side for v in f.verts}) + side
    bmesh.ops.bisect_plane(bm, geom=geom, plane_co=inv @ Vector((0, 0, z)),
                           plane_no=(inv.to_3x3() @ Vector((0, 0, 1))).normalized(), clear_inner=True)
    bm.to_mesh(legs.data)
    bm.free()


bare_cuff()
trim_trousers()

# Cordel que ata la pernera doblada
for k, dz in enumerate((0.018, 0.032)):
    ring = [(stump.x + math.cos(q) * (stump_r + 0.004), stump.y + math.sin(q) * (stump_r + 0.004),
             STUMP_Z + dz + 0.006 * math.sin(q * 2 + k)) for q in np.linspace(0, 2 * math.pi, 28)[:-1]]
    weigh(tube('cordel%d' % k, ring, 0.0045, CORD, closed=True, sides=6), rigid('thigh_r'))
for dx in (-0.012, 0.016):
    start = Vector((stump.x, stump.y - stump_r - 0.006, STUMP_Z + 0.024))
    weigh(tube('cabo', [start, start + Vector((dx, -0.012, -0.035)), start + Vector((dx * 2.4, -0.006, -0.075))],
               0.0038, CORD, sides=6), rigid('thigh_r'))


def cloud(*objects):
    out = []
    for o in objects:
        out += [o.matrix_world @ v.co for v in o.data.vertices]
    return out


torso = cloud(find('Female_Ranger_Legs'), find('Female_Ranger_Body'))
SIDES = 48


def outline(z, band=0.03, margin=0.012):
    """Contorno convexo del cuerpo a la altura z, por sectores alrededor del eje."""
    pts = [p for p in torso if abs(p.z - z) < band and abs(p.x) < 0.24]
    centre = Vector((0, 0.04, z))
    radii = []
    for k in range(SIDES):
        d = Vector((math.cos(2 * math.pi * k / SIDES), math.sin(2 * math.pi * k / SIDES), 0))
        radii.append(max((p - centre).dot(d) for p in pts) if pts else 0.1)
    return centre, radii, margin


def shell(z, grow=0.0, flare=0.0, previous=None):
    centre, support, margin = outline(z)
    ring, radii = [], []
    for k in range(SIDES):
        q = 2 * math.pi * k / SIDES
        d = Vector((math.cos(q), math.sin(q), 0))
        # distancia en la direccion d hasta la envolvente convexa (por funciones soporte)
        r = min(support[j] / math.cos(2 * math.pi * (j - k) / SIDES)
                for j in range(SIDES) if math.cos(2 * math.pi * (j - k) / SIDES) > 0.35)
        r += margin + grow
        if previous:
            r = max(r, previous[k] + flare)
        radii.append(r)
        ring.append(centre + d * r)
    return ring, radii


def bands(name, heights, colour, group='comun', grow=0.0, flare=0.0, thick=0.0, jag=0.0, arc=None):
    rings, radii = [], None
    for i, z in enumerate(heights):
        ring, radii = shell(z, grow, flare, radii if flare else None)
        if jag and i == len(heights) - 1:
            ring = [p + Vector((0, 0, jag * math.sin(k * 1.9) * math.cos(k * 0.7))) for k, p in enumerate(ring)]
        rings.append(ring)
    ks = list(range(SIDES + 1)) if arc is None else arc
    verts, faces = [], []
    for ring in rings:
        verts += [ring[k % SIDES] for k in ks]
    w = len(ks)
    for i in range(len(rings) - 1):
        for k in range(w - 1):
            faces.append((i * w + k, i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k))
    o = make(name, verts, faces, colour, group, soft=True)
    if thick:
        m = o.modifiers.new('s', 'SOLIDIFY')
        m.thickness, m.offset = thick, 0
    return o, rings


def skirt_weights(p):
    low = 1 - smooth(HEM_Z - 0.02, BELT_Z, p.z)
    right = 1 - smooth(-0.07, 0.07, p.x)
    return {'pelvis': 1 - 0.8 * low, 'thigh_r': 0.8 * low * right, 'thigh_l': 0.8 * low * (1 - right)}


heights = list(np.linspace(BELT_Z + 0.01, HEM_Z, 9))
tunic, tunic_rings = bands('faldon', heights, TUNIC, grow=0.004, flare=0.004, thick=0.006, jag=0.012)
weigh(tunic, skirt_weights)
hem = tube('dobladillo', tunic_rings[-2], 0.0035, LEATHER, closed=True, sides=6)
weigh(hem, skirt_weights)
belt, belt_rings = bands('cinturon', [BELT_Z + 0.024, BELT_Z, BELT_Z - 0.03], LEATHER, grow=0.008, thick=0.006)
weigh(belt, rigid('pelvis'))
front = min(belt_rings[1], key=lambda p: p.y)
weigh(box('hebilla', front + Vector((0, -0.008, 0)), (0.055, 0.012, 0.05), METAL, metal=0.8, bevel=0.004), rigid('pelvis'))
weigh(box('hebilla_hueco', front + Vector((0, -0.015, 0)), (0.03, 0.006, 0.028), LEATHER), rigid('pelvis'))


def on_skirt(k, row, lift=0.006):
    p = tunic_rings[row][k % SIDES]
    out = Vector((p.x, p.y - 0.04, 0)).normalized()
    return p + out * lift


def patch(name, k0, k1, r0, r1, colour):
    ks, rs = range(k0, k1 + 1), range(r0, r1 + 1)
    verts = [on_skirt(k, r, 0.007) for r in rs for k in ks]
    w = len(ks)
    faces = [(i * w + k, i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k)
             for i in range(len(rs) - 1) for k in range(w - 1)]
    o = make(name, verts, faces, colour, soft=True)
    weigh(o, skirt_weights)
    edge = [on_skirt(k, r0, 0.009) for k in ks] + [on_skirt(k1, r, 0.009) for r in rs][1:] + \
           [on_skirt(k, r1, 0.009) for k in reversed(ks)][1:] + [on_skirt(k0, r, 0.009) for r in reversed(rs)][1:-1]
    weigh(tube(name + '_hilo', edge, 0.0016, CORD, closed=True, sides=4), skirt_weights)


# sector 36 = delante (-Y); los menores caen a su derecha
patch('parche_a', 40, 43, 4, 6, BLANKET)
patch('parche_b', 21, 24, 3, 5, TROUSER)

# Panuelo rojo oxido
body_cloud = cloud(skin_mesh, find('Female_Ranger_Body'))


def neck_ring(z, grow):
    pts = [p for p in body_cloud if abs(p.z - z) < 0.012 and abs(p.x) < 0.075]
    c = Vector((0, (min(p.y for p in pts) + max(p.y for p in pts)) / 2, z))
    rx = max(abs(p.x) for p in pts) + grow
    ry = (max(p.y for p in pts) - min(p.y for p in pts)) / 2 + grow
    return [c + Vector((math.cos(q) * rx, math.sin(q) * ry, 0)) for q in np.linspace(0, 2 * math.pi, 24)[:-1]]


collar = neck_ring(1.505, 0.006)
collar = [p - Vector((0, 0, 0.022 * max(0, -(p.y - 0.02) / 0.07))) for p in collar]
weigh(tube('panuelo', collar, 0.016, RUST, closed=True), rigid('spine_03'))


def chest(x, z):
    pts = [p for p in body_cloud if abs(p.x - x) < 0.02 and abs(p.z - z) < 0.02]
    return Vector((x, min(p.y for p in pts) - 0.012, z))


tip = [chest(-0.052, 1.485), chest(0.0, 1.488), chest(0.052, 1.485),
       chest(-0.028, 1.44), chest(0.004, 1.438), chest(0.032, 1.44), chest(0.008, 1.385)]
weigh(make('panuelo_pico', tip, [(0, 1, 4, 3), (1, 2, 5, 4), (3, 4, 6), (4, 5, 6)], RUST, soft=True), rigid('spine_03'))

# ------------------------------ huertos: delantal
apron, apron_rings = bands('delantal', list(np.linspace(BELT_Z - 0.02, HEM_Z - 0.015, 7)), APRON, 'huertos',
                           grow=0.022, flare=0.004, thick=0.004, jag=0.006, arc=list(range(31, 42)))
weigh(apron, skirt_weights)
pocket = [apron_rings[r][k] + Vector((0, -0.007, 0)) for r in (2, 3, 4) for k in (33, 34, 35, 36)]
weigh(make('bolsillo', pocket, [(r * 4 + k, r * 4 + k + 1, r * 4 + k + 5, r * 4 + k + 4)
                                for r in range(2) for k in range(3)], WRAP, 'huertos', soft=True), skirt_weights)

# ------------------------------ mercader: mochila, armas y bestiario
M = 'mercader'
SPINE = rigid('spine_03')


def back(x, z):
    pts = [p for p in torso if abs(p.x - x) < 0.03 and abs(p.z - z) < 0.03]
    return max(p.y for p in pts) if pts else 0.15


Y0 = max(back(0, z) for z in (1.15, 1.25, 1.35, 1.42)) + 0.012


def pack(obj):
    weigh(obj, SPINE)
    return obj


pack(box('mochila', (0, Y0 + 0.085, 1.255), (0.27, 0.15, 0.34), PACK, M, bevel=0.035))
pack(box('tapa', (0, Y0 + 0.09, 1.40), (0.285, 0.17, 0.09), LEATHER, M, bevel=0.03))
pack(box('bolsillo_m', (0, Y0 + 0.172, 1.155), (0.17, 0.045, 0.12), PACK, M, bevel=0.018))
for x in (-0.075, 0.075):
    pack(box('correa', (x, Y0 + 0.18, 1.30), (0.022, 0.008, 0.22), LEATHER, M, bevel=0.002))
    pack(box('hebillita', (x, Y0 + 0.187, 1.34), (0.032, 0.008, 0.028), METAL, M, metal=0.8, bevel=0.002))
for x in (-0.15, 0.15):
    pack(tube('armazon', [(x, Y0 + 0.012, 1.02), (x, Y0 + 0.012, 1.52)], 0.012, WOOD, M))
for z in (1.06, 1.44):
    pack(tube('travesano', [(-0.165, Y0 + 0.012, z), (0.165, Y0 + 0.012, z)], 0.01, WOOD, M))
pack(tube('manta', [(-0.2, Y0 + 0.07, 1.505), (0.2, Y0 + 0.07, 1.505)], 0.058, BLANKET, M, sides=16))
for x in (-0.11, 0.11):
    ring = [(x, Y0 + 0.07 + math.cos(q) * 0.061, 1.505 + math.sin(q) * 0.061)
            for q in np.linspace(0, 2 * math.pi, 20)[:-1]]
    pack(tube('atadura', ring, 0.008, LEATHER, M, closed=True, sides=6))


def surface(x, z, direction):
    """Punto sobre el torso mirando desde delante (direction=1) o desde detras (-1)."""
    pts = [p for p in body_cloud if abs(p.x - x) < 0.022 and abs(p.z - z) < 0.022]
    if not pts:
        return None
    y = (min if direction > 0 else max)(p.y for p in pts)
    return Vector((x, y - 0.012 * direction, z))


for s in (-1, 1):
    path = [(s * 0.105, Y0 + 0.01, 1.43)]
    top = [p.z for p in cloud(find('Female_Ranger_Body'), sleeve) if abs(p.x - s * 0.105) < 0.02]
    path.append((s * 0.108, 0.05, max(top) + 0.012))
    for x, z in ((0.105, 1.40), (0.105, 1.33), (0.118, 1.27), (0.135, 1.21)):
        q = surface(s * x, z, 1)
        if q:
            path.append(q)
    path += [(s * 0.165, 0.04, 1.17), (s * 0.135, Y0 + 0.01, 1.12)]
    pack(tube('tirante', path, 0.012, LEATHER, M, sides=6))

# Espada en la vaina: de la cadera izquierda al hombro derecho, empunadura arriba
a, b = Vector((0.17, Y0 + 0.205, 0.93)), Vector((-0.165, Y0 + 0.16, 1.535))
d = (b - a).normalized()
# La vaina va girada sobre su eje como la mano que saca la espada (VesnaGait::Sheath); en Blender Y va al reves
side = Vector((-0.411, -0.864, -0.291))
side = (side - d * side.dot(d)).normalized()
rot = Matrix((side, d.cross(side), d)).transposed()
# Vaina abierta por un canto (-X): arriba son dos tapas de cuero y el canto cerrado, y la hoja desliza,
# se inclina y sale por el lado sin atravesar nada; abajo, donde nunca llega ladeada, va cerrada
length = (b - a).length
OPEN = 0.37   # largo del tramo abierto desde la boca


def sheath_part(name, x, y, z0, z1, size_x, size_y, bevel):
    pack(box(name, a + d * ((z0 + z1) / 2) + side * x + d.cross(side) * y, (size_x, size_y, z1 - z0),
             LEATHER, M, rot=rot, bevel=bevel))


sheath_part('vaina', 0, 0, 0, length - OPEN, 0.05, 0.024, 0.008)
for y in (-0.0097, 0.0097):
    sheath_part('tapa_vaina', 0, y, length - OPEN - 0.006, length, 0.05, 0.0046, 0.0015)
sheath_part('canto_vaina', 0.0228, 0, length - OPEN - 0.006, length, 0.0044, 0.024, 0.0015)
pack(box('contera', a + d * 0.02, (0.056, 0.03, 0.05), METAL, M, rot=rot, metal=0.8, bevel=0.006))
# ------------------------------ espada y ballesta
# Cada arma es una malla rigida modelada en el marco de la mano que la empuna (cm, ejes de Unreal:
# X contra los nudillos, Y palma, Z pulgar). El juego la pone en la mano o en la espalda; los puntos
# y marcos de la espalda deben coincidir con VesnaGait::Sheath
WEAPONS = {'Espada': [], 'Ballesta': [], 'Virote': [], 'Cuerda': []}


def local(p):
    """De centimetros en el marco del arma (Unreal) a metros en el de Blender."""
    return Vector((p[0], -p[1], p[2])) / 100


def part(weapon, obj):
    WEAPONS[weapon].append(obj)
    return obj


def slab(weapon, name, centre, size, colour, **kw):
    return part(weapon, box(name, local(centre), Vector(size) / 100, colour, M, **kw))


def rod(weapon, name, path, radius, colour, **kw):
    r = [v / 100 for v in radius] if isinstance(radius, list) else radius / 100
    return part(weapon, tube(name, [local(p) for p in path], r, colour, M, **kw))


IRON = '77726c'
# Espada corta de mercader: hierro mate, recta y mellada. Z hacia la punta
slab('Espada', 'guarda', (0, 0, 6.0), (15, 2.8, 2.2), METAL, metal=0.8, bevel=0.006)
rod('Espada', 'puno', [(0, 0, -5), (0, 0, 5.2)], 1.5, BOOT)
for i in range(5):
    rod('Espada', 'vuelta', [(0, 0, -3.8 + i * 1.9), (0, 0, -3.2 + i * 1.9)], 1.75, CORD)
rod('Espada', 'pomo', [(0, 0, -5), (0, 0, -6.3), (0, 0, -7.8)], [1.2, 2.5, 1.1], METAL, metal=0.8)
# hoja: secciones en rombo; las dos que se estrechan de un lado son las mellas
sections = ((6.8, -1.9, 1.9), (22, -1.85, 1.85), (24, -1.85, 1.3), (26, -1.85, 1.85), (41, -1.8, 1.8),
            (42.5, -1.25, 1.75), (44, -1.75, 1.75), (56, -1.7, 1.7))
blade, faces = [], []
for z, lo, hi in sections:
    blade += [local((lo, 0, z)), local((0, -0.42, z)), local((hi, 0, z)), local((0, 0.42, z))]
for i in range(len(sections) - 1):
    for k in range(4):
        faces.append((i * 4 + k, i * 4 + (k + 1) % 4, i * 4 + 4 + (k + 1) % 4, i * 4 + 4 + k))
tip, n = len(blade), (len(sections) - 1) * 4
blade.append(local((0, 0, 65)))
faces += [(n + k, n + (k + 1) % 4, tip) for k in range(4)] + [(3, 2, 1, 0)]
part('Espada', make('hoja', blade, faces, IRON, M, metal=0.75))

# Ballesta pequena para una mano: empunadura de pistola bajo la curena. -X hacia delante
rod('Ballesta', 'empunadura', [(1.2, 0, -5), (0, 0, 0), (-0.4, 0, 5)], [1.5, 1.6, 1.5], LEATHER)
slab('Ballesta', 'curena', (-11.5, 0, 6.8), (35, 4.2, 3.0), WOOD, bevel=0.008)
slab('Ballesta', 'culata', (7, 0, 7.0), (6, 4.6, 4.2), WOOD, bevel=0.012)
bow = [(-26 + 8.5 * (y / 17) ** 2, y, 6.6) for y in np.linspace(-17, 17, 15)]
rod('Ballesta', 'arco', bow, [0.9 + 0.8 * (1 - abs(i - 7) / 7) for i in range(15)], LEATHER)
# La cuerda va aparte: un tramo de 1 m que el juego estira de cada punta del arco a la nuez (VesnaGait::StringNock)
rod('Cuerda', 'cuerda', [(0, 0, 0), (0, 0, 100)], 0.25, CORD, sides=5)
slab('Ballesta', 'nuez', (-6, 0, 8.6), (2.8, 3.0, 1.8), METAL, metal=0.8, bevel=0.003)
rod('Ballesta', 'estribo', [(-29 - math.cos(q) * 3.8, math.sin(q) * 3.4, 6.6) for q in np.linspace(-1.9, 1.9, 12)],
    0.6, METAL, metal=0.8, sides=6)
slab('Ballesta', 'gatillo', (-2.9, 0, 3.6), (1.0, 1.0, 3.2), METAL, metal=0.8)

# Virote: origen en la culata, -X hacia la punta, como la ballesta
rod('Virote', 'astil', [(0, 0, 0), (-19, 0, 0)], 0.42, WOOD, sides=6)
rod('Virote', 'hierro', [(-19, 0, 0), (-20.2, 0, 0), (-23.5, 0, 0)], [0.5, 0.95, 0.05], IRON, metal=0.75, sides=4)
slab('Virote', 'pluma', (-3, 0, 0), (4.2, 0.18, 2.0), RUST)
slab('Virote', 'pluma_plana', (-3, 0, 0), (4.2, 2.0, 0.18), RUST)

# Gancho del cinturon, delante a la derecha: de el engancha la cuerda para tensar (VesnaGait::BeltHook)
mouth = min((p for p in belt_rings[1] if p.y < 0.04), key=lambda p: abs(p.x + 0.075))
weigh(box('placa_gancho', mouth + Vector((0, -0.007, 0)), (0.024, 0.008, 0.05), LEATHER, M, bevel=0.002), rigid('pelvis'))
weigh(tube('gancho', [mouth + Vector(v) for v in ((0, -0.010, 0.016), (0, -0.016, -0.018), (0, -0.026, -0.036),
                                                  (0, -0.040, -0.030), (0, -0.043, -0.012))], 0.0042, METAL, M,
           sides=6, metal=0.8), rigid('pelvis'))
hook = mouth + Vector((0, -0.030, -0.024))
print('INFO gancho', [round(hook.x * 100, 1), round(-hook.y * 100 + 7, 1), round(hook.z * 100, 1)])

# Tres virotes de repuesto en la correa izquierda, culata arriba: de ahi coge la mano al recargar
for k, dx in enumerate((-0.013, 0.0, 0.013)):
    top, low = surface(0.105 + dx, 1.39, 1), surface(0.118 + dx, 1.23, 1)
    top, low = top + Vector((0, -0.013, 0)), low + Vector((0, -0.013, 0))
    weigh(tube('repuesto%d' % k, [top, low], 0.0042, WOOD, M, sides=6), rigid('spine_03'))
    weigh(tube('repuesto_hierro%d' % k, [low, low + (low - top).normalized() * 0.025], [0.0075, 0.0006], METAL, M,
               sides=4, metal=0.8), rigid('spine_03'))
    weigh(box('repuesto_pluma%d' % k, top.lerp(low, 0.14), (0.003, 0.016, 0.036), RUST, M), rigid('spine_03'))
    if k == 1:
        print('INFO virotes', [round(top.x * 100, 1), round(-top.y * 100 + 7, 1), round(top.z * 100, 1)])
loop = surface(0.11, 1.30, 1) + Vector((0, -0.017, 0))
weigh(box('presilla', loop, (0.05, 0.014, 0.022), LEATHER, M, bevel=0.003), rigid('spine_03'))


def sheath(grip_ue, z_ue, x_ue):
    """Coloca en el mundo de Blender una malla modelada en el marco del arma."""
    z = Vector(z_ue).normalized()
    x = (Vector(x_ue) - z * z.dot(Vector(x_ue))).normalized()
    r = Matrix((x, z.cross(x), z)).transposed()
    flip = Matrix.Diagonal((1, -1, 1))
    # al exportar todo avanza 7 cm: aqui aun no
    return Matrix.Translation(flip @ (Vector(grip_ue) - Vector((0, 7, 0))) / 100) @ (flip @ r @ flip).to_4x4()


along_ue = Vector((d.x, -d.y, d.z))
grip_point = b + d * 0.072
sword_grip = Vector((grip_point.x * 100, -grip_point.y * 100 + 7, grip_point.z * 100))
print('INFO vaina espada', [round(v, 2) for v in sword_grip], [round(v, 3) for v in -along_ue],
      [round(v, 3) for v in side])
SHEATHS = {'Espada': sheath(sword_grip, -along_ue, (-0.411, 0.864, -0.291)),
           'Ballesta': sheath((-24.5, -19, 128), (1, 0, 0), (0, 0.5, 0.866))}
# correa de la que cuelga la ballesta en el costado derecho
pack(tube('colgador', [(-0.14, Y0 + 0.07, 1.43), (-0.19, 0.26, 1.43), (-0.2, 0.26, 1.34), (-0.15, Y0 + 0.07, 1.31)],
          0.008, LEATHER, M, sides=6))
bpy.context.view_layer.update()
for weapon, objs in WEAPONS.items():
    for o in objs:
        o['arma'] = weapon

# Bestiario colgado del cinturon, cadera izquierda
# (hacia delante, para que no tape la mano que lleva la muleta en modo arma)
hip = max(belt_rings[1], key=lambda p: p.x * 0.65 - p.y * 0.76)
out = Vector((hip.x, hip.y - 0.04, 0)).normalized()
along = out.cross(Vector((0, 0, 1))).normalized()
R = Matrix((along, out, Vector((0, 0, 1)))).transposed()
c = hip + out * 0.045 + Vector((0, 0, -0.14))
weigh(box('tapas', c, (0.11, 0.045, 0.15), BOOK, M, rot=R, bevel=0.006), skirt_weights)
weigh(box('hojas', c + along * 0.008, (0.104, 0.032, 0.14), 'd8ccae', M, rot=R), skirt_weights)
weigh(box('cinta', c + out * 0.025, (0.018, 0.006, 0.155), CORD, M, rot=R), skirt_weights)
for s in (-0.03, 0.03):
    weigh(tube('colgante', [c + along * s + Vector((0, 0, 0.07)), hip + along * s + out * 0.012],
               0.006, LEATHER, M, sides=6), skirt_weights)

# La capa de brazaletes solo la lleva de mercader
bracer = find('Female_Ranger_Arms_Bracer')
for col in list(bracer.users_collection):
    col.objects.unlink(bracer)
COLLECTIONS[M].objects.link(bracer)
# Sin la placa del dorso: va rigida con el antebrazo y, al doblar la muneca, queda como un bloque suelto
shape = bmesh.new()
shape.from_mesh(bracer.data)
to_local = bracer.matrix_world.inverted()
for s in (-1, 1):
    bmesh.ops.bisect_plane(shape, geom=shape.verts[:] + shape.edges[:] + shape.faces[:],
                           plane_co=to_local @ Vector((s * 0.622, 0, 0)),
                           plane_no=(to_local.to_3x3() @ Vector((s, 0, 0))).normalized(), clear_outer=True)
shape.to_mesh(bracer.data)
shape.free()

# Cinturones del traje original: sobran bajo el cinturon ancho
bpy.data.objects.remove(outfit.pop('Female_Ranger_Body_Belt_2'))


# ---------------------------------------------------------------- pose y muleta

def aim(bone, direction):
    bpy.context.view_layer.update()
    pb = RIG.pose.bones[bone]
    mw = RIG.matrix_world
    head, tail = mw @ pb.head, mw @ next(c for c in pb.children if c.name.startswith(('lowerarm', 'hand', 'middle'))).head
    q = (tail - head).rotation_difference(Vector(direction).normalized()).to_matrix().to_4x4()
    pb.matrix = mw.inverted() @ Matrix.Translation(head) @ q @ Matrix.Translation(-head) @ mw @ pb.matrix


def turn(bone, rotation):
    """Gira un hueso (y lo que cuelga de el) alrededor de su cabeza, en ejes del mundo."""
    bpy.context.view_layer.update()
    pb = RIG.pose.bones[bone]
    mw = RIG.matrix_world
    head = mw @ pb.head
    pb.matrix = mw.inverted() @ Matrix.Translation(head) @ rotation @ Matrix.Translation(-head) @ mw @ pb.matrix
    bpy.context.view_layer.update()


def heading(a, b):
    mw = RIG.matrix_world
    return (mw @ RIG.pose.bones[b].head - mw @ RIG.pose.bones[a].head).normalized()


DOWN = Vector((0, 0, -1))   # en la pose T las palmas miran al suelo


def toward(bone, child, target, deg):
    """Dobla el tramo bone->child hacia 'target' los grados indicados."""
    bpy.context.view_layer.update()
    axis = heading(bone, child).cross(target).normalized()
    turn(bone, Matrix.Rotation(math.radians(deg), 4, axis))


# Las manos se posan antes de bajar los brazos, con la palma aun mirando al suelo
CURL = {'r': {'index': (58, 78, 50), 'middle': (62, 82, 52), 'ring': (66, 84, 52), 'pinky': (70, 84, 50)},
        'l': {'index': (10, 16, 10), 'middle': (15, 22, 13), 'ring': (20, 27, 15), 'pinky': (25, 31, 17)}}
for side in 'lr':
    bpy.context.view_layer.update()
    ref = heading('middle_01_' + side, 'middle_02_' + side)
    for finger in ('index', 'ring', 'pinky'):
        # menos separacion entre dedos
        d = heading('%s_01_%s' % (finger, side), '%s_02_%s' % (finger, side))
        flat, goal = Vector((d.x, d.y, 0)), Vector((ref.x, ref.y, 0))
        q = flat.rotation_difference(goal)
        turn('%s_01_%s' % (finger, side), Matrix.Rotation(q.angle * 0.7 * (1 if q.axis.z > 0 else -1), 4, 'Z'))
    for finger, angles in CURL[side].items():
        for i, deg in enumerate(angles, 1):
            bone = '%s_%02d_%s' % (finger, i, side)
            child = '%s_%02d_%s' % (finger, i + 1, side) if i < 3 else '%s_04_leaf_%s' % (finger, side)
            toward(bone, child, DOWN, deg)
    if side == 'l':   # pulgar relajado, pegado a la mano
        index = heading('index_01_l', 'index_02_l')
        toward('thumb_01_l', 'thumb_02_l', index, 14)
        toward('thumb_01_l', 'thumb_02_l', DOWN, 6)
        toward('thumb_02_l', 'thumb_03_l', (index + DOWN).normalized(), 8)
        toward('thumb_03_l', 'thumb_04_leaf_l', (index + DOWN).normalized(), 10)
    # manos algo mas pequenas, acordes a una chica menuda
    RIG.pose.bones['hand_' + side].scale = RIG.pose.bones['hand_' + side].scale * 0.93

aim('upperarm_l', (0.22, 0.02, -1))
aim('lowerarm_l', (0.14, -0.14, -1))
aim('upperarm_r', (-0.30, 0.05, -1))
aim('lowerarm_r', (-0.12, -0.22, -1))
bpy.context.view_layer.update()

mw = RIG.matrix_world
hand = RIG.pose.bones['hand_r']
delta = (mw @ hand.matrix).to_quaternion() @ (mw @ hand.bone.matrix_local).to_quaternion().inverted()
palm = delta @ DOWN
knuckle = mw @ RIG.pose.bones['middle_01_r'].head


def circumcentre(a, b, c):
    u, v = b - a, c - a
    n = u.cross(v)
    return a + (n.cross(u) * v.length_squared + v.cross(n) * u.length_squared) / (2 * n.length_squared)


# el mango va en el hueco que cierran los dedos
holes = [circumcentre(*(mw @ RIG.pose.bones[f % finger].head
                        for f in ('%s_01_r', '%s_02_r', '%s_04_leaf_r'))) for finger in ('middle', 'ring')]
grip = (holes[0] + holes[1]) / 2 + heading('pinky_01_r', 'index_01_r') * 0.006
across = heading('pinky_01_r', 'index_01_r')
before = set(bpy.data.objects)
bpy.ops.wm.obj_import(filepath=os.path.join(ROOT, 'design', 'assets', 'muleta-vesna-concept.obj'))
crutch = [o for o in bpy.data.objects if o not in before]
bpy.context.view_layer.update()
pts = cloud(*crutch)
lo = Vector([min(p[i] for p in pts) for i in range(3)])
hi = Vector([max(p[i] for p in pts) for i in range(3)])
axis = max(range(3), key=lambda i: hi[i] - lo[i])
up = Vector([1 if i == axis else 0 for i in range(3)])
# el mango en T es el extremo mas ancho
other = [i for i in range(3) if i != axis]


def width(top):
    end = [p for p in pts if (p[axis] > hi[axis] - 0.05 * (hi[axis] - lo[axis]) if top
                               else p[axis] < lo[axis] + 0.05 * (hi[axis] - lo[axis]))]
    return max(max(p[i] for p in end) - min(p[i] for p in end) for i in other)


if width(False) > width(True):
    up = -up
tvals = [p.dot(up) for p in pts]
length = max(tvals) - min(tvals)
mid = (lo + hi) / 2
handle = mid + up * (max(tvals) - mid.dot(up) - length * 0.025)
tip_point = Vector((grip.x - 0.045, grip.y - 0.015, 0.004))
target = grip - tip_point
scale = target.length / (length * 0.965)
align = up.rotation_difference(target.normalized())
# centro del mango (el fuste esta torcido: no sirve el centro de toda la pieza)
for i in other:
    vals = [p[i] for p in pts if p.dot(up) > max(tvals) - 0.05 * length]
    handle[i] = (max(vals) + min(vals)) / 2
# gira la muleta sobre su eje para que el mango en T siga la linea de los nudillos
top = [p for p in pts if p.dot(up) > max(tvals) - 0.05 * length]
bar_axis = max(other, key=lambda i: max(p[i] for p in top) - min(p[i] for p in top))
shaft = target.normalized()
bar = align @ Vector([1 if i == bar_axis else 0 for i in range(3)])
bar = (bar - shaft * bar.dot(shaft)).normalized()
goal = (across - shaft * across.dot(shaft)).normalized()
if bar.dot(goal) < 0:
    bar = -bar
spin = bar.rotation_difference(goal)
M4 = Matrix.Translation(grip) @ (spin @ align).to_matrix().to_4x4() @ Matrix.Scale(scale, 4) @ Matrix.Translation(-handle)
for o in crutch:
    o.matrix_world = M4 @ o.matrix_world
    names = [s.material.name for s in o.material_slots]
    for i, n in enumerate(names):
        colour = METAL if 'metal' in n else (LEATHER if 'cuero' in n else WOOD)
        o.material_slots[i].material = material('V_' + colour, colour)


def point(bone, child, goal, amount=1.0):
    bpy.context.view_layer.update()
    mw = RIG.matrix_world
    d = (goal - mw @ RIG.pose.bones[bone].head).normalized()
    q = heading(bone, child).rotation_difference(d)
    turn(bone, Matrix.Rotation(q.angle * amount, 4, q.axis))


# el pulgar rodea el mango por el lado contrario al de los dedos
fingers = heading('hand_r', 'middle_01_r')
point('thumb_01_r', 'thumb_02_r', grip - fingers * 0.03 + across * 0.035, 0.75)
point('thumb_02_r', 'thumb_03_r', grip + palm * 0.012 - fingers * 0.018 + across * 0.025)
point('thumb_03_r', 'thumb_04_leaf_r', grip + palm * 0.024 + across * 0.008, 0.85)
bpy.context.view_layer.update()


def export_parts():
    """Fija la pose de las manos como pose de referencia (brazos en T) y escribe un GLB por pieza."""
    fingers_dir = heading('hand_r', 'middle_01_r')
    bar_dir = heading('pinky_01_r', 'index_01_r')
    x = -(fingers_dir - bar_dir * fingers_dir.dot(bar_dir)).normalized()
    y = (palm - bar_dir * palm.dot(bar_dir) - x * palm.dot(x)).normalized()
    local = grip - RIG.matrix_world @ RIG.pose.bones['hand_r'].head
    print('INFO GripOffset', [round(local.dot(a) * 100, 2) for a in (x, y, bar_dir)])
    for bone in ('upperarm_l', 'lowerarm_l', 'upperarm_r', 'lowerarm_r'):
        RIG.pose.bones[bone].matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()

    def group_of(o):
        if o.name in COLLECTIONS['huertos'].objects:
            return 'Huertos'
        if o.name in COLLECTIONS['mercader'].objects:
            return 'Mercader'
        if o.name in COLLECTIONS['bota'].objects:
            return 'Bota'
        if o.name in COLLECTIONS['pie'].objects:
            return 'Pie'
        return 'Cuerpo'

    meshes = [o for o in scene.objects if o.type == 'MESH' and any(m.type == 'ARMATURE' for m in o.modifiers)]
    groups = {o.name: group_of(o) for o in meshes}
    graph = bpy.context.evaluated_depsgraph_get()
    baked = {o.name: bpy.data.meshes.new_from_object(o.evaluated_get(graph), preserve_all_data_layers=True,
                                                     depsgraph=graph) for o in meshes}
    for o in meshes:
        o.modifiers.clear()
        o.data = baked[o.name]
    bpy.ops.object.select_all(action='DESELECT')
    RIG.select_set(True)
    bpy.context.view_layer.objects.active = RIG
    bpy.ops.object.mode_set(mode='POSE')
    bpy.ops.pose.armature_apply(selected=False)
    bpy.ops.object.mode_set(mode='OBJECT')
    # el maniqui tiene la pelvis 7 cm mas adelante: la marcha esta calculada para ese sitio
    worlds = {o.name: Matrix.Translation((0, -0.07, 0)) @ o.matrix_world.copy() for o in meshes}
    rig_world = Matrix.Translation((0, -0.07, 0)) @ RIG.matrix_world.copy()
    for o in meshes:
        o.parent = None
    RIG.matrix_world = rig_world
    bpy.ops.object.select_all(action='DESELECT')
    RIG.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for o in meshes:
        if o.data.users > 1:
            o.data = o.data.copy()
        o.data.transform(worlds[o.name])
        o.matrix_world = Matrix.Identity(4)
        o.parent = RIG
        o.modifiers.new('rig', 'ARMATURE').object = RIG
        for uv in o.data.uv_layers[:1]:
            uv.name = 'UVMap'

    # texturas contenidas: el repo es publico y van por LFS
    for image in bpy.data.images:
        limit = 1024 if ('Normal' in image.name or 'ORM' in image.name or 'Rough' in image.name) else 2048
        if max(image.size) > limit:
            image.scale(limit, limit)
            image.pack()

    folder = os.path.join(OUT, 'export')
    os.makedirs(folder, exist_ok=True)
    parts = {n: [o for o in meshes if groups[o.name] == n]
             for n in ('Cuerpo', 'Huertos', 'Mercader', 'Bota', 'Pie')}
    for name, part in parts.items():
        bpy.ops.object.select_all(action='DESELECT')
        for o in part:
            o.hide_set(False)
            o.select_set(True)
        bpy.context.view_layer.objects.active = part[0]
        if len(part) > 1:
            bpy.ops.object.join()
        joined = bpy.context.view_layer.objects.active
        joined.name = 'Vesna_' + name
        RIG.select_set(True)
        bpy.ops.export_scene.gltf(filepath=os.path.join(folder, 'SKM_Vesna_%s.glb' % name), export_format='GLB',
                                  use_selection=True, export_animations=False, export_morph=False)
        tris = sum(len(f.vertices) - 2 for f in joined.data.polygons)
        print('INFO pieza', name, len(part), 'objetos', tris, 'triangulos')

    # la bota suelta: la misma malla, rigida, con el origen en el tobillo
    worn = bpy.data.objects['Vesna_Bota']
    loose = bpy.data.objects.new('Vesna_BotaSuelta', worn.data.copy())
    scene.collection.objects.link(loose)
    ankle = RIG.data.bones['foot_l'].head_local.copy()
    loose.data.transform(Matrix.Translation(-ankle))
    loose.vertex_groups.clear()
    bpy.ops.object.select_all(action='DESELECT')
    loose.select_set(True)
    bpy.context.view_layer.objects.active = loose
    bpy.ops.export_scene.gltf(filepath=os.path.join(folder, 'SM_Vesna_BotaSuelta.glb'), export_format='GLB',
                              use_selection=True, export_animations=False, export_morph=False, export_skins=False)
    print('INFO tobillo', [round(v * 100, 2) for v in ankle],
          'suela', round(min(v.co.z for v in loose.data.vertices) * 100, 2))

    # las armas, rigidas y en su propio marco
    for name, objs in WEAPONS.items():
        bpy.ops.object.select_all(action='DESELECT')
        for o in objs:
            o.matrix_world = Matrix.Identity(4)
            o.hide_set(False)
            o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        bpy.ops.object.convert(target='MESH')
        bpy.ops.object.join()
        bpy.context.view_layer.objects.active.name = 'Vesna_' + name
        bpy.ops.export_scene.gltf(filepath=os.path.join(folder, 'SM_Vesna_%s.glb' % name), export_format='GLB',
                                  use_selection=True, export_animations=False, export_morph=False)
        print('INFO arma', name, len(objs), 'objetos')


if not EXPORT:
    for o in WEAPONS.pop('Virote') + WEAPONS.pop('Cuerda'):
        bpy.data.objects.remove(o)
    for weapon, objs in WEAPONS.items():
        for o in objs:
            o.matrix_world = SHEATHS[weapon] @ o.matrix_world

if EXPORT:
    export_parts()
    sys.exit(0)
print('INFO muleta', round(length, 3), 'escala', round(scale, 3), 'eje', axis, 'agarre', [round(v, 3) for v in grip])


# ---------------------------------------------------------------- render

world = bpy.data.worlds.new('w')
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes['Background']
bg.inputs['Color'].default_value = linear('b9b4a8')
bg.inputs['Strength'].default_value = 0.75
for name, energy, rx, rz in (('sol', 2.6, 55, -35), ('relleno', 0.9, 70, 70), ('contra', 2.0, 60, 165)):
    l = bpy.data.lights.new(name, 'SUN')
    l.energy, l.angle = energy, math.radians(8)
    o = bpy.data.objects.new(name, l)
    scene.collection.objects.link(o)
    o.rotation_euler = (math.radians(rx), 0, math.radians(rz))
floor = make('suelo', [(-6, -6, 0), (6, -6, 0), (6, 6, 0), (-6, 6, 0)], [(0, 1, 2, 3)], '8f8a7e')
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam'))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type = 'ORTHO'
scene.render.engine = 'BLENDER_EEVEE'
scene.view_settings.view_transform = 'Standard'


def shot(name, angle, scale=2.0, height=0.92, res=(600, 960)):
    a = math.radians(angle)
    pos = Vector((math.sin(a) * 6, -math.cos(a) * 6, height + 0.55))
    cam.location = pos
    cam.rotation_euler = (Vector((0, 0, height)) - pos).to_track_quat('-Z', 'Y').to_euler()
    cam.data.ortho_scale = scale
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.filepath = os.path.join(OUT, name + '.png')
    bpy.ops.render.render(write_still=True)


def look(kind, barefoot=False):
    for key in ('huertos', 'mercader'):
        COLLECTIONS[key].hide_render = key != kind
    COLLECTIONS['bota'].hide_render = barefoot
    COLLECTIONS['pie'].hide_render = not barefoot


for kind in ('mercader', 'huertos'):
    look(kind)
    for label, angle in (('frente', 0), ('tres_cuartos', -35), ('perfil_der', -90), ('espalda', 180), ('espalda_34', 145)):
        shot(kind + '_' + label, angle)
    shot(kind + '_cara', -20, 0.52, 1.56, (600, 600))
    shot(kind + '_cara_izq', 40, 0.52, 1.56, (600, 600))
    shot(kind + '_cadera', -30, 0.85, 0.85, (600, 600))

def detail(name, angle, target, scale, lift=0.55, res=(600, 700)):
    a = math.radians(angle)
    pos = Vector(target) + Vector((math.sin(a) * 6, -math.cos(a) * 6, 6 * lift))
    cam.location = pos
    cam.rotation_euler = (Vector(target) - pos).to_track_quat('-Z', 'Y').to_euler()
    cam.data.ortho_scale = scale
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.filepath = os.path.join(OUT, name + '.png')
    bpy.ops.render.render(write_still=True)


# descalza, y la pierna de cerca por todos los lados
for barefoot, label in ((False, 'calzada'), (True, 'descalza')):
    look('mercader', barefoot)
    shot(label + '_entera', -35)
    for side, angle, lift in (('frente', 0, 0.1), ('dentro', -80, 0.15), ('fuera', 80, 0.15), ('detras', 180, 0.15),
                              ('arriba', 35, 1.2)):
        detail('%s_%s' % (label, side), angle, (0.11, 0.02, 0.27), 0.68, lift)
# la bota suelta, de pie en el suelo junto a ella
look('mercader', True)
loose = boot.copy()
loose.data = boot.data.copy()
loose.name = 'bota_suelta'
scene.collection.objects.link(loose)
loose.modifiers.clear()
loose.parent = None
loose.matrix_world = Matrix.Translation((0.34, -0.05, 0)) @ boot.matrix_world
for side, angle, lift in (('frente', 0, 0.15), ('lado', 75, 0.35), ('boca', 20, 1.6)):
    detail('suelta_%s' % side, angle, (0.45, -0.02, 0.25), 0.7, lift)
shot('suelta_entera', -20, 2.0, 0.92)
bpy.data.objects.remove(loose)
look('mercader')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'vesna.blend'))
print('INFO listo')
