"""The clapper and its chain: things.py OUT_FOLDER. Makes clapper.blend and link.blend. Started by make.py.
The clapper's middle is its bulb, the heavy part that hits. The chain comes from -Z, in the game's axes; here that is +Y."""
import bpy, bmesh, math, os, random, sys
from mathutils import Matrix as M, Vector as V, noise
OUT = sys.argv[sys.argv.index('--') + 1]
src = open(os.path.dirname(os.path.abspath(__file__)) + '/../aldane/body.py', encoding='utf-8').read()
def part(a, b): return src[src.index(a):src.index(b)]
KIT = part('rnd = random', '# ---- which bones') + part('def of(', 'FRONT = V(') + 'UP = V((0, 0, 1))\n' + part('def tube(', "tube('HoodRim'") + part('def curve(', 'r = random.Random(4)')
def begin(name):
    global sc, arm
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; exec(KIT, globals()); a = bpy.data.armatures.new(name); arm = bpy.data.objects.new(name, a); sc.collection.objects.link(arm); bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT'); b = a.edit_bones.new('root'); b.head, b.tail = (0, 0, 0), (0, 0, .1); bpy.ops.object.mode_set(mode='OBJECT'); arm.animation_data_create()
def finish(name):
    for o, _ in PARTS: o.vertex_groups.new(name='root').add(range(len(o.data.vertices)), 1, 'REPLACE')
    bpy.ops.object.select_all(action='DESELECT'); os_ = [o for o, _ in PARTS]; [o.select_set(True) for o in os_]; bpy.context.view_layer.objects.active = os_[0]
    if len(os_) > 1: bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active; o.name = o.data.name = name.capitalize(); o.parent = arm; m = o.modifiers.new('arm', 'ARMATURE'); m.object = arm; o.data.calc_loop_triangles(); print('THING', name, len(o.data.vertices), len(o.data.loop_triangles)); bpy.ops.wm.save_as_mainfile(filepath=f'{OUT}/{name}.blend')
def lathe(name, prof, mat, n=56, rough=0., shine=None):                       # prof: (along the clapper, radius); knocked out of shape by what it has hit
    vs, edge, fs = [], [], []
    for y, r in prof:
        for j in range(n):
            a = j / n * 6.2832; d = V((math.sin(a), 0, math.cos(a))); p = V((d.x * r, y, d.z * r)); q = 1 + rough * nz(p.x * 5, p.y * 5, p.z * 5) + rough * .6 * nz(p.x * 13, p.y * 13, p.z * 13); vs.append(V((p.x * q, y, p.z * q))); edge.append(shine(y, a) if shine else 0)
    for i in range(len(prof) - 1): fs += [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for j in range(n)]
    fs += [tuple(range(n - 1, -1, -1)), tuple(range((len(prof) - 1) * n, len(prof) * n))]; return make(name, vs, fs, mat, of('root'), edge)
def dense(p, k): return [(a[0] + (b[0] - a[0]) * i / k, a[1] + (b[1] - a[1]) * i / k) for a, b in zip(p, p[1:]) for i in range(k)] + [p[-1]]
begin('clapper_rig')
R = .31; bulb = [(math.cos(t) * R * 1.04, math.sin(t) * R) for t in [.05 + (math.pi - .62) * i / 26 for i in range(27)]][::-1]      # from the stem's side outwards
bulb = [(-y, r) for y, r in bulb][::-1]
def shine(y, a): return max(0, 1 - abs(y) / .13) ** .6 * (.55 + .45 * abs(math.cos(a)))
lathe('Bulb', bulb, 'clapper', rough=.055, shine=shine)
stem = dense([(.215, .150), (.27, .102), (.34, .076), (.46, .060), (.60, .052), (.76, .050), (.84, .056), (.875, .062), (.90, .052)], 4)
lathe('Stem', stem, 'clapper', 28, rough=.05)
flight = dense([(-.285, .118), (-.33, .080), (-.38, .066), (-.43, .078), (-.47, .100), (-.505, .098), (-.525, .060), (-.53, .004)], 4)
lathe('Flight', flight[::-1], 'clapper', 28, rough=.05)
for y, r in ((.285, .112), (.40, .083)): tube(f'Band{y}', [V((math.sin(j / 40 * 6.2832) * r, y, math.cos(j / 40 * 6.2832) * r)) for j in range(41)], .017, 'clapper', of('root'), 8)
for i, a in enumerate((.4, 2.6, 4.6)): d = V((math.sin(a), 0, math.cos(a))); lathe_at = d * .062 + V((0, .70, 0)); tube(f'Bolt{i}', [lathe_at - d * .03, lathe_at + d * .016, lathe_at + d * .020], lambda t: .020 if t < .9 else .012, 'clapper', of('root'), 6)
tube('Eye', [V((math.sin(j / 30 * 6.2832) * .070, .965 + math.cos(j / 30 * 6.2832) * .082, 0)) for j in range(31)], lambda t: .025, 'clapper', of('root'), 10)
tube('Strap', [V((math.sin(j / 30 * 6.2832) * .058, .60 + .02 * math.sin(j), math.cos(j / 30 * 6.2832) * .058)) for j in range(31)], .012, 'clapper', of('root'), 8)
finish('clapper')
begin('link_rig')                                                            # two links, the second turned a quarter; the next pair goes on .23 m further
S = .168
for i in range(2):
    c = V((0, -.115 * i, 0)); side = V((1, 0, 0)) if i == 0 else V((0, 0, 1)); half, rad = S * .28, S * .235
    tube(f'Link{i}', [c + V((0, 1, 0)) * (half * (1 if math.cos(q) > 0 else -1) + rad * math.cos(q)) + side * rad * math.sin(q) for q in [j / 20 * 6.2832 + .15 for j in range(21)]], S * .098, 'clapper', of('root'), 7)
finish('link')
