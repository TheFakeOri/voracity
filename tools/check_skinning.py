#!/usr/bin/env python3
"""Checks render_probe's "skin" pictures against an independent NumPy implementation of glTF skinning and animation.
Usage: check_skinning.py <placeholder_fighter.glb> <render_probe out dir>. Prints how well the silhouettes overlap (1 = identical)."""
import json, math, struct, sys
import numpy as np
from PIL import Image, ImageDraw

raw = open(sys.argv[1], "rb").read()
n = struct.unpack("<I", raw[12:16])[0]
g, blob = json.loads(raw[20:20 + n]), raw[28 + n:]
SIZE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
TYPE = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}


def acc(i):
    a = g["accessors"][i]; v = g["bufferViews"][a["bufferView"]]; c = SIZE[a["type"]]; t = np.dtype(TYPE[a["componentType"]])
    off = v.get("byteOffset", 0) + a.get("byteOffset", 0); step = v.get("byteStride", c * t.itemsize)
    out = np.stack([np.frombuffer(blob, t, c, off + k * step) for k in range(a["count"])]).astype(float)
    return out / np.iinfo(t).max if a.get("normalized") else out


def nlerp_exact(a, b, u):  # slerp through the angle, short way round
    d = float(a @ b)
    if d < 0: b, d = -b, -d
    if d > .99999: q = a + (b - a) * u
    else: th = math.acos(d); q = (math.sin((1 - u) * th) * a + math.sin(u * th) * b) / math.sin(th)
    return q / np.linalg.norm(q)


def rest(): return [[np.array(x.get("translation", [0, 0, 0]), float), np.array(x.get("rotation", [0, 0, 0, 1]), float), np.array(x.get("scale", [1, 1, 1]), float)] for x in g["nodes"]]


def pose(name, t):
    p = rest()
    if not name: return p
    an = next(a for a in g["animations"] if a["name"] == name)
    t += min(acc(s["input"])[0, 0] for s in an["samplers"])
    for ch in an["channels"]:
        s = an["samplers"][ch["sampler"]]; k, v = acc(s["input"])[:, 0], acc(s["output"]); slot = ["translation", "rotation", "scale"].index(ch["target"]["path"])
        i = int(np.clip(np.searchsorted(k, t, "right") - 1, 0, len(k) - 1))
        if i == len(k) - 1 or t <= k[0] or s.get("interpolation") == "STEP": val = v[i if t > k[0] else 0]
        else:
            u = (t - k[i]) / (k[i + 1] - k[i]); val = nlerp_exact(v[i], v[i + 1], u) if slot == 1 else v[i] + (v[i + 1] - v[i]) * u
        p[ch["target"]["node"]][slot] = val
    return p


def matrix(t, q, s):
    x, y, z, w = q / np.linalg.norm(q)
    r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
    m = np.eye(4); m[:3, :3] = r * s; m[:3, 3] = t; return m


def triangles(p):
    glob = {}
    def walk(i, up): glob[i] = up @ matrix(*p[i]); [walk(c, glob[i]) for c in g["nodes"][i].get("children", [])]
    for r in g["scenes"][0]["nodes"]: walk(r, np.eye(4))
    for i, x in enumerate(g["nodes"]):
        if "mesh" not in x or i not in glob: continue
        for pr in g["meshes"][x["mesh"]]["primitives"]:
            v = acc(pr["attributes"]["POSITION"]); v = np.c_[v, np.ones(len(v))]
            if "skin" in x:
                sk = g["skins"][x["skin"]]; ib = acc(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
                m = np.stack([glob[j] @ b for j, b in zip(sk["joints"], ib)]); j, w = acc(pr["attributes"]["JOINTS_0"]).astype(int), acc(pr["attributes"]["WEIGHTS_0"])
                v = np.einsum("vk,vkab,vb->va", w, m[j], v)
            else: v = v @ glob[i].T
            yield v[acc(pr["indices"])[:, 0].astype(int)].reshape(-1, 3, 4)


eye, target, W = np.array([2., 3, 4]), np.array([0, .9, 0]), 512
f = target - eye; f /= np.linalg.norm(f); r = np.cross(f, [0, 1, 0]); r /= np.linalg.norm(r); u = np.cross(r, f); foc = 1 / math.tan(.375)
c, s = math.cos(.5), math.sin(.5); place = np.array([[c, 0, s, .1], [0, 1, 0, 0], [-s, 0, c, 0], [0, 0, 0, 1]])
cases = [("Running_A", "", .3, 0, 0), ("1H_Melee_Attack_Slice_Diagonal", "", .55, 0, 0), ("Death_A", "", 1, 0, 0), ("Idle", "Dodge_Forward", .4, .25, .35), ("", "", 0, 0, 0)]
worst = 1
for k, (a, b, ta, tb, bl) in enumerate(cases):
    p = pose(a, ta)
    if bl:
        q = pose(b, tb); p = [[x[0] + (y[0] - x[0]) * bl, nlerp_exact(x[1], y[1], bl), x[2] + (y[2] - x[2]) * bl] for x, y in zip(p, q)]
    im = Image.new("L", (W * 4, W * 4)); d = ImageDraw.Draw(im)
    for t in triangles(p):
        w = (t @ place.T)[..., :3] - eye; z = w @ f; x = (w @ r) / z * foc; y = (w @ u) / z * foc
        for tri in np.stack([(x + 1) * 2 * W, (1 - y) * 2 * W], -1): d.polygon([tuple(q) for q in tri], fill=255)
    want = np.asarray(im.resize((W, W), 4)) > 127
    got = np.asarray(Image.open(f"{sys.argv[2]}/skin{k}.png").convert("L")) > 110
    iou = (want & got).sum() / max(1, (want | got).sum()); worst = min(worst, iou)
    print(f"skin{k}.png {a or 'bind pose'}{' + ' + b if b else ''}: overlap {iou:.4f}")
sys.exit(worst < .985)
