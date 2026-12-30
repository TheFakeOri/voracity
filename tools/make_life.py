#!/usr/bin/env python3
"""Makes what lives in the arena, see src/app/life.h: the crow (assets/models/env/crow.glb) and the pictures of a falling leaf (assets/ui/fx/leaf_*.png).
Usage: python tools/make_life.py
Everything comes out of this script. Needs numpy and Pillow. Metres, x to its left, y up, z ahead, feet on the ground."""
import json, math, pathlib, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ASSETS = pathlib.Path(__file__).resolve().parent.parent / "assets"
BLACK, HORN, EYE = 0, 1, 2


class Shape:
    def __init__(self): self.p, self.f, self.m = [], [], []
    def add(self, points, faces, material):
        at = len(self.p)
        self.p += [tuple(map(float, q)) for q in points]
        self.f += [tuple(at + i for i in f) for f in faces]
        self.m += [material] * len(faces)
    def loft(self, rings, material, around=10):
        """rings: (z, y, half width, half height), first and last may be a point"""
        pts, faces = [], []
        for z, y, w, h in rings:
            for k in range(around):
                a = 2 * math.pi * k / around
                pts.append((math.sin(a) * w, y + math.cos(a) * h, z))
        for r in range(len(rings) - 1):
            for k in range(around):
                a, b = r * around + k, r * around + (k + 1) % around
                faces += [(a, b, b + around), (a, b + around, a + around)]
        self.add(pts, faces, material)
    def plate(self, top, thick, material):
        """a thin sheet from an outline (list of x, y, z), a fan around its middle"""
        n, mid = len(top), np.mean(np.array(top), axis=0)
        pts = [tuple(mid + (0, thick, 0))] + list(top) + [tuple(mid - (0, thick * .4, 0))]
        faces = []
        for k in range(n):
            a, b = 1 + k, 1 + (k + 1) % n
            faces += [(0, a, b), (n + 1, b, a)]
        self.add(pts, faces, material)


def feathered(front, tips, notch, y=0.0):
    """outline of a wing: its front edge from the inside out, then the tips of its feathers from the outside in, with notches between"""
    out = [(x, y, z) for x, z in front]
    for i, (x, z) in enumerate(tips):
        if i:
            px, pz = tips[i - 1]
            out.append(((x + px) / 2, y, (z + pz) / 2 + notch))
        out.append((x, y - .004, z))
    return out


def parts():
    body, head, tail, legs = Shape(), Shape(), Shape(), Shape()
    body.loft([(-.17, .150, .004, .004), (-.13, .152, .034, .026), (-.05, .158, .056, .050), (.03, .166, .062, .060), (.10, .184, .050, .054), (.15, .205, .034, .038), (.165, .212, .010, .012)], BLACK, 12)
    # the head hangs on a joint at (0, .20, .12)
    head.loft([(-.02, .000, .030, .032), (.02, .022, .036, .038), (.055, .040, .036, .037), (.085, .042, .026, .026), (.100, .040, .014, .015)], BLACK, 10)
    head.loft([(.090, .040, .014, .015), (.125, .036, .0095, .012), (.160, .026, .003, .004), (.166, .021, .0005, .0005)], HORN, 8)
    for s in (1, -1): head.loft([(.060, .050, .0, .0), (.064, .050, .0055, .0055), (.070, .050, .0, .0)], EYE, 6); head.p[-18:] = [(x + s * .0335, y, z) for x, y, z in head.p[-18:]]
    tail.plate([(.022, 0, .03), (.034, -.004, -.10), (.040, -.006, -.165), (.020, -.004, -.180), (0, -.004, -.186), (-.020, -.004, -.180), (-.040, -.006, -.165), (-.034, -.004, -.10), (-.022, 0, .03)], .012, BLACK)
    for s in (1, -1):
        x = s * .026
        legs.loft([(-.012, .055, .006, .055), (.0, .055, .006, .055)], HORN, 6)
        legs.p[-12:] = [(px + x, py + .002, pz) for px, py, pz in legs.p[-12:]]
        legs.plate([(x - .012, .004, .045), (x, .004, .02), (x + .012, .004, .045), (x + .006, .003, -.03), (x - .006, .003, -.03)], .006, HORN)
    folded = {}
    for name, s in (("l", 1), ("r", -1)):
        w = Shape()                              # lies along the side
        pts = [(.040, .205, .105), (.066, .190, .03), (.060, .165, -.09), (.030, .158, -.20), (.012, .160, -.225), (.020, .176, -.14), (.030, .205, -.02)]
        w.plate([(s * x, y, z) for x, y, z in (pts if s > 0 else pts[::-1])], .006, BLACK)
        w.p = [(x + s * .006 * (i % 9 == 0), y, z) for i, (x, y, z) in enumerate(w.p)]
        folded[name] = w
    spread = {}
    for name, s in (("l", 1), ("r", -1)):
        arm, hand = Shape(), Shape()
        a = feathered([(0, .055), (.08, .075), (.17, .085)], [(.17, -.085), (.125, -.10), (.08, -.10), (.035, -.09), (0, -.075)], .022)
        h = feathered([(0, .085), (.09, .080), (.17, .045)], [(.235, .010), (.225, -.045), (.185, -.085), (.135, -.105), (.08, -.108), (.035, -.10), (0, -.085)], .030)
        for shape, outline in ((arm, a), (hand, h)):
            o = [(s * x, y, z) for x, y, z in outline]
            shape.plate(o if s > 0 else o[::-1], .007, BLACK)
        spread[name] = (arm, hand)
    return body, head, tail, legs, folded, spread


def turn(x=0, y=0, z=0):
    """quaternion x y z w: about z first, then x, then y; degrees"""
    q = np.array([0, 0, 0, 1.0])
    for axis, a in ((1, y), (0, x), (2, z)):
        r = np.zeros(4); r[axis], r[3] = math.sin(math.radians(a) / 2), math.cos(math.radians(a) / 2)
        x1, y1, z1, w1 = q; x2, y2, z2, w2 = r
        q = np.array([w1*x2 + x1*w2 + y1*z2 - z1*y2, w1*y2 - x1*z2 + y1*w2 + z1*x2, w1*z2 + x1*y2 - y1*x2 + z1*w2, w1*w2 - x1*x2 - y1*y2 - z1*z2])
    return q.tolist()


class Glb:
    def __init__(self):
        self.bin = bytearray()
        self.j = {"asset": {"version": "2.0", "generator": "tools/make_life.py"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [], "meshes": [], "accessors": [], "bufferViews": [], "animations": [],
                  "materials": [{"name": n, "pbrMetallicRoughness": {"baseColorFactor": c + [1], "metallicFactor": m, "roughnessFactor": r}, "doubleSided": True} for n, c, m, r in
                                (("feathers", [.020, .021, .028], .75, .85), ("horn", [.030, .028, .027], .6, .6), ("eye", [.22, .20, .17], 0, .15))]}
    def put(self, a, kind, target=None):
        a = np.asarray(a)
        while len(self.bin) % 4: self.bin.append(0)
        view = {"buffer": 0, "byteOffset": len(self.bin), "byteLength": a.nbytes}
        if target: view["target"] = target
        self.bin += a.tobytes()
        self.j["bufferViews"].append(view)
        acc = {"bufferView": len(self.j["bufferViews"]) - 1, "componentType": 5126 if a.dtype == np.float32 else 5123, "count": len(a), "type": kind}
        if a.dtype == np.float32: acc["min"], acc["max"] = np.atleast_1d(a.min(0)).tolist(), np.atleast_1d(a.max(0)).tolist()
        self.j["accessors"].append(acc)
        return len(self.j["accessors"]) - 1
    def mesh(self, shape):
        p, f, m = np.array(shape.p, np.float32), np.array(shape.f), np.array(shape.m)
        flat = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]])
        n = np.zeros_like(p)
        for k in range(3): np.add.at(n, f[:, k], flat)
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        n[np.linalg.norm(n, axis=1) < .5] = (0, 1, 0)
        uv = np.stack([p[:, 0], p[:, 2]], 1).astype(np.float32) * 4
        at = {"POSITION": self.put(p, "VEC3", 34962), "NORMAL": self.put(n.astype(np.float32), "VEC3", 34962), "TEXCOORD_0": self.put(uv, "VEC2", 34962)}
        self.j["meshes"].append({"primitives": [{"attributes": at, "indices": self.put(f[m == k].astype(np.uint16).ravel(), "SCALAR", 34963), "material": int(k)} for k in sorted(set(shape.m))]})
        return len(self.j["meshes"]) - 1
    def node(self, name, at=(0, 0, 0), shape=None, parent=None):
        self.j["nodes"].append({"name": name, "translation": list(at)} | ({"mesh": self.mesh(shape)} if shape else {}))
        i = len(self.j["nodes"]) - 1
        if parent is not None: self.j["nodes"][parent].setdefault("children", []).append(i)
        return i
    def clip(self, name, tracks):
        """tracks: node -> list of (time, quaternion) or, with a key of (node, 'translation'), of (time, place)"""
        a = {"name": name, "samplers": [], "channels": []}
        for key, keys in tracks.items():
            node, path = key if isinstance(key, tuple) else (key, "rotation")
            t = self.put(np.array([k for k, _ in keys], np.float32), "SCALAR")
            v = self.put(np.array([q for _, q in keys], np.float32), "VEC4" if path == "rotation" else "VEC3")
            a["samplers"].append({"input": t, "output": v, "interpolation": "LINEAR"})
            a["channels"].append({"sampler": len(a["samplers"]) - 1, "target": {"node": node, "path": path}})
        self.j["animations"].append(a)
    def save(self, path):
        while len(self.bin) % 4: self.bin.append(0)
        self.j["buffers"] = [{"byteLength": len(self.bin)}]
        text = json.dumps(self.j, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        path.write_bytes(struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(self.bin)) + struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(self.bin), 0x004E4942) + bytes(self.bin))


def crow():
    body, head, tail, legs, folded, spread = parts()
    g = Glb()
    root = g.node("crow")
    b = g.node("body", (0, 0, 0), body, root)
    h = g.node("head", (0, .200, .125), head, b)
    t = g.node("tail", (0, .152, -.145), tail, b)
    g.node("legs", (0, 0, 0), legs, root)
    for s, f in folded.items(): g.node("folded_" + s, (0, 0, 0), f, b)
    arm, hand = {}, {}
    for s, (a, d) in spread.items():
        k = 1 if s == "l" else -1
        arm[s] = g.node("wing_" + s, (k * .045, .200, .035), a, b)
        hand[s] = g.node("tip_" + s, (k * .165, 0, 0), d, arm[s])
    still = {t: [(0, turn(x=-4)), (4, turn(x=-4))]}
    # Looks about in jerks, as birds do.
    look = [(0, 0, 0), (.7, 0, 0), (.78, 5, 48), (1.5, 5, 48), (1.57, -6, 20), (2.0, -6, 20), (2.08, 8, -52), (3.1, 8, -52), (3.18, 0, -12), (3.6, 0, -12), (3.68, 0, 0), (4, 0, 0)]
    g.clip("Idle", still | {h: [(q, turn(x=x, y=y)) for q, x, y in look], b: [(0, turn()), (2, turn(x=-2)), (4, turn())]})
    # Bows down and pecks three times.
    low = [(0, 0), (.22, 34), (.34, 41), (.42, 33), (.54, 42), (.62, 34), (.80, 34), (.90, 42), (1.0, 32), (1.3, 0), (1.6, 0)]
    g.clip("Peck", {b: [(q, turn(x=a)) for q, a in low], (b, "translation"): [(q, [0, .055 * a / 40, .05 * a / 40]) for q, a in low], h: [(q, turn(x=a * .9)) for q, a in low], t: [(q, turn(x=-a * .3 - 4)) for q, a in low]})
    beat, wing, tip = np.linspace(0, .30, 13), {}, {}
    for s, k in (("l", 1), ("r", -1)):
        wing[arm[s]] = [(float(q), turn(z=k * (12 + 46 * math.cos(2 * math.pi * q / .30)), x=-10 * math.sin(2 * math.pi * q / .30))) for q in beat]
        tip[hand[s]] = [(float(q), turn(z=k * (-6 + 40 * math.cos(2 * math.pi * q / .30 - 1.1)))) for q in beat]
    g.clip("Fly", wing | tip | {(b, "translation"): [(float(q), [0, -.022 * math.cos(2 * math.pi * q / .30), 0]) for q in beat], h: [(0, turn(x=10)), (.3, turn(x=10))], t: [(0, turn(x=6)), (.3, turn(x=6))]})
    g.clip("Glide", {arm["l"]: [(0, turn(z=9)), (.5, turn(z=12)), (1, turn(z=9))], arm["r"]: [(0, turn(z=-9)), (.5, turn(z=-12)), (1, turn(z=-9))], hand["l"]: [(0, turn(z=-3)), (1, turn(z=-3))], hand["r"]: [(0, turn(z=3)), (1, turn(z=3))], t: [(0, turn(x=2)), (1, turn(x=2))]})
    g.save(ASSETS / "models" / "env" / "crow.glb")


def leaf(name, narrow, seed):
    r, n = np.random.default_rng(seed), 256
    im = Image.new("RGBA", (n, n), (128, 80, 35, 0))
    d = ImageDraw.Draw(im)
    left, right = [], []
    for i in range(25):
        k = i / 24
        w = (math.sin(math.pi * k ** .8) ** .8) * 62 * narrow * (1 + .10 * math.sin(k * 40 + seed)) + 1
        y, bend = 28 + 176 * k, 14 * math.sin(k * 2.4)
        left.append((128 + bend - w, y)), right.append((128 + bend + w * .94, y))
    d.polygon(left + right[::-1], fill=(214, 142, 66, 255))
    d.polygon([(128 + 14 * math.sin(i / 10), 28 + 7.3 * i) for i in range(25)] + right[::-1], fill=(184, 112, 48, 255))
    d.line([(128 + 14 * math.sin(k / 24 * 2.4), 28 + 176 / 24 * k) for k in range(30)], fill=(122, 70, 32, 255), width=5)
    for i in range(4, 20, 3): d.line([(128 + 14 * math.sin(i / 10), 40 + 7.3 * i), (128 + 46 * narrow, 14 + 7.3 * i)], fill=(140, 82, 36, 255), width=2), d.line([(128 + 14 * math.sin(i / 10), 40 + 7.3 * i), (128 - 46 * narrow, 14 + 7.3 * i)], fill=(150, 90, 40, 255), width=2)
    for _ in range(26):
        x, y, s = r.uniform(80, 180), r.uniform(40, 200), r.uniform(2, 7)
        a = im.getpixel((int(x), int(y)))
        if a[3]: d.ellipse((x - s, y - s, x + s, y + s), fill=(int(a[0] * .72), int(a[1] * .66), int(a[2] * .7), 255))
    path = ASSETS / "ui" / "fx" / (name + ".png")
    path.parent.mkdir(parents=True, exist_ok=True)
    im.filter(ImageFilter.GaussianBlur(1.2)).resize((64, 64), Image.LANCZOS).save(path, optimize=True)


crow()
leaf("leaf_1", 1, 3), leaf("leaf_2", .55, 8), leaf("leaf_3", .16, 5)
