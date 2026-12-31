"""Aldane's body on Orsin's skeleton: body.py ORSIN.glb OUT.blend Started by make.py.
There is nobody in these robes: no legs, and behind the mask only the dark. The hands are Orsin's, thinner and black."""
import bpy, bmesh, math, os, random, sys
from mathutils import Matrix as M, Vector as V, noise
A = sys.argv[sys.argv.index('--') + 1:]; SRC, OUT = A[0], A[1]
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.fps = 30
bpy.ops.import_scene.gltf(filepath=SRC)
arm = next(o for o in sc.objects if o.type == 'ARMATURE'); arm.name = 'Aldane'; arm.data.pose_position = 'REST'; bpy.context.view_layer.update()
old = next(o for o in sc.objects if o.type == 'MESH' and len(o.data.vertices) > 1000)
J = {b.name: arm.matrix_world @ b.head_local for b in arm.data.bones}
rnd = random.Random(7); PARTS = []
def cl(x, a=0., b=1.): return min(b, max(a, x))
def sm(x, a, b): t = cl((x - a) / (b - a)); return t * t * (3 - 2 * t)
def lerp(tab, z):                       # tab: (z, values...) from high to low
    if z >= tab[0][0]: return tab[0][1:]
    for p, q in zip(tab, tab[1:]):
        if z >= q[0]:
            t = (p[0] - z) / (p[0] - q[0]); t = t * t * (3 - 2 * t) * .5 + t * .5
            return tuple(a + (b - a) * t for a, b in zip(p[1:], q[1:]))
    return tab[-1][1:]
def nz(*p): return noise.noise(V(p))
# ---- which bones carry what
def spine(z):
    tab = [(1.02, 'pelvis'), (1.10, 'spine_01'), (1.18, 'spine_02'), (1.30, 'spine_03'), (1.545, 'spine_03'), (1.62, 'neck_01'), (1.70, 'head')]
    if z <= tab[0][0]: return {'pelvis': 1}
    for (a, n), (b, m) in zip(tab, tab[1:]):
        if z <= b:
            t = sm(z, a, b); w = {}
            for k, x in ((n, 1 - t), (m, t)): w[k] = w.get(k, 0) + x
            return w
    return {'head': 1}
def skirt(p):
    if p.z > 1.0: return spine(p.z)
    a = math.degrees(math.atan2(p.x, -(p.y - .0))) % 360          # 0 = front, 90 = its left
    ring = [(45, 'f%d_l'), (135, 'b%d_l'), (225, 'b%d_r'), (315, 'f%d_r'), (405, 'f%d_l')]
    if a < 45: a += 360
    for (s, n), (e, m) in zip(ring, ring[1:]):
        if s <= a <= e: t = sm(a, s + 8, e - 8); pair = ((n, 1 - t), (m, t)); break
    d1, d2 = sm(p.z, 1.0, .80), sm(p.z, .72, .50); w = {'pelvis': 1 - d1}
    for n, x in pair:
        for k, y in ((1, d1 * (1 - d2)), (2, d2)): w['coat_' + n % k] = w.get('coat_' + n % k, 0) + x * y
    return w
def shoulder(p):
    s = 'l' if p.x > 0 else 'r'; x = abs(p.x); a = .72 * sm(x, .15, .37); c = (1 - a) * .7 * sm(x, .05, .20); w = spine(min(p.z, 1.545) if p.z < 1.6 else p.z)
    w = {k: v * (1 - a - c) for k, v in w.items()}; w['upperarm_' + s] = a; w['clavicle_' + s] = c; return w
def cowl(p):
    t = sm(p.z, 1.53, 1.69); w = shoulder(p); return {**{k: v * (1 - t) for k, v in w.items() if k not in ('head', 'neck_01')}, 'head': t * .8 + w.get('head', 0) * (1 - t), 'neck_01': t * .2 + w.get('neck_01', 0) * (1 - t)}
def of(b): return lambda p: {b: 1}
# ---- meshes
def make(name, vs, fs, mat, weigh, edge=None, thick=0, lining=None, smooth=True, sub=0):
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in vs], [], fs)
    at = me.attributes.new('hem', 'FLOAT', 'POINT')
    if edge: at.data.foreach_set('value', edge)
    me.materials.append(bpy.data.materials.get(mat) or bpy.data.materials.new(mat))
    if lining: me.materials.append(bpy.data.materials.get(lining) or bpy.data.materials.new(lining))
    o = bpy.data.objects.new(name, me); sc.collection.objects.link(o)
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = smooth
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    if sub: m = o.modifiers.new('s', 'SUBSURF'); m.levels = sub
    if thick: m = o.modifiers.new('t', 'SOLIDIFY'); m.thickness = thick; m.offset = -1; m.material_offset = 1 if lining else 0; m.material_offset_rim = 0
    for m in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=m.name)
    o.select_set(False); o['w'] = len(PARTS); PARTS.append((o, weigh)); return o
def cloth(name, rows, cols, at, ends, mat, weigh, closed=True, thick=.006, lining='lining', turn=False):
    """at(u, v) -> point, u around 0..1, v down 0..1. ends(u) -> how far down the cloth goes there: the rows are squeezed, so the torn edge is a clean line."""
    vs, edge, fs = [], [], []
    n = cols if closed else cols + 1; L = [ends(i / cols) for i in range(n)]
    for j in range(rows + 1):
        v = j / rows; v = v * .6 + (1 - (1 - v) ** 1.6) * .4                      # closer together near the tear
        for i in range(n): vs.append(V(at(i / cols, v * L[i]))); edge.append(cl(1 - (1 - v) * L[i] / .10))
    for j in range(rows):
        for i in range(cols):
            q = (i + 1) % n if closed else i + 1; f = (j * n + i, (j + 1) * n + i, (j + 1) * n + q, j * n + q); fs.append(f[::-1] if turn else f)
    return make(name, vs, fs, mat, weigh, edge, thick, lining)
def teeth(u, many, seed, deep):             # long torn tongues of cloth, as a share of the length
    x = u * many + .8 * nz(u * 5, seed, 0); k = math.floor(x); f = x - k; r = random.Random(int(k % many) * 31 + seed); tip = .25 + .5 * r.random(); long = r.random()
    tri = f / tip if f < tip else (1 - f) / (1 - tip)
    return deep * ((1 - tri) * (.45 + .75 * long) + .25 * abs(nz(u * many * 3, seed, 4)))
FRONT = V((0, -1, 0)); UP = V((0, 0, 1)); X = V((1, 0, 0))
# ---- the gown underneath, closed and nearly black
def folds(a, v, seed, n):                    # a in turns
    w = a + .012 * nz(math.cos(a * 6.283) * 2, math.sin(a * 6.283) * 2, v * 2 + seed)
    return .6 * math.sin(w * 6.283 * n + 1.3 * math.sin(w * 6.283 * 3 + seed)) + .35 * math.sin(w * 6.283 * (n * 2 - 3) + seed) + .5 * nz(math.cos(a * 6.283) * 3, math.sin(a * 6.283) * 3, v * 1.6 + seed)
UND = [(1.56, .085, .085), (1.50, .17, .115), (1.42, .185, .13), (1.25, .160, .118), (1.06, .140, .108), (.92, .175, .14), (.60, .215, .195), (.30, .245, .225), (.03, .265, .245)]
def under(u, v):
    z = 1.56 - v * 1.53; rx, ry = lerp(UND, z); a = u * 2 * math.pi; k = 1 + .10 * sm(z, 1.0, .3) * folds(u, v, 3, 11)
    return V((math.sin(a) * rx * k, .012 - math.cos(a) * ry * k, z))
cloth('Gown', 40, 88, under, lambda u: 1 - .05 * abs(nz(u * 30, 1, 1)), 'gown', skirt, lining=None, thick=0)
# ---- the robe: open in front from the waist down, torn at the foot
ROB = [(1.555, .100, .100), (1.50, .195, .135), (1.42, .212, .152), (1.25, .186, .142), (1.08, .160, .130), (1.02, .165, .134), (.90, .225, .190), (.62, .315, .290), (.32, .385, .365), (.05, .425, .415), (.0, .43, .42)]
def robe(u, v):
    z = 1.555 - v * 1.545; rx, ry = lerp(ROB, z); a = u * 2 * math.pi
    gap = sm(z, 1.04, .10) * .42; a2 = a if gap <= 0 else gap + (a / (2 * math.pi)) * (2 * math.pi - 2 * gap)
    amp = .16 * sm(z, 1.04, .25) + .018; k = 1 + amp * folds(a2 / 6.283, v, 11, 13)
    trail = .13 * sm(z, .5, 0) * max(0, -math.cos(a2))                       # longer behind
    return V((math.sin(a2) * rx * k, .012 - math.cos(a2) * ry * k + trail, z + .012 * nz(math.sin(a) * 4, math.cos(a) * 4, 2)))
def robe_ends(u): return 1.0 - teeth(u, 17, 5, .20 - .06 * (.5 - .5 * math.cos(u * 6.283)))
cloth('Robe', 48, 204, robe, robe_ends, 'cloth', skirt, closed=False)
# ---- the mantle: three torn layers over the shoulders
MAN = [(0, .098, .100, 1.585), (.12, .150, .135, 1.560), (.27, .245, .165, 1.512), (.42, .350, .205, 1.455), (.60, .440, .235, 1.365), (.80, .500, .255, 1.265), (1.0, .530, .270, 1.150)]
def mantle(scale, drop, seed):
    def at(u, v):
        t = [m for m in MAN]; w = v * scale
        for p, q in zip(t, t[1:]):
            if w <= q[0] + 1e-6: f = (w - p[0]) / (q[0] - p[0]); rx, ry, z = [a + (b - a) * f for a, b in zip(p[1:], q[1:])]; break
        a = u * 2 * math.pi; side = abs(math.sin(a)); k = 1 + (.09 * sm(w, .2, .9)) * folds(u, v, seed, 10) + .02 * drop
        low = .10 * sm(w, .35, 1) * (1 - side)                             # front and back hang lower than over the arms
        return V((math.sin(a) * rx * k, .008 - math.cos(a) * ry * k, z - low + .010 * drop))
    return at
for n, (s, d, c) in enumerate(((1.0, 0, 15), (.74, 1.0, 13), (.47, 2.1, 11))):
    cloth(f'Mantle{n}', 24 - 4 * n, 150, mantle(s, d, 20 + n), lambda u, c=c, n=n: 1.0 - teeth(u, c, 40 + n, .34), 'cloth', shoulder)
# ---- sleeves: narrow at the shoulder, wide and torn at the hand
def sleeve(s):
    sh, el, wr, mid = (J[b + s] for b in ('upperarm', 'lowerarm', 'hand', 'middle_01')); end = wr + (mid - wr).normalized() * .035
    L1, L2 = (el - sh).length, (end - el).length; T = L1 + L2
    def axis(d):
        t = d / L1 if d < L1 else 1 + (d - L1) / L2
        p = sh.lerp(el, t) if t < 1 else el.lerp(end, t - 1); b = sm(t, .7, 1.3); return p, ((el - sh).normalized().lerp((end - el).normalized(), b)).normalized()
    def at(u, v):
        d = -.03 + v * (T + .03); p, ax = axis(cl(d, 0, T)); 
        if d < 0: p = p + ax * d
        low = (V((0, 0, -1)) - ax * ax.dot(V((0, 0, -1)))).normalized(); side = ax.cross(low); a = u * 2 * math.pi
        r = .064 + .074 * sm(v, .22, 1.0); c, q = math.cos(a), math.sin(a); k = 1 + (.05 + .10 * sm(v, .4, 1)) * folds(u, v, 60, 7)
        hang = .20 * sm(v, .45, 1.0) * max(0, c) ** 1.5                      # the lower side falls away from the arm
        return p + low * (c * r * k + hang) + side * (q * r * k * (1 - .25 * sm(v, .6, 1) * max(0, c))) - ax * (hang * .15)
    def weigh(p):
        a, b = (p - sh).dot((el - sh).normalized()), (p - el).dot((end - el).normalized()); f = sm(a - L1, -.09, .05) if b < .12 else 1; h = sm(b, L2 * .75, L2 * 1.05) * .45
        c = .35 * sm(a, .06, -.03); return {'upperarm' + s: (1 - f) * (1 - c), 'clavicle' + s: (1 - f) * c, 'lowerarm' + s: f * (1 - h), 'hand' + s: f * h}
    cloth('Sleeve' + s, 32, 90, at, lambda u: 1.0 - teeth(u, 9, 70, .20), 'cloth', weigh, turn=True)
sleeve('_l'); sleeve('_r')
# ---- the hood
HC = V((0, -.030, 1.765))
def hood(u, v):
    a = (u - .5) * 2 * math.pi * (1 - .20 * sm(v, .35, .50) + .18 * sm(v, .64, .90))      # an oval opening in front, closed again under the chin
    if v < .62:
        t = v / .62; e = t * math.pi * .56; r = math.sin(e); rx, ry, rz = .128, .150, .150
        p = HC + V((math.sin(a) * rx * r, math.cos(a) * ry * r * (1.0 if math.cos(a) < 0 else 1.14), math.cos(e) * rz)); p.y += .03 * (1 - r) + .035 * r * max(0, math.cos(a))
        peak = max(0, 1 - ((p.x / .05) ** 2 + ((p.y - .06) / .06) ** 2) * .5); p.z += .020 * peak
    else:
        t = (v - .62) / .38; b = HC + V((math.sin(a) * .1265, math.cos(a) * .148 * (1.14 if math.cos(a) > 0 else 1) + .035 * max(0, math.cos(a)), -.028))
        e = V((math.sin(a) * .235, .004 + math.cos(a) * .185, 1.500)); p = b.lerp(e, t); s = math.sin(t * math.pi); p.x *= 1 - .07 * s; p.y -= .012 * s; p.z += .035 * t * s
    k = .008 * folds(u, v, 90, 9) * sm(v, .15, .6); out = V((math.sin(a), math.cos(a), 0)); return p + out * k
cloth('Hood', 54, 110, hood, lambda u: 1.0 - teeth(u, 14, 95, .12), 'cloth', cowl, closed=False, thick=.009, turn=True)
def rim(s):                                                                  # a rolled edge around the opening
    return [hood(s, .35 + v / 34 * .52) for v in range(35)]
def tube(name, pts, r, mat, weigh, m=8, flat=1):
    vs, fs = [], []
    for i, p in enumerate(pts):
        ax = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized(); f = ax.orthogonal().normalized(); g = ax.cross(f); q = r(i / (len(pts) - 1)) if callable(r) else r
        vs += [p + (f * math.cos(2 * math.pi * k / m) + g * math.sin(2 * math.pi * k / m) * flat) * q for k in range(m)]
    for i in range(len(pts) - 1): fs += [(i * m + k, i * m + (k + 1) % m, (i + 1) * m + (k + 1) % m, (i + 1) * m + k) for k in range(m)]
    fs += [tuple(range(m - 1, -1, -1)), tuple(range((len(pts) - 1) * m, len(pts) * m))]
    return make(name, vs, fs, mat, weigh)
tube('HoodRim', rim(0)[::-1] + rim(1)[1:], lambda t: .0085 + .0025 * nz(t * 30, 2, 2), 'cloth', cowl)
# ---- behind the mask
def ball(name, c, r, mat, weigh, n=24, m=16, cut=lambda p: True):
    vs = [c + V((math.sin(math.pi * j / m) * math.sin(2 * math.pi * i / n) * r.x, math.sin(math.pi * j / m) * math.cos(2 * math.pi * i / n) * r.y, math.cos(math.pi * j / m) * r.z)) for j in range(m + 1) for i in range(n)]
    return make(name, vs, [(j * n + i, (j + 1) * n + i, (j + 1) * n + (i + 1) % n, j * n + (i + 1) % n) for j in range(m) for i in range(n)], mat, weigh)
ball('Dark', V((0, -.045, 1.745)), V((.098, .100, .130)), 'void', of('head'), 32, 20)
# ---- the mask: an egg of bone with hardly a face
def mask(name, weigh, frame, k=1., rows=44, cols=44, mat='mask'):
    vs, fs, n = [], [], cols + 1
    def f(x, y):                                                            # how far it stands out, x and y from -1 to 1
        r2 = x * x + y * y; d = .62 * math.sqrt(max(0, 1 - .93 * r2))
        d += .085 * math.exp(-(x / .11) ** 2) * sm(y, -.42, -.18) * sm(y, .46, .02) + .05 * math.exp(-((x / .17) ** 2 + ((y + .24) / .13) ** 2))      # nose
        for s in (1, -1):
            e = ((x - s * .37) / .23) ** 2 + ((y - .13 - s * x * .10) / .085) ** 2; d -= .16 * math.exp(-e * 1.1); d += .035 * math.exp(-(((x - s * .38) / .30) ** 2 + ((y - .34) / .10) ** 2)); d += .035 * math.exp(-(((x - s * .46) / .24) ** 2 + ((y + .22) / .2) ** 2))
        d -= .028 * math.exp(-((x / .24) ** 2 + ((y + .545) / .030) ** 2)); d += .03 * math.exp(-((x / .22) ** 2 + ((y + .80) / .12) ** 2)); return d
    pts, face = [], []
    for side in (0, 1):
        for j in range(rows + 1):
            for i in range(n):
                a, b = i / cols * 2 - 1, j / rows * 2 - 1; x, y = a * math.sqrt(1 - b * b / 2), b * math.sqrt(1 - a * a / 2)      # a square bent into a disc
                w = .086 * (1 + .10 * y - .16 * max(0, -y) ** 2); d = f(x, y) * .080 - side * .0075; face += [x, y, side]; pts.append(frame @ V((x * w * k * (1 - side * .012), -d * k, (y * .124) * k * (1 - side * .012))))
    q = (rows + 1) * n
    solid = {(i, j) for j in range(rows) for i in range(cols)}
    for i, j in solid:
        a = [j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i]; fs.append(tuple(a)); fs.append(tuple(q + v for v in reversed(a)))
        for (di, dj), (e, g) in (((0, -1), (a[1], a[0])), ((1, 0), (a[2], a[1])), ((0, 1), (a[3], a[2])), ((-1, 0), (a[0], a[3]))):
            if (i + di, j + dj) not in solid: fs.append((e, g, q + g, q + e))
    o = make(name, pts, fs, mat, weigh); at = o.data.attributes.new('face', 'FLOAT_VECTOR', 'POINT'); at.data.foreach_set('vector', face); return o
MF = M.Translation(V((0, -.140, 1.737))) @ M.Rotation(math.radians(-13), 4, 'X')
mask('Mask', of('head'), MF, .99)
# ---- the crown: thin, dull gold, and nothing about it is straight
def crown():
    C = V((.004, -.022, 1.866)); tilt = M.Rotation(math.radians(9), 3, 'X') @ M.Rotation(math.radians(11), 3, 'Y'); n = 90; vs, fs = [], []
    r = random.Random(3); many = 11; tips = [(.075 + .085 * r.random(), r.uniform(-.3, .3), r.uniform(-.02, .045)) for _ in range(many)]; tips[0] = (.19, .12, .02); tips[6] = (.05, .3, .05)
    def rad(a): return .114 * (1 + .025 * math.sin(2 * a + .6) + .02 * nz(math.cos(a) * 2, math.sin(a) * 2, 5)), .143 * (1 + .02 * math.sin(3 * a))
    for side in (0, 1):
        for i in range(n):
            a = 2 * math.pi * i / n; x = a / (2 * math.pi) * many; k = int(x) % many; f = x - math.floor(x); h, lean, out = tips[k]; rx, ry = rad(a)
            up = h * max(0, 1 - abs(f - .5) * 2.25) ** 1.15; 
            for z, bulge in ((-.022, .003), (-.018, .006), (0, .001), (.016, .005), (.021, .002), (.021 + up * .5, out * .45), (.021 + up, out)):
                q = a + (lean * (z - .021) * 1.6 if z > .021 else 0); g = 1 + (bulge * (up / h if h and z > .021 else 1) - side * .0045) / .125
                vs.append(C + tilt @ V((math.sin(q) * rx * g, -math.cos(q) * ry * g, z)))
    R = 7
    for i in range(n):
        j = (i + 1) % n
        for k in range(R - 1):
            a, b, c, d = i * R + k, j * R + k, j * R + k + 1, i * R + k + 1; fs.append((a, b, c, d)); o = n * R; fs.append((o + d, o + c, o + b, o + a))
        fs.append((i * R, n * R + i * R, n * R + j * R, j * R)); fs.append((j * R + R - 1, n * R + j * R + R - 1, n * R + i * R + R - 1, i * R + R - 1))
    make('Crown', vs, fs, 'gold', of('head'))
    for i in range(many):                                                   # black stones, and one is missing
        if i == 4: continue
        a = 2 * math.pi * (i + .5) / many; rx, ry = rad(a); ball(f'Stone{i}', C + tilt @ V((math.sin(a) * rx * 1.05, -math.cos(a) * ry * 1.05, -.001)), V((.0085, .0085, .0105)), 'stone', of('head'), 10, 6)
crown()
# ---- a sash, cords, and strips that trail behind
def sash(u, v):
    z = 1.075 - v * .085 + .012 * math.sin(u * 6.283 + .5); a = u * 2 * math.pi; rx, ry = lerp(ROB, z); k = 1.07 + .035 * math.sin(v * math.pi) + .03 * math.sin(v * 19 + 2 * math.sin(a * 2)); return V((math.sin(a) * rx * k, .012 - math.cos(a) * ry * k, z))
cloth('Sash', 12, 64, sash, lambda u: 1, 'gown', skirt, thick=.004, lining=None)
def strip(name, start, way, length, wide, seed, weigh, mat='cloth', curl=.05, fall=.75):
    r = random.Random(seed); n = 18; m = 4; vs, fs, edge = [], [], []; way = V(way).normalized(); side = way.cross(UP).normalized(); p = V(start); d = way.copy(); ph = r.random() * 6
    for i in range(n + 1):
        t = i / n; w = wide * (1 - .35 * t) * (1 + .25 * nz(t * 6, seed, 0)) * (1 if t < .82 else (1 - t) / .18 * .9 + .1)
        tw = .7 * math.sin(t * 3 + ph) * t; s = (side * math.cos(tw) + d.cross(side) * math.sin(tw)).normalized()
        for k in range(m + 1): c = k / m * 2 - 1; vs.append(p + s * (c * w / 2) + d.cross(s) * (.012 * (1 - c * c))); edge.append(cl(abs(c) * .6 + sm(t, .7, 1)))
        d = (d + V((0, 0, -1)) * (fall / n * 2.2) + side * (curl * math.sin(t * 7 + ph)) + V((0, 0, curl * 1.2 * math.cos(t * 9 + ph)))).normalized(); p = p + d * (length / n)
        if p.z < .03: p.z = .03 + .004 * r.random()
    for i in range(n):
        for k in range(m): a = i * (m + 1) + k; fs.append((a, a + 1, a + m + 2, a + m + 1))
    make(name, vs, fs, mat, weigh, edge, .005, 'lining' if mat == 'cloth' else None)
for i, (a, z, L) in enumerate(((150, .80, .62), (172, .66, .70), (198, .76, .66), (222, .60, .52), (118, .55, .45), (246, .52, .44))):
    q = math.radians(a); rx, ry = lerp(ROB, z); strip(f'Trail{i}', (math.sin(q) * rx * 1.05, .012 - math.cos(q) * ry * 1.05, z), (math.sin(q), -math.cos(q), -.55), L, .055 + .012 * (i % 3), 100 + i, skirt)
for i, (a, L) in enumerate(((158, .50), (187, .62), (212, .46))):
    q = math.radians(a); base = V((math.sin(q) * .36, .008 - math.cos(q) * .215, 1.33)); strip(f'Back{i}', base, (math.sin(q) * .5, -math.cos(q), -.8), L, .06, 130 + i, lambda p: {**{k: v * sm(p.z, .85, 1.25) for k, v in shoulder(p).items()}, 'coat_b1_l': .5 * (1 - sm(p.z, .85, 1.25)), 'coat_b1_r': .5 * (1 - sm(p.z, .85, 1.25))})
for s in (1, -1): strip(f'Tail{s}', (s * .045, -.135, 1.03), (s * .06, -1, -2.4), .55 + .06 * s, .05, 150 + s, skirt, 'gown', .02, 1.4)
# ---- the hands
g = {v.name: v.index for v in old.vertex_groups}; own = {g[n]: n for n in g if any(n.startswith(k) for k in ('hand_', 'index', 'middle', 'pinky', 'ring', 'thumb'))}
bm = bmesh.new(); bm.from_mesh(old.data); bm.transform(old.matrix_world); dl = bm.verts.layers.deform.active; keep = [v for v in bm.verts if sum(w for i, w in v[dl].items() if i in own) > .55]
ks = set(keep); fs = [f for f in bm.faces if all(v in ks for v in f.verts)]; idx = {}; vs = []; ws = []
for f in fs:
    for v in f.verts:
        if v not in idx: idx[v] = len(vs); vs.append(v.co.copy()); ws.append({own[i]: w for i, w in v[dl].items() if i in own})
# loose things that Orsin holds or wears there are small islands: only the two largest stay
faces = [tuple(idx[v] for v in f.verts) for f in fs]; par = list(range(len(vs)))
def root(i):
    while par[i] != i: par[i] = par[par[i]]; i = par[i]
    return i
by = {}
for i, v in enumerate(vs): by.setdefault(tuple(round(c, 5) for c in v), []).append(i)
for l in by.values():
    for i in l[1:]: par[root(i)] = root(l[0])
for f in faces:
    for v in f[1:]: par[root(v)] = root(f[0])
size = {}
for i in range(len(vs)): size[root(i)] = size.get(root(i), 0) + 1
big = sorted(size, key=size.get)[-2:]; print('HANDS', sorted(size.values())[-6:])
faces = [f for f in faces if root(f[0]) in big]; bm.free()
for i, v in enumerate(vs):                                                   # longer and thinner than they should be
    s = '_l' if v.x > 0 else '_r'; h, m = J['hand' + s], J['middle_01' + s]; ax = (m - h).normalized(); d = (v - h).dot(ax); vs[i] = h + ax * d + (v - h - ax * d) * .93
look = {tuple(round(c, 4) for c in v): w for v, w in zip(vs, ws)}; from mathutils.kdtree import KDTree
kd = KDTree(len(vs)); [kd.insert(v, i) for i, v in enumerate(vs)]; kd.balance()
o = make('Hands', vs, faces, 'skin', lambda p: ws[kd.find(p)[1]])
bpy.context.view_layer.objects.active = o; m = o.modifiers.new('w', 'WELD'); m.merge_threshold = .00005; bpy.ops.object.modifier_apply(modifier='w')
bpy.data.objects.remove(old, do_unlink=True)
for x in list(sc.objects):
    if x.name.startswith('Icosphere'): bpy.data.objects.remove(x, do_unlink=True)
# ---- weights, and all of it into two meshes: the mask comes off
for o, weigh in PARTS:
    groups = {}
    for v in o.data.vertices:
        for b, w in weigh(o.matrix_world @ v.co).items():
            if w > .002: (groups.get(b) or groups.setdefault(b, o.vertex_groups.new(name=b))).add([v.index], w, 'REPLACE')
def join(name, os_):
    bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in os_]; bpy.context.view_layer.objects.active = os_[0]; bpy.ops.object.join() if len(os_) > 1 else None
    o = bpy.context.view_layer.objects.active; o.name = o.data.name = name; o.data.calc_loop_triangles(); print('JOINED', name, len(o.data.vertices), len(o.data.loop_triangles), [m.name for m in o.data.materials])
    o.parent = arm; m = o.modifiers.new('arm', 'ARMATURE'); m.object = arm; return o
msk = bpy.data.objects["Mask"]; rest = [o for o, _ in PARTS if o != msk]; join("AldaneMask", [msk]); join("AldaneBody", rest)
bpy.ops.wm.save_as_mainfile(filepath=OUT)
