"""Aldane's own movements, added to Orsin's: moves.py OUT.blend, on body.blend. Started by make.py.
What he walks on are eight long fingers under the hem; they stay where they are put while the robes sway over them, and scuttle when he goes. The head is never quite still.
He comes up through the floor and goes down through it, as on a stage, and those fingers come first and go last."""
import bpy, math, sys
from mathutils import Matrix as M, Quaternion as Q, Vector as V
OUT = sys.argv[sys.argv.index('--') + 1]; sc = bpy.context.scene; FPS = 30
arm = next(o for o in sc.objects if o.type == 'ARMATURE'); arm.data.pose_position = 'POSE'; ad = arm.animation_data or arm.animation_data_create()
for t in list(ad.nla_tracks): ad.nla_tracks.remove(t)
KEEP = {'hit': 'hit', 'stunned': 'stunned', 'throw_right': 'tatter', 'throw_backhand': 'tatter_back', 'cast_spell': 'script', 'sacrifice': 'curtain', 'ultimate': 'carcosa', 'shuffle': 'gather'}
for a in list(bpy.data.actions):
    if a.name in KEEP: a.name = KEEP[a.name]; a.use_fake_user = True
    else: bpy.data.actions.remove(a)
bpy.context.view_layer.objects.active = arm; bpy.ops.object.mode_set(mode='EDIT')
for b in list(arm.data.edit_bones):
    if b.name.startswith('lid.') or b.name in ('ponytail', 'reliquary'): arm.data.edit_bones.remove(b)
bpy.ops.object.mode_set(mode='OBJECT')
PB = arm.pose.bones; REST = {b.name: b.bone.matrix_local.copy() for b in PB}; ORDER = [b for b in PB]      # parents come first
for b in PB: b.rotation_mode = 'QUATERNION'
def sm(x, a, b): t = min(1, max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t)
LEGS = [tuple(f'{j}_{s}{n}' for j in ('femur', 'shin', 'needle')) for s in 'lr' for n in (1, 2, 3, 4)]; FEET = [REST[l[2]].to_translation() for l in LEGS]
def frame(a, n): a = a.normalized(); n = (n - a * n.dot(a)).normalized(); c = a.cross(n); return M((a, n, c)).transposed()
def reach(leg, body, foot, up):                  # bends a leg so that it ends at a place of the world, or as near as it can. up: how far its hip has left the body
    h0, k0, f0 = (REST[b].to_translation() for b in leg); n0 = (k0 - h0).cross(f0 - h0); h = body @ h0 + V((0, 0, up)); a, b = (k0 - h0).length, (f0 - k0).length; way = foot - h; d = min(max(way.length, abs(a - b) + .02), a + b - .004); u = way.normalized()
    out = V((h0.x, h0.y, 0)).normalized(); pole = V((0, 0, 1)) + out * .35; pole = (pole - u * pole.dot(u)).normalized(); x = (a * a - b * b + d * d) / (2 * d); k = h + u * x + pole * math.sqrt(max(0, a * a - x * x)); f = h + u * d; n = (k - h).cross(f - h)
    one, two = (frame(p, n) @ frame(q, n0).transposed() for p, q in ((k - h, k0 - h0), (f - k, f0 - k0))); return {leg[0]: M.Translation(h) @ one.to_4x4() @ M.Translation(-h0) @ REST[leg[0]], leg[1]: M.Translation(k) @ two.to_4x4() @ M.Translation(-k0) @ REST[leg[1]]}
def pose(turns, moves, feet=None):
    """turns: bone -> (x, y, z) degrees about the axes of the world, on top of what its parent does. moves: bone -> metres. feet: for each leg where it stands, and how far its hip has left the body."""
    now, set_ = {}, {}
    for b in ORDER:
        r = REST[b.name]; p = b.parent; m = (now[p.name] @ REST[p.name].inverted() @ r) if p else r.copy()
        if feet and p and p.name == 'pelvis' and not set_:
            for leg, (foot, up) in zip(LEGS, feet): set_.update(reach(leg, now['pelvis'] @ REST['pelvis'].inverted(), foot, up))
        if b.name in set_: m = set_[b.name]
        if b.name in turns or b.name in moves:
            h = m.to_translation(); x, y, z = [math.radians(v) for v in turns.get(b.name, (0, 0, 0))]
            m = M.Translation(h + V(moves.get(b.name, (0, 0, 0)))) @ (M.Rotation(z, 4, 'Z') @ M.Rotation(y, 4, 'Y') @ M.Rotation(x, 4, 'X')) @ M.Translation(-h) @ m
        now[b.name] = m
        local = (r.inverted() @ REST[p.name] @ now[p.name].inverted() @ m) if p else r.inverted() @ m
        b.location, b.rotation_quaternion, b.scale = local.to_translation(), local.to_quaternion(), (1, 1, 1)
def clip(name, seconds, f):
    a = bpy.data.actions.new(name); a.use_fake_user = True; ad.action = a; n = round(seconds * FPS); last = {}
    for i in range(n + 1):
        pose(*f(i / n * seconds))
        for b in ORDER:
            q = b.rotation_quaternion.copy()
            if b.name in last and q.dot(last[b.name]) < 0: q.negate(); b.rotation_quaternion = q
            last[b.name] = q; b.keyframe_insert('rotation_quaternion', frame=i); 
            if b.name in ('pelvis', 'Root') or b.name.startswith('femur'): b.keyframe_insert('location', frame=i)
for n in KEEP.values():                          # in Orsin's movements the fingers just stand there
    ad.action = bpy.data.actions[n]
    for l in LEGS:
        for b in l: PB[b].rotation_quaternion = (1, 0, 0, 0); PB[b].keyframe_insert('rotation_quaternion', frame=ad.action.frame_range[0])
def both(d, bone, x, y, z):                     # the same on both sides, y and z the other way round
    for s, k in (('_l', 1), ('_r', -1)): o = d.get(bone + s, (0, 0, 0)); d[bone + s] = (o[0] + x, o[1] + y * k, o[2] + z * k)
def add(d, bone, x=0, y=0, z=0): o = d.get(bone, (0, 0, 0)); d[bone] = (o[0] + x, o[1] + y, o[2] + z)
def fingers(d, bend, w=None):                    # w: they feel around, one after the other
    for i, f in enumerate(('index', 'middle', 'ring', 'pinky')):
        q = bend * (1.15 if f in ('ring', 'pinky') else .8) + (13 * math.sin(w - i * .75) if w is not None else 0)
        for k in ('_01', '_02'): both(d, f + k, q, 0, 0)
def snap(t, a, b, back=.5): return sm(t, a, a + .07) * (1 - sm(t, b, b + back))      # there in two frames, and slowly back
def hunch(d, k=1.):                              # bent forward, the neck stretched out and the face turned up
    add(d, 'spine_01', 5 * k); add(d, 'spine_02', 9 * k); add(d, 'spine_03', 13 * k); add(d, 'neck_01', 8 * k); add(d, 'head', -35 * k)
def claws(d, k=1.):                              # held before the chest, the hands hanging down
    both(d, 'upperarm', -2 * k, 13 * k, 0); both(d, 'lowerarm', -34 * k, 0, 6 * k); both(d, 'hand', 34 * k, -6 * k, 0)
def stands(t=None, wide=1., T=4.8):              # where the feet are, and one after the other feels for a better place
    out = []
    for i, f in enumerate(FEET):
        k = 0 if t is None else sm((t - .15 - ((i * 3) % 8) * .58) % T, 0, .12) * (1 - sm((t - .15 - ((i * 3) % 8) * .58) % T, .16, .30)); out.append((V((f.x * wide * (1 + .07 * k), f.y * wide * (1 + .07 * k), f.z + .085 * k)), 0))
    return out
def stand(t, period=4.8):                        # a and b at the end are the same: it goes round
    w = 2 * math.pi * t / period; d = {}; hunch(d); claws(d); fingers(d, 6, w * 3)
    both(d, 'upperarm', 0, 1.5 * math.sin(w), 0); both(d, 'lowerarm', 3 * math.sin(w * 2 + .8), 0, 0); both(d, 'hand', 5 * math.sin(w * 2 - .4), 0, 0)
    add(d, 'spine_01', 1.4 * math.sin(w)); add(d, 'spine_03', -2.0 * math.sin(w + .5), 1.2 * math.sin(w)); add(d, 'head', 2 * math.sin(w - .6), 7 + 3 * math.sin(w), 3 * math.sin(w + 1.2))
    a, b, c = snap(t, 1.60, 2.05, .10), snap(t, 2.10, 3.05), snap(t, 3.62, 3.70, .12); add(d, 'head', 4 * b, -20 * a + 27 * b, 10 * a - 14 * b + 12 * c); add(d, 'neck_01', 0, 6 * b, 6 * a); add(d, 'spine_03', 0, 3 * a - 4 * b)      # a head that tries which way it goes on
    for i, n in enumerate(('coat_f1_l', 'coat_b1_l', 'coat_b1_r', 'coat_f1_r')): add(d, n, 1.6 * math.sin(w + i * 1.57), 1.6 * math.cos(w + i * 1.57)); add(d, n.replace('1', '2'), 2.6 * math.sin(w + i * 1.57 - .8), 2.6 * math.cos(w + i * 1.57 - .8))
    return d, {'pelvis': (.010 * math.sin(w), 0, .020 + .022 * math.sin(w))}, stands(t)
clip('idle', 4.8, stand)
def glide(x, y):                                 # x: to its left, y: forwards
    def f(t):
        T = .8; w = 2 * math.pi * t / T; d = {}; lean = 13 if y >= 0 else 8; hunch(d, 1.15); claws(d, .8); fingers(d, 2, w * 2)
        ax, ay = y * lean, x * lean                                            # turning about X tips it forwards, about Y to its left
        add(d, 'pelvis', ax * .6 + 1.5 * math.sin(w * 4), ay * .6 + 2.2 * math.sin(w * 4 + 1)); add(d, 'spine_01', ax * .5 + 1.2 * math.sin(w * 2), ay * .4); add(d, 'spine_03', 0, 3.5 * math.sin(w), 5 * math.sin(w)); add(d, 'head', -ax * 1.3 - 6 + 2 * math.sin(w * 4), 6 - ay * .8 + 4 * math.sin(w), -5 * math.sin(w))
        for s, p in (('_l', 0), ('_r', math.pi)): add(d, 'upperarm' + s, -12 * y + 9 * math.sin(w + p), 10 * x); add(d, 'lowerarm' + s, 7 * math.sin(w + p - 1), 6 * x); add(d, 'hand' + s, 10 * math.sin(w + p - 2), 6 * x)
        for i, n in enumerate(('coat_f1_l', 'coat_b1_l', 'coat_b1_r', 'coat_f1_r')):
            a, b = math.sin(w + i * 1.57), math.sin(w * 2 + i * 1.57); trail = 1.0 if (('b' in n) == (y >= 0)) or x else .45
            add(d, n, (9 * trail) * y + 3 * a, (10 * trail) * x + 2 * b); add(d, n.replace('1', '2'), 13 * trail * y + 6 * math.sin(w + i * 1.57 - 1.1), 13 * trail * x + 4 * math.sin(w * 2 + i * 1.57 - 1.1))
        feet = []
        for i, p in enumerate(FEET):                                           # four and four, each a little after the one before it
            q = (t / T * 4 + (.5 if (i % 4 + i // 4) % 2 else 0) + .06 * (i % 4)) % 1; k = 1 - q / .5 if q < .5 else -1 + (q - .5) / .5; k = k * 2 - 1 if q < .5 else (sm(q, .5, 1) * 2 - 1); up = 0 if q < .5 else math.sin((q - .5) * 6.2832) * .15
            feet.append((V((p.x * .96 + x * k * .20, p.y * .96 - y * k * .20, p.z + up)), 0))
        return d, {'pelvis': (0, 0, .030 + .016 * math.sin(w * 4))}, feet
    return f
for n, x, y in (('run', 0, 1), ('run_left', 1, 0), ('run_back', 0, -1), ('run_right', -1, 0)): clip(n, .8, glide(x, y))
def mixed(t, k, f):                              # k of the way from standing to f(d)
    d, m, _ = stand(0); g = {}; f(g)
    for n, (x, y, z) in g.items(): add(d, n, x * k, y * k, z * k)
    return d, m
def hands_up(d): both(d, 'upperarm', -58, 0, 0); both(d, 'lowerarm', -42, 0, 34); both(d, 'hand', -44, 0, 0); add(d, 'spine_03', -6); add(d, 'head', 10, -5)
def hands_out(d): both(d, 'upperarm', -46, -34, 0); both(d, 'lowerarm', -10, 0, -6); both(d, 'hand', -74, 0, 0); add(d, 'spine_03', -9); add(d, 'head', -8, -5)
def mask(t):
    a, b, c = sm(t, 0, .12), sm(t, .14, .30), sm(t, .55, .85); d, m = mixed(t, a * (1 - b), hands_up); g = {}; hands_out(g)
    for n, (x, y, z) in g.items(): add(d, n, x * b * (1 - c), y * b * (1 - c), z * b * (1 - c))
    fingers(d, -10 * b * (1 - c)); return d, m
clip('mask', .85, mask)
def wide(d, k): both(d, 'upperarm', -14 * k, -52 * k, 0); both(d, 'lowerarm', -22 * k, -10 * k, -14 * k); both(d, 'hand', -18 * k, 0, 0); add(d, 'spine_03', -9 * k); add(d, 'head', -9 * k)
def heap(d, k):                                  # the clothes with nobody in them
    for n, x, y in (('coat_f1_l', -1, 1), ('coat_b1_l', 1, 1), ('coat_b1_r', 1, -1), ('coat_f1_r', -1, -1)): add(d, n, 44 * x * k, -44 * y * k); add(d, n.replace('1', '2'), 12 * x * k, -12 * y * k)
def leaving(z, k):                               # the body is z below the floor; the fingers hold on to its edge until k is 1
    up = max(0., -z - .34); return [(V((f.x * (.92 - .25 * k), f.y * (.92 - .25 * k), f.z - .75 * k)), up) for f in FEET]
def leave(t):                                    # down through the floor, sleeves last
    k = sm(t, .02, .34); d, m, _ = stand(0); wide(d, sm(t, 0, .14)); both(d, 'upperarm', 0, -40 * k, 0); heap(d, .35 * k); add(d, 'head', 22 * k); z = .020 - 1.95 * k * k; return d, {'pelvis': (0, 0, z)}, leaving(z, sm(t, .26, .40))
clip('exit', .4, leave)
def enter(t):
    k = sm(t, .30, 1.00); w = sm(t, .35, .9) * (1 - sm(t, 1.35, 1.9)); d, m, _ = stand(0); wide(d, w); add(d, 'head', 34 * (1 - sm(t, .7, 1.15))); a, b = snap(t, 1.25, 1.42, .08), snap(t, 1.45, 1.65, .30); add(d, 'head', 0, -24 * a + 30 * b, 12 * a); add(d, 'spine_01', 14 * (1 - k)); heap(d, .3 * (1 - k)); z = .020 - 2.15 * (1 - k)
    feet = leaving(z, 0) if z < -.02 else stands(); return d, {'pelvis': (0, 0, z)}, [(V((p.x, p.y, p.z - .75 * (1 - sm(t, .04 * i, .16 + .04 * i)))), up) for i, (p, up) in enumerate(feet)]
clip('enter', 2.0, enter)
def death(t):                                    # nothing holds them up any more, and the fingers curl as those of a dead spider do
    k = sm(t, .10, .62) ** 1.3; j = sm(t, 0, .22); f = sm(t, .30, .85); q = sm(t, .55, 1.0); d, m, _ = stand(0); add(d, 'spine_03', -14 * j * (1 - f)); add(d, 'head', -18 * j * (1 - f) + 52 * f, 14 * q)
    heap(d, 1.55 * k); add(d, 'spine_01', 30 * f, 8 * q); add(d, 'spine_02', 22 * f, 6 * q); add(d, 'spine_03', 12 * f); both(d, 'upperarm', 20 * f, -26 * k, 0); both(d, 'lowerarm', 30 * f, -8 * k, 0); both(d, 'hand', 10 * f, 0, 0); fingers(d, 26 * f)
    feet = []
    for i, p in enumerate(FEET): c = sm(t, .45 + .03 * i, 1.05 + .04 * i); w = 1 + .22 * sm(t, .1, .5); feet.append((V((p.x * (w * (1 - c) + .50 * c), p.y * (w * (1 - c) + .50 * c), p.z + (.44 + .05 * (i * 3 % 4)) * c + .12 * math.sin(c * math.pi))), .82 * k))
    return d, {'pelvis': (0, 0, .020 * (1 - k) - .83 * k)}, feet
clip('death', 1.5, death)
def bow(t):
    a = sm(t, .15, .75) * (1 - sm(t, 1.5, 2.2)); b = sm(t, 1.7, 2.5) * (1 - sm(t, 3.3, 4.0)); d, m, feet = stand(0); add(d, 'spine_01', 24 * a); add(d, 'spine_02', 12 * a); add(d, 'head', 12 * a); add(d, 'pelvis', 6 * a); u, v = snap(t, 2.75, 2.95, .06), snap(t, 3.0, 3.35, .35); add(d, 'head', 0, -26 * u + 34 * v, 10 * u)
    add(d, 'upperarm_r', -34 * a, -8 * a, 0); add(d, 'lowerarm_r', -30 * a, 0, -52 * a); add(d, 'upperarm_l', 30 * a, -42 * a); add(d, 'hand_l', -30 * a); wide(d, b); return d, m, feet
clip('victory', 4.0, bow)
ad.action = None
for b in PB: b.location, b.rotation_quaternion = (0, 0, 0), (1, 0, 0, 0)
bpy.ops.wm.save_as_mainfile(filepath=OUT); print('MOVES', [a.name for a in bpy.data.actions])
