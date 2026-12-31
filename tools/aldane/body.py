"""Aldane's body on Orsin's skeleton, pulled out of shape: body.py ORSIN.glb OUT.blend Started by make.py.
Whatever wears these robes is not a man: a cage of ribs with nothing in it, arms that are too long, and under the hem eight fingers to walk on.
Behind the mask it is dark, and in the dark there are eyes. Its own hands hold the mask in place, from the inside."""
import bpy, bmesh, math, os, random, sys
from mathutils import Matrix as M, Vector as V, noise
A = sys.argv[sys.argv.index('--') + 1:]; SRC, OUT = A[0], A[1]
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.fps = 30
bpy.ops.import_scene.gltf(filepath=SRC)
arm = next(o for o in sc.objects if o.type == 'ARMATURE'); arm.name = 'Aldane'; arm.data.pose_position = 'REST'; bpy.context.view_layer.update()
old = next(o for o in sc.objects if o.type == 'MESH' and len(o.data.vertices) > 1000)
# ---- the skeleton: a longer neck that hangs forward, arms down to the knees, and something to walk on. Nothing is turned, so Orsin's movements still fit.
LONG = {'upperarm': 1.10, 'lowerarm': 1.30, 'hand': 1.45, 'index': 1.95, 'middle': 2.0, 'ring': 1.95, 'pinky': 2.0, 'thumb': 1.5}      # from this joint to the next
PUSH = {'spine_02': (0, 0, .015), 'spine_03': (0, 0, .020), 'clavicle_l': (0, 0, .045), 'clavicle_r': (0, 0, .045), 'neck_01': (0, -.020, .055), 'head': (0, -.060, .075)}
bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='EDIT'); EB = arm.data.edit_bones; was = {b.name: (b.head.copy(), b.tail.copy()) for b in EB}; at = {}
for b in EB: b.use_connect = False
def moved(b):
    if b.name not in at:
        h, p = was[b.name][0], b.parent; k = next((v for n, v in LONG.items() if p and p.name.startswith(n)), 1.)
        at[b.name] = h.copy() if not p else moved(p) + (h - was[p.name][0]) * k + V(PUSH.get(b.name, (0, 0, 0)))
    return at[b.name]
for b in list(EB): moved(b)
for b in EB: b.head, b.tail = at[b.name], at[b.name] + was[b.name][1] - was[b.name][0]
LEGS = []
for s, k in (('l', 1), ('r', -1)):
    for n, (a, r, bend) in enumerate(((26, .66, .30), (66, .74, .27), (112, .76, .26), (154, .84, .29))):
        q = math.radians(a); out = V((math.sin(q) * k, -math.cos(q), 0)); pts = [out * .15 + V((0, 0, .33)), out * (r * .56) + V((0, 0, bend + .12)), out * r + V((0, 0, .012))]; names = [f'{j}_{s}{n + 1}' for j in ('femur', 'shin', 'needle')]      # the names by which the game finds feet
        for i, nm in enumerate(names): b = EB.new(nm); b.head = pts[i]; b.tail = pts[i] + (pts[min(i + 1, 2)] - pts[min(i, 1)]).normalized() * .1; b.parent = EB['pelvis'] if i == 0 else EB[names[i - 1]]
        LEGS.append((names, pts))
bpy.ops.object.mode_set(mode='OBJECT'); bpy.context.view_layer.update()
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
    tab = [(1.02, 'pelvis'), (1.10, 'spine_01'), (1.19, 'spine_02'), (1.33, 'spine_03'), (1.63, 'spine_03'), (1.72, 'neck_01'), (1.83, 'head')]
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
    s = 'l' if p.x > 0 else 'r'; x = abs(p.x); a = .72 * sm(x, .15, .37); c = (1 - a) * .7 * sm(x, .05, .20); w = spine(min(p.z, 1.63) if p.z < 1.69 else p.z)
    w = {k: v * (1 - a - c) for k, v in w.items()}; w['upperarm_' + s] = a; w['clavicle_' + s] = c; return w
def cowl(p):
    t = sm(p.z, 1.62, 1.80); w = shoulder(p); return {**{k: v * (1 - t) for k, v in w.items() if k not in ('head', 'neck_01')}, 'head': t * .8 + w.get('head', 0) * (1 - t), 'neck_01': t * .2 + w.get('neck_01', 0) * (1 - t)}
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
UND = [(1.14, .098, .088), (1.06, .108, .098), (.92, .135, .120), (.60, .165, .155), (.36, .185, .175), (.20, .20, .19)]
def under(u, v):
    z = 1.14 - v * .94; rx, ry = lerp(UND, z); a = u * 2 * math.pi; k = 1 + .10 * sm(z, 1.0, .3) * folds(u, v, 3, 11)
    return V((math.sin(a) * rx * k, .012 - math.cos(a) * ry * k, z))
cloth('Gown', 32, 88, under, lambda u: 1 - teeth(u, 15, 3, .30), 'gown', skirt, lining=None, thick=0)
# ---- the robe: hangs open from the collar down, and what is left of its foot is strips
ROB = [(1.645, .085, .090), (1.60, .180, .118), (1.50, .212, .140), (1.32, .182, .136), (1.14, .138, .120), (1.05, .134, .118), (.90, .170, .155), (.62, .262, .250), (.36, .345, .335), (.16, .405, .405), (.03, .43, .43)]
def robe(u, v):
    z = 1.645 - v * 1.61; rx, ry = lerp(ROB, z); a = u * 2 * math.pi
    gap = .10 + .62 * sm(z, 1.62, 1.44) * sm(z, 1.10, 1.24) + .10 * sm(z, 1.24, 1.10) + .44 * sm(z, 1.0, .25); a2 = gap + (a / (2 * math.pi)) * (2 * math.pi - 2 * gap)
    amp = .20 * sm(z, 1.06, .35) + .022; k = 1 + amp * folds(a2 / 6.283, v, 11, 12)
    trail = .15 * sm(z, .6, 0) * max(0, -math.cos(a2))                       # longer behind
    return V((math.sin(a2) * rx * k, .012 - math.cos(a2) * ry * k + trail, z + .012 * nz(math.sin(a) * 4, math.cos(a) * 4, 2)))
def robe_ends(u): return 1.0 - teeth(u, 15, 5, .40 - .10 * (.5 - .5 * math.cos(u * 6.283))) - .05 * abs(nz(u * 60, 3, 8))
cloth('Robe', 50, 210, robe, robe_ends, 'cloth', skirt, closed=False)
# ---- the mantle: two torn layers that hang from thin shoulders like wet feathers
MAN = [(0, .085, .092, 1.680), (.10, .145, .120, 1.662), (.22, .232, .148, 1.612), (.34, .300, .175, 1.535), (.52, .348, .205, 1.400), (.76, .385, .235, 1.180), (1.0, .410, .262, .930)]
def mantle(scale, drop, seed):
    def at(u, v):
        t = [m for m in MAN]; w = v * scale
        for p, q in zip(t, t[1:]):
            if w <= q[0] + 1e-6: f = (w - p[0]) / (q[0] - p[0]); rx, ry, z = [a + (b - a) * f for a, b in zip(p[1:], q[1:])]; break
        a = u * 2 * math.pi; side = abs(math.sin(a)); front = max(0, math.cos(a)); k = 1 + (.12 * sm(w, .2, .8)) * folds(u, v, seed, 9) + .024 * drop
        return V((math.sin(a) * rx * k, .008 - math.cos(a) * ry * k, z + .010 * drop - .05 * sm(w, .3, .9) * (1 - side)))
    return at
def shreds(u, many, seed, deep):             # short in front, where the ribs show, and longest behind
    f = .5 + .5 * math.cos(u * 6.283); return min(.93, teeth(u, many, seed, deep) + .52 * f ** 1.6 + .06 * abs(nz(u * 70, seed, 1)))
for n, (s, d, c, deep) in enumerate(((1.0, 0, 17, .62), (.62, 1.3, 13, .55))): cloth(f'Mantle{n}', 34 - 10 * n, 160, mantle(s, d, 20 + n), lambda u, c=c, n=n, deep=deep: 1.0 - shreds(u, c, 40 + n, deep), 'cloth', shoulder)
# ---- sleeves: rags that end where the bones begin
def sleeve(s):
    sh, el, wr = (J[b + s] for b in ('upperarm', 'lowerarm', 'hand')); end = el.lerp(wr, .74)
    L1, L2 = (el - sh).length, (end - el).length; T = L1 + L2
    def axis(d):
        t = d / L1 if d < L1 else 1 + (d - L1) / L2
        p = sh.lerp(el, t) if t < 1 else el.lerp(end, t - 1); b = sm(t, .7, 1.3); return p, ((el - sh).normalized().lerp((end - el).normalized(), b)).normalized()
    def at(u, v):
        d = -.03 + v * (T + .03); p, ax = axis(cl(d, 0, T)); 
        if d < 0: p = p + ax * d
        low = (V((0, 0, -1)) - ax * ax.dot(V((0, 0, -1)))).normalized(); side = ax.cross(low); a = u * 2 * math.pi
        r = .056 + .040 * sm(v, .30, 1.0); c, q = math.cos(a), math.sin(a); k = 1 + (.05 + .16 * sm(v, .4, 1)) * folds(u, v, 60, 6)
        hang = .34 * sm(v, .40, 1.0) * max(0, c) ** 1.8                      # the lower side falls away from the arm
        return p + low * (c * r * k + hang) + side * (q * r * k * (1 - .35 * sm(v, .6, 1) * max(0, c))) - ax * (hang * .22)
    def weigh(p):
        a, b = (p - sh).dot((el - sh).normalized()), (p - el).dot((end - el).normalized()); f = sm(a - L1, -.09, .05) if b < .12 else 1
        c = .35 * sm(a, .06, -.03); return {'upperarm' + s: (1 - f) * (1 - c), 'clavicle' + s: (1 - f) * c, 'lowerarm' + s: f}
    cloth('Sleeve' + s, 28, 84, at, lambda u: 1.0 - teeth(u, 9, 70, .42), 'cloth', weigh, turn=True)
sleeve('_l'); sleeve('_r')
# ---- the hood
HD = J['head']; HC = HD + V((0, .015, .073))
def hood(u, v):
    a = (u - .5) * 2 * math.pi * (1 - .25 * sm(v, .28, .46) + .245 * sm(v, .66, .84))      # a long opening in front, closed again far under the chin
    if v < .62:
        t = v / .62; e = t * math.pi * .56; r = math.sin(e); rx, ry, rz = .138, .160, .160
        p = HC + V((math.sin(a) * rx * r, math.cos(a) * ry * r * (1.0 if math.cos(a) < 0 else 1.14), math.cos(e) * rz)); p.y += .03 * (1 - r) + .060 * r * max(0, math.cos(a)); p.y -= .058 * sm(v, .06, .30) * max(0, -math.cos(a)) ** .7; p.z -= .010 * sm(v, .25, .40) * max(0, -math.cos(a))
        peak = max(0, 1 - ((p.x / .05) ** 2 + ((p.y - .06) / .06) ** 2) * .5); p.z += .020 * peak
    else:
        t = (v - .62) / .38; b = HC + V((math.sin(a) * .1365, math.cos(a) * .158 * (1.14 if math.cos(a) > 0 else 1) + .060 * max(0, math.cos(a)) - .058 * max(0, -math.cos(a)) ** .7, -.042))
        e = V((math.sin(a) * .262, .004 + math.cos(a) * .190, 1.585)); p = b.lerp(e, t); s = math.sin(t * math.pi); p.x *= 1 - .20 * s; p.y -= .010 * s; p.z += .035 * t * s
    k = .012 * folds(u, v, 90, 7) * sm(v, .10, .5) + .010 * nz(p.x * 14, p.y * 14, p.z * 9) + .009 * math.sin((v - .62) * 62 + 2.2 * nz(u * 5, 1, 9)) * sm(v, .66, .78) * sm(v, 1, .9); out = V((math.sin(a), math.cos(a), 0)); return p + out * k
cloth('Hood', 56, 120, hood, lambda u: 1.0 - teeth(u, 16, 95, .13), 'cloth', cowl, closed=False, thick=.009, turn=True)
def rim(s):                                                                  # a rolled edge around the opening
    return [hood(s, .30 + v / 40 * .52) for v in range(41)]
def tube(name, pts, r, mat, weigh, m=8, flat=1):
    vs, fs, f = [], [], None
    for i, p in enumerate(pts):
        ax = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized(); f = ax.orthogonal() if f is None else f - ax * f.dot(ax); f = f.normalized(); g = ax.cross(f); q = r(i / (len(pts) - 1)) if callable(r) else r
        vs += [p + (f * math.cos(2 * math.pi * k / m) + g * math.sin(2 * math.pi * k / m) * flat) * q for k in range(m)]
    for i in range(len(pts) - 1): fs += [(i * m + k, i * m + (k + 1) % m, (i + 1) * m + (k + 1) % m, (i + 1) * m + k) for k in range(m)]
    fs += [tuple(range(m - 1, -1, -1)), tuple(range((len(pts) - 1) * m, len(pts) * m))]
    return make(name, vs, fs, mat, weigh)
tube('HoodRim', rim(0)[::-1] + rim(1)[1:], lambda t: .0075 + .0030 * nz(t * 30, 2, 2), 'cloth', cowl)
# ---- behind the mask
def ball(name, c, r, mat, weigh, n=24, m=16, cut=lambda p: True):
    vs = [c + V((math.sin(math.pi * j / m) * math.sin(2 * math.pi * i / n) * r.x, math.sin(math.pi * j / m) * math.cos(2 * math.pi * i / n) * r.y, math.cos(math.pi * j / m) * r.z)) for j in range(m + 1) for i in range(n)]
    return make(name, vs, [(j * n + i, (j + 1) * n + i, (j + 1) * n + (i + 1) % n, j * n + (i + 1) % n) for j in range(m) for i in range(n)], mat, weigh)
ball('Dark', HD + V((0, .004, .050)), V((.112, .092, .150)), 'void', of('head'), 32, 20)
ball('Neck', V((0, -.030, 1.690)), V((.098, .080, .150)), 'void', cowl, 24, 14)
# ---- the mask: a calm face of bone with holes for eyes. Below the nose it has broken off, and what is under it has teeth
EYES = ((1, .385, .08, .245, .185), (-1, .365, .10, .215, .155))                 # side, how far out, how high, half its width and height: they don't match
def hole(x, y):                                                              # below 1: in an eye
    return min(math.sqrt(((s * x - a) / w) ** 2 + ((y - b + .16 * (s * x - a) + .22 * abs(s * x - a) ** 1.5) / h) ** 2) for s, a, b, w, h in EYES)
def broken(x, y):                                                            # not there any more
    jag = abs((x * 3.1 + .35) % 1 - .5) * .30 + abs((x * 7.7 + .1) % 1 - .5) * .10 + .05 * nz(x * 8, y * 8, 1); low = -.30 - jag - .95 * sm(x, -.38, -.62)
    return y < low or (x + .92) * .9 + (.80 - y) * .75 + .10 * nz(x * 9, y * 9, 3) < .30
def mask(name, weigh, frame, k=1., rows=104, cols=88, mat='mask'):
    vs, fs, n = [], [], cols + 1
    def f(x, y):                                                            # how far it stands out, x and y from -1 to 1
        r2 = x * x + y * y; d = .66 * math.sqrt(max(0, 1 - .93 * r2)); ax = abs(x)
        d += .105 * math.exp(-(x / .080) ** 2) * sm(y, -.30, -.12) * sm(y, .50, .12) + .040 * math.exp(-((x / .13) ** 2 + ((y + .17) / .07) ** 2))      # a nose like a blade
        for s, a, b, w, h in EYES:
            u, v = s * x - a, y - b; d -= .16 * math.exp(-((u / (w * 1.30)) ** 2 + ((v + .16 * u) / (h * 1.55)) ** 2) * 1.2)                          # sockets
            d += .095 * math.exp(-((u + .03) / .33) ** 2 - ((v - h * 1.42 + .10 * u) / .085) ** 2)                                                   # a heavy brow
            d += .075 * math.exp(-(((s * x - .56) / .20) ** 2 + ((y + .20) / .10) ** 2)) - .120 * math.exp(-(((s * x - .54) / .15) ** 2 + ((y + .50) / .20) ** 2))      # cheekbones, and nothing under them
        d -= .030 * math.exp(-(x / .05) ** 2) * sm(y, .45, .60); return d
    pts, face, inside = [], [], []
    for side in (0, 1):
        for j in range(rows + 1):
            for i in range(n):
                a, b = i / cols * 2 - 1, j / rows * 2 - 1; x, y = a * math.sqrt(1 - b * b / 2), b * math.sqrt(1 - a * a / 2)      # a square bent into a disc
                e = hole(x, y)
                for _ in range(3):                                          # the net is pulled onto the edge of the eyes, so they are cut cleanly
                    if .86 < hole(x, y) < 1.14:
                        g = .002; e = hole(x, y); dx, dy = (hole(x + g, y) - e) / g, (hole(x, y + g) - e) / g; q = (1 - e) / max(1e-6, dx * dx + dy * dy); x += dx * q; y += dy * q
                inside.append(hole(x, y) < 1.02)
                w = .088 * (1 + .10 * y - .30 * max(0, -y) ** 1.7); d = f(x, y) * .084 - side * .0075; face += [x, y, side]; pts.append(frame @ V((x * w * k * (1 - side * .012), -d * k, (y * (.148 if y < 0 else .122) - .012) * k * (1 - side * .012))))
    q = (rows + 1) * n
    def there(i, j):
        if not (0 <= i < cols and 0 <= j < rows): return False
        a = [j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i]; x, y = (i + .5) / cols * 2 - 1, (j + .5) / rows * 2 - 1
        return not all(inside[v] for v in a) and not broken(x, y)
    solid = {(i, j) for j in range(rows) for i in range(cols) if there(i, j)}
    for i, j in solid:
        a = [j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i]; fs.append(tuple(a)); fs.append(tuple(q + v for v in reversed(a)))
        for (di, dj), (e, g) in (((0, -1), (a[1], a[0])), ((1, 0), (a[2], a[1])), ((0, 1), (a[3], a[2])), ((-1, 0), (a[0], a[3]))):
            if (i + di, j + dj) not in solid: fs.append((e, g, q + g, q + e))
    used = sorted({v for t in fs for v in t}); to = {v: i for i, v in enumerate(used)}
    o = make(name, [pts[v] for v in used], [tuple(to[v] for v in t) for t in fs], mat, weigh); at = o.data.attributes.new('face', 'FLOAT_VECTOR', 'POINT'); at.data.foreach_set('vector', [face[v * 3 + c] for v in used for c in range(3)]); return o
def eyeball(name, c, look, q, weigh):                                       # 'hem' is the angle from where it looks
    f = look.orthogonal().normalized(); g = look.cross(f); n, m = 12, 8; vs, face = [], []
    for j in range(m + 1):
        t = math.pi * .62 * j / m; vs += [c + (look * math.cos(t) + (f * math.cos(6.283 * k / n) + g * math.sin(6.283 * k / n)) * math.sin(t)) * q for k in range(n)]; face += [t] * n
    o = make(name, vs, [(j * n + k, j * n + (k + 1) % n, (j + 1) * n + (k + 1) % n, (j + 1) * n + k) for j in range(m) for k in range(n)], 'eye', weigh); o.data.attributes['hem'].data.foreach_set('value', [face[v] for v in range(len(o.data.vertices))])
MF = M.Translation(HD + V((0, -.108, .050))) @ M.Rotation(math.radians(-9), 4, 'X') @ M.Rotation(math.radians(3), 4, 'Y')
mask('Mask', of('head'), MF, 1.04)
# ---- what is behind it: eyes of all sizes, and teeth around the opening
def eyes():
    r = random.Random(12); got = [(s * a * .088 * 1.04 - s * .003, b * .148 * 1.04 - .012, .0062) for s, a, b, *_ in EYES]      # two of them look through the mask
    for _ in range(4000):
        x, z, q = r.gauss(0, .036), r.gauss(.030, .040), r.choice((.0040, .0050, .0065, .0090, .0125))
        if (x / .080) ** 2 + ((z - .035) / .070) ** 2 < 1 and all(math.hypot(x - a, z - b) > (q + c) * 1.12 for a, b, c in got): got.append((x, z, q))
        if len(got) > 20: break
    for i, (x, z, q) in enumerate(got):
        y = .004 - .092 * math.sqrt(max(.05, 1 - (x / .112) ** 2 - (z / .150) ** 2)); c = HD + V((x, y - q * (.9 if i < 2 else .15), .050 + z)); eyeball(f'Eye{i}', c, V((-x * 1.1 + r.uniform(-.15, .15), -1, -z * .6 - .25)).normalized(), q, of('head'))
eyes()
def curve(pts, k=5):                                                         # a smooth line through some places
    out = []; P = [pts[0] * 2 - pts[1], *pts, pts[-1] * 2 - pts[-2]]
    for a, b, c, d in zip(P, P[1:], P[2:], P[3:]):
        for i in range(k): t = i / k; out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [pts[-1]]
def stained(o, t):                                                           # t: 0..1 along a tube, how far the black has crept
    m = len(o.data.vertices) // len(t); o.data.attributes['hem'].data.foreach_set('value', [v for v in t for _ in range(m)]); return o
r = random.Random(4); MID = HD + V((0, 0, .050))
def bite(name, c, way, L, thick): side = V((0, 1, 0)); stained(tube(name, curve([c, c + way * L * .5 + V((0, -.10, 0)) * L, c + way * L + side * L * .22], 3), lambda t: thick * max(0, 1 - t) ** .8 + .0004, 'bone', of('head'), 6), [.75 * (1 - j / 6) ** 2 for j in range(7)])
for row, (many, back, k) in enumerate(((13, 0, 1.), (11, .020, .8))):
    for i in range(many):
        t = (i + .5 * row) / (many - 1) * 2 - 1; x = t * .068 * (1 - .1 * row) + r.uniform(-.002, .002); y = -.122 + .055 * t * t + back
        bite(f'Upper{row}_{i}', MID + V((x, y, -.030 - .010 * abs(t))), V((r.uniform(-.12, .12) - .10 * t, 0, -1)).normalized(), r.uniform(.034, .068) * k * (1 - .35 * t * t), .0054 * k)
        bite(f'Lower{row}_{i}', MID + V((x * .92, y + .012, -.150 + .062 * t * t)), V((r.uniform(-.12, .12) - .10 * t, -.10, 1)).normalized(), r.uniform(.032, .062) * k * (1 - .30 * t * t), .0050 * k)
JAW = [MID + V((t * .098, -.112 + .118 * t * t, -.156 + .110 * abs(t) ** 2.4)) for t in [j / 10 - 1 for j in range(21)]]; stained(tube('Jaw', JAW, lambda t: .0125 + .004 * math.cos((t - .5) * 6.283) + .0015 * nz(t * 20, 1, 1), 'claw', of('head'), 9), [.80] * 21)
# ---- the crown: a band of black iron, and what has grown out of it
def crown():
    C = HC + V((.004, .012, .096)); tilt = M.Rotation(math.radians(7), 3, 'X') @ M.Rotation(math.radians(6), 3, 'Y'); n = 72; vs, fs = [], []; r = random.Random(5)
    def rad(a): return .119 * (1 + .025 * math.sin(2 * a + .6) + .02 * nz(math.cos(a) * 2, math.sin(a) * 2, 5)), .150 * (1 + .02 * math.sin(3 * a))
    prof = [(-.024, 0), (-.022, .010), (-.006, .006), (.010, .012), (.024, .008), (.027, 0), (.010, -.006), (-.010, -.006)]; R = len(prof)
    for i in range(n):
        a = 2 * math.pi * i / n; rx, ry = rad(a)
        for z, b in prof: vs.append(C + tilt @ V((math.sin(a) * (rx + b), -math.cos(a) * (ry + b), z + .006 * nz(math.cos(a) * 3, math.sin(a) * 3, z * 20))))
    for i in range(n):
        j = (i + 1) % n; fs += [(i * R + k, j * R + k, j * R + (k + 1) % R, i * R + (k + 1) % R) for k in range(R)]
    make('Crown', vs, fs, 'gold', of('head'))
    def thorn(name, a, L, lean, twist, thick, broken=False):
        rx, ry = rad(a); out = V((math.sin(a), -math.cos(a), 0)); side = V((-out.y, out.x, 0)); b = V((out.x * rx, out.y * ry, .006)); pts = [C + tilt @ (b - V((0, 0, .02)))]
        for i in range(1, 7):
            t = i / 6; pts.append(C + tilt @ (b + out * (L * lean * math.sin(t * 1.9) * .75) + side * (L * twist * t * t) + V((0, 0, L * (t - .16 * t * t))) + V((nz(i, a, 1), nz(i, a, 2), 0)) * .030 * L / .25))
        pts = curve(pts, 4); k = .72 if broken else 1; pts = pts[:max(4, int(len(pts) * k))]; o = tube(name, pts, lambda t: (thick * max(0, 1 - t * k) ** .8 + .0012) * (1 + .16 * nz(t * 14, a, 7)), 'gold', of('head'), 7); return pts
    for i, (deg, L, lean, twist) in enumerate(((4, .30, .10, .10), (-22, .17, .45, -.2), (28, .20, .40, .25), (52, .37, .62, -.15), (-50, .33, .70, .20), (80, .21, .95, .3), (-82, .24, 1.0, -.3), (108, .33, .85, -.2), (-112, .30, .80, .25), (140, .20, .70, .2), (-142, .24, .75, -.1), (172, .36, .80, .12))):
        p = thorn(f'Thorn{i}', math.radians(deg), L, lean, twist, .0150 if L > .25 else .0115, i == 7)
        if L > .29 and i != 7:                                              # and thorns on the thorns
            for j, f in ((0, .45), (1, .66)):
                q = p[int(len(p) * f)]; w = (p[int(len(p) * f) + 1] - q).normalized(); s = w.cross(V((math.sin(deg), math.cos(deg), .3))).normalized() * (1 if j else -1); l = L * (.34 - .10 * j)
                tube(f'Twig{i}_{j}', curve([q, q + (w * .5 + s * .8) * l * .5, q + (w * 1.25 + s * .95) * l], 4), lambda t: .0065 * (1 - t) + .0010, 'gold', of('head'), 5)
crown()
# ---- a sash, cords, and strips that trail behind
def sash(u, v):
    z = 1.075 - v * .075 + .018 * math.sin(u * 6.283 + .5); a = u * 2 * math.pi; rx, ry = lerp(ROB, z); k = 1.07 + .035 * math.sin(v * math.pi) + .03 * math.sin(v * 19 + 2 * math.sin(a * 2)); return V((math.sin(a) * rx * k, .012 - math.cos(a) * ry * k, z))
cloth('Sash', 12, 64, sash, lambda u: 1 - teeth(u, 9, 77, .55), 'gown', skirt, thick=.004, lining=None)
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
for i, (a, z, L) in enumerate(((150, .86, .80), (172, .74, .95), (198, .84, .86), (222, .66, .62), (118, .60, .52), (246, .58, .55), (184, .52, .70))):
    q = math.radians(a); rx, ry = lerp(ROB, z); strip(f'Trail{i}', (math.sin(q) * rx * 1.05, .012 - math.cos(q) * ry * 1.05, z), (math.sin(q), -math.cos(q), -.75), L, .040 + .014 * (i % 3), 100 + i, skirt, 'gown' if i % 2 else 'cloth')
def behind(p): t = sm(p.z, .85, 1.25); return {**{k: v * t for k, v in shoulder(p).items()}, 'coat_b1_l': .5 * (1 - t), 'coat_b1_r': .5 * (1 - t)}
for i, (a, L) in enumerate(((152, .72), (180, .95), (207, .78), (128, .55), (232, .60))):
    q = math.radians(a); base = V((math.sin(q) * .27, .008 - math.cos(q) * .19, 1.50)); strip(f'Back{i}', base, (math.sin(q) * .5, -math.cos(q), -1.1), L, .050, 130 + i, behind, 'cloth' if i % 2 else 'gown', .04, 1.0)
for s in (1, -1): strip(f'Tail{s}', (s * .040, -.128, 1.06), (s * .06, -1, -2.8), .66 + .08 * s, .045, 150 + s, skirt, 'gown', .02, 1.5)
# ---- the cage: ribs that close like fingers, and nothing in it
def ribs():
    spine_ = [V((0, .088 - .03 * math.sin((z - 1.10) * 6), z)) for z in [1.10 + .035 * i for i in range(16)]]; tube('Spine', spine_, lambda t: .013 * (1 + .35 * math.cos(t * 15 * 6.283)), 'bone', lambda p: spine(p.z), 8)
    for i in range(8):
        z = 1.575 - i * .050; rx = (.120, .146, .160, .166, .164, .154, .138, .116)[i]; ry = rx * .74
        for s in (1, -1):
            stop = math.radians((30, 17, 9, 6, 8, 14, 26, 44)[i] + 5 * nz(i, s, 3)); pts = []
            for j in range(15): t = j / 14; a = math.pi - (math.pi - stop) * t; pts.append(V((math.sin(a) * rx * s, .010 - math.cos(a) * ry - (.022 * sm(t, .8, 1)), z - .062 * t + .030 * math.sin(t * 3.1416) + (.030 * sm(t, .72, 1)))))
            stained(tube(f'Rib{i}{s}', pts, lambda t: (.0118 if t < .72 else .0118 * (1 - (t - .72) / .28) + .0016), 'bone', lambda p: spine(p.z), 7), [.15 + .5 * abs(j / 14 - .5) for j in range(15)])
    ball('Hollow', V((0, .012, 1.40)), V((.092, .066, .225)), 'void', lambda p: spine(p.z), 28, 18)
ribs()
# ---- limbs: bone under skin that has dried onto it
def along(chain, pts):                                                       # the bones of a limb, each from its place to the next, soft at the joints
    seg = [(b - a, (b - a).length) for a, b in zip(pts, pts[1:])]
    def w(p):
        best = min(range(len(seg)), key=lambda i: (p - (pts[i] + seg[i][0] * cl((p - pts[i]).dot(seg[i][0]) / seg[i][1] ** 2))).length); t = (p - pts[best]).dot(seg[best][0]) / seg[best][1]; L = seg[best][1]; e = min(.016, L * .3); out = {}
        if best > 0 and t < e: k = .5 + .5 * cl(t / e, -1, 1); out = {chain[best - 1]: 1 - k, chain[best]: k}
        elif best + 1 < len(seg) and t > L - e: k = .5 + .5 * cl((t - L) / e, -1, 1); out = {chain[best]: 1 - k, chain[best + 1]: k}
        else: out = {chain[best]: 1}
        return out
    return w
def limb(name, joints, chain, r0, r1, knob, claw, black, m=8, bow=None):     # joints: places; the last piece is a claw
    pts = curve(joints, 6); n = len(pts) - 1; k = len(joints) - 1
    def rr(t):
        x = t * k; i = min(k - 1, int(x)); f = x - i; near = min(f, 1 - f) if 0 < i + (f > .5) < k else 9; q = r0 + (r1 - r0) * min(1, x / max(1, k - 1))
        if i == k - 1 and claw: return q * (1.12 * max(0, 1 - f) ** .75 + .04)
        return q * (1 + knob * math.exp(-(near / .13) ** 2) - .16 * math.sin(math.pi * f))
    return stained(tube(name, pts, rr, 'claw', along(chain, joints), m), [cl((i / n - black) / (1.02 - black)) ** .7 for i in range(n + 1)])
for s in ('_l', '_r'):
    h, el = J['hand' + s], J['lowerarm' + s]; ax = (h - el).normalized(); side = ax.cross(UP).normalized(); up = side.cross(ax); k = 1 if s == '_l' else -1
    for i, o in enumerate((.013, -.013)):                                   # two bones, wound around each other
        pts = [el - ax * .03 + side * o + (h - el) * 1.02 * t + (side * math.cos(t * 2.6) + up * math.sin(t * 2.6)) * o * .8 - side * o * .8 for t in [j / 12 for j in range(13)]]
        stained(tube(f'Arm{i}{s}', pts, lambda t: .0155 - .0045 * math.sin(t * math.pi) + .003 * sm(t, .85, 1), 'claw', lambda p, s=s: {'lowerarm' + s: 1}, 7), [.10] * 13)
    ball('Wrist' + s, h, V((.0165, .0165, .0165)), 'claw', lambda p, s=s: {'lowerarm' + s: .5, 'hand' + s: .5}, 12, 8)
    for f, r_ in (('index', .0100), ('middle', .0105), ('ring', .0100), ('pinky', .0088), ('thumb', .0108)):
        a, b, c = (J[f'{f}_0{i}{s}'] for i in (1, 2, 3)); d = (c - b).normalized(); L = (c - b).length; e = c + d * L * .95; tip = e + (d + V((0, .10, -.55)) * .7).normalized() * (.078 if f != 'thumb' else .060)
        limb('Finger_' + f + s, [h + (a - h) * .10, a, b, c, e, tip], ['hand' + s, f'{f}_01{s}', f'{f}_02{s}', f'{f}_03{s}', f'{f}_03{s}'], r_ * 1.28, r_ * .92, .40, True, .52)
# ---- and the ones it walks on
for names, (hip, knee, foot) in LEGS:
    out = V((foot.x, foot.y, 0)).normalized(); d = (foot - knee); mid = knee + d * .48 + out * .045 + V((0, 0, .02)); back = foot - d.normalized() * .09 + out * .022 + V((0, 0, .008))
    limb('Leg' + names[0], [hip, hip.lerp(knee, .52) + V((0, 0, .02)), knee, mid, back, foot + V((0, 0, -.008))], [names[0], names[0], names[1], names[1], names[1]], .0265, .0140, .36, True, .40, 9)
# ---- the hands that hold the mask, from the inside
for i, (x, z, way) in enumerate(((1, .052, -.004), (1, .020, -.006), (1, -.012, -.010), (1, -.046, -.004), (-1, .040, -.006), (-1, .006, -.012), (-1, -.030, -.006), (-1, -.066, .010))):
    P = [V((x * .074, .050, z + .012)), V((x * .102, .012, z + .010)), V((x * .1035, -.026, z + .003)), V((x * .080, -.052, z - .004 + way)), V((x * (.058 + .006 * (i % 3)), -.0665, z - .014 + way * 2))]
    P = [MF @ p for p in P]; stained(tube(f'Hold{i}', curve(P, 6), lambda t: (.0088 - .0020 * t) * (1 + .30 * math.exp(-((t - .50) / .05) ** 2) + .24 * math.exp(-((t - .76) / .04) ** 2)) * (max(0, 1 - (t - .84) / .16) ** .7 + .03 if t > .84 else 1), 'claw', of('head'), 8), [cl((j / 24 - .55) / .45) for j in range(25)])
bpy.data.objects.remove(old, do_unlink=True)
for x in list(sc.objects):
    if x.name.startswith('Icosphere'): bpy.data.objects.remove(x, do_unlink=True)
# ---- weights, and all of it into three meshes: the mask comes off, and the eyes shine a little
for o, weigh in PARTS:
    groups = {}
    for v in o.data.vertices:
        for b, w in weigh(o.matrix_world @ v.co).items():
            if w > .002: (groups.get(b) or groups.setdefault(b, o.vertex_groups.new(name=b))).add([v.index], w, 'REPLACE')
def join(name, os_):
    bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in os_]; bpy.context.view_layer.objects.active = os_[0]; bpy.ops.object.join() if len(os_) > 1 else None
    o = bpy.context.view_layer.objects.active; o.name = o.data.name = name; o.data.calc_loop_triangles(); print('JOINED', name, len(o.data.vertices), len(o.data.loop_triangles), [m.name for m in o.data.materials])
    o.parent = arm; m = o.modifiers.new('arm', 'ARMATURE'); m.object = arm; return o
msk = bpy.data.objects["Mask"]; eye = [o for o, _ in PARTS if o.name.startswith('Eye')]; rest = [o for o, _ in PARTS if o != msk and o not in eye]; join("AldaneMask", [msk]); join("AldaneEyes", eye); join("AldaneBody", rest)
bpy.ops.wm.save_as_mainfile(filepath=OUT)
