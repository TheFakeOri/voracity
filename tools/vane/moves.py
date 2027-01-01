"""Vane's own movements, added to Orsin's: moves.py OUT.blend, on body.blend. Started by make.py.
The arms only do their part here when his hands are free: with the clapper on the chain the game moves them after it. What counts is the body under them, which hangs in the chain."""
import bpy, math, os, sys
from mathutils import Matrix as M, Quaternion as Q, Vector as V
OUT = sys.argv[sys.argv.index('--') + 1]; sc = bpy.context.scene; FPS = 30
arm = next(o for o in sc.objects if o.type == 'ARMATURE'); arm.data.pose_position = 'POSE'; ad = arm.animation_data or arm.animation_data_create()
for t in list(ad.nla_tracks): ad.nla_tracks.remove(t)
KEEP = ('hit', 'stunned', 'death', 'run')
for a in list(bpy.data.actions):
    if a.name not in KEEP: bpy.data.actions.remove(a)
    else: a.use_fake_user = True
PB = arm.pose.bones; REST = {b.name: b.bone.matrix_local.copy() for b in PB}; ORDER = [b for b in PB]
for b in PB: b.rotation_mode = 'QUATERNION'
def sm(x, a, b): t = min(1, max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t)
LEGS = [(f'thigh_{s}', f'calf_{s}', f'foot_{s}') for s in 'lr']; FEET = [REST[l[2]].to_translation() for l in LEGS]
def frame(a, n): a = a.normalized(); n = (n - a * n.dot(a)).normalized(); c = a.cross(n); return M((a, n, c)).transposed()
def reach(leg, body, foot, turn):                # bends a leg so that the ankle is there; turn: of the foot, about the axes of the world
    h0, k0, f0 = (REST[b].to_translation() for b in leg); k0 = k0 + V((0, -.03, 0)); n0 = (k0 - h0).cross(f0 - h0); h = body @ h0; a, b = (k0 - h0).length, (f0 - k0).length; way = foot - h; d = min(max(way.length, abs(a - b) + .02), a + b - .002); u = way.normalized()
    pole = body.to_3x3() @ V((.16 if h0.x > 0 else -.16, -1, .1)); pole = (pole - u * pole.dot(u)).normalized(); x = (a * a - b * b + d * d) / (2 * d); k = h + u * x + pole * math.sqrt(max(0, a * a - x * x)); f = h + u * d; n = (k - h).cross(f - h)
    one, two = (frame(p, n) @ frame(q, n0).transposed() for p, q in ((k - h, k0 - h0), (f - k, f0 - k0))); x, y, z = [math.radians(v) for v in turn]
    return {leg[0]: M.Translation(h) @ one.to_4x4() @ M.Translation(-h0) @ REST[leg[0]], leg[1]: M.Translation(k) @ two.to_4x4() @ M.Translation(-k0) @ REST[leg[1]], leg[2]: M.Translation(f) @ (M.Rotation(z, 4, 'Z') @ M.Rotation(y, 4, 'Y') @ M.Rotation(x, 4, 'X')) @ M.Translation(-f0) @ REST[leg[2]]}
def pose(turns, moves, feet=None, base=None):
    """turns: bone -> (x, y, z) degrees about the axes of the world, on top of what its parent does. moves: bone -> metres. feet: where each ankle is and how its foot is turned. base: instead of the pose of rest."""
    now, set_ = {}, {}
    for b in ORDER:
        r = REST[b.name]; p = b.parent; own = base[b.name] if base else M(); m = (now[p.name] @ REST[p.name].inverted() @ r @ own) if p else r @ own
        if feet and p and p.name == 'pelvis' and not set_:
            for leg, (foot, turn) in zip(LEGS, feet): set_.update(reach(leg, now['pelvis'] @ REST['pelvis'].inverted(), foot, turn))
        if b.name in set_: m = set_[b.name]
        elif b.name in turns or b.name in moves:
            h = m.to_translation(); x, y, z = [math.radians(v) for v in turns.get(b.name, (0, 0, 0))]
            m = M.Translation(h + V(moves.get(b.name, (0, 0, 0)))) @ (M.Rotation(z, 4, 'Z') @ M.Rotation(y, 4, 'Y') @ M.Rotation(x, 4, 'X')) @ M.Translation(-h) @ m
        now[b.name] = m; local = (r.inverted() @ REST[p.name] @ now[p.name].inverted() @ m) if p else r.inverted() @ m
        b.location, b.rotation_quaternion, b.scale = local.to_translation(), local.to_quaternion(), (1, 1, 1)
def clip(name, seconds, f, base=None):
    a = bpy.data.actions.new(name); a.use_fake_user = True; n = round(seconds * FPS); last = {}
    under = [base(i / n) for i in range(n + 1)] if base else None; ad.action = a
    for i in range(n + 1):
        pose(*f(i / n * seconds), base=under[i] if under else None)
        for b in ORDER:
            q = b.rotation_quaternion.copy()
            if b.name in last and q.dot(last[b.name]) < 0: q.negate(); b.rotation_quaternion = q
            last[b.name] = q; b.keyframe_insert('rotation_quaternion', frame=i)
            if b.name in ('pelvis', 'Root') or b.name.startswith('thigh'): b.keyframe_insert('location', frame=i)
def both(d, bone, x, y=0, z=0):                  # the same on both sides, y and z the other way round
    for s, k in (('_l', 1), ('_r', -1)): o = d.get(bone + s, (0, 0, 0)); d[bone + s] = (o[0] + x, o[1] + y * k, o[2] + z * k)
def add(d, bone, x=0, y=0, z=0): o = d.get(bone, (0, 0, 0)); d[bone] = (o[0] + x, o[1] + y, o[2] + z)
def fingers(d, bend, sides='lr'):                # closed around a chain
    for s in sides:
        k = 1 if s == 'l' else -1; ax = (REST[f'pinky_01_{s}'].to_translation() - REST[f'index_01_{s}'].to_translation()).normalized()
        for f in ('index', 'middle', 'ring', 'pinky'):
            for j, w in (('_01', .9), ('_02', 1.2), ('_03', .8)): add(d, f'{f}{j}_{s}', ax.x * bend * w * k, ax.y * bend * w * k, ax.z * bend * w * k)
def hunch(d, k=1.): add(d, 'spine_01', 6 * k); add(d, 'spine_02', 8 * k); add(d, 'spine_03', 12 * k); add(d, 'neck_01', 4 * k); add(d, 'head', -19 * k)
def grips(d, k=1.):                              # one fist before the chest, the other lower at the hip: how one holds a chain
    add(d, 'upperarm_r', -24 * k, -14 * k, 0); add(d, 'lowerarm_r', -46 * k, 0, 30 * k); add(d, 'upperarm_l', 6 * k, 18 * k, 0); add(d, 'lowerarm_l', -20 * k, 0, -38 * k); fingers(d, 62 * k)
def coat(d, x, y, w=None, k=1.):                 # x: blown backwards, y: to its left
    for i, n in enumerate(('coat_f1_l', 'coat_b1_l', 'coat_b1_r', 'coat_f1_r')):
        a = math.sin(w + i * 1.57) if w is not None else 0; back = 1. if 'b' in n else .45
        add(d, n, x * back + 2.2 * a * k, y + 1.6 * a * k); add(d, n.replace('1', '2'), x * 1.3 * back + 3.4 * (math.sin(w + i * 1.57 - 1) if w is not None else 0) * k, y * 1.2)
def feet(l=(0, 0, 0), r=(0, 0, 0), tl=(0, 0, 0), tr=(0, 0, 0)): return [(FEET[0] + V(l), tl), (FEET[1] + V(r), tr)]
WIDE = ((.05, -.10, 0), (-.06, .13, 0), (0, 0, 8), (0, 0, -22))               # a wide stance, one foot behind, to hold against a pull
def stand(t, T=4.0):
    w = 2 * math.pi * t / T; d = {}; hunch(d); grips(d); add(d, 'spine_01', 1.2 * math.sin(w), 0, 2 * math.sin(w)); add(d, 'spine_03', -1.8 * math.sin(w + .6), 1.0 * math.sin(w), 0); add(d, 'head', 2.2 * math.sin(w - .7), 4 * math.sin(w - .4), 4 * math.sin(w + 1)); coat(d, 0, 0, w, .7)
    return d, {'pelvis': (.012 * math.sin(w), .03, -.055 + .008 * math.sin(w * 2))}, feet(*WIDE)
clip('idle', 4.0, stand)
def held(action):                                 # the pose of one of Orsin's clips, as it is relative to rest
    a = bpy.data.actions[action]; s, e = a.frame_range
    def at(k):
        ad.action = a; ad.action_slot = a.slots[0]; sc.frame_set(int(s + (e - s) * k), subframe=(s + (e - s) * k) % 1); bpy.context.view_layer.update(); return {b.name: b.matrix_basis.copy() for b in ORDER}
    return at
def run(t):
    w = 2 * math.pi * t / .56; d = {}; hunch(d, .9); add(d, 'pelvis', 5); coat(d, 9, 0, w, 1.2); fingers(d, 40); return d, {'pelvis': (0, 0, -.03)}, None
orsin = bpy.data.actions['run']; orsin.name = 'run_orsin'; clip('run', .56, run, held('run_orsin')); bpy.data.actions.remove(orsin)
def snap(t, a, b, up=.09, back=.35): return sm(t, a, a + up) * (1 - sm(t, b, b + back))
def move(name, seconds, f):                       # f(t, d, m) -> feet, on top of standing
    def at(t): d, m, _ = stand(0); m = {k: list(v) for k, v in m.items()}; got = f(t, d, m); return d, m, got or feet(*WIDE)
    clip(name, seconds, at)
def hurl(t, d, m):                                # everything he has goes after it, and the hands open
    a = sm(t, 0, .06) * (1 - sm(t, .06, .16)); b = snap(t, .06, .22, .08, .30); add(d, 'spine_01', -8 * a + 16 * b, 0, 22 * a - 24 * b); add(d, 'spine_03', -10 * a + 18 * b, 0, 18 * a - 22 * b); add(d, 'head', -14 * b, 0, 18 * b); add(d, 'upperarm_r', -52 * b, -10 * b); add(d, 'lowerarm_r', 26 * b, 0, -24 * b); add(d, 'upperarm_l', 34 * b, 22 * b); fingers(d, -58 * b); coat(d, 12 * b, 0); m['pelvis'][1] -= .16 * b; m['pelvis'][2] -= .05 * b
    return feet((.05, -.10 - .24 * b, .05 * math.sin(b * 3.14)), WIDE[1], (0, 0, 8), (26 * b, 0, -22))
move('hurl', .6, hurl)
def call(t, d, m):                                # hauls it in, hand over hand
    a = sm(t, 0, .10) * (1 - sm(t, .10, .26)); b = snap(t, .12, .30, .12, .30); add(d, 'upperarm_r', -44 * a + 24 * b, -8 * a); add(d, 'lowerarm_r', 28 * a - 24 * b); add(d, 'spine_01', 10 * a - 12 * b, 0, -14 * a + 18 * b); add(d, 'spine_03', 8 * a - 16 * b, 0, -10 * a + 14 * b); add(d, 'head', 12 * b); add(d, 'upperarm_l', -30 * b); m['pelvis'][1] += .14 * b; m['pelvis'][2] -= .07 * b; coat(d, -7 * b, 0)
move('call', .7, call)
def moor(t, d, m):                                # overhead, and down into the ground
    a = sm(t, 0, .05) * (1 - sm(t, .05, .13)); b = snap(t, .06, .30, .08, .35); both(d, 'upperarm', -78 * a - 20 * b, -6 * a); both(d, 'lowerarm', -30 * a + 30 * b); add(d, 'spine_01', -16 * a + 24 * b); add(d, 'spine_02', -10 * a + 16 * b); add(d, 'spine_03', -8 * a + 10 * b); add(d, 'head', 14 * a - 26 * b); coat(d, 8 * b, 0); m['pelvis'][2] -= .17 * b; m['pelvis'][1] += .06 * b
    return feet((.06, -.18 * max(a, b), 0), (-.07, .16, 0), (0, 0, 8), (0, 0, -24))
move('moor', .7, moor)
def swung(t, d, m):                               # hangs in the chain while it swings him around: this one goes round
    w = 2 * math.pi * t / .8; add(d, 'pelvis', 20, 0, 0); add(d, 'spine_01', 6); add(d, 'spine_03', -10 + 2 * math.sin(w)); add(d, 'head', -18); both(d, 'upperarm', -52); both(d, 'lowerarm', 30); coat(d, 30, 0, w, 2.2); m['pelvis'] = [0, .10, -.10 + .012 * math.sin(w)]
    return feet((.03, .30 + .03 * math.sin(w), .10), (-.05, .46 + .03 * math.cos(w), .20), (34, 0, 0), (58, 0, 0))
move('swung', .8, swung)
def counter(t, d, m):                             # for a moment the chain has him by the chest
    b = snap(t, 0, .07, .03, .26); add(d, 'pelvis', -12 * b); add(d, 'spine_01', 26 * b); add(d, 'spine_03', 22 * b); add(d, 'head', 20 * b); both(d, 'upperarm', -40 * b, 20 * b); both(d, 'lowerarm', 24 * b); coat(d, 26 * b, 0); m['pelvis'][2] += .10 * b
    return feet((.05, -.10 - .15 * b, .14 * b), (-.06, .13 - .16 * b, .20 * b), (-20 * b, 0, 8), (16 * b, 0, -22))
move('counter', .45, counter)
def ride(t, d, m):                                # dragged along behind it, heels in the ground
    b = snap(t, 0, .30, .05, .22); add(d, 'pelvis', 14 * b); add(d, 'spine_01', 10 * b); add(d, 'spine_03', -6 * b); add(d, 'head', -14 * b); both(d, 'upperarm', -58 * b); both(d, 'lowerarm', 34 * b); coat(d, 34 * b, 0, t * 20, 2.5 * b); m['pelvis'][2] -= .10 * b; m['pelvis'][1] -= .10 * b
    return feet((.04, .24 * b - .10 * (1 - b), .02 * b), (-.05, .40 * b + .13 * (1 - b), .10 * b), (22 * b, 0, 8 * (1 - b)), (46 * b, 0, -22 * (1 - b)))
move('ride', .6, ride)
def knell(t, d, m):                               # the head goes back, the arms up, and then the whole bell is rung
    a = snap(t, 0, .26, .22, .12); b = snap(t, .30, .48, .07, .40); add(d, 'spine_01', -14 * a + 18 * b); add(d, 'spine_02', -10 * a + 12 * b); add(d, 'spine_03', -12 * a + 14 * b); add(d, 'neck_01', -8 * a + 10 * b); add(d, 'head', -14 * a + 22 * b, 0, 0); both(d, 'upperarm', -96 * a - 20 * b, -16 * a); both(d, 'lowerarm', -10 * a); coat(d, -6 * a + 14 * b, 0); m['pelvis'][2] += .06 * a - .12 * b
    if b > .2: add(d, 'head', 0, 9 * b * math.sin(t * 52))
    return feet((.05, -.10, .02 * a), (-.06, .13, .02 * a), (8 * a, 0, 8), (8 * a, 0, -22))
move('knell', .95, knell)
def enter(t, d, m):                               # drags it in, gives the chain a tug, and knocks on the bell
    k = 1 - sm(t, 0, .9); add(d, 'spine_01', 22 * k); add(d, 'spine_03', 14 * k); add(d, 'head', 16 * k); b = snap(t, .95, 1.05, .10, .25); add(d, 'spine_01', -14 * b, 0, 20 * b); add(d, 'upperarm_r', 30 * b); c = snap(t, 1.45, 1.95, .18, .25); add(d, 'upperarm_l', -92 * c, 14 * c); add(d, 'lowerarm_l', -62 * c, 0, 30 * c)
    for q in (1.66, 1.84): add(d, 'head', 0, 0, 10 * snap(t, q, q + .03, .03, .10)); add(d, 'lowerarm_l', -12 * snap(t, q - .03, q, .03, .05))
    m['pelvis'][2] -= .12 * k; return feet((.05, -.10 + .34 * k * (1 if t < .01 else 1), .10 * math.sin(min(1, t / .45) * 3.14) * (t < .45)), (-.06, .13 + .30 * (1 - sm(t, .35, .9)), .09 * math.sin(min(1, max(0, (t - .4) / .45)) * 3.14)), (0, 0, 8), (0, 0, -22))
move('enter', 2.3, enter)
def victory(t, d, m):                             # tolls himself: three strokes, head hanging at the end
    for q in (.5, 1.15, 1.8): b = snap(t, q, q + .05, .07, .35); add(d, 'spine_01', 9 * b, 7 * b * (-1 if q == 1.15 else 1)); add(d, 'head', 12 * b, 13 * b * (-1 if q == 1.15 else 1)); a = snap(t, q - .32, q - .04, .20, .10); both(d, 'upperarm', -84 * a, -8 * a); both(d, 'lowerarm', -18 * a); add(d, 'spine_03', -10 * a)
    e = sm(t, 2.5, 3.2); add(d, 'head', 20 * e); add(d, 'spine_03', 8 * e); m['pelvis'][2] -= .03 * e
move('victory', 3.6, victory)
ad.action = None
for b in PB: b.location, b.rotation_quaternion = (0, 0, 0), (1, 0, 0, 0)
bpy.ops.wm.save_as_mainfile(filepath=OUT); print('MOVES', [a.name for a in bpy.data.actions])
