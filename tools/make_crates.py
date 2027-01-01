#!/usr/bin/env python3
"""Builds the crates with a little gold in them that lie about in the arenas, and the bell of The Last Bell.

    python tools/make_crates.py assets/models/wild [coin_crate coin_box omen_bell] [--draft]

Needs Blender as a Python module (pip install bpy). The shapes are made here, the surfaces come from make_tollcrabs.py, because the coins are the same.
Every board, band and coin is a piece of its own: that is what the game lets fly apart. Blender's axes: Z up.
"""
import math, os, random, sys
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector, noise
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_tollcrabs import Nodes, Shape, ball, bake, coin, grid, image_of, surfaces, tube

KINDS = {"coin_crate": dict(seed=5, size=1024), "coin_box": dict(seed=9, size=1024), "omen_bell": dict(seed=3, size=512)}


class Box:
    def __init__(self, kind):
        self.rnd, self.parts = random.Random(KINDS[kind]["seed"]), []
        getattr(self, kind)()

    def part(self, material): s = Shape(material, None); self.parts.append(s); return s

    def board(self, size, at, turn=(0, 0, 0), material="planks", chip=.012, round_=.007):
        """A plank, long along x, with worn edges and ends that were sawn unevenly."""
        r = self.rnd
        l, w, h = (v / 2 for v in size)
        seed, rows, bow = r.uniform(0, 99), 6, r.uniform(-.004, .004)
        ring = []
        for cx, cy, a0 in ((w - round_, h - round_, 0), (-w + round_, h - round_, 90), (-w + round_, -h + round_, 180), (w - round_, -h + round_, 270)):
            for k in range(3): a = math.radians(a0 + 45 * k); ring.append((cx + round_ * math.cos(a), cy + round_ * math.sin(a)))
        def place(v, c):
            i = min(int(round(c * len(ring))), len(ring) - 1)
            y, z = ring[i]
            x = -l + 2 * l * v
            n = noise.noise(Vector((x * 7 + seed, y * 9, z * 9)))
            y += math.copysign(1, y) * -abs(n) * chip * (1 if abs(y) > w * .6 else 0)
            z += bow * math.sin(math.pi * v) + n * .002
            if v < .01 or v > .99: x += noise.noise(Vector((y * 30, z * 30, seed))) * .010
            return Vector((x, y, z))
        p, f = grid(rows, len(ring), place, caps=(True, True))
        return self.part(material).add(p, f, Matrix.Translation(at) @ Euler([math.radians(t) for t in turn]).to_matrix().to_4x4())

    def nail(self, at, way, size=.011):
        p, f = ball(4, 7)
        m = Vector(way).to_track_quat("Z", "Y").to_matrix().to_4x4(); m.translation = at
        self.part("iron").add([Vector((v[0], v[1], v[2] * .55)) * size for v in p], f, m)

    def coin_at(self, at, size, turn):
        p, f = coin(13); self.part("gold").add([Vector((v[0], v[1], v[2] * .6)) * size for v in p], f, Matrix.Translation(at) @ Euler([math.radians(t) for t in turn]).to_matrix().to_4x4())

    def sides(self, x, y, high, rows, thick=.030, foot=.03):
        """Boards around it. x, y: half of the outside."""
        tall = (high - foot) / rows
        for i in range(rows):
            z = foot + tall * (i + .5)
            for s in (-1, 1):
                self.board((2 * x - .03, tall - self.rnd.uniform(.006, .014), thick), (self.rnd.uniform(-.005, .005), s * (y - thick / 2), z), (90, 0, self.rnd.uniform(-.8, .8)))
                self.board((2 * y - 2 * thick - .01, tall - self.rnd.uniform(.006, .014), thick), (s * (x - thick / 2), 0, z), (90, 0, 90 + self.rnd.uniform(-.8, .8)))

    def coin_crate(self):
        """A square crate, braced across, with a coin nailed to each side and a lid that has a board missing."""
        x = y = .375; high = .66
        self.sides(x, y, high, 4)
        self.board((2 * x - .07, 2 * y - .07, .03), (0, 0, .045))
        post = .062
        for sx in (-1, 1):
            for sy in (-1, 1):
                self.board((high + .012, post, post), (sx * (x - .012), sy * (y - .012), (high + .012) / 2), (0, 90, 0), chip=.006, round_=.010)
        for s in (-1, 1):                              # frame and brace on every side
            for z in (.065, high - .045):
                self.board((2 * x - .10, .070, .024), (0, s * (y + .010), z), (90, 0, 0), chip=.006)
                self.board((2 * y - .10, .070, .024), (s * (x + .010), 0, z), (90, 0, 90), chip=.006)
            long = math.hypot(2 * x - .14, high - .24); a = math.degrees(math.atan2(high - .24, 2 * x - .14))
            self.board((long, .062, .020), (0, s * (y + .008), high / 2 + .01), (90, -a * s, 0), chip=.006)
            self.board((long, .062, .020), (s * (x + .008), 0, high / 2 + .01), (90, a * s, 90), chip=.006)
            self.coin_at((0, s * (y + .026), high / 2 + .01), .066, (90, 0, self.rnd.uniform(0, 90)))
            self.coin_at((s * (x + .026), 0, high / 2 + .01), .066, (90, 0, 90))
        wide = (2 * y + .02) / 5
        for i in range(5):                             # the lid: one board is gone, and another one is askew
            if i == 3: continue
            self.board((2 * x + .03, wide - .010, .026), (self.rnd.uniform(-.008, .008), -y - .01 + wide * (i + .5), high + .020), (0, 0, 7.5 if i == 2 else self.rnd.uniform(-1, 1)))
        for sx in (-1, 1):
            self.board((2 * y + .02, .060, .020), (sx * (x - .07), 0, high + .043), (0, 0, 90), chip=.005)
            for i in (0, 1, 2, 4): self.nail((sx * (x - .07), -y - .01 + wide * (i + .5), high + .055), (0, 0, 1))
        self.corners(x, y, high + .034)
        # Straw would hide them: coins right below the gap.
        self.heap(0, -y - .01 + wide * 3.5, high - .050, .27, .075, 13)

    def coin_box(self):
        """Longer and lower, with iron bands and a lid that doesn't close any more."""
        x, y, high = .44, .29, .40
        self.sides(x, y, high, 3, foot=.045)
        self.board((2 * x - .07, 2 * y - .07, .03), (0, 0, .060))
        for sx in (-1, 1): self.board((2 * y + .02, .075, .045), (sx * (x - .12), 0, .0225), (0, 0, 90), chip=.006)
        for sx in (-1, 1):                             # bands, each in three parts
            at = sx * (x - .13)
            for s in (-1, 1): self.board((high - .03, .050, .010), (at, s * (y + .006), high / 2 + .02), (90, 90, 0), "iron", .003, .003)
            for s in (-1, 1):
                for z in (.10, .22, .34): self.nail((at, s * (y + .012), z), (0, s, 0), .010)
        lid = Matrix.Translation((0, y, high + .006)) @ Matrix.Rotation(math.radians(-11), 4, "X") @ Matrix.Translation((0, -y, 0))
        before = len(self.parts)
        wide = (2 * y + .03) / 4
        for i in range(4): self.board((2 * x + .03, wide - .006, .028), (self.rnd.uniform(-.005, .005), -y - .015 + wide * (i + .5), .014), (0, 0, self.rnd.uniform(-.5, .5)))
        for sx in (-1, 1):
            self.board((2 * y + .03, .050, .010), (sx * (x - .13), 0, .034), (0, 0, 90), "iron", .003, .003)
            for i in range(4): self.nail((sx * (x - .13), -y - .015 + wide * (i + .5), .040), (0, 0, 1), .010)
        p, f = tube([Vector((-.045, -y - .018, .012)), Vector((-.040, -y - .050, -.020)), Vector((0, -y - .062, -.040)), Vector((.040, -y - .050, -.020)), Vector((.045, -y - .018, .012))], [.008] * 5, 8)
        self.part("iron").add(p, f)
        for s in self.parts[before:]: s.points = [lid @ q for q in s.points]
        self.coin_at((0, -y - .014, high * .52), .062, (90, 0, 20))
        self.heap(0, -y + .145, high - .035, .36, .060, 15)

    def corners(self, x, y, high):
        """Iron over the upper and lower corners."""
        for sx in (-1, 1):
            for sy in (-1, 1):
                for z, up in ((.055, 1), (high - .065, -1)):
                    self.board((.110, .085, .007), (sx * (x - .030), sy * (y + .024), z), (90, 0, 0), "iron", .002, .002)
                    self.board((.110, .085, .007), (sx * (x + .024), sy * (y - .030), z), (90, 0, 90), "iron", .002, .002)
                    self.nail((sx * (x - .055), sy * (y + .029), z), (0, sy, 0), .009)
                    self.nail((sx * (x + .029), sy * (y - .055), z), (sx, 0, 0), .009)

    def omen_bell(self):
        """Hangs over somebody's head: the origin is where it hangs from, so that it can swing. Half a metre high."""
        outside = [(0, .0), (.055, .0), (.105, -.012), (.135, -.045), (.148, -.10), (.158, -.18), (.172, -.26), (.196, -.33), (.232, -.385), (.262, -.415), (.266, -.435)]
        inside = [(.246, -.437), (.215, -.385), (.178, -.32), (.155, -.24), (.140, -.14), (.115, -.06), (0, -.04)]
        line = outside + inside
        p, f = grid(len(line), 36, lambda v, c: Vector((line[int(round(v * (len(line) - 1)))][0] * math.cos(2 * math.pi * c), line[int(round(v * (len(line) - 1)))][0] * math.sin(2 * math.pi * c), line[int(round(v * (len(line) - 1)))][1] - .06)))
        self.part("gold").add(p, f, Matrix.Identity(4))
        def hoop(radius, z, thick, material="gold", turn=Matrix.Identity(4)):
            p, f = grid(25, 7, lambda v, c: turn @ Vector(((radius + thick * math.cos(2 * math.pi * c)) * math.cos(2 * math.pi * v), (radius + thick * math.cos(2 * math.pi * c)) * math.sin(2 * math.pi * v), z + thick * math.sin(2 * math.pi * c))))
            self.part(material).add(p, f, Matrix.Identity(4))
        for r, z in ((.158, -.215), (.166, -.240), (.226, -.425), (.150, -.130)): hoop(r, z, .008)
        hoop(.045, 0, .016, "iron", Matrix.Translation((0, 0, -.025)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
        p, f = ball(8, 12); self.part("iron").add([Vector(v) * .058 for v in p], f, Matrix.Translation((0, 0, -.50)))
        p, f = tube([(0, 0, -.12), (0, 0, -.30), (0, 0, -.48)], [.014, .014, .018], 8); self.part("iron").add(p, f, Matrix.Identity(4))

    def heap(self, x, y, z, long, wide, count):
        r = self.rnd
        for i in range(count):
            self.coin_at((x + r.uniform(-long, long), y + r.uniform(-wide, wide), z + r.uniform(-.012, .018)), r.uniform(.040, .052), (r.uniform(-28, 28), r.uniform(-28, 28), r.uniform(0, 180)))


def looks():
    all_ = surfaces()
    n = Nodes("planks")                                 # each board has its own shade and its own grain along its length, whichever way it lies
    each = n.node("ShaderNodeAttribute", attribute_name="grain").outputs[1]
    shade = n.node("ShaderNodeAttribute", attribute_name="shade").outputs[2]
    stretch = n.node("ShaderNodeMapping", {"Vector": each, "Scale": (1.2, 16, 16)}).outputs[0]
    lines = n.node("ShaderNodeTexNoise", {"Vector": stretch, "Scale": 3.2, "Detail": 9, "Roughness": .68, "Distortion": .5}).outputs[0]
    fine = n.node("ShaderNodeTexNoise", {"Vector": n.node("ShaderNodeMapping", {"Vector": each, "Scale": (3, 60, 60)}).outputs[0], "Scale": 4.0, "Detail": 5}).outputs[0]
    big = n.noise(3.5, 5)
    c = n.mix(n.ramp(lines, .34, .68), (.040, .026, .015), (.200, .130, .072))
    c = n.mix(n.ramp(shade, 0, 1, 0, .55), c, n.mix(n.ramp(lines, .30, .70), (.062, .050, .037), (.220, .172, .120)))
    c = n.mix(n.ramp(n.point(), .515, .58, 0, .65), c, (.330, .240, .150))             # worn edges
    c = n.mix(n.math("MULTIPLY", n.ramp(big, .50, .68), .50), c, (.040, .030, .020))   # damp
    c = n.mix(n.math("MULTIPLY", n.ramp(n.up(), .5, .9), n.ramp(n.noise(9, 8, .7), .58, .68)), c, (.060, .078, .030))
    all_["planks"] = (n, c, n.blend(lines, .95, .72), 0.0, n.math("ADD", lines, n.math("MULTIPLY", fine, .35)), .6, .006)
    return all_


def build(kind, out, draft):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    box, every = Box(kind), looks()
    mats = sorted({p.material for p in box.parts})
    points, faces, which, grain, shade = [], [], [], [], []
    for p in box.parts:
        at = len(points)
        q = np.array([tuple(v) for v in p.points]); mid = q.mean(0)
        _, _, axes = np.linalg.svd(q - mid, full_matrices=False)      # the longest way first
        points += p.points; faces += [tuple(at + i for i in f) for f in p.faces]; which += [mats.index(p.material)] * len(p.faces)
        grain += ((q - mid) @ axes.T + np.array([box.rnd.uniform(0, 50) for _ in range(3)])).tolist(); shade += [box.rnd.random()] * len(q)
    me = bpy.data.meshes.new(kind); me.from_pydata(points, [], faces); me.validate()
    for m in mats: me.materials.append(every[m][0].m)
    me.polygons.foreach_set("material_index", which); me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
    me.attributes.new("grain", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.array(grain, np.float32).ravel())
    me.attributes.new("shade", "FLOAT", "POINT").data.foreach_set("value", np.array(shade, np.float32))
    ob = bpy.data.objects.new(kind, me); bpy.context.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob; ob.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=.002, area_weight=.3); bpy.ops.object.mode_set(mode="OBJECT")
    me.set_sharp_from_angle(angle=math.radians(50))
    maps = bake(ob, every, 512 if draft else KINDS[kind]["size"])
    ao = maps["ao"] ** 1.1
    skin = bpy.data.materials.new(kind); skin.use_nodes = True
    t = skin.node_tree; b = t.nodes["Principled BSDF"]
    def picture(name, rgb, colour): n = t.nodes.new("ShaderNodeTexImage"); n.image = image_of(name, rgb, colour); return n
    t.links.new(picture("base", maps["colour"] * (.5 + .5 * ao), True).outputs[0], b.inputs["Base Color"])
    split = t.nodes.new("ShaderNodeSeparateColor"); t.links.new(picture("orm", np.stack([ao[:, :, 0], maps["rough"][:, :, 0], maps["metal"][:, :, 0]], 2), False).outputs[0], split.inputs[0])
    t.links.new(split.outputs[1], b.inputs["Roughness"]); t.links.new(split.outputs[2], b.inputs["Metallic"])
    group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree"); group.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    g = t.nodes.new("ShaderNodeGroup"); g.node_tree = group; t.links.new(split.outputs[0], g.inputs[0])
    nm = t.nodes.new("ShaderNodeNormalMap"); t.links.new(picture("normal", maps["normal"], False).outputs[0], nm.inputs[1]); t.links.new(nm.outputs[0], b.inputs["Normal"])
    me.materials.clear(); me.materials.append(skin); me.polygons.foreach_set("material_index", [0] * len(me.polygons))
    for name in ("grain", "shade"): me.attributes.remove(me.attributes[name])
    path = f"{out}/{kind}.glb"
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_image_format="JPEG", export_jpeg_quality=88, export_yup=True, export_tangents=False, export_animations=False)
    me.calc_loop_triangles()
    print(f"{path}: {len(me.loop_triangles)} triangles, {len(box.parts)} pieces")


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args: sys.exit(__doc__)
    for name in args[1:] or KINDS: build(name, args[0], "--draft" in sys.argv)
