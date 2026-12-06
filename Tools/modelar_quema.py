# Modela en Blender lo de la quema del Hurgador (hato con brea, cabo, brasas, pedernal, eslabon,
# llamas, chispa y humo) y lo renderiza suelto, ardiendo y colgado de la mochila de Vesna.
# Uso, desde la raiz del proyecto:
#   /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup
#     --python-exit-code 1 --python Tools/modelar_quema.py -- Saved/Quema
# Para la escala usa Saved/VesnaModelo/vesna.blend (lo deja Tools/adaptar_vesna.py).
# Con la opcion "exportar" no renderiza: escribe un GLB por pieza en <salida>/export.
# Ejes: Z arriba, metros. El hato tiene el origen en su centro y el nudo hacia -X; el cabo sale
# de su nudo hacia -X; las llamas y el humo crecen hacia +Z desde su origen.
import os

HERE = os.path.dirname(os.path.abspath(__file__))
# Las piezas rigidas de varios colores y los materiales son los del Hurgador
with open(os.path.join(HERE, 'modelar_hurgador.py')) as source:
    exec(source.read().split('# ---------------------------------------------------------------- brazos')[0])

RAG = '4a3a2a'
RAG_DARK = '2b2119'
TAR = '0e0b09'
STICK = '8a6a45'
STICK_END = '3a2a1b'
TWINE = 'a8895c'
FLINT = '4b4f52'
FLINT_EDGE = '8b9093'
STEEL = '6f747a'
EMBER = 'ff5a10'
FLAME = 'ff6a0c'
FLAME_CORE = 'ffae1e'
SPARK = 'fff0b0'
SMOKE = '6e6964'
GLOW = {EMBER: 1.6, FLAME: 1.0, FLAME_CORE: 1.15, SPARK: 6.0}
GLOSSY = {TAR: 0.28, STEEL: 0.4, FLINT_EDGE: 0.35}

HALF = 0.13         # medio largo del hato
KNOT = -0.142       # donde se ata el cabo


def paint(obj):
    """Brillo de la brea y el acero, y luz propia del fuego."""
    for m in obj.data.materials:
        colour = m.name[2:]
        b = m.node_tree.nodes['Principled BSDF']
        if colour in GLOSSY:
            b.inputs['Roughness'].default_value = GLOSSY[colour]
            b.inputs['Specular IOR Level'].default_value = 0.5
        if colour == STEEL:
            b.inputs['Metallic'].default_value = 0.8
        if colour == SMOKE:
            b.inputs['Alpha'].default_value = 0.5
            m.surface_render_method = 'BLENDED'
        if colour in GLOW:
            b.inputs['Base Color'].default_value = (0, 0, 0, 1)
            b.inputs['Emission Color'].default_value = linear(colour)
            b.inputs['Emission Strength'].default_value = GLOW[colour]
    return obj


def build(piece):
    o = piece.build()
    # todo en facetas, como el resto
    o.data.polygons.foreach_set('use_smooth', [False] * len(o.data.polygons))
    return paint(o)


def bulk(x):
    """Radio del hato a lo largo: prieto en las ataduras y abultado entre ellas."""
    shape = [(-HALF, 0.020), (-0.112, 0.046), (-0.085, 0.040), (-0.045, 0.062), (0.000, 0.050),
             (0.045, 0.064), (0.080, 0.044), (0.108, 0.056), (HALF, 0.030)]
    for (a, u), (b, v) in zip(shape, shape[1:]):
        if x <= b:
            return u + (v - u) * max(0.0, x - a) / (b - a)
    return shape[-1][1]


def surface(x, angle, lift=0.0):
    wobble = 1 + 0.16 * noise.noise(Vector((x * 31, math.cos(angle) * 2.3, math.sin(angle) * 2.3)))
    r = bulk(x) * wobble + lift
    return Vector((x, math.cos(angle) * r, math.sin(angle) * r))


def bundle():
    p = Piece('Hato')
    xs = [-HALF + 2 * HALF * i / 18 for i in range(19)]
    sides = 11
    rings = [[surface(x, 2 * math.pi * i / sides + 2.1 * x) for i in range(sides)] for x in xs]
    shades = [RAG if noise.noise(Vector((k * 0.43, i * 0.77, 3.1))) > -0.05 else RAG_DARK
              for k in range(len(rings) - 1) for i in range(sides)] + [RAG_DARK, RAG_DARK]
    p.loft(rings, shades)
    # astillas metidas a lo largo, que asoman por los dos extremos
    for n in range(11):
        a = 2 * math.pi * n / 11 + random.uniform(-0.2, 0.2)
        r = random.uniform(0.012, 0.034)
        mid = Vector((0, math.cos(a) * r, math.sin(a) * r))
        lean = Vector((1, math.cos(a) * random.uniform(0.05, 0.16), math.sin(a) * random.uniform(0.05, 0.16)))
        far = mid + lean * random.uniform(0.145, 0.19)
        near = mid - Vector((lean.x, -lean.y * 0.3, -lean.z * 0.3)) * random.uniform(0.125, 0.14)
        w = random.uniform(0.0045, 0.0075)
        p.tube([near, mid, far - lean * 0.02], [w, w * 1.15, w * 0.9], STICK, 5)
        p.cone(far - lean * 0.022, far, w * 0.9, STICK_END, 5)
    # tres ataduras de cordel
    for x in (-0.085, 0.000, 0.080):
        for turn, shift in enumerate((-0.006, 0.006)):
            ring = [surface(x + shift + 0.004 * math.sin(a * 2 + turn), a, 0.004)
                    for a in (2 * math.pi * i / 14 for i in range(15))]
            p.tube(ring, [0.0042] * len(ring), TWINE, 5)
    # el nudo del cabo
    p.ball((KNOT, 0, 0), 0.016, 0.019, 0.019, TWINE, 8, 4)
    p.tube([(-0.108, 0.0, 0.044), (-0.130, 0, 0.022), (KNOT, 0, 0.012)], [0.0045] * 3, TWINE, 5)
    p.tube([(-0.108, 0.0, -0.044), (-0.130, 0, -0.022), (KNOT, 0, -0.012)], [0.0045] * 3, TWINE, 5)
    # pegotes de brea y goterones
    for n in range(24):
        x = random.uniform(-0.105, 0.115)
        a = random.uniform(0, 2 * math.pi)
        c = surface(x, a, -0.002)
        out = Vector((0, math.cos(a), math.sin(a)))
        u, v = Vector((1, 0, 0)), out.cross(Vector((1, 0, 0)))
        w, h = random.uniform(0.012, 0.026), random.uniform(0.009, 0.019)
        rim = [c + u * math.cos(b) * w + v * math.sin(b) * h - out * 0.003
               for b in (2 * math.pi * i / 7 for i in range(7))]
        p.add(rim + [c + out * 0.008], [(i, (i + 1) % 7, 7) for i in range(7)], TAR)
    # un jiron de trapo suelto
    flap = [surface(0.028, 4.35, 0.003), surface(0.070, 4.25, 0.003),
            Vector((0.068, -0.030, -0.082)), Vector((0.062, -0.040, -0.112))]
    p.add(flap + [v + Vector((0, -0.004, 0)) for v in flap],
          [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], RAG)
    return build(p)


def cord():
    """El cabo: dos ramales que salen del nudo y se cierran en una lazada para cogerlo."""
    p = Piece('Cabo')
    path = [(0.0, 0.004, 0), (-0.07, 0.007, 0), (-0.14, 0.010, 0), (-0.175, 0.030, 0), (-0.215, 0.034, 0),
            (-0.245, 0.016, 0), (-0.250, -0.006, 0), (-0.232, -0.030, 0), (-0.192, -0.034, 0),
            (-0.150, -0.014, 0), (-0.075, -0.008, 0), (0.0, -0.004, 0)]
    p.tube(path, [0.0048] * len(path), TWINE, 6)
    p.ball((-0.145, -0.002, 0), 0.013, 0.015, 0.009, TWINE, 7, 4)
    return build(p)


def embers(hato):
    """Grietas encendidas sobre el hato, cuando ya prende."""
    p = Piece('Brasas')
    skin = BVHTree.FromPolygons([v.co.copy() for v in hato.data.vertices], [list(f.vertices) for f in hato.data.polygons])

    def stick(point):
        """El punto de la superficie mas cercano, apenas por fuera."""
        at, normal, _, _ = skin.find_nearest(point)
        return at + normal * 0.0012

    for n in range(30):
        x = random.uniform(-0.11, 0.12)
        a = random.uniform(0, 2 * math.pi)
        c, out, _, _ = skin.find_nearest(surface(x, a, 0.002))
        u = Vector((1, random.uniform(-0.5, 0.5), random.uniform(-0.5, 0.5)))
        u = (u - out * u.dot(out)).normalized()
        v = out.cross(u).normalized()
        w, h = random.uniform(0.006, 0.018), random.uniform(0.0025, 0.006)
        p.add([stick(c + u * w), stick(c + v * h), stick(c - u * w), stick(c - v * h), c + out * 0.0035],
              [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], EMBER)
    return build(p)


def flint():
    p = Piece('Pedernal')
    rings = []
    for x, w, h in ((-0.030, 0.006, 0.004), (-0.021, 0.019, 0.011), (-0.002, 0.024, 0.013),
                    (0.017, 0.017, 0.008), (0.033, 0.004, 0.002)):
        rings.append([Vector((x + random.uniform(-0.004, 0.004), math.cos(a) * w * random.uniform(0.75, 1.2),
                              math.sin(a) * h * random.uniform(0.75, 1.2)))
                      for a in (2 * math.pi * i / 6 for i in range(6))])
    shades = [FLINT if random.random() > 0.28 else FLINT_EDGE for _ in range(24)] + [FLINT, FLINT_EDGE]
    p.loft(rings, shades)
    return build(p)


def steel():
    """Eslabon forjado en C: la barra de golpear y las dos volutas por donde se coge."""
    p = Piece('Eslabon')
    path = [(-0.020, 0, 0.012), (-0.030, 0, 0.022), (-0.043, 0, 0.018), (-0.046, 0, 0.004),
            (-0.040, 0, -0.012), (-0.022, 0, -0.019), (0.000, 0, -0.021), (0.022, 0, -0.019),
            (0.040, 0, -0.012), (0.046, 0, 0.004), (0.043, 0, 0.018), (0.030, 0, 0.022), (0.020, 0, 0.012)]
    radii = [0.0025, 0.0032, 0.004, 0.0045, 0.0052, 0.0065, 0.0072, 0.0065, 0.0052, 0.0045, 0.004,
             0.0032, 0.0025]
    p.tube(path, [r * 1.3 for r in radii], STEEL, 6, squash=0.8)
    return build(p)


def tongue(name, height, radius, colour, sway, twist, sides=6):
    """Una lengua de fuego: bulbo abajo y punta que se tuerce."""
    p = Piece(name)
    rings = []
    for k, (t, r) in enumerate(((0.0, 0.45), (0.12, 0.95), (0.28, 1.0), (0.48, 0.72), (0.68, 0.46),
                                (0.85, 0.24), (1.0, 0.02))):
        c = Vector((math.sin(t * math.pi * 1.5) * sway * t, math.sin(t * math.pi * 2.2) * sway * 0.6 * t,
                    t * height))
        rings.append([c + Vector((math.cos(a) * radius * r, math.sin(a) * radius * r * 0.75, 0))
                      for a in (2 * math.pi * i / sides + twist * t for i in range(sides))])
    p.loft(rings, colour)
    return build(p)


def spark():
    p = Piece('Chispa')
    p.add([(0.014, 0, 0), (-0.014, 0, 0), (0, 0.0022, 0), (0, -0.0022, 0), (0, 0, 0.0022), (0, 0, -0.0022)],
          [(0, 2, 4), (0, 4, 3), (0, 3, 5), (0, 5, 2), (1, 4, 2), (1, 3, 4), (1, 5, 3), (1, 2, 5)], SPARK)
    return build(p)


def puff():
    p = Piece('Humo')
    p.ball((0, 0, 0), 0.085, 0.09, 0.075, SMOKE, 9, 6)
    p.verts = [tuple(Vector(v) * (1 + 0.8 * noise.noise(Vector(v) * 19 + Vector((5.2, 1.3, 8.8))))) for v in p.verts]
    return build(p)


os.makedirs(OUT, exist_ok=True)
hato = bundle()
parts = {o.name: o for o in (hato, cord(), embers(hato), flint(), steel(),
                             tongue('Llama', 0.26, 0.052, FLAME, 0.035, 1.6),
                             tongue('LlamaCorta', 0.17, 0.045, FLAME, -0.030, -2.0),
                             tongue('LlamaDentro', 0.14, 0.027, FLAME_CORE, 0.018, 1.2),
                             spark(), puff())}

if EXPORT:
    folder = os.path.join(OUT, 'export')
    os.makedirs(folder, exist_ok=True)
    for o in parts.values():
        bpy.ops.object.select_all(action='DESELECT')
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.gltf(filepath=os.path.join(folder, 'SM_Quema_%s.glb' % o.name),
                                  export_format='GLB', use_selection=True)
        print('INFO exportada', o.name, len(o.data.polygons), 'caras')
    sys.exit(0)

for o in parts.values():
    o.hide_render = True

# ---------------------------------------------------------------- escena

with bpy.data.libraries.load(VESNA) as (src, dst):
    dst.objects = list(src.objects)
vesna = []
for o in dst.objects:
    if o.type in ('CAMERA', 'LIGHT') or o.name.startswith('suelo') or o.name in ('delantal', 'bolsillo'):
        continue
    scene.collection.objects.link(o)
    o.hide_render = False
    vesna.append(o)

world = bpy.data.worlds.new('w')
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes['Background']
bg.inputs['Color'].default_value = linear('b9b4a8')
bg.inputs['Strength'].default_value = 0.75
suns = []
for name, energy, rx, rz in (('sol', 2.8, 48, -35), ('relleno', 0.9, 70, 70), ('contra', 1.8, 60, 165)):
    l = bpy.data.lights.new(name, 'SUN')
    l.energy, l.angle = energy, math.radians(6)
    o = bpy.data.objects.new(name, l)
    scene.collection.objects.link(o)
    o.rotation_euler = (math.radians(rx), 0, math.radians(rz))
    suns.append(l)
ground = Piece('suelo_quema')
ground.add([(-30, -30, 0), (30, -30, 0), (30, 30, 0), (-30, 30, 0)], [(0, 1, 2, 3)], FLOOR)
floor = ground.build()
cam = bpy.data.objects.new('cam_quema', bpy.data.cameras.new('cam_quema'))
scene.collection.objects.link(cam)
scene.camera = cam
scene.render.engine = 'BLENDER_EEVEE'
scene.view_settings.view_transform = 'Standard'


def orbit(name, target, distance, yaw, pitch, lens=60, res=(1000, 800)):
    a, b = math.radians(yaw), math.radians(pitch)
    t = Vector(target)
    eye = t + Vector((math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b))) * distance
    cam.location = eye
    cam.rotation_euler = (t - eye).to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = lens
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.filepath = os.path.join(OUT, name + '.png')
    bpy.ops.render.render(write_still=True)


made = []


def put(name, at, x=(1, 0, 0), up=(0, 0, 1), scale=1.0):
    """Una copia de la pieza con su +X hacia 'x' y su +Z lo mas hacia 'up'."""
    o = parts[name].copy()
    scene.collection.objects.link(o)
    o.hide_render = False
    x = Vector(x).normalized()
    up = Vector(up)
    z = (up - x * up.dot(x)).normalized()
    o.matrix_world = Matrix.Translation(Vector(at)) @ Matrix((x, z.cross(x), z)).transposed().to_4x4() \
        @ Matrix.Scale(scale, 4)
    made.append(o)
    return o


def clear():
    for o in made:
        bpy.data.objects.remove(o)
    made.clear()


def show_vesna(on):
    for o in vesna:
        o.hide_render = not on


# 1. las piezas sueltas
show_vesna(False)
floor.hide_render = True
put('Hato', (-0.34, 0, 0.30))
put('Cabo', (-0.34 + KNOT, 0, 0.30), up=(0, -1, 0))
put('Hato', (0.16, 0, 0.30))
put('Brasas', (0.16, 0, 0.30))
put('Pedernal', (0.42, 0, 0.34), up=(0, -1, 0.3), scale=1.0)
put('Eslabon', (0.42, 0, 0.23), up=(0, 0, 1))
put('Llama', (-0.34, 0, -0.14))
put('LlamaCorta', (-0.18, 0, -0.14))
put('LlamaDentro', (-0.04, 0, -0.14))
put('Chispa', (0.13, 0, -0.06), x=(1, 0, 0.5))
put('Chispa', (0.17, 0, -0.01), x=(0.4, 0, 1))
put('Humo', (0.36, 0, -0.05))
orbit('quema_piezas', (-0.16, 0, 0.14), 2.85, -90, 6, lens=75, res=(1280, 800))
orbit('quema_hato', (-0.38, 0, 0.30), 1.0, -62, 24, lens=75)
clear()

# 2. el hato en el suelo, apagado y ardiendo
floor.hide_render = False


def lying(x):
    put('Hato', (x, 0, 0.064))
    put('Cabo', (x + KNOT, 0, 0.064), x=(1, 0, -0.27))


def burning(x):
    lying(x)
    put('Brasas', (x, 0, 0.064))
    for name, dx, dy, dz, s in (('Llama', -0.03, 0.0, 0.09, 1.0), ('LlamaCorta', 0.065, -0.015, 0.085, 1.05),
                                ('LlamaCorta', -0.09, 0.02, 0.07, 0.8), ('LlamaDentro', -0.015, -0.035, 0.09, 1.1),
                                ('LlamaDentro', 0.06, -0.045, 0.075, 0.8), ('Llama', 0.03, 0.035, 0.085, 0.8)):
        put(name, (x + dx, dy, dz), scale=s)
    for i, (dx, dz, s) in enumerate(((0.02, 0.43, 0.55), (-0.03, 0.56, 0.75), (0.04, 0.72, 0.95))):
        put('Humo', (x + dx, 0.02, dz), x=(1, 0.4 * i, 0.2), scale=s)


lying(-0.27)
burning(0.27)
orbit('quema_suelo', (0.0, 0, 0.22), 2.0, -72, 20, res=(1200, 800))
lamp = bpy.data.lights.new('fuego', 'POINT')
lamp.color, lamp.energy = (1.0, 0.42, 0.1), 6.0
fire = bpy.data.objects.new('fuego', lamp)
scene.collection.objects.link(fire)
fire.location = (0.27, -0.08, 0.22)
dim = [(l, l.energy) for l in suns]
for l, e in dim:
    l.energy = e * 0.25
bg.inputs['Strength'].default_value = 0.2
orbit('quema_penumbra', (0.0, 0, 0.22), 2.0, -72, 20, res=(1200, 800))
for l, e in dim:
    l.energy = e
bg.inputs['Strength'].default_value = 0.75
bpy.data.objects.remove(fire)
clear()

# 3. colgado del costado izquierdo de la mochila (el derecho lo ocupa la ballesta)
show_vesna(True)
LOOP = Vector((0.181, 0.230, 1.432))     # donde la lazada cuelga del palo de la manta
down = Vector((0.19, 0.02, -1.0)).normalized()
centre = LOOP + down * (0.25 - 0.006 - KNOT)
put('Cabo', centre + down * KNOT, x=down, up=(0.25, -1, 0.05))
put('Hato', centre, x=down, up=(0.1, 1, 0.1))
bpy.context.view_layer.update()
deps = bpy.context.evaluated_depsgraph_get()


def tree(o):
    e = o.evaluated_get(deps)
    me = e.to_mesh()
    v = [e.matrix_world @ x.co for x in me.vertices]
    f = [list(x.vertices) for x in me.polygons]
    e.to_mesh_clear()
    return BVHTree.FromPolygons(v, f)


hung = [tree(o) for o in made]
for o in vesna:
    if o.type == 'MESH':
        hits = sum(len(t.overlap(tree(o))) for t in hung)
        if hits:
            print('INFO el hato colgado corta', o.name, hits)
print('INFO hato colgado, centro', [round(v, 3) for v in centre], 'eje', [round(v, 3) for v in down])
orbit('quema_vesna_detras', (0.0, 0.1, 0.95), 4.4, 90, 8, lens=75, res=(800, 1000))
orbit('quema_vesna_izquierda', (0.0, 0.1, 0.95), 4.4, 8, 8, lens=75, res=(800, 1000))
orbit('quema_vesna_tres_cuartos', (0.0, 0.1, 1.0), 4.4, 50, 14, lens=75, res=(800, 1000))
orbit('quema_vesna_cerca', (0.15, 0.2, 1.22), 1.6, 56, 14, lens=75, res=(800, 800))
orbit('quema_vesna_frente', (0.0, 0.1, 0.95), 4.4, -78, 8, lens=75, res=(800, 1000))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'quema.blend'))
print('INFO listo')
