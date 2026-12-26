"""What the item pictures are built from: shapes, materials, light and the last touches. Every shape is modelled in front of the camera: x right, z up, -y towards it.
The size doesn't matter, shoot() moves the camera so that everything fits. Colours are linear unless they come from rgb()."""
import functools, glob, math, os, random
import bpy, bmesh
import numpy as np
from mathutils import Matrix, Quaternion, Vector
from scipy import ndimage as nd

def rgb(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(v / 12.92 if v < .04045 else ((v + .055) / 1.055) ** 2.4 for v in c)

# ---- materials: described when this file is read, built when a shape first wears them
_mats = {}
class Recipe:
    def __init__(self, build, args, more): self.build, self.args, self.more, self.key = build, args, more, repr((build.__name__, args, sorted(more.items())))
    def made(self):
        if self.key not in _mats: _mats[self.key] = self.build(*self.args, **self.more)
        return _mats[self.key]
def recipe(build): return functools.wraps(build)(lambda *a, **k: Recipe(build, a, k))
class Nodes:
    def __init__(self, tree): self.t = tree
    def __call__(self, kind, inputs=(), out=0, **props):
        n = self.t.nodes.new(kind)
        for k, v in props.items(): setattr(n, k, v)
        for k, v in dict(inputs).items(): self.put(n.inputs[k], v)
        n_out = [o for o in n.outputs if o.enabled]
        return n_out[out] if isinstance(out, int) else n.outputs[out]
    def put(self, socket, v):
        if isinstance(v, bpy.types.NodeSocket): self.t.links.new(v, socket)
        elif isinstance(v, tuple) and len(v) == 3 and socket.type == "RGBA": socket.default_value = (*v, 1)
        else: socket.default_value = v
    def math(self, op, a, b=0., clamp=False): return self("ShaderNodeMath", {0: a, 1: b}, operation=op, use_clamp=clamp)
    def mix(self, f, a, b, blend="MIX"):
        n = self.t.nodes.new("ShaderNodeMix"); n.data_type = "RGBA"; n.blend_type = blend; n.clamp_factor = True
        s = {(i.name, i.type): i for i in n.inputs}
        self.put(s["Factor", "VALUE"], f); self.put(s["A", "RGBA"], a); self.put(s["B", "RGBA"], b)
        return next(o for o in n.outputs if o.type == "RGBA")
    def ramp(self, f, lo, hi, a=0., b=1.): return self("ShaderNodeMapRange", {"Value": f, "From Min": lo, "From Max": hi, "To Min": a, "To Max": b}, clamp=True)

@recipe
def mat(color, metal=0., rough=.5, *, dark=.45, vary=.5, scale=3., bump=.15, fine=0., wear=None, wide=.02, grime=.7, grimy=None, coat=0., sub=0., glass=0., ior=1.45, glow=None, power=0.,
        stretch=(1, 1, 1), wave=None, spots=None, alpha=1., sheen=0., fade=None):
    """color varies towards dark*color with noise of `scale`; bump and fine make it uneven; wear: colour of worn edges, `wide` across; grime darkens the crevices.
    wave=(scale, distortion, strength) grain; spots=(colour, amount, scale) moss, rust or frost; fade=(colour, z0, z1) turns into that colour from z0 to z1 of the object."""
    m = bpy.data.materials.new("m%d" % len(_mats)); m.use_nodes = True; t = m.node_tree; t.nodes.clear(); N = Nodes(t)
    where = N("ShaderNodeTexCoord", out="Object"); at = N("ShaderNodeMapping", {"Vector": where, "Scale": stretch})
    big = N("ShaderNodeTexNoise", {"Vector": at, "Scale": scale, "Detail": 6., "Roughness": .62})
    small = N("ShaderNodeTexNoise", {"Vector": at, "Scale": scale * 9, "Detail": 5., "Roughness": .6})
    base = N.mix(N.ramp(big, .35, .65, 0, vary), color, tuple(c * dark for c in color))
    height = N.math("MULTIPLY", big, 1.)
    if wave:
        w = N("ShaderNodeTexWave", {"Vector": at, "Scale": wave[0], "Distortion": wave[1], "Detail": 3., "Detail Scale": 1.5}, out="Fac")
        base = N.mix(N.math("MULTIPLY", w, wave[2]), base, tuple(c * dark * .8 for c in color)); height = N.math("ADD", height, N.math("MULTIPLY", w, wave[2]))
    if fade: base = N.mix(N.ramp(N("ShaderNodeSeparateXYZ", {0: where}, out=2), fade[1], fade[2]), base, fade[0])
    roughness = N.math("ADD", N.ramp(small, .3, .7, -.09, .09), rough, clamp=True); metallic = metal
    if spots:
        s = N.ramp(N("ShaderNodeTexNoise", {"Vector": where, "Scale": spots[2], "Detail": 8., "Roughness": .7}), .62 - spots[1] * .3, .68 - spots[1] * .3)
        base = N.mix(s, base, spots[0]); metallic = N.math("MULTIPLY", N.math("SUBTRACT", 1., s), metal); height = N.math("ADD", height, N.math("MULTIPLY", s, .5)); roughness = N.math("ADD", roughness, N.math("MULTIPLY", s, .35), clamp=True)
    normal = N("ShaderNodeBump", {"Strength": min(1., bump + fine), "Distance": .03, "Height": N.math("ADD", N.math("MULTIPLY", height, bump * 4), N.math("MULTIPLY", small, fine * 2))}) if bump + fine > 0 else None
    if wear:
        soft = N("ShaderNodeBevel", {"Radius": wide}, samples=6)
        flat = N("ShaderNodeNewGeometry", out="Normal")
        edge = N.math("SUBTRACT", 1., N("ShaderNodeVectorMath", {0: soft, 1: flat}, out="Value", operation="DOT_PRODUCT"))
        edge = N.ramp(N.math("ADD", edge, N.ramp(small, .35, .7, -.05, .03)), .015, .09)
        base = N.mix(edge, base, wear); roughness = N.math("SUBTRACT", roughness, N.math("MULTIPLY", edge, .12), clamp=True)
    if grime:
        ao = N("ShaderNodeAmbientOcclusion", {"Distance": .22}, out="AO", samples=6)
        base = N.mix(N.math("MULTIPLY", N.ramp(ao, .85, .35), grime), base, grimy or tuple(c * .12 for c in color))
    s = {"Base Color": base, "Metallic": metallic, "Roughness": roughness, "IOR": ior}
    if normal: s["Normal"] = normal
    if coat: s["Coat Weight"] = coat; s["Coat Roughness"] = .12
    if sub: s["Subsurface Weight"] = sub; s["Subsurface Radius"] = (.25, .12, .07); s["Subsurface Scale"] = .6
    if glass: s["Transmission Weight"] = glass
    if sheen: s["Sheen Weight"] = sheen; s["Sheen Roughness"] = .4
    if glow: s["Emission Color"] = glow; s["Emission Strength"] = power
    if alpha < 1: s["Alpha"] = alpha
    t.links.new(N("ShaderNodeBsdfPrincipled", s), t.nodes.new("ShaderNodeOutputMaterial").inputs[0])
    return m

@recipe
def light(color, power=6., edge=None, soft=0., top=None, z=(0, 1), thin=0.):
    """Something that shines by itself. edge: another colour towards its outline; soft: how much the outline fades away; thin: how much one sees through it; top: colour from z[0] to z[1]."""
    m = bpy.data.materials.new("m%d" % len(_mats)); m.use_nodes = True; t = m.node_tree; t.nodes.clear(); N = Nodes(t)
    face = N("ShaderNodeLayerWeight", {"Blend": .5}, out="Facing"); c = color
    if top: c = N.mix(N.ramp(N("ShaderNodeSeparateXYZ", {0: N("ShaderNodeTexCoord", out="Object")}, out=2), *z), color, top)
    if edge: c = N.mix(N.ramp(face, .15, .75), c, edge)
    e = N("ShaderNodeEmission", {"Color": c, "Strength": power})
    if soft or thin: e = N("ShaderNodeMixShader", {0: N.ramp(face, .2, 1., thin, max(soft, thin)), 1: e, 2: N("ShaderNodeBsdfTransparent")})
    t.links.new(e, t.nodes.new("ShaderNodeOutputMaterial").inputs[0])
    return m

STEEL = mat(rgb("c2cad4"), 1, .24, dark=.72, scale=4, bump=.05, fine=0., stretch=(5, 5, .5), wear=rgb("eef3f8"), wide=.02)
IRON = mat(rgb("757c88"), 1, .36, dark=.5, scale=5, bump=.2, fine=.05, wear=rgb("c4ccd6"), wide=.03)
BLACK = mat(rgb("30333a"), .9, .42, dark=.5, scale=5, bump=.2, fine=.1, wear=rgb("8c94a0"), wide=.03)
BRASS = mat(rgb("cf9a4a"), 1, .27, dark=.5, scale=3, bump=.08, fine=.03, wear=rgb("ffdf9c"), wide=.025, grimy=rgb("2a1606"))
GOLD = mat(rgb("f0b440"), 1, .2, dark=.62, scale=3, bump=.05, wear=rgb("ffe9a8"), wide=.025, grimy=rgb("4a2404"))
BRONZE = mat(rgb("a86a38"), 1, .33, dark=.45, scale=3, bump=.12, fine=.05, wear=rgb("eab276"), wide=.03, grimy=rgb("1a0d06"))
COPPER = mat(rgb("c8693e"), 1, .28, dark=.5, scale=4, bump=.06, wear=rgb("ffb58c"), wide=.02)
SILVER = mat(rgb("d8dce2"), 1, .18, dark=.65, scale=3, bump=.04, wear=rgb("ffffff"), wide=.02, grimy=rgb("14161c"))
LEAD = mat(rgb("8f8a84"), 1, .38, dark=.6, scale=4, bump=.15, wear=rgb("d6d0c6"))
WOOD = mat(rgb("7e4c28"), 0, .5, dark=.4, vary=.7, scale=2.5, bump=.12, stretch=(6, 6, .6), wave=(1.2, 5, .55), wear=rgb("b88250"), wide=.02, coat=.25)
DARKWOOD = mat(rgb("4c2c1a"), 0, .5, dark=.4, vary=.7, scale=2.5, bump=.14, stretch=(6, 6, .6), wave=(1.2, 5, .55), wear=rgb("8a5c38"), wide=.02, coat=.25)
LEATHER = mat(rgb("85481f"), 0, .5, dark=.45, vary=.8, scale=3, bump=.1, fine=.16, wear=rgb("c98a4e"), wide=.035, coat=.15)
DARKLEATHER = mat(rgb("45281a"), 0, .48, dark=.5, vary=.8, scale=3, bump=.1, fine=.16, wear=rgb("90603c"), wide=.03, coat=.2)
BONE = mat(rgb("dccba4"), 0, .5, dark=.6, vary=.8, scale=3, bump=.12, fine=.05, sub=.12, grime=.95, grimy=rgb("3c2412"))
LINEN = mat(rgb("dccfb4"), 0, .85, dark=.75, scale=4, bump=.08, fine=.25, sheen=.3, grime=.8, grimy=rgb("5a4630"))
WAXY = mat(rgb("eadab0"), 0, .4, dark=.8, scale=2, bump=.05, sub=.4, coat=.2, grime=.6, grimy=rgb("8a5e2c"))
STONE = mat(rgb("85878c"), 0, .82, dark=.55, vary=.9, scale=4, bump=.3, fine=.25, wear=rgb("b8bac0"), wide=.03)
BLOOD = mat(rgb("a50e10"), 0, .12, dark=.5, scale=2, bump=0, coat=.8, sub=.1, grime=.3)
GLASS = mat(rgb("e6f2f4"), 0, .03, vary=0, bump=0, glass=1, grime=0, ior=1.3)
ROPE = mat(rgb("c2a06a"), 0, .8, dark=.6, scale=5, bump=.1, fine=.3, grime=.9, grimy=rgb("3a2410"))

# ---- shapes
_all = []
def _place(o, at, rot, size):
    s = size if isinstance(size, (tuple, list)) else (size,) * 3
    o.matrix_world = Matrix.LocRotScale(Vector(at), Matrix(np.eye(3).tolist()).to_quaternion() if not any(rot) else _euler(rot), Vector(s))
    return o
def _euler(rot):
    from mathutils import Euler
    return Euler([math.radians(a) for a in rot]).to_quaternion()
def mesh(verts, faces, m, *, smooth=True, bevel=0., seg=3, sub=0, at=(0, 0, 0), rot=(0, 0, 0), size=1, sharp=38, solid=0.):
    me = bpy.data.meshes.new("s"); me.from_pydata([tuple(map(float, v)) for v in verts], [], [tuple(int(i) for i in f) for f in faces]); me.validate()
    b = bmesh.new(); b.from_mesh(me); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(me); b.free()
    return thing(me, m, smooth=smooth, bevel=bevel, seg=seg, sub=sub, at=at, rot=rot, size=size, sharp=sharp, solid=solid)
def thing(data, m, *, smooth=True, bevel=0., seg=3, sub=0, at=(0, 0, 0), rot=(0, 0, 0), size=1, sharp=38, solid=0.):
    o = bpy.data.objects.new("o", data); bpy.context.scene.collection.objects.link(o)
    if m: data.materials.append(m.made()); o.pass_index = m.build.__name__ == "light"
    if smooth and hasattr(data, "shade_smooth"):
        data.shade_smooth()
        if sharp and not sub: data.set_sharp_from_angle(angle=math.radians(sharp))
    if solid: k = o.modifiers.new("t", "SOLIDIFY"); k.thickness = solid; k.offset = 0
    if bevel: k = o.modifiers.new("b", "BEVEL"); k.width = bevel; k.segments = seg; k.limit_method = "ANGLE"; k.angle_limit = math.radians(35); k.harden_normals = False
    if sub: k = o.modifiers.new("s", "SUBSURF"); k.levels = k.render_levels = sub
    _all.append(o); return _place(o, at, rot, size)
def group(parts, at=(0, 0, 0), rot=(0, 0, 0), size=1):
    """Moves, turns and scales finished parts together, around the origin."""
    flat = []
    def walk(p):
        if isinstance(p, (list, tuple)): [walk(q) for q in p]
        elif p is not None: flat.append(p)
    walk(parts); s = size if isinstance(size, (tuple, list)) else (size,) * 3
    move = Matrix.LocRotScale(Vector(at), _euler(rot), Vector(s))
    for o in flat: o.matrix_world = move @ o.matrix_world
    return flat
def copy(parts, **k):
    new = []
    for o in group(parts): c = o.copy(); bpy.context.scene.collection.objects.link(c); c.matrix_world = o.matrix_world.copy(); _all.append(c); new.append(c)
    return group(new, **k)
def everything(): return list(_all)
def drop(parts):
    for o in group(parts): _all.remove(o); bpy.data.objects.remove(o)

def box(sx, sy, sz, m, bevel=.03, **k):
    v = [(x * sx / 2, y * sy / 2, z * sz / 2) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
    return mesh(v, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], m, bevel=bevel, **k)
def lathe(profile, m, *, seg=96, fold=None, curve=False, **k):
    """Turns (radius, z) around z. curve smooths the profile; fold(angle, t) scales the radius."""
    p = smooth_line(profile, 8) if curve else [tuple(q) for q in profile]
    v, f, rows = [], [], []
    for i, (r, z) in enumerate(p):
        if r < 1e-6: rows.append([len(v)] * seg); v.append((0, 0, z)); continue
        rows.append(list(range(len(v), len(v) + seg)))
        for j in range(seg):
            a = 2 * math.pi * j / seg; q = r * (fold(a, i / (len(p) - 1)) if fold else 1); v.append((q * math.cos(a), q * math.sin(a), z))
    for a, b in zip(rows, rows[1:]):
        for j in range(seg):
            q = [a[j], a[(j + 1) % seg], b[(j + 1) % seg], b[j]]; q = [x for i, x in enumerate(q) if x != q[i - 1]]
            if len(q) > 2: f.append(q)
    return mesh(v, f, m, **k)
def cyl(r, h, m, r2=None, bevel=.02, seg=64, **k):
    r2 = r if r2 is None else r2
    return lathe([(0, -h / 2), (r, -h / 2), (r2, h / 2), (0, h / 2)], m, seg=seg, bevel=bevel, **k)
def ball(r, m, seg=48, **k): return lathe([(r * math.sin(math.pi * i / seg), -r * math.cos(math.pi * i / seg)) if 0 < i < seg else (0, r * (-1 if i == 0 else 1)) for i in range(seg + 1)], m, seg=seg * 2, sharp=0, **k)
def ring(R, r, m, flat=1., arc=360, **k):
    n = max(12, int(arc / 4)); pts = [(R * math.cos(math.radians(arc * i / n)), 0, R * math.sin(math.radians(arc * i / n))) for i in range(n + (arc < 360))]
    return sweep(pts, [(r * math.cos(a), r * flat * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 24, endpoint=False)], m, closed=arc >= 360, exact=True, up=(0, 1, 0), **k)
def smooth_line(p, n=8, closed=False):
    p = [np.array(q, float) for q in p]; out = []; c = len(p)
    if c < 3 and not closed: return [tuple(p[0] + (p[-1] - p[0]) * i / n) for i in range(n + 1)]
    for i in range(c if closed else c - 1):
        g = (lambda j: p[j % c]) if closed else (lambda j: p[j] if 0 <= j < c else 2 * p[0] - p[1] if j < 0 else 2 * p[-1] - p[-2])
        a, b, d, e = g(i - 1), g(i), g(i + 1), g(i + 2)
        for s in range(n):
            t = s / n; out.append(tuple(.5 * (2 * b + (d - a) * t + (2 * a - 5 * b + 4 * d - e) * t * t + (3 * b - a - 3 * d + e) * t ** 3)))
    if not closed: out.append(tuple(p[-1]))
    return out
def sweep(pts, section, m, *, radii=None, closed=False, exact=False, n=8, up=None, twist=0., cap=True, **k):
    """Moves a flat outline (sideways, upwards) along a line. radii: its size along the way, a list or a function of 0..1. up keeps its top on one side."""
    P = [Vector(q) for q in (pts if exact else smooth_line(pts, n, closed))]; c = len(P); s = len(section); v, f = [], []
    if radii is None: R = lambda t: 1.
    elif callable(radii): R = radii
    else: R = lambda t: float(np.interp(t, np.linspace(0, 1, len(radii)), radii))
    def tangent(i): return ((P[(i + 1) % c] - P[(i - 1) % c]) if closed else (P[min(i + 1, c - 1)] - P[max(i - 1, 0)])).normalized()
    t0 = tangent(0); side = t0.orthogonal().normalized() if up is None else t0.cross(Vector(up)).normalized()
    for i in range(c):
        t = tangent(i)
        if up is not None: side = t.cross(Vector(up)); side = side.normalized() if side.length > 1e-4 else t.orthogonal().normalized()
        else: side = (t0.rotation_difference(t) @ side); side = (side - t * side.dot(t)).normalized()
        t0 = t; over = side.cross(t); q = Quaternion(t, math.radians(twist) * i / max(1, c - 1)); a, b = q @ side, q @ over; r = max(1e-4, R(i / max(1, c - 1)))
        v += [P[i] + (a * x + b * y) * r for x, y in section]
    for i in range(c if closed else c - 1):
        for j in range(s): f.append((i * s + j, i * s + (j + 1) % s, (i + 1) % c * s + (j + 1) % s, (i + 1) % c * s + j))
    if cap and not closed: f += [tuple(range(s))[::-1], tuple(range((c - 1) * s, c * s))]
    return mesh(v, f, m, **k)
CIRCLE = [(math.cos(a), math.sin(a)) for a in np.linspace(0, 2 * math.pi, 20, endpoint=False)]
def tube(pts, r, m, **k): return sweep(pts, CIRCLE, m, radii=(r if callable(r) or isinstance(r, (list, tuple)) else [r, r]), **k)
def rect(w, h, c=.25):
    e = min(w, h) * c / 2; w /= 2; h /= 2
    return [(w, -h + e), (w, h - e), (w - e, h), (-w + e, h), (-w, h - e), (-w, -h + e), (-w + e, -h), (w - e, -h)]
def strap(pts, w, h, m, **k): return sweep(pts, rect(w, h), m, sharp=30, **k)
def rope(pts, r, m, turns=10, closed=False, strands=3, **k):
    line = smooth_line(pts, 14, closed); c = len(line); parts = []; P = [Vector(p) for p in line]; T = [(P[(i + 1) % c] - P[i - 1] if closed else P[min(i + 1, c - 1)] - P[max(i - 1, 0)]).normalized() for i in range(c)]
    S = [T[0].orthogonal().normalized()]
    for i in range(1, c): q = T[i - 1].rotation_difference(T[i]) @ S[-1]; S.append((q - T[i] * q.dot(T[i])).normalized())
    for j in range(strands):
        pts2 = [P[i] + (Quaternion(T[i], 2 * math.pi * (turns * i / c + j / strands)) @ S[i]) * r * .52 for i in range(c)]
        parts.append(tube(pts2, r * .56, m, exact=True, closed=closed, **k))
    return parts
def plate(outline, depth, m, *, holes=(), bevel=.03, curve=False, res=3, **k):
    """A flat piece in the picture's plane out of an (x, z) outline, `depth` thick."""
    c = bpy.data.curves.new("c", "CURVE"); c.dimensions = "2D"; c.fill_mode = "BOTH"; c.extrude = max(1e-4, depth / 2 - bevel); c.bevel_depth = bevel; c.bevel_resolution = res; c.offset = -bevel
    for line in (outline, *holes):
        line = smooth_line(line, 8, True) if curve else line
        s = c.splines.new("POLY"); s.points.add(len(line) - 1); s.use_cyclic_u = True
        for p, q in zip(s.points, line): p.co = (q[0], q[1], 0, 1)
    return _curve(c, m, **k)
def _curve(c, m, **k):
    o = bpy.data.objects.new("c", c); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.update()
    me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); bpy.data.objects.remove(o)
    me.materials.clear(); me.transform(Matrix.Rotation(math.pi / 2, 4, "X"))
    return thing(me, m, **k)
def write(text, size, depth, m, bevel=.01, font=None, **k):
    c = bpy.data.curves.new("t", "FONT"); c.body = text; c.size = size; c.extrude = depth / 2; c.bevel_depth = bevel; c.align_x = "CENTER"; c.align_y = "CENTER"
    if font: c.font = bpy.data.fonts.load(font)
    return _curve(c, m, **k)
def blade(stations, thick, m, *, flat=.55, **k):
    """A ground blade along z. stations: (z, left, right); `flat` is how much of the width is the thick middle."""
    st = smooth_line(stations, 6) if k.pop("curve", False) else stations; v, f = [], []
    for z, l, r in st:
        c, h = (l + r) / 2, (r - l) / 2; e = h * flat; t = thick / 2 * min(1, h / (abs(stations[0][2] - stations[0][1]) / 2 + 1e-6) + .25)
        v += [(l, 0, z), (c - e, -t, z), (c, -t * .72, z), (c + e, -t, z), (r, 0, z), (c + e, t, z), (c, t * .72, z), (c - e, t, z)]
    for i in range(len(st) - 1):
        for j in range(8): f.append((i * 8 + j, i * 8 + (j + 1) % 8, (i + 1) * 8 + (j + 1) % 8, (i + 1) * 8 + j))
    f += [tuple(range(8))[::-1], tuple(range(len(v) - 8, len(v)))]
    return mesh(v, f, m, sharp=12, **k)
def edged(outline, thick, grind, m, **k):
    """A flat piece whose rim is ground down to an edge: outline (x, z), `grind` how far in the grinding reaches."""
    import shapely.geometry as sg
    p = sg.Polygon(outline); q = p.buffer(-grind, join_style=2)
    if q.geom_type != "Polygon": q = max(q.geoms, key=lambda g: g.area)
    b = bmesh.new(); from scipy.spatial import cKDTree
    out = [np.array(p.exterior.interpolate(t, True).coords[0]) for t in np.linspace(0, 1, 240, endpoint=False)]; inn = np.array(q.exterior.interpolate(0, True).coords[0])
    pts = [np.array(q.exterior.interpolate(q.exterior.project(sg.Point(o))).coords[0]) for o in out]; n = len(out)
    v = [(o[0], 0, o[1]) for o in out] + [(i[0], -thick / 2, i[1]) for i in pts] + [(i[0], thick / 2, i[1]) for i in pts]
    f = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [(i, 2 * n + i, 2 * n + (i + 1) % n, (i + 1) % n) for i in range(n)]
    a = mesh(v, f, m, sharp=20, **k)
    c = [tuple(z) for z in q.exterior.coords[:-1]]
    return [a, plate(c, thick, m, bevel=.0005, **k)]

# ---- soft shapes, from distances
class D:
    """Distances to shapes as functions of points (n, 3); fused() melts them together."""
    @staticmethod
    def ball(c, r): c = np.array(c); r = np.broadcast_to(np.array(r, float), 3); return lambda p: (np.linalg.norm((p - c) / r, axis=-1) - 1) * r.min()
    @staticmethod
    def rod(a, b, r, r2=None):
        a, b = np.array(a, float), np.array(b, float); r2 = r if r2 is None else r2
        def f(p):
            t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1); return np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - (r + (r2 - r) * t)
        return f
    @staticmethod
    def line(pts, radii):
        pts = smooth_line(pts, 6); R = np.interp(np.linspace(0, 1, len(pts)), np.linspace(0, 1, len(radii)), radii)
        return D.any(*[D.rod(a, b, r, s) for a, b, r, s in zip(pts, pts[1:], R, R[1:])])
    @staticmethod
    def box(c, h, r=.05): c, h = np.array(c), np.array(h) - r; return lambda p: (lambda q: np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - r)(np.abs(p - c) - h)
    @staticmethod
    def any(*fs): return lambda p: np.min([f(p) for f in fs], axis=0)
    @staticmethod
    def fused(k, *fs):
        def g(p):
            d = fs[0](p)
            for f in fs[1:]: e = f(p); h = np.clip(.5 + .5 * (e - d) / k, 0, 1); d = e + (d - e) * h - k * h * (1 - h)
            return d
        return g
    @staticmethod
    def cut(k, a, *bs):
        def g(p):
            d = a(p)
            for b in bs: e = -b(p); h = np.clip(.5 + .5 * (d - e) / k, 0, 1); d = e + (d - e) * h + k * h * (1 - h)
            return d
        return g
    @staticmethod
    def both(f): return lambda p: f(np.stack([np.abs(p[..., 0]), p[..., 1], p[..., 2]], -1))      # mirrored left and right
def cast(f, lo, hi, m, res=110, rough=0., seed=1, **k):
    from skimage.measure import marching_cubes
    lo, hi = np.array(lo, float), np.array(hi, float); step = (hi - lo).max() / res; n = np.ceil((hi - lo) / step).astype(int) + 1
    p = np.stack(np.meshgrid(*[lo[i] + np.arange(n[i]) * step for i in range(3)], indexing="ij"), -1); d = f(p.reshape(-1, 3)).reshape(n)
    if rough:
        r = np.random.default_rng(seed); d = d + rough * sum(nd.zoom(r.standard_normal([c] * 3), [a / c for a in n], order=3)[:n[0], :n[1], :n[2]] / s for c, s in ((6, 1), (12, 2), (24, 4)))
    v, t, _, _ = marching_cubes(np.pad(d, 1, constant_values=step * 3), 0); return mesh(v * step + lo - step, t, m, sharp=0, **k)

# ---- models from the internet, see models.py
MODELS = os.environ.get("ICON_MODELS") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "models")
def model(name, keep=None, *, size=2., turn=(), **k):
    """Loads a downloaded model, its middle at the origin, `size` along its longest side; keep(name) picks some of its parts; turn: ((axis, degrees), ...) one after the other."""
    before = set(bpy.data.objects); path = next(p for p in sorted(glob.glob(os.path.join(MODELS, name, "**", "*"), recursive=True)) if p.endswith((".gltf", ".glb", ".obj")))
    if path.endswith(".obj"): bpy.ops.wm.obj_import(filepath=path)
    else: bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]; bpy.context.view_layer.update(); parts = [o for o in new if o.type == "MESH" and (not keep or keep(o.name))]
    for o in parts: w = o.matrix_world.copy(); o.parent = None; o.matrix_world = w
    for o in set(new) - set(parts): bpy.data.objects.remove(o)
    bpy.context.view_layer.update(); p = np.array([o.matrix_world @ Vector(c) for o in parts for c in o.bound_box]); lo, hi = p.min(0), p.max(0); s = size / (hi - lo).max(); M = Matrix.Scale(s, 4) @ Matrix.Translation(-Vector((lo + hi) / 2))
    for axis, a in turn: M = Matrix.Rotation(math.radians(a), 4, axis) @ M
    for o in parts: o.matrix_world = M @ o.matrix_world
    _all.extend(parts); return group(parts, **k)
def grade(parts, tint=(1, 1, 1), sat=1., val=1.):
    """Changes the colour of a downloaded model."""
    for m in {m for o in parts for m in o.data.materials if m}:
        t = m.node_tree; b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED"); s = b.inputs["Base Color"]; h = t.nodes.new("ShaderNodeHueSaturation"); h.inputs["Saturation"].default_value = sat; h.inputs["Value"].default_value = val
        if s.links: t.links.new(s.links[0].from_socket, h.inputs["Color"])
        else: h.inputs["Color"].default_value = s.default_value
        x = t.nodes.new("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = "MULTIPLY"; x.inputs[0].default_value = 1; t.links.new(h.outputs[0], x.inputs[6]); x.inputs[7].default_value = (*tint, 1); t.links.new(x.outputs[2], s)
    return parts
def wear(parts, m):
    """Gives finished parts another material."""
    for o in parts: o.data.materials.clear(); o.data.materials.append(m.made())
    return parts

# ---- the picture
def reset():
    _mats.clear(); _all.clear(); bpy.ops.wm.read_factory_settings(use_empty=True)
def studio():
    s = bpy.context.scene; w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True; t = w.node_tree; t.nodes.clear(); N = Nodes(t)
    room = N("ShaderNodeTexEnvironment", {0: N("ShaderNodeTexCoord", out="Generated")}, image=bpy.data.images.load(os.path.join(MODELS, "studio_small_09.hdr"))); t.links.new(N("ShaderNodeBackground", {"Color": room, "Strength": .5}), t.nodes.new("ShaderNodeOutputWorld").inputs[0])
    def lamp(at, size, power, color, shape=(1, 1)):
        l = bpy.data.lights.new("l", "AREA"); l.shape = "RECTANGLE"; l.size = size * shape[0]; l.size_y = size * shape[1]; l.energy = power; l.color = color
        o = bpy.data.objects.new("l", l); s.collection.objects.link(o); o.location = at; o.rotation_euler = (-Vector(at)).to_track_quat("-Z", "Y").to_euler()
    lamp((-3.4, -3.2, 4.4), 1.5, 300, (1, .90, .76)); lamp((4.2, -4.6, 1.6), 2.6, 120, (.86, .92, 1)); lamp((3.8, 2.6, 2.6), 1.2, 330, (.70, .82, 1), (.5, 2)); lamp((-3.6, 3.4, 1.4), 1., 150, (1, .84, .66), (.5, 2))
def shoot(path, n=512, samples=24, *, tilt=16, turn=0, room=.86):
    """Renders everything there is. Returns the light times opacity, the opacity, the way every point faces as the camera sees it, and what shines by itself."""
    s = bpy.context.scene; studio(); cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); s.collection.objects.link(cam); s.camera = cam; cam.data.lens = 95; cam.data.sensor_width = 36; far = 1 / math.tan(cam.data.angle / 2)
    a, b = math.radians(tilt), math.radians(turn); d = Vector((math.sin(b) * math.cos(a), -math.cos(b) * math.cos(a), math.sin(a))); cam.matrix_world = Matrix.LocRotScale(d * 9, d.to_track_quat("Z", "Y"), None)
    def seen():
        bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get(); inv = cam.matrix_world.inverted(); pts = []
        for o in _all:
            if o.get("free"): continue
            e = o.evaluated_get(dg); me = e.to_mesh(); v = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", v); v = v.reshape(-1, 3)[::max(1, len(v) // 24000)]; M = np.array(inv @ o.matrix_world); pts.append(v @ M[:3, :3].T + M[:3, 3]); e.to_mesh_clear()
        return np.concatenate(pts)
    # everything is brought to the same size in front of the lamps, then the camera moves until it fills the picture
    p = seen(); lo, hi = p.min(0), p.max(0); mid = cam.matrix_world @ Vector((lo + hi) / 2); k = 2 / max(hi[0] - lo[0], hi[1] - lo[1])
    for o in _all: o.matrix_world = Matrix.Diagonal((k, k, k, 1)) @ Matrix.Translation(-mid) @ o.matrix_world
    for _ in range(4):
        p = seen(); x, y = p[:, 0] / -p[:, 2] * far, p[:, 1] / -p[:, 2] * far; half = max(np.ptp(x), np.ptp(y)) / 2; dist = -np.median(p[:, 2])
        cam.location += cam.matrix_world.to_3x3() @ Vector(((x.max() + x.min()) / 2 / far * dist, (y.max() + y.min()) / 2 / far * dist, dist * (half / room - 1)))
    s.render.engine = "CYCLES"; c = s.cycles; c.device = "CPU"; c.samples = samples; c.use_adaptive_sampling = True; c.adaptive_threshold = .03; c.use_denoising = True; c.denoiser = "OPENIMAGEDENOISE"
    c.max_bounces = 10; c.transparent_max_bounces = 16; c.caustics_refractive = c.caustics_reflective = False; c.sample_clamp_indirect = 8; c.film_transparent_glass = True
    s.render.film_transparent = True; s.render.resolution_x = s.render.resolution_y = n; f = s.render.image_settings; f.file_format = "OPEN_EXR"; f.color_mode = "RGBA"; f.color_depth = "32"
    def take():
        s.render.filepath = path; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(path); a = np.array(im.pixels[:], np.float32).reshape(n, n, 4)[::-1].copy(); bpy.data.images.remove(im); os.remove(path); return a
    lit = take(); m = bpy.data.materials.new("faces"); m.use_nodes = True; t = m.node_tree; t.nodes.clear(); N = Nodes(t)
    t.links.new(N("ShaderNodeEmission", {0: N("ShaderNodeVectorMath", {0: N("ShaderNodeNewGeometry", out="Normal"), 1: (.5, .5, .5), 2: (.5, .5, .5)}, out="Vector", operation="MULTIPLY_ADD"), 1: N.math("SUBTRACT", 1., N("ShaderNodeObjectInfo", out="Object Index"))}), t.nodes.new("ShaderNodeOutputMaterial").inputs[0])
    s.view_layers[0].material_override = m; c.samples = 8; c.use_denoising = False; f = take(); o = f[..., 3:]
    return lit[..., :3], np.clip(lit[..., 3], 0, 1), (f[..., :3].sum(-1) > .02)[..., None] * (f[..., :3] / np.maximum(o, 1e-3) * 2 - 1) @ np.array(cam.matrix_world.to_3x3()) * (o > .5), ((f[..., :3].sum(-1) < .02) & (o[..., 0] > .5)).astype(np.float32)
