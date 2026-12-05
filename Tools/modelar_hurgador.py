# Modela en Blender la madriguera y el Hurgador (piezas rigidas, para animarlas por codigo)
# y los renderiza en varias posturas junto a Vesna. Uso, desde la raiz del proyecto:
#   /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup
#     --python-exit-code 1 --python Tools/modelar_hurgador.py -- Saved/Hurgador
# Para la escala usa Saved/VesnaModelo/vesna.blend (lo deja Tools/adaptar_vesna.py).
# Con la opcion "exportar" no renderiza: escribe un GLB por pieza en <salida>/export
# (los importa Tools/importar_hurgador.py).
# Ejes: Z arriba. Unidades en metros. Cada pieza tiene el origen en su articulacion,
# se alarga hacia +X y su lomo mira a +Z.
import bpy, bmesh, sys, os, math, random
from mathutils import Vector, Matrix, noise
from mathutils.bvhtree import BVHTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.abspath(sys.argv[sys.argv.index('--') + 1])
EXPORT = 'exportar' in sys.argv
VESNA = os.path.join(ROOT, 'Saved', 'VesnaModelo', 'vesna.blend')

SKIN = 'a38476'
BELLY = 'bfa391'
PLATE = '45342a'
PLATE_LIGHT = '65503c'
HORN = '31261e'
TIP = 'cdbd9d'
NOSE = 'b4857a'
MAW = '5e2c27'
EARTH = '7c6047'
EARTH_LIGHT = '8f7253'
EARTH_DARK = '503b2a'
PIT = '2a1e15'
HOLE = '0d0906'
FLOOR = '8f8a7e'

ARM = 1.05          # brazo
FORE = 1.05         # antebrazo
CURL_X = 0.18       # centro del aro del garfio, desde la muneca
CURL = 0.155        # radio del aro
LENGTH, WIDTH = 2.2, 1.4
FURROW = 3.0

random.seed(7)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def linear(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(((v + 0.055) / 1.055) ** 2.4 if v > 0.04045 else v / 12.92 for v in c) + (1.0,)


MATERIALS = {}


def material(colour, rough=0.85):
    if colour not in MATERIALS:
        m = bpy.data.materials.new('h_' + colour)
        m.use_nodes = True
        b = m.node_tree.nodes['Principled BSDF']
        b.inputs['Base Color'].default_value = linear(colour)
        b.inputs['Roughness'].default_value = rough
        b.inputs['Specular IOR Level'].default_value = 0.25
        MATERIALS[colour] = m
    return MATERIALS[colour]


class Piece:
    """Una pieza rigida: malla con varios colores y el origen en su articulacion."""

    def __init__(self, name):
        self.name, self.verts, self.faces, self.colours = name, [], [], []

    def add(self, verts, faces, colour):
        base = len(self.verts)
        self.verts += [tuple(v) for v in verts]
        self.faces += [[base + i for i in f] for f in faces]
        self.colours += [colour if isinstance(colour, str) else colour[n] for n in range(len(faces))]

    def loft(self, rings, colour, caps=True):
        n = len(rings[0])
        verts = [v for r in rings for v in r]
        faces = [(k * n + i, k * n + (i + 1) % n, (k + 1) * n + (i + 1) % n, (k + 1) * n + i)
                 for k in range(len(rings) - 1) for i in range(n)]
        if caps:
            faces.append(tuple(reversed(range(n))))
            faces.append(tuple((len(rings) - 1) * n + i for i in range(n)))
        self.add(verts, faces, colour)

    def tube(self, path, radii, colour, sides=10, squash=1.0):
        path = [Vector(p) for p in path]
        rings, side = [], None
        for k, p in enumerate(path):
            t = (path[min(k + 1, len(path) - 1)] - path[max(k - 1, 0)]).normalized()
            if side is None:
                side = t.orthogonal().normalized() if abs(t.y) > 0.9 else Vector((0, 1, 0))
            side = (side - t * side.dot(t)).normalized()
            up = t.cross(side).normalized()
            r = radii[k]
            rings.append([p + side * math.cos(a) * r + up * math.sin(a) * r * squash
                          for a in (2 * math.pi * i / sides for i in range(sides))])
        self.loft(rings, colour)

    def body(self, stations, colour, sides=12, belly=None):
        """Seccion eliptica a lo largo de X: (x, medio ancho, medio alto, z del centro)."""
        rings = [[Vector((x, math.cos(a) * w, z + math.sin(a) * h))
                  for a in (2 * math.pi * (i + 0.5) / sides for i in range(sides))]
                 for x, w, h, z in stations]
        n = len(self.faces)
        self.loft(rings, colour)
        if belly:
            for f in range(n, len(self.faces)):
                if sum(self.verts[i][2] for i in self.faces[f]) / len(self.faces[f]) < \
                        min(s[3] for s in stations) - 0.35 * min(s[2] for s in stations):
                    self.colours[f] = belly

    def plate(self, x0, x1, w0, w1, h0, h1, z0, z1, colour, arc=(15, 165), lift=0.018, sides=10,
              back=False, point=0.55, shape=None):
        """Placa del lomo en escudo: el borde libre (el de delante, o el de atras con
        'back') se levanta, acaba en pico arriba y se recoge en los costados."""
        rows, span = 6, x1 - x0
        outer, inner = [], []
        for k in range(rows + 1):
            t = k / rows
            o, n = [], []
            for i in range(sides + 1):
                u = i / sides
                a = math.radians(arc[0] + (arc[1] - arc[0]) * u)
                side = abs(2 * u - 1)
                free = (1 - t) if back else t               # 1 en el borde libre
                shift = (point * (0.35 - side ** 1.6) * span) * free ** 2 * (-1 if back else 1)
                x = x0 + span * t + shift
                # con 'shape' la placa sigue el bulto que tapa, para que no asome la piel
                w, h, z = shape(x) if shape else (w0 + (w1 - w0) * t, h0 + (h1 - h0) * t, z0 + (z1 - z0) * t)
                grow = lift * (0.35 + 1.4 * free ** 1.5) * (1 - 0.45 * side ** 3)
                ridge = 0.22 * lift * max(0.0, 1 - side * 4)
                o.append(Vector((x, math.cos(a) * (w + grow), z + math.sin(a) * (h + grow + ridge))))
                n.append(Vector((x, math.cos(a) * (w - 0.01), z + math.sin(a) * (h - 0.01))))
            outer.append(o)
            inner.append(n)
        self.loft([o + n[::-1] for o, n in zip(outer, inner)], colour)

    def cone(self, base, tip, radius, colour, sides=6):
        base, tip = Vector(base), Vector(tip)
        self.tube([base, base.lerp(tip, 0.55), tip], [radius, radius * 0.55, radius * 0.05], colour, sides)

    def ball(self, centre, rx, ry, rz, colour, sides=10, rows=6):
        c = Vector(centre)
        rings = []
        for k in range(rows + 1):
            b = math.radians(-86 + 172 * k / rows)
            rings.append([c + Vector((math.sin(b) * rx, math.cos(b) * math.cos(a) * ry,
                                      math.cos(b) * math.sin(a) * rz))
                          for a in (2 * math.pi * i / sides for i in range(sides))])
        self.loft(rings, colour)

    def build(self):
        me = bpy.data.meshes.new(self.name)
        me.from_pydata(self.verts, [], self.faces)
        order = sorted(set(self.colours))
        for c in order:
            me.materials.append(material(c, 0.55 if c in (HORN, TIP, NOSE, MAW) else 0.85))
        for p, c in zip(me.polygons, self.colours):
            p.material_index = order.index(c)
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(me)
        bm.free()
        me.shade_smooth()
        me.set_sharp_from_angle(angle=math.radians(38))
        o = bpy.data.objects.new(self.name, me)
        scene.collection.objects.link(o)
        return o


# ---------------------------------------------------------------- brazos

def limb(name, length, r0, r1, spurs):
    p = Piece(name)
    shape = [(0.0, 0.80), (0.08, 1.12), (0.24, 1.30), (0.45, 0.98), (0.70, 0.74), (0.88, 0.76), (1.0, 0.90)]

    def radius(t):
        return r0 + (r1 - r0) * min(max(t, 0), 1)

    def swell(t):
        for (a, u), (b, v) in zip(shape, shape[1:]):
            if t <= b:
                return u + (v - u) * (t - a) / (b - a)
        return shape[-1][1]

    def girth(x):
        t = min(max(x / length, 0), 1)
        r = radius(t) * swell(t)
        return r * 0.94, r, 0.006 * math.sin(math.pi * t)

    p.body([(t * length, *girth(t * length)) for t, _ in shape], SKIN, belly=BELLY)
    for k, (a, b) in enumerate(((0.07, 0.36), (0.32, 0.58), (0.64, 0.97))):
        p.plate(a * length, b * length, 0, 0, 0, 0, 0, 0, PLATE if k != 1 else PLATE_LIGHT,
                arc=(22, 158), lift=0.017 + 0.003 * k, point=0.45, shape=girth)
    for k in range(spurs):
        t = 0.24 + 0.17 * k
        h = radius(t) * swell(t) + 0.012
        size = 1 - 0.18 * k
        p.cone((t * length + 0.02, 0, h), (t * length - 0.12 * size, 0, h + 0.085 * size), 0.024 * size, HORN)
    # nudo de la articulacion, con su pico hacia atras
    p.ball((0, 0, 0), r0 * 1.02, r0 * 1.12, r0 * 1.12, PLATE)
    p.cone((0, 0, r0 * 0.7), (-0.13, 0, r0 * 1.9), r0 * 0.45, HORN)
    return p.build()


def hook_path():
    pts = [(0.0, 0, 0), (CURL_X * 0.5, 0, 0.006)]
    for i in range(13):
        a = math.radians(232 * i / 12)
        pts.append((CURL_X + CURL * math.sin(a), 0, -CURL + CURL * math.cos(a)))
    return pts


def hook():
    p = Piece('Garfio')
    pts = hook_path()
    n = len(pts)
    radii = [0.064, 0.054] + [0.052 - 0.049 * (i / 12) ** 1.5 for i in range(13)]
    p.tube(pts[:n - 3], radii[:n - 3], HORN, 10, squash=0.82)
    p.tube(pts[n - 4:], radii[n - 4:], TIP, 10, squash=0.82)
    p.ball((0, 0, 0), 0.068, 0.082, 0.062, PLATE)
    p.plate(-0.02, 0.15, 0.072, 0.05, 0.064, 0.05, 0.0, 0.006, PLATE_LIGHT, lift=0.012)
    # unas cortas a los lados de la muneca, para escarbar y agarrarse al suelo
    for side in (-1, 1):
        base = Vector((0.015, side * 0.062, -0.006))
        mid = base + Vector((0.075, side * 0.04, -0.012))
        p.tube([base, mid, mid + Vector((0.055, side * 0.004, -0.045))], [0.024, 0.015, 0.002], HORN, 7)
    # dientes en la cara de dentro: lo que se clava en la bota
    for i in (3, 5, 7):
        a = math.radians(232 * i / 12)
        inward = Vector((-math.sin(a), 0, -math.cos(a)))
        base = Vector((CURL_X + CURL * math.sin(a), 0, -CURL + CURL * math.cos(a))) + inward * radii[i + 2] * 0.6
        p.cone(base, base + inward * 0.032, 0.012, TIP, 5)
    return p.build()


def pincer():
    """Garfio menor, con su eje en el origen: cierra el aro por detras del tobillo."""
    p = Piece('Pinza')
    pts = [(0, 0, 0), (-0.016, 0, -0.060), (-0.011, 0, -0.118), (0.016, 0, -0.168), (0.056, 0, -0.200)]
    radii = [0.030, 0.026, 0.021, 0.014, 0.002]
    p.tube(pts[:4], radii[:4], HORN, 8)
    p.tube(pts[3:], radii[3:], TIP, 8)
    p.ball((0, 0, 0), 0.036, 0.04, 0.036, PLATE)
    return p.build()


PINCER_AT = Vector((0.035, 0, -0.045))


# ---------------------------------------------------------------- cabeza

HEAD = [(0.00, 0.150, 0.140, 0.000), (0.10, 0.220, 0.170, 0.012), (0.25, 0.250, 0.150, 0.014),
        (0.40, 0.205, 0.105, 0.000), (0.54, 0.145, 0.074, -0.012), (0.66, 0.108, 0.062, -0.012),
        (0.71, 0.092, 0.056, -0.008)]


def station(x):
    for a, b in zip(HEAD, HEAD[1:]):
        if a[0] <= x <= b[0]:
            t = (x - a[0]) / (b[0] - a[0])
            return [a[i] + (b[i] - a[i]) * t for i in range(4)]
    return list(HEAD[0] if x < 0 else HEAD[-1])


def head():
    p = Piece('Cabeza')
    # la mitad de arriba: la panza queda plana para que cierre la mandibula
    rings = []
    for x, w, h, z in HEAD:
        ring = []
        for i in range(14):
            a = 2 * math.pi * i / 14
            s = math.sin(a)
            ring.append(Vector((x, math.cos(a) * w, z + (s * h if s > 0 else s * h * 0.34))))
        rings.append(ring)
    p.loft(rings, SKIN)
    # tres escudos: nuca, craneo y la pala del morro; sin sitio para ojos
    for x0, x1, colour, lift, point, arc in ((-0.03, 0.17, PLATE, 0.028, 0.5, (4, 176)),
                                             (0.15, 0.40, PLATE_LIGHT, 0.026, 0.65, (8, 172)),
                                             (0.38, 0.62, PLATE, 0.018, 0.75, (16, 164))):
        p.plate(x0, x1, 0, 0, 0, 0, 0, 0, colour, arc=arc, lift=lift, sides=14,
                back=True, point=point, shape=lambda x: station(x)[1:])
    # cejas sin ojos: dos rebordes que apartan la tierra
    for side in (-1, 1):
        pts = []
        for x, ang in ((0.50, 62), (0.36, 48), (0.22, 36), (0.08, 34)):
            s = station(x)
            a = math.radians(90 - side * (90 - ang))
            pts.append(Vector((x, math.cos(a) * (s[1] + 0.028), s[3] + math.sin(a) * (s[2] + 0.028))))
        p.tube(pts, [0.006, 0.022, 0.030, 0.016], HORN, 7, squash=0.7)
        p.cone(pts[3], pts[3] + Vector((-0.065, side * 0.045, 0.035)), 0.026, HORN)
    # quilla para escarbar
    for x, size in ((0.14, 1.0), (0.34, 0.8), (0.52, 0.5)):
        s = station(x)
        p.cone((x + 0.02, 0, s[3] + s[2] + 0.012), (x - 0.10 * size, 0, s[3] + s[2] + 0.03 + 0.07 * size),
               0.034 * size, HORN)
    # morro: almohadilla rodeada de dedos de carne, con lo que nota la piel
    tip = HEAD[-1]
    centre = Vector((0.718, 0, tip[3] + 0.004))
    p.ball(centre, 0.038, 0.080, 0.052, NOSE, 14, 8)
    for i in range(14):
        a = 2 * math.pi * (i + 0.5) / 14
        ring = Vector((0, math.cos(a) * 0.076, math.sin(a) * 0.050))
        long = (0.105 if i % 2 else 0.075) * (1.0 if math.sin(a) > -0.5 else 0.65)
        spread = Vector((0, math.cos(a), math.sin(a)))
        base = centre + ring + Vector((0.006, 0, 0))
        mid = base + (Vector((0.9, 0, 0)) + spread * 0.55).normalized() * long * 0.55
        end = mid + (Vector((0.8, 0, 0)) + spread * (0.9 if i % 3 else 0.25)).normalized() * long * 0.5
        p.tube([base, mid, end], [0.0155, 0.011, 0.0045], NOSE, 6)
    for y, z in ((-0.028, 0.012), (0.028, 0.012), (0.0, -0.016)):
        p.ball(centre + Vector((0.034, y, z)), 0.008, 0.012, 0.012, MAW, 8, 4)
    # cerdas
    for side in (-1, 1):
        for x, drop, long in ((0.62, -0.5, 0.17), (0.54, -0.15, 0.15)):
            s = station(x)
            base = Vector((x, side * s[1] * 0.97, s[3] + 0.002))
            mid = base + Vector((0.45, side * 0.8, drop * 0.4)).normalized() * long * 0.55
            end = mid + Vector((0.75, side * 0.35, drop)).normalized() * long * 0.55
            p.tube([base, mid, end], [0.0065, 0.0045, 0.0012], BELLY, 5)
    # encia y dientes de arriba
    for side in (-1, 1):
        for k in range(8):
            x = 0.22 + 0.06 * k
            s = station(x)
            base = Vector((x, side * s[1] * 0.80, s[3] - s[2] * 0.22))
            p.cone(base, base + Vector((-0.008, side * 0.006, -0.040 - 0.012 * (k % 2))), 0.012, TIP, 5)
    p.ball((0.0, 0, 0), 0.13, 0.15, 0.13, PLATE)
    return p.build()


JAW_AT = Vector((0.12, 0, -0.045))


def jaw():
    """Mandibula, con la bisagra en el origen."""
    p = Piece('Mandibula')
    stations = [(0.0, 0.160, 0.065, -0.025), (0.14, 0.180, 0.078, -0.040), (0.30, 0.135, 0.060, -0.030),
                (0.45, 0.092, 0.042, -0.016), (0.53, 0.062, 0.028, -0.006)]
    rings = []
    for x, w, h, z in stations:
        ring = []
        for i in range(14):
            a = 2 * math.pi * i / 14
            s = math.sin(a)
            ring.append(Vector((x, math.cos(a) * w, z + (s * h * 0.25 if s > 0 else s * h))))
        rings.append(ring)
    p.loft(rings, BELLY)
    for side in (-1, 1):
        p.tube([(0.0, side * 0.158, -0.036), (0.15, side * 0.176, -0.052), (0.31, side * 0.132, -0.040),
                (0.47, side * 0.078, -0.018)], [0.030, 0.032, 0.022, 0.006], PLATE_LIGHT, 7, squash=0.75)
    p.tube([(0.03, 0, -0.012), (0.22, 0, -0.016), (0.42, 0, -0.006), (0.50, 0, -0.003)],
           [0.070, 0.075, 0.045, 0.012], MAW, 10, squash=0.22)
    for side in (-1, 1):
        for k in range(7):
            x = 0.12 + 0.063 * k
            w = 0.155 + (0.06 - 0.155) * max(0, (x - 0.12) / 0.42)
            base = Vector((x, side * w * 0.84, -0.022 + 0.014 * (x / 0.54)))
            p.cone(base, base + Vector((-0.006, side * 0.006, 0.032 + 0.012 * ((k + 1) % 2))), 0.011, TIP, 5)
    return p.build()


NECK = 0.34


def neck():
    p = Piece('Cuello')
    p.body([(-0.03, 0.14, 0.13, 0), (0.08, 0.185, 0.165, 0), (0.22, 0.175, 0.155, 0), (NECK + 0.04, 0.13, 0.12, 0)],
           SKIN, 14, belly=BELLY)
    p.plate(0.0, 0.20, 0.168, 0.182, 0.150, 0.162, 0, 0, PLATE, arc=(14, 166), lift=0.022, sides=12, back=True)
    p.plate(0.19, 0.37, 0.178, 0.140, 0.158, 0.128, 0, 0, PLATE_LIGHT, arc=(26, 154), lift=0.02, sides=12, back=True)
    p.cone((0.12, 0, 0.19), (0.015, 0, 0.275), 0.032, HORN)
    return p.build()


# ---------------------------------------------------------------- madriguera

def teardrop(t, scale=1.0):
    """Contorno en lagrima, con la punta hacia +X."""
    x = math.cos(t) * LENGTH / 2
    y = math.sin(t) * math.sin(t / 2) ** 1.0 * (WIDTH / 2) / 0.7698
    return Vector((x * scale, y * scale, 0))


def rough(v, amount, freq=7.0):
    return noise.noise(v * freq + Vector((11.3, 4.1, 7.7))) * amount


def burrow():
    p = Piece('Madriguera')
    steps = 96
    # perfil del aro: (desplazamiento hacia fuera, altura)
    profile = [(0.20, 0.000), (0.14, 0.030), (0.065, 0.100), (0.015, 0.125), (-0.045, 0.118),
               (-0.085, 0.085), (-0.115, 0.040), (-0.135, 0.004)]
    shades = [EARTH, EARTH, EARTH_LIGHT, EARTH_LIGHT, EARTH, EARTH_DARK, EARTH_DARK]
    rings = []
    for i in range(steps):
        t = 2 * math.pi * i / steps
        c = teardrop(t)
        tangent = teardrop(t + 0.01) - teardrop(t - 0.01)
        out = Vector((tangent.y, -tangent.x, 0)).normalized()
        if out.dot(c) < 0:
            out = -out
        if tangent.length < 1e-6 or i == 0:
            out = Vector((1, 0, 0))
        # en la punta el aro se abre: por ahi entran los surcos
        notch = max(0.0, 1 - abs(c.y) / 0.34) if c.x > 0.55 else 0.0
        ring = []
        for d, z in profile:
            q = c + out * d
            ring.append(q + Vector((rough(q, 0.045, 5), rough(q + Vector((3, 0, 0)), 0.045, 5),
                                    z * (1 - 0.8 * notch) * (1 + rough(c, 0.75, 3.1)) + (rough(q, 0.03, 11) if z > 0.02 else 0))))
        rings.append(ring)
    n = len(profile)
    verts = [v for r in rings for v in r]
    faces, colours = [], []
    for i in range(steps):
        j = (i + 1) % steps
        for k in range(n - 1):
            faces.append((i * n + k, j * n + k, j * n + k + 1, i * n + k + 1))
            colours.append(shades[k])
    p.add(verts, faces, colours)
    # la boca: bajadas cada vez mas oscuras, a ras de suelo para no tener que agujerearlo
    levels = [(1.0, 0.004, PIT), (0.80, 0.006, PIT), (0.66, 0.007, HOLE), (0.0, 0.008, HOLE)]
    for (s0, z0, colour), (s1, z1, _) in zip(levels, levels[1:]):
        verts, faces = [], []
        for i in range(steps):
            t = 2 * math.pi * i / steps
            c = teardrop(t)
            inner = c * max(0.0, 1 - 0.125 / max(c.length, 0.2))
            wob = 1 + rough(c, 0.10, 3)
            verts.append(inner * (s0 * (wob if s0 < 1 else 1)) + Vector((0, 0, z0)))
            verts.append(inner * (s1 * wob) + Vector((0, 0, z1)))
        for i in range(steps):
            j = (i + 1) % steps
            faces.append((2 * i, 2 * j, 2 * j + 1, 2 * i + 1))
        p.add(verts, faces, colour)
    # surcos: tierra levantada a los lados de una raya apisonada que muere en la boca
    for y0, y1, bend, length, w in ((0.03, 0.06, 0.05, FURROW, 0.075), (-0.13, -0.62, -0.10, FURROW * 0.9, 0.062),
                                    (0.15, 0.70, 0.13, FURROW * 0.8, 0.056)):
        start = Vector((LENGTH / 2 - 0.12, y0, 0))
        end = Vector((LENGTH / 2 + length - 0.12, y1, 0))
        pts = []
        for k in range(31):
            t = k / 30
            q = start.lerp(end, t)
            q.y += math.sin(t * math.pi) * bend + rough(q, 0.035, 2.3)
            pts.append(q)
        rings = []
        phase = random.uniform(0, 20)
        for k, q in enumerate(pts):
            t = k / 30
            lumps = [0.35 + 1.3 * abs(noise.noise(Vector((t * 11 + phase, side_id * 5.3, 0.4)))) * 1.6
                     for side_id in (0, 1)]
            wide = w * (1 + 0.55 * noise.noise(Vector((t * 7 + phase, 2.2, 9.1))))
            tangent = (pts[min(k + 1, 30)] - pts[max(k - 1, 0)]).normalized()
            side = Vector((-tangent.y, tangent.x, 0))
            fade = min(1.0, (1 - t) * 2.4) * (0.75 + 0.25 * min(1, t * 6))
            section = [(-2.0, 0.0), (-1.35, 0.034), (-0.8, 0.012), (0.0, 0.005), (0.8, 0.012), (1.35, 0.034), (2.0, 0.0)]
            ring = []
            for s, z in section:
                high = z * fade * (lumps[s > 0] if abs(s) > 0.5 else 1)
                jag = rough(q + side * s * 0.3, 0.55, 13) if abs(s) > 1 else rough(q + side * s, 0.2, 9)
                ring.append(q + side * (s + jag * 1.6) * wide * (0.2 + 0.8 * fade) +
                            Vector((0, 0, max(0.0015, high + (rough(q + side * s, 0.01, 21) if z > 0.02 else 0)))))
            rings.append(ring)
        # tierra suelta a los lados y aranazos de lo que se llevo
        for _ in range(int(26 * length / FURROW)):
            t = random.uniform(0.04, 0.9)
            k = int(t * 30)
            tangent = (pts[k + 1] - pts[k]).normalized()
            side = Vector((-tangent.y, tangent.x, 0))
            sz = random.uniform(0.008, 0.028) * (1 - 0.6 * t)
            centre = pts[k] + side * random.choice((-1, 1)) * w * random.uniform(1.7, 3.1)
            p.ball(centre + Vector((0, 0, sz * 0.4)), sz, sz * random.uniform(0.7, 1.4), sz * 0.7,
                   random.choice((EARTH, EARTH_DARK, EARTH_LIGHT)), 5, 3)
        for _ in range(5):
            k = random.randint(2, 24)
            tangent = (pts[k + 4] - pts[k]).normalized()
            side = Vector((-tangent.y, tangent.x, 0))
            off = side * random.choice((-1, 1)) * w * random.uniform(2.1, 3.4)
            for n in range(random.randint(2, 4)):
                a = pts[k] + off + side * n * 0.028
                b = a + tangent * random.uniform(0.10, 0.24)
                p.add([a, a.lerp(b, 0.5) + side * 0.007, b, a.lerp(b, 0.5) - side * 0.007],
                      [(0, 1, 2, 3)], EARTH_DARK)
                for v in range(len(p.verts) - 4, len(p.verts)):
                    p.verts[v] = (p.verts[v][0], p.verts[v][1], 0.003)
        verts = [v for r in rings for v in r]
        faces, colours = [], []
        for k in range(30):
            for s in range(6):
                faces.append((k * 7 + s, (k + 1) * 7 + s, (k + 1) * 7 + s + 1, k * 7 + s + 1))
                colours.append([EARTH, EARTH_LIGHT, EARTH_DARK, EARTH_DARK, EARTH_LIGHT, EARTH][s])
        p.add(verts, faces, colours)
    # terrones
    for _ in range(70):
        t = random.uniform(0, 2 * math.pi)
        c = teardrop(t, random.uniform(1.12, 1.45))
        if c.x > 0.7 and abs(c.y) < 0.5:
            continue
        s = random.uniform(0.012, 0.045)
        centre = c + Vector((random.uniform(-0.06, 0.06), random.uniform(-0.06, 0.06), s * 0.35))
        p.ball(centre, s, s * random.uniform(0.7, 1.3), s * 0.65, random.choice((EARTH, EARTH_DARK, EARTH_LIGHT)), 5, 3)
    return p.build()


# ---------------------------------------------------------------- posturas

def frame(x, up):
    x = Vector(x).normalized()
    up = Vector(up)
    z = (up - x * up.dot(x)).normalized()
    y = z.cross(x)
    return Matrix((x, y, z)).transposed().to_4x4()


def place(obj, at, x, up=(0, 0, 1)):
    obj.matrix_world = Matrix.Translation(Vector(at)) @ frame(x, up)


def reach(shoulder, wrist, pole):
    shoulder, wrist = Vector(shoulder), Vector(wrist)
    d = wrist - shoulder
    dist = min(d.length, ARM + FORE - 0.001)
    axis = d.normalized()
    a = (ARM ** 2 - FORE ** 2 + dist ** 2) / (2 * dist)
    h = math.sqrt(max(0.0, ARM ** 2 - a ** 2))
    side = Vector(pole) - axis * Vector(pole).dot(axis)
    elbow = shoulder + axis * a + side.normalized() * h
    return elbow, shoulder + axis * dist


class Arm:
    def __init__(self, tag, parts):
        self.upper, self.fore, self.hook, self.pincer = (copy(o, tag) for o in parts)

    def pose(self, shoulder, wrist, pole, aim, roll_up=(0, 0, 1), closed=0.0):
        elbow, wrist = reach(shoulder, wrist, pole)
        place(self.upper, shoulder, elbow - Vector(shoulder), pole)
        place(self.fore, elbow, wrist - elbow, pole)
        place(self.hook, wrist, aim, roll_up)
        self.pincer.matrix_world = self.hook.matrix_world @ Matrix.Translation(PINCER_AT) @ \
            Matrix.Rotation(math.radians(40 * (1 - closed)), 4, 'Y')
        return elbow, wrist

    def rest(self, shoulder, wrist, pole, aim, roll_up=(0, 0, 1)):
        """Postura con la mano posada: sube o baja la muneca hasta que lo mas bajo toca el suelo."""
        wrist = Vector(wrist)
        for _ in range(4):
            self.pose(shoulder, wrist, pole, aim, roll_up)
            wrist.z -= min(lowest(self.hook), lowest(self.pincer)) - 0.002

    def objects(self):
        return (self.upper, self.fore, self.hook, self.pincer)


def lowest(obj):
    return min((obj.matrix_world @ v.co).z for v in obj.data.vertices)


def copy(obj, tag):
    o = obj.copy()
    o.name = obj.name + '_' + tag
    scene.collection.objects.link(o)
    return o


def bezier(a, b, c, t):
    return a.lerp(b, t).lerp(b.lerp(c, t), t)


class Hurgador:
    def __init__(self, parts):
        upper, fore, hk, pn, hd, jw, nk = parts
        self.left, self.right = Arm('i', (upper, fore, hk, pn)), Arm('d', (upper, fore, hk, pn))
        self.head, self.jaw = copy(hd, 'h'), copy(jw, 'h')
        self.neck = [copy(nk, str(i)) for i in range(4)]

    def neck_pose(self, root, bend, head_at, look, gape, up=(0, 0, 1)):
        root, bend, head_at, look = Vector(root), Vector(bend), Vector(head_at), Vector(look).normalized()
        pts = [bezier(root, bend, head_at, i / 4) for i in range(5)]
        for i, o in enumerate(self.neck):
            d = pts[i + 1] - pts[i]
            place(o, pts[i], d, up)
            o.scale = (d.length / NECK, 1 - 0.02 * i, 1 - 0.02 * i)
        place(self.head, head_at, look, up)
        self.jaw.matrix_world = self.head.matrix_world @ Matrix.Translation(JAW_AT) @ \
            Matrix.Rotation(math.radians(gape), 4, 'Y')

    def show(self, on):
        for o in [self.head, self.jaw, *self.neck, *self.left.objects(), *self.right.objects()]:
            o.hide_render = not on


# ---------------------------------------------------------------- escena

os.makedirs(OUT, exist_ok=True)

parts = (limb('Brazo', ARM, 0.092, 0.066, 2), limb('Antebrazo', FORE, 0.074, 0.056, 3), hook(), pincer(),
         head(), jaw(), neck())
den = burrow()


def clod():
    """Un terron suelto: los que saltan cuando tiembla la tierra."""
    p = Piece('Terron')
    p.ball((0, 0, 0), 0.04, 0.034, 0.028, EARTH_DARK, 6, 4)
    return p.build()


if EXPORT:
    folder = os.path.join(OUT, 'export')
    os.makedirs(folder, exist_ok=True)
    for o in (*parts, den, clod()):
        bpy.ops.object.select_all(action='DESELECT')
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.gltf(filepath=os.path.join(folder, 'SM_Hurgador_%s.glb' % o.name),
                                  export_format='GLB', use_selection=True)
        print('INFO exportada', o.name, len(o.data.polygons), 'caras')
    sys.exit(0)

beast = Hurgador(parts)
for o in parts:
    o.hide_render = True
    o.hide_viewport = True

# Vesna, de aspecto mercader, para la escala (sin las piezas que solo lleva en los huertos)
with bpy.data.libraries.load(VESNA) as (src, dst):
    dst.objects = list(src.objects)
vesna = []
for o in dst.objects:
    if o.type in ('CAMERA', 'LIGHT') or o.name.startswith('suelo') or o.name in ('delantal', 'bolsillo'):
        continue
    scene.collection.objects.link(o)
    o.hide_render = False
    vesna.append(o)
holder = bpy.data.objects.new('vesna', None)
scene.collection.objects.link(holder)
bpy.context.view_layer.update()
for o in vesna:
    if o.parent is None:
        world = o.matrix_world.copy()
        o.parent = holder
        o.matrix_world = world


def stand(at, yaw):
    holder.matrix_world = Matrix.Translation(Vector(at)) @ Matrix.Rotation(math.radians(yaw), 4, 'Z')
    bpy.context.view_layer.update()


def show_vesna(on):
    for o in vesna:
        o.hide_render = not on


def ankle():
    rig = next(o for o in vesna if o.type == 'ARMATURE')
    return rig.matrix_world @ rig.pose.bones['foot_l'].head


world = bpy.data.worlds.new('w')
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes['Background']
bg.inputs['Color'].default_value = linear('b9b4a8')
bg.inputs['Strength'].default_value = 0.75
for name, energy, rx, rz in (('sol', 2.8, 48, -35), ('relleno', 0.9, 70, 70), ('contra', 1.8, 60, 165)):
    l = bpy.data.lights.new(name, 'SUN')
    l.energy, l.angle = energy, math.radians(6)
    o = bpy.data.objects.new(name, l)
    scene.collection.objects.link(o)
    o.rotation_euler = (math.radians(rx), 0, math.radians(rz))
ground = Piece('suelo')
ground.add([(-30, -30, 0), (30, -30, 0), (30, 30, 0), (-30, 30, 0)], [(0, 1, 2, 3)], FLOOR)
floor = ground.build()
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam'))
scene.collection.objects.link(cam)
scene.camera = cam
scene.render.engine = 'BLENDER_EEVEE'
scene.view_settings.view_transform = 'Standard'


def shot(name, eye, target, lens=50, res=(1280, 800)):
    eye, target = Vector(eye), Vector(target)
    cam.location = eye
    cam.rotation_euler = (target - eye).to_track_quat('-Z', 'Y').to_euler()
    cam.data.type = 'PERSP'
    cam.data.lens = lens
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.filepath = os.path.join(OUT, name + '.png')
    bpy.ops.render.render(write_still=True)


def orbit(name, target, distance, yaw, pitch, **kw):
    a, b = math.radians(yaw), math.radians(pitch)
    t = Vector(target)
    shot(name, t + Vector((math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b))) * distance, t, **kw)


def overlaps(label):
    """Avisa de que piezas se cortan entre si, con la madriguera o con Vesna."""
    bpy.context.view_layer.update()
    deps = bpy.context.evaluated_depsgraph_get()

    def tree(o):
        e = o.evaluated_get(deps)
        me = e.to_mesh()
        v = [e.matrix_world @ x.co for x in me.vertices]
        f = [list(x.vertices) for x in me.polygons]
        e.to_mesh_clear()
        return v, f

    def bvh(o):
        v, f = tree(o)
        if o == den:                    # la boca se cruza al salir: solo cuenta lo que levanta
            f = [x for x in f if max(v[i].z for i in x) > 0.03]
        return BVHTree.FromPolygons(v, f)

    groups = {'brazo_i': beast.left.objects(), 'brazo_d': beast.right.objects(),
              'cabeza': (beast.head, beast.jaw), 'cuello': tuple(beast.neck), 'madriguera': (den,),
              'vesna': tuple(o for o in vesna if o.type == 'MESH' and not o.hide_render)}
    trees = {k: [(o.name, bvh(o)) for o in v] for k, v in groups.items()}
    for o in (*groups['brazo_i'], *groups['brazo_d'], *groups['cabeza']):
        print('INFO bajo', label, o.name, round(lowest(o), 3))
    names = list(groups)
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            if {a, b} <= {'madriguera', 'vesna'} or {a, b} == {'cabeza', 'cuello'}:
                continue
            hit = ['%s/%s %d' % (n, m, len(t.overlap(u))) for n, t in trees[a] for m, u in trees[b] if t.overlap(u)]
            if hit:
                print('INFO corte', label, a, b, ', '.join(hit[:6]))
                for n, t in trees[a]:
                    for m, u in trees[b]:
                        pairs = t.overlap(u)
                        if pairs:
                            o = bpy.data.objects[n]
                            v, f = tree(o)
                            pts = [sum((v[k] for k in f[x]), Vector()) / len(f[x]) for x, _ in pairs] \
                                if o != den else []
                            if pts:
                                c = sum(pts, Vector()) / len(pts)
                                print('INFO    en', n, m, [round(q, 2) for q in c])


# 1. oculto: solo la madriguera. Vesna mira hacia ella (hacia -X)
beast.show(False)
stand((2.75, -1.15, 0), -62)
orbit('madriguera_alto', (1.0, 0, 0), 9.0, -90, 76, lens=55)
orbit('madriguera_vesna', (1.1, -0.1, 0.35), 8.2, -52, 27)

# 2. asomado, tanteando el suelo
beast.show(True)


def probing():
    beast.neck_pose((-0.45, 0, -0.62), (-0.40, 0, 0.55), (0.28, 0.04, 0.50), (0.9, 0.12, -0.36), 14)
    beast.left.rest((-0.12, 0.31, -0.14), (1.40, 0.80, 0.19), (0.0, 0.22, 1.0), (1.0, 0.12, -0.22), (0, 0.25, 1))
    beast.right.rest((-0.22, -0.31, -0.14), (0.95, -1.02, 0.26), (-0.1, -0.28, 1.0), (0.85, -0.45, -0.38), (0, -0.2, 1))


probing()
stand((3.0, -0.75, 0), -68)
overlaps('asomado')
orbit('asomado_vesna', (0.8, 0, 0.45), 7.4, -48, 18)
show_vesna(False)
orbit('asomado_frente', (0.35, 0, 0.40), 4.6, -4, 17)
orbit('asomado_lado', (0.35, 0, 0.40), 5.0, -90, 9)
orbit('asomado_detras', (0.35, 0, 0.40), 5.2, 140, 30)
orbit('cabeza', (0.55, 0.03, 0.43), 1.9, -52, 14, lens=65, res=(1000, 800))
orbit('cabeza_frente', (0.62, 0.07, 0.40), 1.7, 2, 8, lens=65, res=(800, 800))
orbit('cabeza_alto', (0.45, 0.03, 0.43), 2.1, -80, 62, lens=65, res=(800, 800))

# 3. el garfio se cierra en el tobillo
show_vesna(True)
stand((2.05, -0.06, 0), -90)
foot = ankle()

def slice_of(name, z, band=0.045):
    """Centro y radios de la seccion de una prenda a la altura z."""
    deps = bpy.context.evaluated_depsgraph_get()
    o = next(o for o in vesna if o.name.startswith(name))
    e = o.evaluated_get(deps)
    me = e.to_mesh()
    pts = [e.matrix_world @ v.co for v in me.vertices]
    e.to_mesh_clear()
    pts = [p for p in pts if abs(p.z - z) < band]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), z))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), z))
    mid = (lo + hi) / 2
    return mid, max((p - mid).xy.length for p in pts), (hi - lo) / 2


GRIP_Z = 0.215
boot, radius, half = slice_of('Female_Ranger_Feet', GRIP_Z)
print('INFO bota', [round(v, 3) for v in boot], 'radio', round(radius, 3), [round(v, 3) for v in half])
print('INFO tobillo', [round(v, 3) for v in foot])
aim = Vector((0.80, -0.60, 0.0)).normalized()
up = aim.cross(Vector((0, 0, 1)))                      # el aro queda tumbado, rodeando el tobillo
turn = frame(aim, up)
wrist = boot - turn @ Vector((CURL_X, 0, -CURL))
beast.neck_pose((-0.50, -0.05, -0.62), (-0.38, -0.12, 0.80), (0.32, -0.30, 0.78), (1.0, 0.02, -0.30), 30)
shoulder = Vector((0.02, 0.31, -0.10))
elbow, got = beast.left.pose(shoulder, wrist, (0.0, 0.25, 1.0), aim, up, closed=1.0)
beast.right.rest((-0.22, -0.31, -0.14), (0.80, -1.05, 0.22), (-0.1, -0.28, 1.0), (0.75, -0.6, -0.3), (0, -0.2, 1))
print('INFO alcance', round((wrist - shoulder).length, 3), 'de', ARM + FORE, 'falta', round((wrist - got).length, 3))
overlaps('agarre')
orbit('agarre_general', (1.25, 0, 0.55), 7.0, -58, 16)
orbit('agarre_alto', (1.35, 0, 0.2), 7.0, -90, 62)
orbit('agarre_tobillo', (foot.x, foot.y, 0.17), 1.45, -50, 30, lens=65, res=(800, 800))
orbit('agarre_tobillo_alto', (foot.x, foot.y, 0.15), 1.5, -90, 80, lens=65, res=(800, 800))
orbit('agarre_tobillo_detras', (foot.x, foot.y, 0.17), 1.45, 35, 22, lens=65, res=(800, 800))

# 4. las piezas sueltas y el garfio abierto
beast.show(False)
show_vesna(False)
den.hide_render = True
layout = [(0, (-1.45, 0, 1.25)), (1, (-0.25, 0, 1.25)), (2, (0.98, 0, 1.25)), (3, (1.55, 0, 1.25)),
          (6, (-1.30, 0, 0.55)), (4, (-0.55, 0, 0.55)), (5, (0.60, 0, 0.55))]
sheet = []
for i, at in layout:
    o = copy(parts[i], 'hoja')
    o.hide_render = False
    o.hide_viewport = False
    place(o, at, (1, 0, 0))
    sheet.append(o)
orbit('piezas', (0.05, 0, 0.83), 8.0, -90, 4, lens=75)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'hurgador.blend'))
print('INFO listo')
