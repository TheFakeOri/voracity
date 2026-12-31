"""Aldane's own movements, added to Orsin's: moves.py OUT.blend, on body.blend. Started by make.py.
He has no legs, so he glides, leaning the way he goes. He comes up through the floor and goes down through it, as on a stage."""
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
def pose(turns, moves):
    """turns: bone -> (x, y, z) degrees about the axes of the world, on top of what its parent does. moves: bone -> metres."""
    now = {}
    for b in ORDER:
        r = REST[b.name]; p = b.parent; m = (now[p.name] @ REST[p.name].inverted() @ r) if p else r.copy()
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
            if b.name in ('pelvis', 'Root'): b.keyframe_insert('location', frame=i)
def both(d, bone, x, y, z):                     # the same on both sides, y and z the other way round
    for s, k in (('_l', 1), ('_r', -1)): o = d.get(bone + s, (0, 0, 0)); d[bone + s] = (o[0] + x, o[1] + y * k, o[2] + z * k)
def add(d, bone, x=0, y=0, z=0): o = d.get(bone, (0, 0, 0)); d[bone] = (o[0] + x, o[1] + y, o[2] + z)
def fingers(d, bend):
    for f in ('index', 'middle', 'ring', 'pinky'):
        for k in ('_01', '_02'): both(d, f + k, bend * (1.15 if f in ('ring', 'pinky') else .8), 0, 0)
def stand(t, period=3.6):                        # a and b at the end are the same: it goes round
    w = 2 * math.pi * t / period; d = {}
    both(d, 'upperarm', 0, 17 + 1.5 * math.sin(w), 0); both(d, 'lowerarm', 10 + 2 * math.sin(w + .8), 0, 0); both(d, 'hand', 12, -8, 0)
    add(d, 'spine_01', 1.0 * math.sin(w)); add(d, 'spine_03', -1.6 * math.sin(w + .5), .8 * math.sin(w)); add(d, 'head', 4 + 1.5 * math.sin(w - .6), 5 + 2.5 * math.sin(w), 2 * math.sin(w + 1.2))
    for i, n in enumerate(('coat_f1_l', 'coat_b1_l', 'coat_b1_r', 'coat_f1_r')): add(d, n, 1.6 * math.sin(w + i * 1.57), 1.6 * math.cos(w + i * 1.57)); add(d, n.replace('1', '2'), 2.6 * math.sin(w + i * 1.57 - .8), 2.6 * math.cos(w + i * 1.57 - .8))
    return d, {'pelvis': (0, 0, .035 + .018 * math.sin(w))}
clip('idle', 3.6, stand)
def glide(x, y):                                 # x: to its left, y: forwards
    def f(t):
        T = .8; w = 2 * math.pi * t / T; d = {}; lean = 13 if y >= 0 else 8
        ax, ay = y * lean, x * lean                                            # turning about X tips it forwards, about Y to its left
        add(d, 'pelvis', ax * .7, ay * .7); add(d, 'spine_01', ax * .5 + 1.2 * math.sin(w * 2), ay * .4); add(d, 'spine_03', 0, 2.0 * math.sin(w), 3 * math.sin(w)); add(d, 'head', 5 - ax * .9, 4 - ay * .8, -2 * math.sin(w))
        both(d, 'upperarm', 0, 10, 0); both(d, 'lowerarm', 8, 0, 0)
        for s in ('_l', '_r'): add(d, 'upperarm' + s, 20 * y + 5 * math.sin(w), 16 * x); add(d, 'lowerarm' + s, 12 * y + 4 * math.sin(w - 1), 8 * x); add(d, 'hand' + s, 14 * y, 8 * x)
        for i, n in enumerate(('coat_f1_l', 'coat_b1_l', 'coat_b1_r', 'coat_f1_r')):
            a, b = math.sin(w + i * 1.57), math.sin(w * 2 + i * 1.57); trail = 1.0 if (('b' in n) == (y >= 0)) or x else .45
            add(d, n, (9 * trail) * y + 3 * a, (10 * trail) * x + 2 * b); add(d, n.replace('1', '2'), 13 * trail * y + 6 * math.sin(w + i * 1.57 - 1.1), 13 * trail * x + 4 * math.sin(w * 2 + i * 1.57 - 1.1))
        return d, {'pelvis': (0, 0, .055 + .02 * math.sin(w * 2))}
    return f
for n, x, y in (('run', 0, 1), ('run_left', 1, 0), ('run_back', 0, -1), ('run_right', -1, 0)): clip(n, .8, glide(x, y))
def mixed(t, k, f):                              # k of the way from standing to f(d)
    d, m = stand(0); g = {}; f(g)
    for n, (x, y, z) in g.items(): add(d, n, x * k, y * k, z * k)
    return d, m
def hands_up(d): both(d, 'upperarm', -62, 6, 0); both(d, 'lowerarm', -58, 0, 34); both(d, 'hand', -14, 0, 0); add(d, 'spine_03', -6); add(d, 'head', 10, -5)
def hands_out(d): both(d, 'upperarm', -48, -30, 0); both(d, 'lowerarm', -36, 0, -6); both(d, 'hand', -34, 0, 0); add(d, 'spine_03', -9); add(d, 'head', -8, -5)
def mask(t):
    a, b, c = sm(t, 0, .12), sm(t, .14, .30), sm(t, .55, .85); d, m = mixed(t, a * (1 - b), hands_up); g = {}; hands_out(g)
    for n, (x, y, z) in g.items(): add(d, n, x * b * (1 - c), y * b * (1 - c), z * b * (1 - c))
    fingers(d, -10 * b * (1 - c)); return d, m
clip('mask', .85, mask)
def wide(d, k): both(d, 'upperarm', -14 * k, -52 * k, 0); both(d, 'lowerarm', -22 * k, -10 * k, -14 * k); both(d, 'hand', -18 * k, 0, 0); add(d, 'spine_03', -9 * k); add(d, 'head', -9 * k)
def heap(d, k):                                  # the clothes with nobody in them
    for n, x, y in (('coat_f1_l', -1, 1), ('coat_b1_l', 1, 1), ('coat_b1_r', 1, -1), ('coat_f1_r', -1, -1)): add(d, n, 44 * x * k, -44 * y * k); add(d, n.replace('1', '2'), 12 * x * k, -12 * y * k)
def leave(t):                                    # down through the floor, sleeves last
    k = sm(t, .02, .36); d, m = stand(0); wide(d, sm(t, 0, .14)); both(d, 'upperarm', 0, -40 * k, 0); heap(d, .35 * k); add(d, 'head', 22 * k); return d, {'pelvis': (0, 0, .035 - 1.75 * k * k)}
clip('exit', .4, leave)
def enter(t):
    k = sm(t, .05, .85); w = sm(t, .25, .8) * (1 - sm(t, 1.35, 1.9)); d, m = stand(0); wide(d, w); add(d, 'head', 26 * (1 - sm(t, .5, 1.1))); add(d, 'spine_01', 14 * (1 - k)); heap(d, .3 * (1 - k)); return d, {'pelvis': (0, 0, .035 - 1.95 * (1 - k))}
clip('enter', 2.0, enter)
def death(t):                                    # nothing holds them up any more
    k = sm(t, .10, .62) ** 1.3; j = sm(t, 0, .22); f = sm(t, .30, .85); q = sm(t, .55, 1.0); d, m = stand(0); add(d, 'spine_03', -14 * j * (1 - f)); add(d, 'head', -18 * j * (1 - f) + 38 * f, 14 * q)
    heap(d, 1.55 * k); add(d, 'spine_01', 30 * f, 8 * q); add(d, 'spine_02', 22 * f, 6 * q); add(d, 'spine_03', 12 * f); both(d, 'upperarm', 20 * f, -26 * k, 0); both(d, 'lowerarm', 22 * f, -8 * k, 0); both(d, 'hand', 30 * f, 0, 0); return d, {'pelvis': (0, 0, .035 * (1 - k) - .83 * k)}
clip('death', 1.4, death)
def bow(t):
    a = sm(t, .15, .75) * (1 - sm(t, 1.5, 2.2)); b = sm(t, 1.7, 2.5) * (1 - sm(t, 3.3, 4.0)); d, m = stand(0); add(d, 'spine_01', 24 * a); add(d, 'spine_02', 12 * a); add(d, 'head', 12 * a); add(d, 'pelvis', 6 * a)
    add(d, 'upperarm_r', -34 * a, -8 * a, 0); add(d, 'lowerarm_r', -30 * a, 0, -52 * a); add(d, 'upperarm_l', 30 * a, -42 * a); add(d, 'hand_l', -30 * a); wide(d, b); return d, m
clip('victory', 4.0, bow)
ad.action = None
for b in PB: b.location, b.rotation_quaternion = (0, 0, 0), (1, 0, 0, 0)
bpy.ops.wm.save_as_mainfile(filepath=OUT); print('MOVES', [a.name for a in bpy.data.actions])
