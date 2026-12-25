#!/usr/bin/env python3
"""Writes small glTF files that exercise loader features render_probe looks at. Usage: make_probe_assets.py <out dir>"""
import json, math, pathlib, sys
import numpy as np
from PIL import Image

out = pathlib.Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)


class Doc:
    def __init__(self):
        self.bin = bytearray()
        self.j = dict(asset={"version": "2.0"}, buffers=[], bufferViews=[], accessors=[], meshes=[], nodes=[], materials=[], textures=[], images=[], samplers=[{"wrapS": 10497, "wrapT": 10497}], scenes=[{"nodes": []}], scene=0)

    def acc(self, a, kind, comp=None, normalized=False, target=None):
        a = np.asarray(a); comp = comp or {"float32": 5126, "uint32": 5125, "uint16": 5123, "uint8": 5121, "int16": 5122}[a.dtype.name]
        while len(self.bin) % 4: self.bin.append(0)
        self.j["bufferViews"].append(dict(buffer=0, byteOffset=len(self.bin), byteLength=a.nbytes))
        self.bin += a.tobytes()
        r = dict(bufferView=len(self.j["bufferViews"]) - 1, componentType=comp, count=len(a), type=kind)
        if normalized: r["normalized"] = True
        if a.dtype == np.float32 and kind != "MAT4": r["min"] = np.atleast_1d(a.min(0)).tolist(); r["max"] = np.atleast_1d(a.max(0)).tolist()
        self.j["accessors"].append(r)
        return len(self.j["accessors"]) - 1

    def tex(self, img, name):
        img.save(out / name); self.j["images"].append(dict(uri=name)); self.j["textures"].append(dict(source=len(self.j["images"]) - 1, sampler=0))
        return len(self.j["textures"]) - 1

    def mesh(self, attrs, idx, mat, mode=4):
        p = dict(attributes=attrs, mode=mode)
        if mat is not None: p["material"] = mat
        if idx is not None: p["indices"] = idx
        self.j["meshes"].append(dict(primitives=[p])); return len(self.j["meshes"]) - 1

    def node(self, root=True, **k):
        self.j["nodes"].append(k); i = len(self.j["nodes"]) - 1
        if root: self.j["scenes"][0]["nodes"].append(i)
        return i

    def save(self, name):
        self.j["buffers"] = [dict(uri=name + ".bin", byteLength=len(self.bin))]
        (out / (name + ".bin")).write_bytes(self.bin)
        (out / (name + ".gltf")).write_text(json.dumps({k: v for k, v in self.j.items() if v != []}))


f32 = lambda a: np.asarray(a, np.float32)


def sphere(r=.5, n=32):
    p, uv, idx = [], [], []
    for y in range(n // 2 + 1):
        for x in range(n + 1):
            t, a = math.pi * y / (n // 2), 2 * math.pi * x / n
            p.append((math.sin(t) * math.cos(a), math.cos(t), -math.sin(t) * math.sin(a))); uv.append((x / n * 2, y / (n // 2)))
    for y in range(n // 2):
        for x in range(n):
            a = y * (n + 1) + x; b = a + n + 1
            idx += [a, b, a + 1, a + 1, b, b + 1]
    return f32(p) * np.float32(r), f32(p), f32(uv), np.array(idx, np.uint32)


# Ground: tiles with a normal map repeated by KHR_texture_transform, no tangents in the file.
d = Doc(); N = 256
yy, xx = np.mgrid[0:N, 0:N]; cell = N // 2
edge = np.minimum(np.minimum(xx % cell, cell - xx % cell), np.minimum(yy % cell, cell - yy % cell)); h = np.clip(edge / 9, 0, 1)
rng = np.random.default_rng(1); noise = np.asarray(Image.fromarray((rng.random((32, 32)) * 255).astype(np.uint8)).resize((N, N), 3), float) / 255
tone = np.where(((xx // cell) + (yy // cell)) % 2, .56, .44) + (noise - .5) * .14
col = (np.stack([tone, tone * .95, tone * .88], -1) * (.45 + .55 * h[..., None]) * 255).astype(np.uint8)
gx, gy = np.roll(h, -1, 1) - np.roll(h, 1, 1), np.roll(h, -1, 0) - np.roll(h, 1, 0)
nm = np.stack([-gx * 1.6, gy * 1.6, np.ones_like(h)], -1); nm /= np.linalg.norm(nm, axis=-1, keepdims=True)
b = d.tex(Image.fromarray(col), "ground_c.png"); n = d.tex(Image.fromarray(((nm * .5 + .5) * 255).astype(np.uint8)), "ground_n.png")
xf = {"extensions": {"KHR_texture_transform": {"scale": [12, 12]}}}
d.j["extensionsUsed"] = ["KHR_texture_transform"]
d.j["materials"] = [dict(pbrMetallicRoughness=dict(baseColorTexture=dict(index=b, **xf), metallicFactor=0, roughnessFactor=.75), normalTexture=dict(index=n, **xf))]
S = 24
m = d.mesh(dict(POSITION=d.acc(f32([(-S, 0, -S), (-S, 0, S), (S, 0, S), (S, 0, -S)]), "VEC3"), NORMAL=d.acc(f32([(0, 1, 0)] * 4), "VEC3"), TEXCOORD_0=d.acc(f32([(0, 0), (0, 1), (1, 1), (1, 0)]), "VEC2")), d.acc(np.array([0, 1, 2, 0, 2, 3], np.uint16), "SCALAR"), 0)
d.node(mesh=m); d.save("ground")

# Metal and plastic spheres, five roughness steps each.
d = Doc(); p, nn, uv, ix = sphere(); at = dict(POSITION=d.acc(p, "VEC3"), NORMAL=d.acc(nn, "VEC3"), TEXCOORD_0=d.acc(uv, "VEC2")); ia = d.acc(ix, "SCALAR")
for row, (metal, c) in enumerate([(1, [1, .78, .34, 1]), (0, [.75, .08, .06, 1])]):
    for i in range(5):
        d.j["materials"].append(dict(pbrMetallicRoughness=dict(baseColorFactor=c, metallicFactor=metal, roughnessFactor=.05 + i * .2375)))
        d.node(mesh=d.mesh(at, ia, len(d.j["materials"]) - 1), translation=[(i - 2) * 1.15, .5, row * 1.15])
d.save("spheres")

# A cut-out card, a glass ball, a strong emitter, a flat-shaded pyramid without normals or indices, a strip with 16-bit colours, a mirrored node.
d = Doc(); d.j["extensionsUsed"] = ["KHR_materials_emissive_strength"]
at = dict(POSITION=d.acc(p, "VEC3"), NORMAL=d.acc(nn, "VEC3"), TEXCOORD_0=d.acc(uv, "VEC2")); ia = d.acc(ix, "SCALAR")
a = np.zeros((128, 128, 4), np.uint8); yy, xx = np.mgrid[0:128, 0:128]; rr = np.hypot(xx - 64, yy - 64); ang = np.arctan2(yy - 64, xx - 64)
a[..., :3] = (60, 150, 50); a[..., 3] = np.clip((40 + 20 * np.cos(ang * 7) - rr) * 20 + 128, 0, 255) * (rr > 14)
t = d.tex(Image.fromarray(a), "leaf.png")
d.j["materials"] = [dict(pbrMetallicRoughness=dict(baseColorTexture=dict(index=t), metallicFactor=0), alphaMode="MASK", doubleSided=True),
                    dict(pbrMetallicRoughness=dict(baseColorFactor=[.4, .8, 1, .3], metallicFactor=0, roughnessFactor=.05), alphaMode="BLEND"),
                    dict(pbrMetallicRoughness=dict(baseColorFactor=[0, 0, 0, 1], metallicFactor=0), emissiveFactor=[1, .45, .1], extensions=dict(KHR_materials_emissive_strength=dict(emissiveStrength=6))),
                    dict(pbrMetallicRoughness=dict(metallicFactor=0, roughnessFactor=.6))]
quad = dict(POSITION=d.acc(f32([(-.6, 0, 0), (.6, 0, 0), (.6, 1.2, 0), (-.6, 1.2, 0)]), "VEC3"), NORMAL=d.acc(f32([(0, 0, 1)] * 4), "VEC3"), TEXCOORD_0=d.acc(f32([(0, 1), (1, 1), (1, 0), (0, 0)]), "VEC2"))
d.node(mesh=d.mesh(quad, d.acc(np.array([0, 1, 2, 0, 2, 3], np.uint8), "SCALAR"), 0), translation=[-2.6, 0, 0])
d.node(mesh=d.mesh(at, ia, 1), translation=[-1.3, .5, 0])
d.node(mesh=d.mesh(at, ia, 2), translation=[0, .35, 0], scale=[.6, .6, .6])
q = [(-.5, 0, .5), (.5, 0, .5), (.5, 0, -.5), (-.5, 0, -.5)]; top = (0, .9, 0); tri = [v for i in range(4) for v in (q[i], q[(i + 1) % 4], top)]
d.node(mesh=d.mesh(dict(POSITION=d.acc(f32(tri), "VEC3")), None, 3), translation=[1.3, 0, 0])
strip = [(x, y, 0) for x in (-.5, -.17, .17, .5) for y in (1, 0)]
cols = np.array([(65535, 0, 0), (65535, 0, 0), (0, 65535, 0), (0, 65535, 0), (0, 0, 65535), (0, 0, 65535), (65535, 65535, 0), (65535, 65535, 0)], np.uint16)
d.j["accessors"]; ca = d.acc(np.pad(cols, ((0, 0), (0, 1)), constant_values=65535), "VEC4", normalized=True)
sm = d.mesh(dict(POSITION=d.acc(f32(strip), "VEC3"), NORMAL=d.acc(f32([(0, 0, 1)] * 8), "VEC3"), COLOR_0=ca), None, 3, mode=5)
d.node(mesh=sm, translation=[2.6, 0, 0]); d.node(mesh=sm, translation=[3.9, 0, 0], scale=[-1, 1, 1])
d.save("features")

# A bending tube: skin under an armature that is scaled by 0.01 and turned upright, cubic and step keys, clip starting at 1 s, mesh node with a transform that must be ignored.
d = Doc(); d.j["materials"] = [dict(pbrMetallicRoughness=dict(baseColorFactor=[.2, .5, .9, 1], metallicFactor=0, roughnessFactor=.4))]
pos, nor, joi, wei, idx = [], [], [], [], []; R, H, K = 20, 200, 24
for k in range(K + 1):
    z = H * k / K; w = np.clip((z / H - .35) / .3, 0, 1)
    for s in range(16):
        a_ = 2 * math.pi * s / 16; pos.append((R * math.cos(a_), R * math.sin(a_), z)); nor.append((math.cos(a_), math.sin(a_), 0)); joi.append((0, 1, 0, 0)); wei.append((1 - w, w, 0, 0))
        if k < K: q0, q1 = k * 16 + s, k * 16 + (s + 1) % 16; idx += [q0, q1, q0 + 16, q1, q1 + 16, q0 + 16]
at = dict(POSITION=d.acc(f32(pos), "VEC3"), NORMAL=d.acc(f32(nor), "VEC3"), JOINTS_0=d.acc(np.array(joi, np.uint8), "VEC4"), WEIGHTS_0=d.acc(f32(wei), "VEC4"))
me = d.mesh(at, d.acc(np.array(idx, np.uint32), "SCALAR"), 0)
tip = d.node(root=False, name="tip", translation=[0, 0, 100]); base = d.node(root=False, name="base", children=[tip])
mesh = d.node(root=False, mesh=me, skin=0, translation=[500, 300, 0], scale=[3, 3, 3])
h_ = math.sqrt(.5); d.node(name="Armature", rotation=[-h_, 0, 0, h_], scale=[.01, .01, .01], children=[base, mesh])
ib = np.stack([np.eye(4), np.array([[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, -100], [0, 0, 0, 1]], float).T]).astype(np.float32)
d.j["skins"] = [dict(joints=[base, tip], inverseBindMatrices=d.acc(ib.reshape(2, 16), "MAT4"))]
qx = lambda a: (0, math.sin(a / 2), 0, math.cos(a / 2)); z4 = (0, 0, 0, 0)
ti = d.acc(f32([1, 2, 3]), "SCALAR")
cub = d.acc(f32([z4, qx(0), z4, z4, qx(math.pi / 2), z4, z4, qx(0), z4]), "VEC4"); lin = d.acc(f32([qx(0), qx(-1.2), tuple(-v for v in qx(0))]), "VEC4"); st = d.acc(f32([(0, 0, 100), (0, 0, 140), (0, 0, 100)]), "VEC3")
an = lambda nm, s, path, node: dict(name=nm, samplers=[s], channels=[dict(sampler=0, target=dict(node=node, path=path))])
d.j["animations"] = [an("cubic", dict(input=ti, output=cub, interpolation="CUBICSPLINE"), "rotation", tip), an("linear", dict(input=ti, output=lin), "rotation", tip), an("step", dict(input=ti, output=st, interpolation="STEP"), "translation", tip)]
d.save("tube")
