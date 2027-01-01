"""Sexton Vane's body on Orsin's skeleton: body.py ORSIN.glb OUT.blend Started by make.py. Borrows the tailoring (cloth, tube, ball, limbs) from Aldane's.
A gaunt ringer in a mud-stained coat who wears his broken bell: bronze gone green, with a crack in front that is wide enough for one eye.
He is tied up in what he took from the tower: chain over the shoulder, the bell rope with its red woollen grip around his waist, the keys, a hand bell."""
import bpy, bmesh, math, os, random, sys
from mathutils import Matrix as M, Vector as V, noise
A = sys.argv[sys.argv.index('--') + 1:]; SRC, OUT = A[0], A[1]
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.fps = 30
bpy.ops.import_scene.gltf(filepath=SRC)
arm = next(o for o in sc.objects if o.type == 'ARMATURE'); arm.name = 'Vane'; arm.data.pose_position = 'REST'; bpy.context.view_layer.update()
old = [o for o in sc.objects if o.type == 'MESH']
bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='EDIT'); EB = arm.data.edit_bones
for b in list(EB):
    if b.name.startswith('lid.') or b.name in ('ponytail', 'reliquary', 'socket_fan_l', 'socket_card_r'): EB.remove(b)
b = EB.new('grip'); b.head = EB['hand_r'].head + (EB['middle_01_r'].head - EB['hand_r'].head) * .95 + V((.030, 0, -.022)); b.tail = b.head + V((0, 0, .08)); b.parent = EB['hand_r']      # where the chain begins
bpy.ops.object.mode_set(mode='OBJECT'); bpy.context.view_layer.update()
J = {b.name: arm.matrix_world @ b.head_local for b in arm.data.bones}
src = open(os.path.dirname(os.path.abspath(__file__)) + '/../aldane/body.py', encoding='utf-8').read()
def part(a, b): return src[src.index(a):src.index(b)]
exec(part('rnd = random', 'FRONT = V(') + 'FRONT = V((0, -1, 0)); UP = V((0, 0, 1)); X = V((1, 0, 0))\n' + part('def folds(', 'UND = [') + part('def tube(', "tube('HoodRim'") + part('def ball(', "ball('Dark'") + part('def eyeball(', 'MF = ') + part('def curve(', 'r = random.Random(4)') + part('def along(', "for s in ('_l', '_r'):\n    h, el"))
def leg(s):
    hip, knee, foot = J['thigh' + s], J['calf' + s], J['foot' + s]
    def w(p):
        if p.z > hip.z - .02: return {'thigh' + s: .6, 'pelvis': .4}
        t = sm(p.z, knee.z - .055, knee.z + .055); u = sm(p.z, foot.z - .01, foot.z + .05)
        return {'thigh' + s: t, 'calf' + s: (1 - t) * u, 'foot' + s: (1 - t) * (1 - u)}
    return w
# ---- legs: thin, in trousers that are tied up below the knee, and heavy boots
for s in ('_l', '_r'):
    k = 1 if s == '_l' else -1; hip, knee, foot, toe = J['thigh' + s], J['calf' + s], J['foot' + s], J['ball' + s]; w = leg(s)
    line = curve([hip + V((0, .006, .05)), hip.lerp(knee, .5) + V((.004 * k, -.012, 0)), knee, knee.lerp(foot, .45) + V((0, .016, 0)), foot + V((0, .004, .05))], 9); n = len(line) - 1
    o = tube('Trousers' + s, line, lambda t: lerp([(1.0, .088), (.75, .072), (.5, .057), (.25, .052), (.0, .040)], 1 - t)[0] * (1 + .10 * nz(t * 13, k, 2) + .06 * math.sin(t * 60)), 'gown', w, 20)
    for v in o.data.vertices: q = .010 * nz(v.co.x * 30, v.co.y * 30, v.co.z * 16); v.co += V((v.co.x - (hip.x + foot.x) / 2, v.co.y, 0)).normalized() * q
    for i in range(7):                                                       # strips of linen around the shin
        z = .47 - i * .032; t = (knee.z - z) / (knee.z - foot.z); c = knee.lerp(foot, t) + V((0, .014 * math.sin(t * 3.1), 0)); r = .060 - .016 * t; a0 = rnd.random() * 6; tilt = rnd.uniform(-.30, .30)
        tube(f'Shin{i}{s}', [c + V((math.cos(a0 + j / 20 * 6.4) * r, math.sin(a0 + j / 20 * 6.4) * r, .010 * math.sin(a0 + j / 20 * 6.3) + tilt * .03 * math.cos(j / 20 * 6.3))) for j in range(21)], .0165, 'linen', w, 6, .42)
    shaft = [foot + V((0, .006, .225)), foot + V((0, .008, .16)), foot + V((0, .010, .09)), foot + V((0, .012, .03)), foot + V((0, .018, -.02)), foot + V((0, .018, -.066))]
    tube('Boot' + s, curve(shaft, 5), lambda t: lerp([(1.0, .066), (.9, .061), (.55, .052), (.25, .056), (.1, .058), (0, .050)], 1 - t)[0], 'leather', w, 18)
    tube('Cuff' + s, [shaft[0] + V((math.cos(j / 24 * 6.2832) * .066, math.sin(j / 24 * 6.2832) * .066, .004 * math.sin(j))) for j in range(25)], .010, 'leather', w, 7)
    fwd = V(((toe - foot).x, (toe - foot).y, 0)).normalized(); sole = V((foot.x, foot.y, 0))
    def boot(t): return lerp([(1.0, .038, .030), (.86, .052, .050), (.62, .046, .056), (.40, .054, .044), (.18, .050, .034), (.06, .038, .028), (0, .012, .010)], 1 - t)
    vs, fs, m = [], [], 16
    for i in range(23):
        t = i / 22; wide, high = boot(t); c = sole + fwd * (-.060 + .300 * t); side = V((-fwd.y, fwd.x, 0))
        for j in range(m):
            a = j / m * 6.2832; x, y = math.cos(a), math.sin(a); vs.append(c + side * x * wide + V((0, 0, max(.004, .006 + high + y * high * (1 if y > 0 else 1.05)))))
    for i in range(22): fs += [(i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j) for j in range(m)]
    fs += [tuple(range(m - 1, -1, -1)), tuple(range(22 * m, 23 * m))]
    def ww(p, s=s, toe=toe): u = sm(-(p.y - toe.y), -.03, .03); return {'foot' + s: 1 - u, 'ball' + s: u}
    make('Foot' + s, vs, fs, 'leather', ww)
    for i in range(4): c = foot + fwd * (.045 + .030 * i) + V((0, 0, .042 - .013 * i)); tube(f'Lace{i}{s}', [c + V((-fwd.y, fwd.x, 0)) * x + V((0, 0, -abs(x) * .6)) for x in (-.032, -.016, 0, .016, .032)], .0038, 'rope', ww, 5)
# ---- the body under the coat
BOD = [(1.60, .060, .058), (1.55, .120, .080), (1.48, .158, .100), (1.38, .152, .104), (1.25, .128, .092), (1.14, .112, .086), (1.04, .124, .096), (.96, .120, .100), (.90, .09, .08)]
def shirt(u, v):
    z = 1.60 - v * .70; rx, ry = lerp(BOD, z); a = u * 6.2832; rib = .004 * math.sin(z * 150) * sm(z, 1.2, 1.3) * sm(z, 1.5, 1.42); k = 1 + .035 * folds(u, v, 9, 9) * sm(z, 1.45, 1.1)
    return V((math.sin(a) * rx * k, .014 - math.cos(a) * (ry * k + rib), z))
cloth('Shirt', 44, 64, shirt, lambda u: 1, 'linen', lambda p: spine(min(p.z, 1.63)) if p.z > 1.0 else {'pelvis': 1}, lining=None, thick=0)
# ---- the coat: long, open in front, its foot torn and black with mud
COAT = [(1.615, .088, .088), (1.585, .168, .112), (1.50, .206, .134), (1.34, .184, .136), (1.16, .148, .122), (1.07, .150, .126), (.95, .178, .158), (.68, .232, .214), (.42, .282, .268), (.20, .318, .310)]
def coat(u, v):
    z = 1.615 - v * 1.39; rx, ry = lerp(COAT, z); a = u * 6.2832
    gap = .16 + .40 * sm(z, 1.60, 1.42) * sm(z, 1.08, 1.24) + .46 * sm(z, 1.02, .35); a2 = gap + u * (6.2832 - 2 * gap)
    amp = .15 * sm(z, 1.06, .40) + .020; k = 1 + amp * folds(a2 / 6.283, v, 14, 9); trail = .08 * sm(z, .7, .1) * max(0, -math.cos(a2))
    return V((math.sin(a2) * rx * k, .014 - math.cos(a2) * ry * k + trail, z + .010 * nz(math.sin(a) * 4, math.cos(a) * 4, 2)))
def torn(u): return 1.0 - teeth(u, 11, 5, .26) - .035 * abs(nz(u * 60, 3, 8)) - .06 * (.5 + .5 * math.cos(u * 6.283))
cloth('Coat', 52, 190, coat, torn, 'cloth', skirt, closed=False, thick=.009)
for e, off in ((0, 1), (1, -1)):                                             # lapels, rolled over
    def lapel(u, v, e=e, off=off):
        q = .015 + v * .26; b = coat(e, q); s = math.sin(u * 3.1416); wide = .075 * (1 - v) ** .5 * sm(v, -.02, .10) + .012; n = V((off, -.9, 0)).normalized(); return b + V((off * wide * u * 1.05, -.010 - .016 * s - .012 * u, .012 * u))
    cloth('Lapel' + 'lr'[e], 20, 10, lapel, lambda u: 1, 'lining', shoulder, closed=False, thick=.007, turn=e == 1)
def cape(u, v):                                                              # a short cape over narrow shoulders, its foot in rags
    t = [(0, .092, .096, 1.640), (.16, .150, .118, 1.622), (.36, .236, .146, 1.572), (.58, .288, .170, 1.490), (1.0, .322, .202, 1.290)]
    for p, q in zip(t, t[1:]):
        if v <= q[0] + 1e-6: f = (v - p[0]) / (q[0] - p[0]); rx, ry, z = [a + (b - a) * f for a, b in zip(p[1:], q[1:])]; break
    a = u * 6.2832; k = 1 + .10 * sm(v, .25, .9) * folds(u, v, 31, 8); return V((math.sin(a) * rx * k, .010 - math.cos(a) * ry * k, z - .045 * sm(v, .4, 1) * (1 - abs(math.sin(a)))))
def rags(u): f = .5 + .5 * math.cos(u * 6.283); return 1 - min(.9, teeth(u, 13, 44, .34) + .40 * f ** 3)
cloth('Cape', 30, 150, cape, rags, 'cloth', shoulder, thick=.008)
def patch(name, f, u0, v0, du, dv, mat, weigh):                               # sewn on with big stitches
    P = lambda a, b: f(u0 + du * a + .003 * nz(a * 5, b * 5, u0 * 90), v0 + dv * b + .004 * nz(a * 4, b * 4, v0 * 70))
    def at(a, b): p = P(a, b); n = (P(a + .05, b) - P(a - .05, b)).cross(P(a, b + .05) - P(a, b - .05)).normalized(); c = V((0, .014, p.z)); n = n if n.dot(p - c) > 0 else -n; return p + n * .006
    cloth(name, 8, 8, at, lambda u: 1, mat, weigh, closed=False, thick=.004, lining=None)
    for i in range(14):
        a, b = ((i % 4) / 3 * .9 + .05, 0 if i < 4 else 1) if i < 8 else (0 if i < 11 else 1, ((i - 8) % 3) / 2 * .8 + .1); d = .07 if i < 8 else 0; e = 0 if i < 8 else .07
        p, q = at(a + e, b + d), at(a - e, b - d); n = (p - V((0, .014, p.z))).normalized() * .004; tube(f'{name}S{i}', [p + n, (p + q) / 2 + n * 1.6, q + n], .0022, 'rope', weigh, 4)
patch('Patch0', coat, .30, .50, .045, .085, 'linen', skirt); patch('Patch1', coat, .71, .64, .050, .080, 'leather', skirt); patch('Patch2', cape, .80, .40, .050, .22, 'leather', shoulder)
# ---- sleeves to the middle of the forearm, and bandaged arms
for s in ('_l', '_r'):
    sh, el, wr = J['upperarm' + s], J['lowerarm' + s], J['hand' + s]; end = el.lerp(wr, .50); L1, L2 = (el - sh).length, (end - el).length; T_ = L1 + L2; axs = curve([sh - (el - sh).normalized() * .03, sh.lerp(el, .5), el, end], 12)
    def sleeve(u, v, axs=axs, s=s):
        x = v * (len(axs) - 1); i = min(len(axs) - 2, int(x)); p = axs[i].lerp(axs[i + 1], x - i); ax = (axs[i + 1] - axs[i]).normalized(); f = ax.cross(V((0, 1, .2))).normalized(); g = ax.cross(f); a = u * 6.2832
        r = (.060 - .010 * sm(v, 0, .5) + .012 * sm(v, .75, 1)) * (1 + (.05 + .07 * sm(v, .5, 1) + .06 * math.exp(-((v - .60) / .1) ** 2)) * folds(u, v * 2, 60, 5) + .05 * math.sin(v * 50 + 3 * nz(u * 4, 2, 1)) * math.exp(-((v - .60) / .14) ** 2)); return p + (f * math.cos(a) + g * math.sin(a)) * r
    W = along(['upperarm' + s, 'lowerarm' + s], [sh, el, wr])
    def weigh(p, W=W, s=s, sh=sh, el=el): d = (p - sh).dot((el - sh).normalized()); c = .35 * sm(d, .06, -.03); return {**{k: x * (1 - c) for k, x in W(p).items()}, 'clavicle' + s: c}
    cloth('Sleeve' + s, 34, 60, sleeve, lambda u: 1 - teeth(u, 7, 71, .10), 'cloth', weigh, thick=.007, turn=True)
    fore = along(['lowerarm' + s, 'hand' + s], [el, wr, wr + (wr - el).normalized() * .06]); ax = (wr - el).normalized(); f = ax.orthogonal().normalized(); g = ax.cross(f)
    tube('Fore' + s, [el.lerp(wr, t / 10 * 1.02) for t in range(11)], lambda t: .034 - .011 * t + .004 * math.sin(t * 9), 'skin', fore, 12)
    turns = [el.lerp(wr, .42 + .62 * t) + (f * math.cos(t * 50) + g * math.sin(t * 50)) * (.0325 - .0085 * t) for t in [i / 110 for i in range(111)]]
    tube('Band' + s, turns, lambda t: .0115 * (1 + .2 * nz(t * 40, 1, 2)), 'linen', fore, 6, .42)
    hand, mid = J['hand' + s], (J['index_01' + s] + J['pinky_01' + s]) / 2; pal = (J['index_01' + s] - J['pinky_01' + s])
    tube('Palm' + s, [hand - ax * .012, hand.lerp(mid, .35), hand.lerp(mid, .75), mid + (mid - hand) * .10], lambda t: .027 + .016 * sm(t, .1, .7) - .006 * sm(t, .8, 1), 'skin', of('hand' + s), 12, .55)
    for i in range(3): c = hand.lerp(mid, .28 + .27 * i); n = (mid - hand).normalized(); a = pal.normalized(); b = n.cross(a).normalized(); tube(f'Wrap{i}{s}', [c + n * .006 * math.sin(j) + a * math.cos(j / 18 * 6.35) * (.037 + .006 * i) + b * math.sin(j / 18 * 6.35) * .026 for j in range(19)], .0098, 'linen', of('hand' + s), 6, .5)
    for q, r_ in (('index', .0098), ('middle', .0102), ('ring', .0098), ('pinky', .0086), ('thumb', .0110)):
        a, b, c = (J[f'{q}_0{i}{s}'] for i in (1, 2, 3)); d = (c - b).normalized(); e = c + d * (c - b).length * 1.15
        limb('Finger_' + q + s, [hand + (a - hand) * .25, a, b, c, e], ['hand' + s, f'{q}_01{s}', f'{q}_02{s}', f'{q}_03{s}'], r_ * 1.34, r_ * 1.0, .26, False, .80)
# ---- what he is tied up in
def links(name, pts, size, mat, weigh, thick=.17, twist=0.):                  # a chain: real links along a line
    d = [0.]; 
    for a, b in zip(pts, pts[1:]): d.append(d[-1] + (b - a).length)
    step = size * .68; n = int(d[-1] / step); got = []
    def at(x):
        i = max(0, min(len(pts) - 2, next((i for i, q in enumerate(d) if q > x), len(d)) - 1)); return pts[i].lerp(pts[i + 1], (x - d[i]) / max(1e-6, d[i + 1] - d[i])), (pts[i + 1] - pts[i]).normalized()
    for i in range(n):
        c, ax = at((i + .5) * step); out = V((c.x, c.y - .014, 0)).normalized() if name != 'Sling' else V((0, 0, 1)); f = (out - ax * out.dot(ax)).normalized(); g = ax.cross(f); a = (.35 if i % 2 else 1.25) + twist; side = f * math.cos(a) + g * math.sin(a)
        half, rad = size * .27, size * .23; loop = [c + ax * (half * (1 if math.cos(q) > 0 else -1) + rad * math.cos(q)) + side * rad * math.sin(q) for q in [j / 14 * 6.2832 + .22 for j in range(15)]]
        got.append(tube(f'{name}{i}', loop, size * thick * .5, mat, weigh, 6))
    return got
over = [V(p) for p in ((-.150, .030, 1.640), (-.110, -.085, 1.600), (-.045, -.128, 1.490), (.040, -.146, 1.370), (.118, -.120, 1.240), (.165, -.020, 1.150), (.120, .120, 1.190), (.020, .175, 1.340), (-.080, .165, 1.510), (-.150, .095, 1.615), (-.150, .030, 1.640))]
over = [V((p.x * 1.10, .014 + (p.y - .014) * 1.12, p.z)) for p in over]
links('Sling', curve(over, 8), .062, 'iron', shoulder)
links('Sling2', curve([V((p.x * 1.03 + .012, p.y * 1.03, p.z - .050)) for p in over], 8), .062, 'iron', shoulder, twist=.5)
WA = lambda a, z, r=1.: V((math.sin(a) * .158 * r, .014 - math.cos(a) * .134 * r, z))
hips = lambda p: {'pelvis': .55, 'spine_01': .45}
def rope(name, pts, r, weigh, mat='rope'):
    o = tube(name, pts, r, mat, weigh, 12); n = len(pts)                      # three strands, twisted
    for i, v in enumerate(o.data.vertices):
        q = i // 12
        if q < n: c = pts[q]; v.co = c + (v.co - c) * (1 + .22 * math.cos(3 * ((i % 12) / 12 * 6.2832) + q * .9))
    return o
for i in range(3): rope(f'Rope{i}', [WA(j / 96 * 6.2832, 1.070 + .024 * (i - 1) + .006 * math.sin(j / 96 * 6.2832 * 2 + i), 1.03) for j in range(97)], .0135, hips)
def hang(p):                                                                  # what hangs in front goes with the coat
    d1, d2 = sm(p.z, 1.02, .84), sm(p.z, .74, .56); s = 'l' if p.x > 0 else 'r'; f = 'f' if p.y < 0 else 'b'; return {'pelvis': 1 - d1, f'coat_{f}1_{s}': d1 * (1 - d2), f'coat_{f}2_{s}': d1 * d2}
kn = WA(.42, 1.065, 1.14); ball('Knot', kn, V((.036, .030, .034)), 'rope', hips, 16, 10)
for i, (dx, end, r) in enumerate(((.012, .70, .0135), (-.020, .60, .0135))):
    rope(f'Fall{i}', curve([kn + V((0, -.014, 0)), kn + V((dx, -.030, -.10)), kn + V((dx * 1.7, -.046, -.22)), V((kn.x + dx * 2.2, kn.y - .070, end))], 16), r, hang)
def grip(top, low, name):                                                     # the woollen grip of a bell rope, red and white
    o = tube(name, [top.lerp(low, j / 30) for j in range(31)], lambda t: .030 * (sm(t, -.02, .16) * sm(t, 1.02, .86)) ** .5 + .006, 'sally', hang, 16)
    for v in o.data.vertices: v.co += V((nz(v.co.x * 160, v.co.y * 160, v.co.z * 160), nz(v.co.x * 160, 7, v.co.z * 160), 0)) * .005
a, b = V((kn.x + .012 * 2.2, kn.y - .070, .71)), V((kn.x + .012 * 2.2, kn.y - .090, .46)); grip(a, b, 'Sally'); rope('Tail', [b.lerp(b + V((.004, -.004, -.075)), j / 10) for j in range(11)], .012, hang)
def ring(name, c, r, thick, n, mat, weigh): f = n.orthogonal().normalized(); g = n.cross(f); return tube(name, [c + (f * math.cos(j / 28 * 6.2832) + g * math.sin(j / 28 * 6.2832)) * r for j in range(29)], thick, mat, weigh, 7)
kr = WA(-1.15, 1.000, 1.24); ring('KeyRing', kr, .040, .0040, V((-.9, -.4, .1)).normalized(), 'brass', hang)
for i, t in enumerate((-.35, 0, .30, .62)):
    top = kr + V((.006 * i, math.sin(t) * .036, -math.cos(t) * .038)); way = V((-.10 + .05 * i, math.sin(t) * .35, -1)).normalized(); L = .088 + .014 * (i % 2); low = top + way * L; side = way.cross(V((1, .2, 0))).normalized()
    ring(f'Bow{i}', top + way * .012, .013, .0032, V((-1, .25 * i, 0)).normalized(), 'brass', hang); tube(f'Key{i}', [top + way * .024, low], .0035, 'brass', hang, 7)
    for h in (.012, .024): tube(f'Bit{i}{h}', [low - way * h, low - way * h + side * .019], .0036, 'brass', hang, 6)
def lathe(name, prof, place, mat, weigh, n=28): return make(name, [place @ V((math.sin(j / n * 6.2832) * r, math.cos(j / n * 6.2832) * r, z)) for z, r in prof for j in range(n)], [(i * n + j, (i + 1) * n + j, (i + 1) * n + (j + 1) % n, i * n + (j + 1) % n) for i in range(len(prof) - 1) for j in range(n)], mat, weigh)
at = M.Translation(WA(2.25, .985, 1.45)) @ M.Rotation(.16, 4, 'X'); small = [(.052, .004), (.050, .022), (.040, .031), (.015, .037), (-.015, .045), (-.030, .056), (-.036, .058), (-.034, .050), (.030, .028)]
lathe('HandBell', small, at, 'brass', hang); tube('Handle', [at @ V((0, 0, .05 + .012 * j)) for j in range(7)], lambda t: .008 + .005 * math.sin(t * 3.1), 'leather', hang, 9); ball('Tongue', at @ V((0, 0, -.040)), V((.011, .011, .013)), 'iron', hang, 10, 8)
# ---- a scarf, wound around a neck that is too thin
NK = J['neck_01']
ball('Neck', NK + V((0, .004, .05)), V((.056, .058, .120)), 'skin', cowl, 20, 12)
for i in range(5):
    z = 1.585 + .026 * i; r = .118 - .010 * i; tilt = .05 * math.sin(i * 2.1)
    o = tube(f'Scarf{i}', [V((math.sin(a) * r * (1 + .05 * math.sin(a * 3 + i)), -.018 - math.cos(a) * r * (1 + .05 * math.cos(a * 2 + i)), z + tilt * math.sin(a + i) + .008 * math.sin(a * 2 + i * 1.7))) for a in [j / 48 * 6.2832 + 3.0 + .2 * i for j in range(49)]], lambda t, i=i: .030 * (1 + .20 * nz(t * 9, i, 5)), 'scarf', cowl, 14, .70)
    for v in o.data.vertices: q = V((v.co.x, v.co.y + .018, 0)).normalized(); v.co += q * .004 * math.sin(v.co.z * 420 + 9 * nz(v.co.x * 9, v.co.y * 9, i))
def tail(u, v):
    p = curve([V((-.035, .105, 1.610)), V((-.055, .178, 1.550)), V((-.085, .212, 1.40)), V((-.100, .228, 1.14)), V((-.110, .250, .98))], 12); x = v * (len(p) - 1); i = min(len(p) - 2, int(x)); c = p[i].lerp(p[i + 1], x - i); return c + V(((u - .5) * (.085 + .05 * v), .012 * math.sin(u * 9 + v * 5) + .010 * nz(u * 4, v * 5, 1), .012 * math.sin(u * 3)))
def behind(p): t = sm(p.z, .95, 1.30); return {**{k: v * t for k, v in shoulder(p).items()}, 'coat_b1_l': .2 * (1 - t), 'coat_b1_r': .8 * (1 - t)}
cloth('ScarfEnd', 34, 12, tail, lambda u: 1 - teeth(u, 3, 9, .16), 'scarf', behind, closed=False, thick=.007, lining=None)
# ---- the head, and the bell over it
HD = J['head']; BELL = M.Translation(HD + V((0, .010, .010))) @ M.Rotation(math.radians(-7), 4, 'X') @ M.Rotation(math.radians(4), 4, 'Y')
PROF = [(0, .352, .010), (.05, .351, .058), (.10, .344, .101), (.16, .324, .133), (.24, .284, .149), (.34, .232, .154), (.48, .164, .160), (.62, .098, .171), (.75, .042, .190), (.86, -.001, .218), (.94, -.030, .243), (1.0, -.048, .252)]      # from the crown down to the lip
HIT = .30                                                                    # where the crack is: on its left of the middle
def split(v):                                                                # half the width of the crack, in turns
    jag = .5 * abs((v * 9.3) % 1 - .5) + .32 * abs((v * 21.7 + .3) % 1 - .5); return (.0235 + .060 * sm(v, .52, 1.0) + .020 * (jag - .18)) * sm(v, .30, .47)
def bell(u, v):
    if v < .30 and u > .9999: u = 0.
    for p, q in zip(PROF, PROF[1:]):
        if v <= q[0] + 1e-6: f = (v - p[0]) / (q[0] - p[0]); z, r = [a + (b - a) * f for a, b in zip(p[1:], q[1:])]; break
    w = split(v); a = HIT + 6.2832 * (w * (1.0 + .35 * math.sin(v * 40)) + u * (1 - 2 * w)); off = .05 * math.sin(v * 23) * sm(v, .3, .5) * (1 - abs(2 * u - 1)) ** 9
    band = sum(h * math.exp(-((v - c) / b) ** 2) for c, b, h in ((.265, .010, .0055), (.300, .006, .0035), (.430, .007, .0035), (.690, .008, .0045), (.715, .006, .0030), (.800, .007, .0035)))      # raised lines, as the founder cast them
    dent = -.016 * math.exp(-(((a - 4.1) % 6.2832 - 0) / .32) ** 2 - ((v - .62) / .10) ** 2) - .010 * math.exp(-((a - 2.3) / .25) ** 2 - ((v - .50) / .08) ** 2); r += band + dent + .0016 * nz(math.sin(a) * 6, math.cos(a) * 6, v * 9)
    return BELL @ V((math.sin(a) * r, -math.cos(a) * r, z))
def chipped(u): return 1 - .030 * max(0, nz(u * 22, 4, 4)) * min(1, 12 * u, 12 - 12 * u) - .05 * math.exp(-((u - .62) / .018) ** 2)
ofh = of('head')
plain = make
def make(name, vs, fs, mat, weigh, edge=None, *rest, **more):                 # above the crack both edges are one
    first, to = {}, []
    for i, v in enumerate(vs): to.append(first.setdefault((round(v.x, 5), round(v.y, 5), round(v.z, 5)), i))
    return plain(name, vs, [tuple(dict.fromkeys(to[i] for i in f)) for f in fs], mat, weigh, None, *rest, **more)
cloth('Bell', 68, 136, bell, chipped, 'bronze', ofh, closed=False, thick=.0135, lining='inside')
make = plain
for i in range(3):                                                            # the loops it hung by, one broken off
    a = i * 1.0472 + .3; p = [V((math.cos(a) * .050, math.sin(a) * .050, .338)), V((math.cos(a) * .052, math.sin(a) * .052, .383)), V((math.cos(a) * .026, math.sin(a) * .026, .410)), V((-math.cos(a) * .026, -math.sin(a) * .026, .410)), V((-math.cos(a) * .052, -math.sin(a) * .052, .383)), V((-math.cos(a) * .050, -math.sin(a) * .050, .338))]
    p = curve(p, 6); tube(f'Crown{i}', [BELL @ q for q in (p if i else p[:13])], .0125, 'bronze', ofh, 9)
tube('Stock', [BELL @ V((0, 0, .343 + .012 * j)) for j in range(7)], lambda t: .022 - .004 * t, 'bronze', ofh, 12)
SIDE = M.Rotation(HIT * .45, 3, 'Z')                                          # the face is turned to the crack
def face():                                                                  # starved, and the lower half is under the scarf
    c, n, m = HD + V((0, -.002, .066)), 56, 40; vs = []
    for j in range(m + 1):
        for i in range(n):
            e, a = math.pi * j / m, i / n * 6.2832 - 3.1416; x, y, z = math.sin(e) * math.sin(a), -math.sin(e) * math.cos(a), math.cos(e); f = sm(-y, .1, .6); q = V((x * .080, y * .096, z * .125)); d = 0
            for s in (1, -1):
                d -= .021 * math.exp(-((x * s - .40) / .17) ** 2 - ((z - .17) / .12) ** 2); d += .010 * math.exp(-((x * s - .42) / .24) ** 2 - ((z - .36) / .07) ** 2) + .010 * math.exp(-((x * s - .62) / .16) ** 2 - ((z + .08) / .08) ** 2) - .016 * math.exp(-((x * s - .55) / .16) ** 2 - ((z + .38) / .18) ** 2)
            d += .026 * math.exp(-(x / .095) ** 2) * sm(z, .22, -.10) * sm(z, -.24, -.14) + .006 * math.exp(-(x / .07) ** 2 - ((z - .12) / .15) ** 2) - .005 * math.exp(-((z + .36) / .025) ** 2 - (x / .30) ** 2)
            vs.append(c + SIDE @ (q + q.normalized() * d * f))
    make('Face', vs, [(j * n + i, (j + 1) * n + i, (j + 1) * n + (i + 1) % n, j * n + (i + 1) % n) for j in range(m) for i in range(n)], 'face', ofh)
    for s, nm in ((1, 'L'), (-1, 'R')): eyeball('Eye' + nm, c + SIDE @ V((s * .0315, -.0625, .020)), SIDE @ V((.02, -1, -.05)).normalized(), .0165, ofh)
face()
for o in old: bpy.data.objects.remove(o, do_unlink=True)
for x in list(sc.objects):
    if x.name.startswith('Icosphere'): bpy.data.objects.remove(x, do_unlink=True)
for o, weigh in PARTS:
    groups = {}
    for v in o.data.vertices:
        got = {b: w for b, w in weigh(o.matrix_world @ v.co).items() if w > .002}; all_ = sum(got.values())
        for b, w in got.items(): (groups.get(b) or groups.setdefault(b, o.vertex_groups.new(name=b))).add([v.index], w / all_, 'REPLACE')
def join(name, os_):
    bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in os_]; bpy.context.view_layer.objects.active = os_[0]; bpy.ops.object.join() if len(os_) > 1 else None
    o = bpy.context.view_layer.objects.active; o.name = o.data.name = name; o.data.calc_loop_triangles(); print('JOINED', name, len(o.data.vertices), len(o.data.loop_triangles), [m.name for m in o.data.materials])
    o.parent = arm; m = o.modifiers.new('arm', 'ARMATURE'); m.object = arm; return o
up = [o for o, _ in PARTS if o.name.startswith(('Bell', 'Crown', 'Stock', 'Eye', 'Face'))]; rest = [o for o, _ in PARTS if o not in up]
join('VaneBell', up); join('VaneBody', rest)
bpy.ops.wm.save_as_mainfile(filepath=OUT)
