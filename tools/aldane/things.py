"""What Aldane puts into the world: things.py OUT_FOLDER. Makes curtain, tatter, mask and carcosa .blend, each with its bones and movements. Started by make.py."""
import bpy, bmesh, math, os, random, sys
from mathutils import Matrix as M, Vector as V, noise
OUT = sys.argv[sys.argv.index('--') + 1]; HERE = os.path.dirname(os.path.abspath(__file__)); FPS = 30
src = open(HERE + '/body.py', encoding='utf-8').read()
KIT = src[src.index('rnd = random'):src.index('FRONT = V(')] + src[src.index('def tube('):src.index("tube('HoodRim'")] + src[src.index('def ball('):src.index("ball('Dark'")] + src[src.index('EYES = ('):src.index('MF = ')]
STRIP = src[src.index('def strip('):src.index('for i, (a, z, L) in enumerate')]; UP = V((0, 0, 1)); FRONT = V((0, -1, 0))
def begin():
    global sc, J
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.fps = FPS; J = {}; exec(KIT + STRIP, globals())
def bones(name, spec):                           # spec: bone -> (head, parent)
    global arm, REST, ORDER
    a = bpy.data.armatures.new(name); arm = bpy.data.objects.new(name, a); sc.collection.objects.link(arm); bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='EDIT')
    for n, (h, p) in spec.items():
        b = a.edit_bones.new(n); b.head = h; b.tail = V(h) + V((0, 0, .1)); b.parent = a.edit_bones.get(p) if p else None
    bpy.ops.object.mode_set(mode='OBJECT'); ORDER = list(spec); arm.animation_data_create()
def finish(name):
    global PARTS
    for o, weigh in PARTS:
        g = {}
        for v in o.data.vertices:
            for b, w in weigh(o.matrix_world @ v.co).items():
                if w > .002: (g.get(b) or g.setdefault(b, o.vertex_groups.new(name=b))).add([v.index], w, 'REPLACE')
    bpy.ops.object.select_all(action='DESELECT'); os_ = [o for o, _ in PARTS]; [o.select_set(True) for o in os_]; bpy.context.view_layer.objects.active = os_[0]
    if len(os_) > 1: bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active; o.name = o.data.name = name.capitalize(); o.parent = arm; m = o.modifiers.new('arm', 'ARMATURE'); m.object = arm; o.data.calc_loop_triangles(); print('THING', name, len(o.data.vertices), len(o.data.loop_triangles))
def clip(name, seconds, f):                      # f(t) -> bone -> ((x, y, z) metres, (x, y, z) degrees, size), in the axes of the world
    a = bpy.data.actions.new(name); a.use_fake_user = True; arm.animation_data.action = a; n = round(seconds * FPS)
    for b in ORDER: arm.pose.bones[b].rotation_mode = 'QUATERNION'
    last = {}
    for i in range(n + 1):
        got = f(i / n * seconds)
        for b in ORDER:
            mv, r, s = got.get(b, ((0, 0, 0), (0, 0, 0), 1)); pb = arm.pose.bones[b]; A = arm.data.bones[b].matrix_local.to_3x3(); x, y, z = [math.radians(v) for v in r]
            R = M.Rotation(z, 3, 'Z') @ M.Rotation(y, 3, 'Y') @ M.Rotation(x, 3, 'X'); q = (A.inverted() @ R @ A).to_quaternion()
            if b in last and q.dot(last[b]) < 0: q.negate()
            last[b] = q; pb.location = A.inverted() @ V(mv); pb.rotation_quaternion = q; pb.scale = (s, s, s); pb.keyframe_insert('location', frame=i); pb.keyframe_insert('rotation_quaternion', frame=i); pb.keyframe_insert('scale', frame=i)
def save(name):
    if arm.animation_data: arm.animation_data.action = None
    for b in arm.pose.bones: b.location, b.rotation_quaternion, b.scale = (0, 0, 0), (1, 0, 0, 0), (1, 1, 1)
    bpy.ops.wm.save_as_mainfile(filepath=f'{OUT}/{name}.blend')
sine = lambda w, p=0.: math.sin(2 * math.pi * w + p)

# ---- the curtain: a rod in the air, seven metres of heavy cloth, torn at the foot
begin(); HALF, TOP, N = 3.5, 2.75, 9; X_ = [-HALF + 2 * HALF * (i + .5) / N for i in range(N)]; LV = [TOP, 1.75, .85]
bones('curtain_rig', {'root': ((0, 0, 0), None), **{f'c{i}_{k}': ((X_[i], 0, LV[k]), 'root' if k == 0 else f'c{i}_{k - 1}') for i in range(N) for k in range(3)}})
def hang(p):
    f = cl((p.x + HALF) / (2 * HALF) * N - .5, 0, N - 1.0001); i = int(f); t = sm(f - i, .15, .85); w = {}
    k = (TOP - p.z) / .95; j = 0 if k < .6 else 1 if k < 1.55 else 2; u = sm(k, .3, .9) if k < .9 else 1 + sm(k, 1.25, 1.85); a = int(min(u, 1.999)); b = u - a
    for c, x in ((i, 1 - t), (min(i + 1, N - 1), t)):
        for l, y in ((a, 1 - b), (min(a + 1, 2), b)): w[f'c{c}_{l}'] = w.get(f'c{c}_{l}', 0) + x * y
    return w
def cur(u, v):
    x = (u * 2 - 1) * HALF; n = 26; w = u * n + .35 * nz(u * 9, 3, 0); f = .72 * math.sin(w * 6.283) + .28 * math.sin(w * 2 * 6.283 + 1.1) + .5 * nz(u * 14, v * 2.2, 8); deep = .055 + .055 * v; z = TOP - .05 - v * (TOP - .03)
    return V((x + .025 * math.cos(w * 6.283) * v, f * deep, z - .07 * abs(math.sin(w * 3.1416)) * (1 - v) ** 8))
cloth('Cloth', 30, 416, cur, lambda u: 1 - teeth(u, 31, 201, .17), 'cloth', hang, closed=False, thick=.012)
def val(u, v): x = (u * 2 - 1) * HALF * 1.01; s = abs(math.sin(u * 7 * math.pi)); z = TOP + .03 - v * (.20 + .24 * s ** .8); return V((x, -.13 - .035 * math.sin(u * 7 * 6.283 * 3) * v - .03 * math.sin(v * 9) * s, z))      # a pelmet in swags
cloth('Swags', 10, 210, val, lambda u: 1 - teeth(u, 40, 231, .10), 'gown', lambda p: hang(V((p.x, 0, TOP))), closed=False, thick=.010, lining=None)
tube('Rod', [V((-HALF - .12 + (2 * HALF + .24) * i / 40, -.03, TOP + .055 + .012 * math.sin(i * .8))) for i in range(41)], .038, 'gold', lambda p: hang(V((p.x, 0, TOP))), 12)
for s in (1, -1):
    ball('Knob', V((s * (HALF + .17), -.03, TOP + .055)), V((.085, .085, .085)), 'gold', lambda p: hang(V((p.x, 0, TOP))), 16, 10)
    tube('Spike', [V((s * (HALF + .23 + .09 * i), -.03, TOP + .055)) for i in range(3)], lambda t: .034 * (1 - t) + .002, 'gold', lambda p: hang(V((p.x, 0, TOP))), 8)
finish('curtain')
def wave(t, k=1.):
    w = t / 4; d = {}
    for i in range(N):
        p = i * .75; d[f'c{i}_0'] = ((0, 0, .012 * sine(w, p)), (1.5 * k * sine(w, p), 0, 0), 1); d[f'c{i}_1'] = ((0, 0, 0), (3.5 * k * sine(w, p - .9), 0, 0), 1); d[f'c{i}_2'] = ((0, 0, 0), (6.5 * k * sine(w * 2, p - 1.7), 0, 3 * k * sine(w, p)), 1)
    return d
def drawn(t, k):                                 # k: how far it is open
    d = wave(0, 1); 
    for i in range(N): (mx, my, mz), r, s = d[f'c{i}_0']; d[f'c{i}_0'] = ((-X_[i] * .90 * (1 - k), .10 * (1 - k) * (-1) ** i, mz + .8 * (1 - k) ** 2), (r[0] + 22 * math.sin(k * math.pi) * (1 if i % 2 else -1) * .3, 0, 0), .55 + .45 * k)
    for i in range(N): mv, r, s = d[f'c{i}_2']; d[f'c{i}_2'] = (mv, (r[0] - 26 * math.sin(k * math.pi), -10 * math.sin(k * math.pi) * (1 if X_[i] > 0 else -1), r[2]), s)
    return d
clip('arm', .36, lambda t: drawn(t, 1 - (1 - t / .36) ** 2.4)); clip('idle', 4, wave)
def up(t):
    k = t / .5; d = wave(0, 1)
    for i in range(N): h = cl(k * 1.3 - .3 * abs(X_[i]) / HALF); d[f'c{i}_0'] = ((0, 0, 1.2 * h * h), (0, 0, 0), 1 - .75 * h); d[f'c{i}_2'] = ((0, 0, 0), (35 * h, 0, 0), 1)
    return d
clip('expire', .5, up); save('curtain')

# ---- what he throws: strips of his sleeves, flying, wrapped around each other
begin(); bones('tatter_rig', {'root': ((0, 0, 0), None)}); R1 = of = (lambda b: lambda p: {b: 1}); rr = random.Random(9)
for i in range(5):
    a = i / 5 * 2 * math.pi; L = rr.uniform(1.0, 1.45); n = 26; vs, fs, edge = [], [], []; ph = rr.random() * 6; wd = rr.uniform(.10, .15)
    for j in range(n + 1):
        t = j / n; q = a + 2.6 * t + .4 * math.sin(t * 7 + ph); r = .03 + .13 * math.sin(min(1, t * 1.3) * math.pi * .75); c = V((math.cos(q) * r, .45 - 0 + t * L - .75, math.sin(q) * r * .75 + .03 * math.sin(t * 9 + ph))); s = V((math.cos(q + 1.4), .12, math.sin(q + 1.4))); w = wd * (min(1, t * 7 + .12)) * (1 if t < .75 else (1 - t) / .25 * .92 + .08) * (1 + .3 * nz(t * 7, i, 0))
        for k in range(5): e = k / 4 * 2 - 1; vs.append(c + s * (e * w / 2) + s.cross(V((0, 1, 0))) * (.015 * (1 - e * e))); edge.append(cl(abs(e) * .6 + sm(t, .65, 1)))
    for j in range(n):
        for k in range(4): b = j * 5 + k; fs.append((b, b + 1, b + 6, b + 5))
    make(f'Strip{i}', vs, fs, 'cloth', of('root'), edge, .006, 'lining')
finish('tatter'); save('tatter')

# ---- the mask he hides behind, as tall as a door
begin(); bones('mask_rig', {'root': ((0, 0, 0), None)}); mask('Great', of('root'), M.Rotation(math.radians(-4), 4, 'X'), 4.6)
ball('Behind', V((0, .015, .02)), V((.37, .085, .60)), 'void', of('root'), 36, 24); rr = random.Random(5); got = []      # somebody looks through it, with more eyes than it has holes
for s, a, b, w, h in EYES: got += [(s * a * .40 + dx, b * .635 - .055 + dz, q) for dx, dz, q in ((-.030, .022, .026), (.040, -.030, .017), (.030, .040, .012))]
for i, (x, z, q) in enumerate(got): eyeball(f'Eye{i}', V((x, -.105, z)), V((rr.uniform(-.3, .3), -1, rr.uniform(-.1, .3))).normalized(), q, of('root'))
finish('mask'); save('mask')

# ---- Lost Carcosa: black stars low over the ground, two pale suns, and what is left of the towers
begin(); rr = random.Random(21); stars = []
for i in range(17):
    for _ in range(200):
        a, r = rr.uniform(0, 6.283), 5.9 * math.sqrt(rr.uniform(.03, 1)); p = V((math.cos(a) * r, math.sin(a) * r, rr.uniform(.45, 1.5)))
        if all((p - q).xy.length > 1.7 for q, _ in stars): break
    stars.append((p, rr.uniform(.20, .46)))
SUN = [(V((2.6, 3.1, 1.9)), .42), (V((-3.4, 1.5, 1.6)), .30)]; TW = [(rr.uniform(-.12, .12) + i / 9 * 6.283, rr.uniform(5.7, 6.15), rr.uniform(.8, 1.75), rr.uniform(-9, 9), rr.uniform(-9, 9)) for i in range(9)]
bones('carcosa_rig', {'root': ((0, 0, 0), None), **{f's{i}': (p, 'root') for i, (p, _) in enumerate(stars)}, **{f'sun{i}': (p, 'root') for i, (p, _) in enumerate(SUN)}, **{f't{i}': ((math.cos(a) * r, math.sin(a) * r, 0), 'root') for i, (a, r, *_) in enumerate(TW)}})
def star(name, c, R, w):
    n = rr.choice((5, 6, 7)); vs = [c + V((0, 0, R * .30)), c - V((0, 0, R * .30))]; tilt = M.Rotation(rr.uniform(-.5, .5), 3, 'X') @ M.Rotation(rr.uniform(-.5, .5), 3, 'Y')
    for i in range(2 * n): a = i / (2 * n) * 6.283; q = R * (rr.uniform(.85, 1.35) if i % 2 == 0 else .36); vs.append(c + tilt @ V((math.cos(a) * q, math.sin(a) * q, 0)))
    return make(name, vs, [(0, 2 + i, 2 + (i + 1) % (2 * n)) for i in range(2 * n)] + [(1, 2 + (i + 1) % (2 * n), 2 + i) for i in range(2 * n)], 'star', w, smooth=False)
for i, (p, R) in enumerate(stars): star(f'Star{i}', p, R, of(f's{i}'))
for i, (p, R) in enumerate(SUN): ball(f'Sun{i}', p, V((R, R, R * .55)), 'sun', of(f'sun{i}'), 40, 24)
for i, (a, r, h, lx, ly) in enumerate(TW):       # narrow towers with broken tops, leaning
    c = V((math.cos(a) * r, math.sin(a) * r, -.05)); T_ = M.Rotation(math.radians(lx), 3, 'X') @ M.Rotation(math.radians(ly), 3, 'Y'); w = .13 + .06 * rr.random(); lv = [(0, 1.35), (.12, 1.2), (.14, 1.0), (.55, .86), (.57, 1.02), (.62, 1.02), (.64, .80), (.92, .66), (.94, .84), (.98, .84)]; vs, fs = [], []; m = 6
    for z, s in lv: vs += [c + T_ @ V((math.cos(k / m * 6.283) * w * s, math.sin(k / m * 6.283) * w * s, z * h)) for k in range(m)]
    vs += [c + T_ @ V((math.cos(k / m * 6.283) * w * .5, math.sin(k / m * 6.283) * w * .5, h * (1.02 + .22 * rr.random()))) for k in range(m)]; g = len(lv) + 1
    for j in range(g - 1): fs += [(j * m + k, j * m + (k + 1) % m, (j + 1) * m + (k + 1) % m, (j + 1) * m + k) for k in range(m)]
    fs.append(tuple(range((g - 1) * m, g * m))); make(f'Tower{i}', vs, fs, 'tower', of(f't{i}'), smooth=False)
finish('carcosa')
PH = [rr.random() * 6.283 for _ in range(40)]
def sky(t, k=1.):
    w = t / 8; d = {}
    for i in range(len(stars)): d[f's{i}'] = ((.10 * sine(w, PH[i]), .10 * sine(w, PH[i] + 1.6), .10 * sine(w * 2, PH[i])), (0, 0, 360 * w * (1 if i % 2 else -1)), 1)
    for i in range(2): d[f'sun{i}'] = ((.35 * sine(w, i * 2.), .35 * sine(w, i * 2. + 1.57), .08 * sine(w, i)), (0, 0, 0), 1 + .03 * sine(w * 3, i))
    return d
def rises(t):
    d = sky(0)
    for i in range(len(stars)): k = 1 - (1 - cl((t - .02 * i) / .5)) ** 3; m, r, s = d[f's{i}']; d[f's{i}'] = ((m[0], m[1], m[2] - (stars[i][0].z + .4) * (1 - k)), (0, 0, 200 * (1 - k)), .1 + .9 * k)
    for i in range(2): k = 1 - (1 - cl((t - .1) / .7)) ** 3; m, r, s = d[f'sun{i}']; d[f'sun{i}'] = ((m[0], m[1], m[2] - 2.6 * (1 - k)), r, s)
    for i in range(len(TW)): k = 1 - (1 - cl((t - .03 * i) / .5)) ** 3; d[f't{i}'] = ((0, 0, -2.3 * (1 - k)), (0, 0, 0), 1)
    return d
clip('arm', .85, rises); clip('idle', 8, sky)
def sinks(t):
    k = (t / .6) ** 2; d = sky(0)
    for i in range(len(stars)): m, r, s = d[f's{i}']; d[f's{i}'] = ((m[0], m[1], m[2] - (stars[i][0].z + .5) * k), (0, 0, 120 * k), 1 - .7 * k)
    for i in range(2): m, r, s = d[f'sun{i}']; d[f'sun{i}'] = ((m[0], m[1], m[2] - 2.8 * k), r, s)
    for i in range(len(TW)): d[f't{i}'] = ((0, 0, -2.3 * k), (0, 0, 0), 1)
    return d
clip('expire', .6, sinks); save('carcosa')
