#!/usr/bin/env python3
"""Builds the tollcrabs: crabs that live in broken church bells and wear the coins they found.

    python tools/make_tollcrabs.py assets/models/wild [tollcrab great_tollcrab] [--draft]

Needs Blender as a Python module (pip install bpy). Everything is made here: shapes, textures, bones and moves. --draft bakes small textures.
Blender's axes: Z up, the crab looks along -Y, which is the game's +Z.
"""
import math, random, sys
import bpy
import numpy as np
from mathutils import Euler, Matrix, Quaternion, Vector, noise

FPS = 30
KINDS = {
    # bell: lip radius, height, tilt; claw: size of the large one; coins: how many hang on the cord
    "tollcrab": dict(seed=4, scale=1.0, lip=.37, high=.60, tilt=27, claw=1.0, coins=9, yoke=False, bands=1, barnacles=9, size=2048),
    "great_tollcrab": dict(seed=11, scale=1.72, lip=.41, high=.70, tilt=20, claw=1.18, coins=15, yoke=True, bands=2, barnacles=16, size=2048),
}


# ---------------------------------------------------------------- shapes
class Shape:
    """Points and faces of one material, all of them moved by one bone."""
    def __init__(self, material, bone):
        self.material, self.bone, self.points, self.faces = material, bone, [], []

    def add(self, points, faces, matrix=None):
        at = len(self.points)
        self.points += [matrix @ Vector(p) if matrix else Vector(p) for p in points]
        self.faces += [tuple(at + i for i in f) for f in faces]
        return self

    def rough(self, size, amount, seed=0.0):
        self.points = [p + Vector(noise.noise_vector(p / size + Vector((seed, seed * 2, -seed)))) * amount for p in self.points]
        return self


def grid(rows, cols, at, closed=True, caps=(False, False)):
    points = [at(r / (rows - 1), c / (cols if closed else cols - 1)) for r in range(rows) for c in range(cols)]
    faces = []
    for r in range(rows - 1):
        for c in range(cols if closed else cols - 1):
            d = (c + 1) % cols
            faces.append((r * cols + c, r * cols + d, (r + 1) * cols + d, (r + 1) * cols + c))
    for end, row in ((0, 0), (1, rows - 1)):
        if caps[end]:
            points.append(sum((Vector(points[row * cols + c]) for c in range(cols)), Vector()) / cols)
            m = len(points) - 1
            for c in range(cols):
                d = (c + 1) % cols
                faces.append((row * cols + d, row * cols + c, m) if end == 0 else (row * cols + c, row * cols + d, m))
    return points, faces


def tube(path, radii, sides=12, squash=1.0):
    """A bent limb: a list of points and how thick it is at each of them."""
    path = [Vector(p) for p in path]
    n = 3 * (len(path) - 1) + 1
    def on(t, values):
        x = t * (len(values) - 1); i = min(int(x), len(values) - 2); f = x - i
        p, q = values[i], values[i + 1]
        into, away = (q - values[max(0, i - 1)]) * .5, (values[min(len(values) - 1, i + 2)] - p) * .5
        return p + into * f + ((q - p) * 3 - into * 2 - away) * (f * f) + ((p - q) * 2 + into + away) * (f * f * f)
    line = [on(i / (n - 1), path) for i in range(n)]
    side = Vector((0, 0, 1)).cross(line[-1] - line[0])
    side = side.normalized() if side.length > 1e-4 else Vector((1, 0, 0))
    def at(r, c):
        i = min(int(round(r * (n - 1))), n - 1)
        way = (line[min(i + 1, n - 1)] - line[max(i - 1, 0)]).normalized()
        s = (side - way * side.dot(way)).normalized(); u = way.cross(s)
        a = 2 * math.pi * c; k = max(.0005, on(r, radii))
        return line[i] + s * math.cos(a) * k * squash + u * math.sin(a) * k
    return grid(n, sides, at, caps=(True, True))


def ball(rings=14, sides=18):
    return grid(rings, sides, lambda r, c: Vector((math.sin(math.pi * (r * .98 + .01)) * math.cos(2 * math.pi * c), math.sin(math.pi * (r * .98 + .01)) * math.sin(2 * math.pi * c), -math.cos(math.pi * (r * .98 + .01)))), caps=(True, True))


def coin(sides=16):
    """Lies flat, radius 1, with a rim and a raised mark."""
    ring = [(0, .20), (.34, .20), (.40, .13), (.74, .13), (.80, .22), (.95, .22), (1, .15), (1, -.15), (.95, -.22), (.80, -.22), (.74, -.13), (0, -.13)]
    return grid(len(ring), sides, lambda r, c: (lambda p: Vector((p[0] * math.cos(-2 * math.pi * c) + 1e-4 * math.cos(c), p[0] * math.sin(-2 * math.pi * c), p[1])))(ring[int(round(r * (len(ring) - 1)))]))


def frame(way, up=Vector((0, 0, 1)), at=Vector()):
    """+Z along `way`."""
    z = Vector(way).normalized(); x = up.cross(z)
    x = x.normalized() if x.length > 1e-4 else Vector((1, 0, 0))
    y = z.cross(x)
    m = Matrix((x, y, z)).transposed().to_4x4(); m.translation = at
    return m


# ---------------------------------------------------------------- the crab
class Crab:
    def __init__(self, kind):
        self.k, self.rnd = KINDS[kind], random.Random(KINDS[kind]["seed"])
        self.shapes, self.bones = [], {}               # name: (head, tail, parent)
        k = self.k
        self.bones["root"] = (Vector((0, 0, 0)), Vector((0, 0, .2)), None)
        self.bones["body"] = (Vector((0, 0, .30)), Vector((0, -.25, .30)), "root")
        # The bell leans back and rests on the crab like the house of a hermit crab.
        t = math.radians(k["tilt"])
        self.bell = Matrix.Translation((0, .07, .27)) @ Matrix.Rotation(-t, 4, "X")
        self.bones["bell"] = (self.bell @ Vector((0, 0, 0)), self.bell @ Vector((0, 0, k["high"])), "body")
        self.make_bell(); self.make_body(); self.make_legs(); self.make_claws(); self.make_coins()

    def shape(self, material, bone):
        s = Shape(material, bone); self.shapes.append(s); return s

    def profile(self, h):
        """How wide the bell is, h from the lip to the shoulder."""
        k = self.k
        w = .50 + .50 * (1 - h) ** 2.3 + .05 * math.sin(h * math.pi)
        w *= 1 - max(0, h - .86) ** 2 * 9
        ring = lambda at, wide, much: much * math.exp(-((h - at) / wide) ** 2)
        w += ring(.045, .030, .035) + ring(.20, .012, .020) + ring(.245, .012, .014) + ring(.74, .012, .022) + ring(.79, .012, .016)
        if k["bands"] > 1: w += ring(.47, .012, .018) + ring(.51, .012, .012)
        return w * k["lip"]

    def make_bell(self):
        k, r = self.k, self.rnd
        s, sides, rows = self.shape("bronze", "bell"), 64, 36
        chip = [(r.uniform(0, 1), r.uniform(.025, .05), r.uniform(.05, .10)) for _ in range(3)]
        crack_at = .885                                 # a long crack with a piece missing at its foot
        def broken(c):
            d = abs((c - crack_at + .5) % 1 - .5)
            cut = max(0, .46 * (1 - d / .050)) if d < .050 else 0
            cut += .035 * noise.noise(Vector((c * 60, 3, 1))) if cut > 0 else 0
            for at, wide, high in chip:
                d = abs((c - at + .5) % 1 - .5)
                if d < wide: cut = max(cut, high * (1 - (d / wide) ** 2))
            return max(0, cut)
        thick = .035
        def at(v, c, inner):
            low = broken(c); h = low + (1 - low) * v
            w = self.profile(h) - (thick * (1 - .4 * h) if inner else 0)
            a = 2 * math.pi * c
            dent = 1 + .030 * noise.noise(Vector((math.cos(a) * 1.7, math.sin(a) * 1.7, h * 2.4 + k["seed"])))
            top = .035 if inner else 0
            z = h * k["high"] * (.965 if h > .9 else 1) - top * v
            return Vector((w * dent * math.cos(a), w * dent * math.sin(a), z))
        out, faces = grid(rows, sides, lambda v, c: at(v, c, False), caps=(False, True))
        inn, back = grid(9, sides, lambda v, c: at(v, c, True), caps=(False, True))
        n = len(out)
        s.add(out + inn, faces + [tuple(n + i for i in reversed(f)) for f in back] + [(c, n + c, n + (c + 1) % sides, (c + 1) % sides) for c in range(sides)], self.bell)
        # The loops it once hung from.
        top = k["high"] * .965
        for i in range(3):
            a = i * math.pi / 3
            loop = [Vector((math.cos(a) * x, math.sin(a) * x, z)) * (k["lip"] / .37) for x, z in ((-.13, -.015), (-.135, .06), (-.06, .125), (0, .135), (.06, .125), (.135, .06), (.13, -.015))]
            p, f = tube(loop, [.027, .025, .024, .026, .024, .025, .027], 10)
            s.add([v + Vector((0, 0, top)) for v in p], f, self.bell)
        # Studs along the band.
        for band in ([.86] if k["bands"] == 1 else [.86, .36]):
            count = 16 if band > .5 else 22
            for i in range(count):
                a = 2 * math.pi * i / count + .1
                w = self.profile(band)
                p, f = ball(5, 6)
                s.add([Vector(v) * .017 + Vector((w * math.cos(a), w * math.sin(a), band * top)) for v in p], f, self.bell)
        if k["yoke"]: self.make_yoke(top)
        # Barnacles from the lake.
        b = self.shape("barnacle", "bell")
        for _ in range(k["barnacles"]):
            a, h = r.choice((r.gauss(2.2, .35), r.gauss(5.3, .3))), min(.7, max(.12, r.gauss(.30, .14)))
            w = self.profile(h); size = r.uniform(.016, .032)
            out = Vector((math.cos(a), math.sin(a), .35)).normalized()
            ring = [(1.25, -.4), (1.15, .1), (.85, .75), (.62, 1.15), (.45, 1.1), (.38, .5)]
            p, f = grid(len(ring), 9, lambda v, c: (lambda q: Vector((q[0] * math.cos(2 * math.pi * c) * (1 + .18 * math.cos(c * 6 * math.pi)), q[0] * math.sin(2 * math.pi * c) * (1 + .18 * math.cos(c * 6 * math.pi)), q[1])))(ring[int(round(v * (len(ring) - 1)))]), caps=(False, True))
            b.add([Vector(v) * size for v in p], f, self.bell @ frame(out, at=Vector((w * math.cos(a), w * math.sin(a), h * k["high"]))))

    def make_yoke(self, top):
        """The beam a large bell swung on, broken off on one side."""
        w, iron = self.shape("wood", "bell"), self.shape("iron", "bell")
        def beam(v, c):
            a = 2 * math.pi * c; x = -.36 + .64 * v
            sq = lambda t: math.copysign(abs(t) ** .35, t)
            y, z = sq(math.cos(a)) * .055, sq(math.sin(a)) * .062
            if v > .9: x += .06 * noise.noise(Vector((y * 60, z * 60, 5)))        # splintered
            return Vector((x, y, top + .185 + z + .02 * v))
        p, f = grid(26, 20, beam, caps=(True, True)); w.add(p, f, self.bell)
        for x in (-.11, .11):
            loop = [Vector((x, y, top + z)) for y, z in ((-.075, .02), (-.082, .12), (-.078, .24), (-.03, .268), (.03, .268), (.078, .24), (.082, .12), (.075, .02))]
            p, f = tube(loop, [.013] * 8, 8, 2.0); iron.add(p, f, self.bell)
        for x in (-.32,):
            loop = [Vector((x, math.cos(a) * .083, top + .185 + math.sin(a) * .086)) for a in np.linspace(0, 2 * math.pi, 11)]
            p, f = tube(loop, [.010] * 11, 8, 2.2); iron.add(p, f, self.bell)

    def make_body(self):
        s = self.shape("chitin", "body")
        def carapace(v, c):
            a = 2 * math.pi * c; b = math.pi * (v * .98 + .01)
            x, y, z = math.sin(b) * math.cos(a), math.sin(b) * math.sin(a), -math.cos(b)
            front = max(0, -y)
            ridge = .035 * math.cos(x * 15) * front * max(0, z) + .02 * math.sin(y * 24) * max(0, z)
            return Vector((x * (.255 - .05 * front ** 2), y * .27 - .10, .30 + z * (.125 if z > 0 else .10) + ridge * .5))
        p, f = grid(20, 32, carapace, caps=(True, True)); s.add(p, f)
        for side in (-1, 1):                           # thorns along the edge of its back, and what it chews with
            for i in range(5):
                a = math.radians(-78 + 23 * i)
                base = Vector((side * .235 * math.cos(a) * .98, -.10 + .25 * math.sin(a), .335))
                p, f = tube([base, base + Vector((side * .035 * math.cos(a), .035 * math.sin(a), .030)), base + Vector((side * .062 * math.cos(a), .066 * math.sin(a), .036))], [.022, .013, .002], 8); s.add(p, f)
            for i in range(2):
                x = side * (.030 + .042 * i)
                p, f = tube([Vector((x, -.33, .30)), Vector((x * 1.15, -.395, .275)), Vector((x * .8, -.405, .215 - .01 * i)), Vector((x * .4, -.375, .185))], [.024, .022, .016, .005], 8); s.add(p, f)
        for side, name in ((-1, "eye.R"), (1, "eye.L")):
            foot, top = Vector((side * .080, -.315, .365)), Vector((side * .115, -.375, .515 if side > 0 else .49))
            self.bones[name] = (foot, top, "body")
            e = self.shape("chitin", name)
            p, f = tube([foot - Vector((0, -.03, .03)), foot.lerp(top, .5) + Vector((0, -.012, 0)), top], [.026, .017, .021], 10); e.add(p, f)
            p, f = ball(12, 14); self.shape("eye", name).add([Vector(v) * .036 + top + Vector((0, -.004, .014)) for v in p], f)
            p, f = grid(5, 14, lambda v, c: Vector((math.cos(2 * math.pi * c) * (.036 + .004 * v), math.sin(2 * math.pi * c) * (.036 + .004 * v), .014 * v - .010)), caps=(True, False)); e.add([v + top + Vector((0, .006, .006)) for v in p], f)
        feelers = self.shape("chitin", "body")
        for side in (-1, 1):
            p, f = tube([Vector((side * .045, -.34, .345)), Vector((side * .11, -.47, .44)), Vector((side * .21, -.56, .43)), Vector((side * .33, -.60, .35))], [.010, .007, .005, .002], 6); feelers.add(p, f)

    def make_legs(self):
        self.legs = []                                 # name, hip, knee, foot
        for side in (1, -1):
            for i, (y, out, reach) in enumerate(((-.17, -34, .60), (-.03, -4, .66), (.11, 32, .62))):
                a = math.radians(out)
                way = Vector((side * math.cos(a), math.sin(a), 0))
                hip = Vector((side * .205, y - .02, .275))
                knee = hip + way * (reach * .44) + Vector((0, 0, .165))
                foot = hip + way * reach; foot.z = 0
                name = f"leg{i}." + ("L" if side > 0 else "R")
                self.bones[name] = (hip, knee, "body"); self.bones["shin" + name[3:]] = (knee, foot, name)
                self.legs.append((name, hip, knee, foot))
                u, l = self.shape("chitin", name), self.shape("chitin", "shin" + name[3:])
                p, f = tube([hip - way * .05, hip + (knee - hip) * .3 + Vector((0, 0, .012)), hip + (knee - hip) * .72 + Vector((0, 0, .010)), knee + way * .012], [.040, .046, .040, .030], 12, .72); u.add(p, f)
                p, f = ball(8, 10); u.add([Vector(v) * .031 + knee for v in p], f)
                down = foot - knee
                p, f = tube([knee, knee + down * .33 + way * .034, knee + down * .70 + way * .026, foot], [.029, .031, .019, .003], 12, .75); l.add(p, f)
                for t in (.22, .42, .60):              # thorns
                    at = knee + down * t + way * .055
                    p, f = tube([at - way * .025, at + Vector((0, 0, .004)), at + way * .022 - Vector((0, 0, .004))], [.011, .006, .001], 6); l.add(p, f)

    def make_claws(self):
        """The right one is for fighting. The left one holds a coin."""
        self.arms = {}
        for side, big in ((-1, 1.0 * self.k["claw"]), (1, .70)):
            tag = ".R" if side < 0 else ".L"
            shoulder, elbow = Vector((side * .165, -.27, .285)), Vector((side * .335, -.375, .345))
            wrist = Vector((side * .27, -.545, .315)) if big > .9 else Vector((side * .245, -.52, .30))
            way = (Vector((side * .10, -.95, .30)) - wrist).normalized()
            long = .30 * big
            hinge = wrist + way * long * .46 + Vector((0, 0, .040 * big))
            self.bones["arm" + tag] = (shoulder, elbow, "body"); self.bones["claw" + tag] = (elbow, wrist, "arm" + tag)
            self.bones["nip" + tag] = (hinge, hinge + way * long * .55, "claw" + tag)
            self.arms[tag] = (shoulder, elbow, wrist)
            a, h, n = self.shape("chitin", "arm" + tag), self.shape("claw", "claw" + tag), self.shape("claw", "nip" + tag)
            p, f = tube([shoulder + Vector((-side * .03, .02, 0)), shoulder.lerp(elbow, .55) + Vector((0, 0, .012)), elbow], [.038, .047, .038], 12); a.add(p, f)
            p, f = tube([elbow, elbow.lerp(wrist, .5) + Vector((side * .015, 0, .012)), wrist], [.040, .046 * big ** .5, .036 * big ** .5], 12); h.add(p, f)
            m = frame(way, at=wrist)                   # z along the claw, y up
            def palm(v, c):
                q = 2 * math.pi * c; b = math.pi * (v * .98 + .01)
                x, y, z = math.sin(b) * math.cos(q), math.sin(b) * math.sin(q), -math.cos(b)
                bump = .10 * max(0, noise.noise(Vector((x * 5, y * 5, z * 5))))
                return Vector((x * .066 * (1 + bump), y * .088 * (1 + bump), .145 + z * .17)) * big
            p, f = grid(14, 18, palm, caps=(True, True)); h.add(p, f, m)
            finger = [Vector((0, -.035, .24)), Vector((0, -.060, .33)), Vector((0, -.042, .41)), Vector((0, .002, .455))]
            p, f = tube([q * big for q in finger], [r * big for r in (.052, .043, .029, .004)], 12, .85); h.add(p, f, m)
            thumb = [Vector((0, .040, .20)), Vector((0, .082, .29)), Vector((0, .078, .385)), Vector((0, .030, .452))]
            p, f = tube([q * big for q in thumb], [r * big for r in (.044, .040, .027, .004)], 12, .8); n.add(p, f, m)
            for i in range(4):                         # teeth
                for up, one in ((1, h), (-1, n)):
                    z = .285 + .036 * i; y = (-.018 + .010 * i) if up > 0 else (.044 - .004 * i)
                    p, f = ball(6, 7); one.add([Vector((v[0] * .012, v[1] * .017, v[2] * .014)) * big + Vector((0, y, z)) * big for v in p], f, m)
            if big < .9:
                p, f = coin(); self.shape("gold", "claw" + tag).add([Vector(v) * .058 for v in p], f, m @ Matrix.Translation(Vector((0, .012, .40)) * big) @ Matrix.Rotation(math.radians(90), 4, "X") @ Matrix.Rotation(math.radians(24), 4, "Y"))

    def make_coins(self):
        """A cord around the bell with coins on it, and a few more that stuck to the crab."""
        k, r = self.k, self.rnd
        h = .62; w = self.profile(h) + .012; z = h * k["high"]
        sag = lambda a: z - .030 * (1 + math.sin(a * 5 + 1)) * .5
        cord, gold = self.shape("cord", "bell"), self.shape("gold", "bell")
        loop = [Vector((w * math.cos(a), w * math.sin(a), sag(a))) for a in np.linspace(0, 2 * math.pi, 33)]
        p, f = tube(loop, [.0125] * 33, 7); cord.add(p, f, self.bell)
        for i in range(k["coins"]):
            a = 2 * math.pi * (i + r.uniform(-.25, .25)) / k["coins"]
            size = r.uniform(.042, .060); low = sag(a) - size * 1.02 - .006
            around = self.profile(min(1, low / k["high"])) + .012
            m = Matrix.Translation((around * math.cos(a), around * math.sin(a), low)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(math.radians(90 - 14), 4, "Y") @ Matrix.Rotation(r.uniform(-.3, .3), 4, "X")
            p, f = coin(); gold.add([Vector((v[0], v[1], v[2])) * size for v in p], f, self.bell @ m)
        lying = self.shape("gold", "body")
        for x, y, zz, size in ((.10, -.235, .412, .048), (-.13, -.16, .425, .042), (.02, -.17, .437, .052)):
            p, f = coin(); lying.add([Vector(v) * size for v in p], f, Matrix.Translation((x, y, zz)) @ Euler((r.uniform(.05, .35), r.uniform(-.3, .3), 0)).to_matrix().to_4x4())


# ---------------------------------------------------------------- surfaces
class Nodes:
    def __init__(self, name):
        self.m = bpy.data.materials.new(name); self.m.use_nodes = True
        self.t = self.m.node_tree; self.t.nodes.clear()
        self.out = self.t.nodes.new("ShaderNodeOutputMaterial")
        self.place = self.t.nodes.new("ShaderNodeTexCoord").outputs["Object"]

    def node(self, kind, inputs=None, **fields):
        n = self.t.nodes.new(kind)
        for a, v in fields.items(): setattr(n, a, v)
        for a, v in (inputs or {}).items():
            s = n.inputs[a]
            if hasattr(v, "is_output"): self.t.links.new(v, s)
            else: s.default_value = v
        return n

    def noise(self, scale, detail=6, rough=.6, stretch=None):
        at = self.place
        if stretch: at = self.node("ShaderNodeMapping", {"Vector": at, "Scale": stretch}).outputs[0]
        return self.node("ShaderNodeTexNoise", {"Vector": at, "Scale": scale, "Detail": detail, "Roughness": rough}).outputs[0]

    def ramp(self, value, lo, hi, a=0.0, b=1.0):
        return self.node("ShaderNodeMapRange", {"Value": value, "From Min": lo, "From Max": hi, "To Min": a, "To Max": b}, clamp=True, interpolation_type="SMOOTHSTEP").outputs[0]

    def math(self, op, a, b=0.0): return self.node("ShaderNodeMath", {0: a, 1: b}, operation=op).outputs[0]

    def mix(self, f, a, b):
        n = self.t.nodes.new("ShaderNodeMix"); n.data_type = "RGBA"
        for i, v in ((0, f), (6, a), (7, b)):
            if hasattr(v, "is_output"): self.t.links.new(v, n.inputs[i])
            else: n.inputs[i].default_value = v if i == 0 else (*v, 1)
        return n.outputs[2]

    def blend(self, f, a, b): return self.node("ShaderNodeMapRange", {"Value": f, "To Min": a, "To Max": b}).outputs[0]
    def point(self): return self.node("ShaderNodeNewGeometry").outputs["Pointiness"]
    def up(self): return self.node("ShaderNodeSeparateXYZ", {0: self.node("ShaderNodeNewGeometry").outputs["Normal"]}).outputs[2]


def surfaces():
    """For each material: colour, roughness, metal, height."""
    all_ = {}
    def keep(name, n, colour, rough, metal, height, strength=.35, distance=.01): all_[name] = (n, colour, rough, metal, height, strength, distance)

    n = Nodes("bronze")
    big, fine, run = n.noise(5), n.noise(38, 8), n.noise(9, 7, .65, (1, 1, .16))
    edge = n.ramp(n.math("ADD", n.point(), n.math("MULTIPLY", n.math("SUBTRACT", fine, .5), .10)), .515, .575)
    deep = n.ramp(n.point(), .495, .455)
    green = n.math("MAXIMUM", n.ramp(run, .50, .64), n.math("MULTIPLY", deep, .85))
    green = n.math("MULTIPLY", green, n.math("SUBTRACT", 1.0, n.math("MULTIPLY", edge, .9)))
    moss = n.math("MULTIPLY", n.ramp(n.up(), .25, .75), n.ramp(n.noise(7, 9, .7), .49, .60))
    c = n.mix(big, (.085, .052, .026), (.170, .108, .050))
    c = n.mix(edge, c, (.46, .30, .13))
    c = n.mix(green, c, n.mix(fine, (.075, .150, .120), (.150, .240, .195)))
    c = n.mix(moss, c, n.mix(fine, (.030, .046, .014), (.085, .110, .035)))
    rough = n.blend(moss, n.blend(green, n.blend(edge, .48, .30), .80), .97)
    metal = n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.math("MULTIPLY", green, .85)), n.math("SUBTRACT", 1.0, moss))
    keep("bronze", n, c, rough, metal, n.math("ADD", n.math("MULTIPLY", fine, .5), n.math("ADD", n.math("MULTIPLY", moss, 1.6), n.math("MULTIPLY", green, .35))), .55, .008)

    for name, dark, light, tip in (("chitin", (.050, .052, .046), (.185, .150, .105), (.36, .29, .20)), ("claw", (.085, .036, .024), (.225, .115, .070), (.42, .30, .20))):
        n = Nodes(name)
        big, fine = n.noise(8, 7, .62), n.noise(70, 5)
        spots = n.ramp(n.node("ShaderNodeTexVoronoi", {"Vector": n.place, "Scale": 42.0}).outputs[0], .16, .34)
        c = n.mix(n.ramp(big, .40, .60), dark, light)
        c = n.mix(n.math("MULTIPLY", n.math("SUBTRACT", 1.0, spots), .55), c, dark)
        c = n.mix(n.ramp(n.point(), .52, .60), c, tip)
        c = n.mix(n.ramp(n.point(), .485, .43), c, (.035, .034, .026))
        c = n.mix(n.math("MULTIPLY", n.ramp(n.up(), .5, .9), n.ramp(n.noise(11, 8, .7), .54, .64)), c, (.050, .066, .026))
        keep(name, n, c, n.blend(big, .38, .62), 0.0, n.math("ADD", n.math("MULTIPLY", spots, -.5), n.math("MULTIPLY", fine, .5)), .45, .005)

    n = Nodes("gold"); fine = n.noise(60, 6)
    c = n.mix(n.ramp(n.point(), .50, .56), (.300, .175, .045), (.80, .56, .20)); c = n.mix(n.ramp(n.point(), .49, .44), c, (.050, .032, .012))
    keep("gold", n, c, n.blend(fine, .24, .46), 1.0, fine, .2, .002)
    n = Nodes("eye"); keep("eye", n, n.mix(0.0, (.010, .009, .010), (0, 0, 0)), .08, 0.0, n.noise(5), 0.0, .001)
    n = Nodes("barnacle"); fine = n.noise(50, 6); keep("barnacle", n, n.mix(n.ramp(n.point(), .45, .56), (.085, .080, .068), (.30, .28, .235)), .9, 0.0, fine, .5, .004)
    n = Nodes("cord"); wave = n.node("ShaderNodeTexWave", {"Vector": n.place, "Scale": 28.0, "Distortion": 1.0}, bands_direction="DIAGONAL").outputs[1]
    keep("cord", n, n.mix(wave, (.050, .034, .020), (.160, .115, .070)), .95, 0.0, wave, .7, .006)
    n = Nodes("wood"); fine = n.noise(22, 9, .7, (.10, 1, 1))
    keep("wood", n, n.mix(n.ramp(fine, .35, .68), (.030, .022, .015), (.150, .112, .076)), .92, 0.0, fine, .9, .012)
    n = Nodes("iron"); fine = n.noise(30, 8)
    keep("iron", n, n.mix(n.ramp(fine, .45, .62), (.050, .050, .052), (.135, .062, .030)), n.blend(fine, .5, .9), .7, fine, .5, .004)
    return all_


def bake(ob, looks, size):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"; scene.cycles.device = "CPU"
    scene.render.bake.margin = 8
    names = [m.name for m in ob.data.materials]
    done = {}
    def run(what, samples, colour):
        image = bpy.data.images.new(what, size, size, float_buffer=False, is_data=not colour)
        for name in names:
            t = looks[name][0].t
            n = t.nodes.new("ShaderNodeTexImage"); n.image = image; t.nodes.active = n
        scene.cycles.samples = samples
        bpy.ops.object.bake(type={"normal": "NORMAL", "ao": "AO"}.get(what, "EMIT"))
        a = np.empty(size * size * 4, np.float32); image.pixels.foreach_get(a)
        done[what] = a.reshape(size, size, 4)[:, :, :3].copy()
    for what, which in (("colour", 1), ("rough", 2), ("metal", 3)):
        for name in names:
            n, v = looks[name][0], looks[name][which]
            e = n.node("ShaderNodeEmission")
            if hasattr(v, "is_output"): n.t.links.new(v, e.inputs[0])
            else: e.inputs[0].default_value = (v, v, v, 1)
            n.t.links.new(e.outputs[0], n.out.inputs[0])
        run(what, 4, what == "colour")
    for name in names:
        n, _, _, _, height, strength, distance = looks[name]
        b = n.node("ShaderNodeBump", {"Height": height, "Strength": strength, "Distance": distance})
        d = n.node("ShaderNodeBsdfDiffuse", {"Normal": b.outputs[0]})
        n.t.links.new(d.outputs[0], n.out.inputs[0])
    run("normal", 4, False)
    run("ao", 48, False)
    return done


def image_of(name, rgb, colour):
    size = rgb.shape[0]
    im = bpy.data.images.new(name, size, size, is_data=not colour)
    im.pixels.foreach_set(np.concatenate([np.clip(rgb, 0, 1), np.ones((size, size, 1), np.float32)], 2).astype(np.float32).ravel()); im.update(); im.pack()
    return im


# ---------------------------------------------------------------- moves
def smooth(x): x = min(1, max(0, x)); return x * x * (3 - 2 * x)
def over(t, *keys):
    """A value over time: (time, value), eased in between."""
    if t <= keys[0][0]: return keys[0][1]
    for (a, x), (b, y) in zip(keys, keys[1:]):
        if t < b: return x + (y - x) * smooth((t - a) / (b - a))
    return keys[-1][1]


class Pose:
    def __init__(self, crab):
        self.c = crab
        self.at, self.turn, self.bell_turn, self.bell_at = Vector(), Euler((0, 0, 0)), Euler((0, 0, 0)), Vector()
        self.feet = {name: foot.copy() for name, _, _, foot in crab.legs}
        self.curl = 0.0                                # 1: the legs are pulled in
        self.arm = {".R": [0, 0, 0, 0], ".L": [0, 0, 0, 0]}   # up, out, bend; how far open
        self.eyes = [0.0, 0.0]                         # forward, sideways
        self.inside = 0.0                              # how far the crab hides in the bell

    def matrices(self):
        c, rest = self.c, {}
        for name, (head, tail, _) in c.bones.items(): rest[name] = frame_of(head, tail)
        moved = {"root": rest["root"]}
        body = Matrix.Translation(self.at) @ about(c.bones["body"][0], self.turn.to_matrix().to_4x4())
        bell_move = body @ Matrix.Translation(self.bell_at) @ about(c.bones["bell"][0], self.bell_turn.to_matrix().to_4x4())
        moved["bell"] = bell_move @ rest["bell"]
        crab = body @ Matrix.Translation(Vector((0, .20, .02)) * self.inside)
        moved["body"] = crab @ rest["body"]
        for i, e in enumerate(("eye.R", "eye.L")):
            moved[e] = crab @ about(c.bones[e][0], Euler((self.eyes[0] - 1.2 * self.inside, self.eyes[1] * (1 if i else .8), 0)).to_matrix().to_4x4()) @ rest[e]
        for name, hip, knee, foot in c.legs:
            h = crab @ hip
            target = self.feet[name].lerp(crab @ (hip + Vector((foot.x - hip.x, foot.y - hip.y, 0)) * .34 + Vector((0, 0, -.13))), self.curl)
            k = bend(h, target, (knee - hip).length, (foot - knee).length, crab.to_3x3() @ (Vector((foot.x - hip.x, foot.y - hip.y, 0)).normalized() * .35 + Vector((0, 0, 1))))
            moved[name] = along(rest[name], hip, knee, h, k[0]); moved["shin" + name[3:]] = along(rest["shin" + name[3:]], knee, foot, k[0], k[1])
        for tag, side in ((".R", -1), (".L", 1)):
            up, out, fold, gape = self.arm[tag]
            shoulder, elbow, _ = c.arms[tag]
            hide = self.inside
            a = crab @ about(shoulder, Euler((-up + .5 * hide, 0, side * (out - .9 * hide))).to_matrix().to_4x4())
            b = a @ about(elbow, Euler((-up * .3 - .2 * hide, 0, side * (fold - .5 * hide))).to_matrix().to_4x4())
            moved["arm" + tag] = a @ rest["arm" + tag]; moved["claw" + tag] = b @ rest["claw" + tag]
            head, tail, _ = c.bones["nip" + tag]
            axis = (tail - head).cross(Vector((0, 0, 1))).normalized()
            moved["nip" + tag] = b @ about(head, Matrix.Rotation(gape, 4, axis)) @ rest["nip" + tag]
        return rest, moved


def frame_of(head, tail):
    y = (tail - head).normalized(); x = y.cross(Vector((0, 0, 1)))
    x = x.normalized() if x.length > 1e-3 else Vector((1, 0, 0))
    m = Matrix((x, y, x.cross(y))).transposed().to_4x4(); m.translation = head
    return m
def about(p, m): return Matrix.Translation(p) @ m @ Matrix.Translation(-Vector(p))
def along(rest, a, b, to_a, to_b):
    q = (b - a).rotation_difference(to_b - to_a)
    return Matrix.Translation(to_a) @ q.to_matrix().to_4x4() @ Matrix.Translation(-Vector(a)) @ rest
def bend(hip, foot, upper, lower, up):
    d = foot - hip; far = min(d.length, (upper + lower) * .999); far = max(far, abs(upper - lower) * 1.02)
    d = d.normalized() if d.length > 1e-5 else Vector((0, 0, -1))
    foot = hip + d * far
    x = (upper ** 2 - lower ** 2 + far ** 2) / (2 * far); h = math.sqrt(max(0, upper ** 2 - x ** 2))
    side = up - d * up.dot(d)
    return hip + d * x + side.normalized() * h, foot


def moves(crab, great):
    """name: (seconds, pose at a time)"""
    slow = 1.35 if great else 1.0
    def breathe(p, t, long, much=1.0):
        w = 2 * math.pi * t / long
        p.at.z += .012 * much * math.sin(w); p.turn.x += .025 * much * math.sin(w + .6)
        p.bell_turn.z += .03 * much * math.sin(w + 1); p.bell_turn.x += .02 * much * math.sin(w + 1.8)
    def idle(t):
        p, long = Pose(crab), 3.2 * slow
        breathe(p, t, long)
        w = 2 * math.pi * t / long
        p.at.z -= .045
        p.arm[".R"] = [.10 + .08 * math.sin(w), .05, .05 * math.sin(w), .10 + .10 * max(0, math.sin(2 * w))]
        turned = over(t, (.30 * long, 0), (.40 * long, 1), (.62 * long, 1), (.74 * long, 0))          # it looks at its coin
        p.arm[".L"] = [.12 + .34 * turned, -.38 * turned, -.30 * turned, .06 * math.sin(4 * w) * turned]
        p.eyes = [.10 * math.sin(w * 2) - .25 * turned, .16 * math.sin(w)]
        return p
    def walk(t):
        p, long = Pose(crab), .56 * slow
        w = 2 * math.pi * t / long
        stride = .30
        for name, hip, knee, foot in crab.legs:
            i, side = int(name[3]), 1 if name.endswith("L") else -1
            x = (t / long + (0 if (i + (side < 0)) % 2 else .5)) % 1
            if x < .55: s, up = .5 - x / .55, 0       # on the ground, pushing back
            else: s, up = -.5 + smooth((x - .55) / .45), math.sin(math.pi * (x - .55) / .45)
            p.feet[name] = foot + Vector((0, -s * stride, .13 * up))
        p.at = Vector((.012 * math.sin(w), 0, .016 * math.cos(2 * w) - .005)); p.turn = Euler((.05, .045 * math.sin(w), .05 * math.sin(w)))
        p.bell_turn = Euler((.05 * math.sin(2 * w + .8), .08 * math.sin(w - .7), 0))
        p.arm = {".R": [.26 + .06 * math.sin(w), .10, .10, .14], ".L": [.20 - .06 * math.sin(w), .05, 0, 0]}
        p.eyes = [.08 * math.sin(2 * w), .05 * math.sin(w)]
        return p
    hit_at = .42 if not great else .75
    def attack(t):
        p = Pose(crab)
        back = over(t, (0, 0), (hit_at * .72, 1), (hit_at, -.95), (hit_at + .16, -.8), (hit_at + .55 * slow, 0))
        p.at = Vector((0, .13 * max(0, back) + .24 * min(0, back), -.05 * max(0, back) + .02 * min(0, back)))
        if not great:                                  # a pinch with the large claw
            p.turn = Euler((-.12 * back, 0, -.34 * back)); p.bell_turn = Euler((.12 * back, .10 * back, .06 * back))
            p.arm[".R"] = [.55 * max(0, back) + .20, .55 * max(0, back) + .38 * min(0, back), .35 * max(0, back) + .62 * min(0, back), over(t, (0, .1), (hit_at * .7, .85), (hit_at - .02, .75), (hit_at + .05, -.12), (hit_at + .5, .1))]
            p.arm[".L"] = [.10 + .1 * back, .15 * back, 0, 0]
        else:                                          # rears up and brings the bell down on the ground
            rear = max(0, back)
            p.at = Vector((0, .10 * rear - .10 * max(0, -back), .26 * rear - .17 * max(0, -back)))
            p.turn = Euler((-.55 * rear + .24 * max(0, -back), 0, 0)); p.bell_turn = Euler((-.10 * rear + .30 * max(0, -back), 0, 0))
            for tag in (".R", ".L"): p.arm[tag] = [1.0 * rear - .30 * max(0, -back), .45 * rear, -.2 * rear, .7 * rear]
            for name, hip, knee, foot in crab.legs:
                if name[3] == "0": p.feet[name] = foot + Vector((0, -.05 * rear, .34 * rear))
        p.eyes = [.35 * min(0, back), 0]
        return p
    def hit(t):
        p = Pose(crab)
        a = over(t, (0, 0), (.06, 1), (.17, .8), (.42, 0)); w = math.exp(-t * 7) * math.sin(t * 34)
        p.inside = .55 * a; p.at = Vector((0, .07 * a, -.07 * a)); p.turn = Euler((-.13 * a, .10 * w, 0))
        p.bell_turn = Euler((.20 * w, .24 * w, .10 * w)); p.arm = {".R": [0, .1 * a, 0, 0], ".L": [0, .1 * a, 0, 0]}
        return p
    def death(t):
        p = Pose(crab)
        go = over(t, (0, 0), (.35, 1)); fall = over(t, (.10, 0), (.55, 1)); rock = math.exp(-max(0, t - .55) * 4) * math.sin(max(0, t - .55) * 13)
        p.curl = over(t, (.05, 0), (.50, 1)); p.inside = .9 * go
        p.at = Vector((-.02 * fall, .05 * fall, .10 * math.sin(math.pi * go) - .135 * fall)); p.turn = Euler((-.10 * fall, 0, 0))
        p.bell_turn = Euler((.10 * fall, (1.05 + .16 * rock) * fall, .5 * fall + .10 * rock)); p.bell_at = Vector((.05 * fall, 0, .10 * fall))
        p.arm = {".R": [-.35 * fall, -.5 * fall, .4 * fall, .5 * fall], ".L": [-.35 * fall, .3 * fall, .5 * fall, .4 * fall]}
        return p
    def spawn(t):
        p = Pose(crab)                                 # an old bell lies there, then it gets up
        out = over(t, (.35, 0), (.80, 1)); rise = over(t, (.55, 0), (1.0, 1)); w = math.exp(-t * 3) * math.sin(t * 30) + .5 * math.exp(-abs(t - .6) * 9) * math.sin(t * 38)
        p.inside = 1 - out; p.curl = 1 - out; p.at.z = -.205 * (1 - rise) - .02 * rise; p.bell_turn = Euler((-math.radians(crab.k["tilt"]) * -.8 * (1 - rise), .10 * w, .06 * w))
        p.arm = {".R": [.5 * math.sin(math.pi * rise), .3 * math.sin(math.pi * rise), 0, .6 * math.sin(math.pi * rise)], ".L": [.2 * math.sin(math.pi * rise), 0, 0, 0]}
        return p
    return {"idle": (3.2 * slow, idle), "move": (.56 * slow, walk), "attack": (hit_at + .55 * slow, attack), "hit": (.42, hit), "death": (1.4, death), "spawn": (1.1, spawn)}


# ---------------------------------------------------------------- putting it together
def build(kind, out, draft):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    k = KINDS[kind]; crab = Crab(kind); looks = surfaces(); s = k["scale"]
    mats = sorted({x.material for x in crab.shapes})
    points, faces, which, owner = [], [], [], []
    for x in crab.shapes:
        at = len(points)
        points += x.points; faces += [tuple(at + i for i in f) for f in x.faces]; which += [mats.index(x.material)] * len(x.faces); owner += [x.bone] * len(x.points)
    me = bpy.data.meshes.new(kind); me.from_pydata(points, [], faces); me.validate()
    for m in mats: me.materials.append(looks[m][0].m)
    me.polygons.foreach_set("material_index", which); me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
    ob = bpy.data.objects.new(kind, me); bpy.context.collection.objects.link(ob)
    for name in crab.bones:
        g = ob.vertex_groups.new(name=name); g.add([i for i, b in enumerate(owner) if b == name], 1.0, "REPLACE")
    bpy.context.view_layer.objects.active = ob; ob.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=.0025, area_weight=.3); bpy.ops.object.mode_set(mode="OBJECT")
    me.set_sharp_from_angle(angle=math.radians(48))
    size = 512 if draft else k["size"]
    maps = bake(ob, looks, size)
    ao = maps["ao"] ** 1.1
    skin = bpy.data.materials.new(kind); skin.use_nodes = True
    t = skin.node_tree; b = t.nodes["Principled BSDF"]
    def picture(name, rgb, colour): n = t.nodes.new("ShaderNodeTexImage"); n.image = image_of(name, rgb, colour); return n
    t.links.new(picture("base", maps["colour"] * (.45 + .55 * ao), True).outputs[0], b.inputs["Base Color"])
    orm = picture("orm", np.stack([ao[:, :, 0], maps["rough"][:, :, 0], maps["metal"][:, :, 0]], 2), False)
    split = t.nodes.new("ShaderNodeSeparateColor"); t.links.new(orm.outputs[0], split.inputs[0])
    t.links.new(split.outputs[1], b.inputs["Roughness"]); t.links.new(split.outputs[2], b.inputs["Metallic"])
    group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree"); group.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    g = t.nodes.new("ShaderNodeGroup"); g.node_tree = group; t.links.new(split.outputs[0], g.inputs[0])
    nm = t.nodes.new("ShaderNodeNormalMap"); t.links.new(picture("normal", maps["normal"], False).outputs[0], nm.inputs[1]); t.links.new(nm.outputs[0], b.inputs["Normal"])
    me.materials.clear(); me.materials.append(skin); me.polygons.foreach_set("material_index", [0] * len(me.polygons))

    arm = bpy.data.armatures.new(kind + "_bones"); rig = bpy.data.objects.new(kind + "_rig", arm); bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig; bpy.ops.object.mode_set(mode="EDIT")
    for name, (head, tail, parent) in crab.bones.items():
        e = arm.edit_bones.new(name); e.head, e.tail = head, tail; e.matrix = frame_of(head, tail)
        if parent: e.parent = arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    ob.parent = rig; mod = ob.modifiers.new("bones", "ARMATURE"); mod.object = rig
    rig.scale = (s, s, s)
    bpy.context.scene.render.fps = FPS
    rig.animation_data_create()
    for pb in rig.pose.bones: pb.rotation_mode = "QUATERNION"
    for name, (long, at) in moves(crab, k["yoke"]).items():
        action = bpy.data.actions.new(name); rig.animation_data.action = action
        n = max(2, int(round(long * FPS)) + 1); before = {}
        for i in range(n):
            rest, moved = at(long * i / (n - 1)).matrices()
            for bone, (_, _, parent) in crab.bones.items():
                pb = rig.pose.bones[bone]
                local = (rest[parent].inverted() @ rest[bone]).inverted() @ (moved[parent].inverted() @ moved[bone]) if parent else rest[bone].inverted() @ moved[bone]
                q = local.to_quaternion()
                if bone in before and before[bone].dot(q) < 0: q.negate()
                before[bone] = q
                pb.location, pb.rotation_quaternion = local.to_translation(), q
                pb.keyframe_insert("location", frame=i); pb.keyframe_insert("rotation_quaternion", frame=i)
        track = rig.animation_data.nla_tracks.new(); track.name = name
        strip = track.strips.new(name, 0, action); strip.name = name
        if hasattr(strip, "action_slot") and action.slots: strip.action_slot = action.slots[0]
        rig.animation_data.action = None
    for pb in rig.pose.bones: pb.location, pb.rotation_quaternion = (0, 0, 0), (1, 0, 0, 0)
    path = f"{out}/{kind}.glb"
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_animation_mode="NLA_TRACKS", export_image_format="JPEG", export_jpeg_quality=88, export_yup=True, export_tangents=False, export_optimize_animation_size=True, export_def_bones=False)
    me.calc_loop_triangles()
    print(f"{path}: {len(me.loop_triangles)} triangles, {len(crab.bones)} bones")
    if "--blend" in sys.argv: bpy.ops.wm.save_as_mainfile(filepath=f"/root/art/{kind}.blend")


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args: sys.exit(__doc__)
    for name in args[1:] or KINDS: build(name, args[0], "--draft" in sys.argv)
