#!/usr/bin/env python3
"""Makes the stage of the menu, assets/models/menu/dais.glb and fang.glb, from nothing but arithmetic. Needs numpy, scipy and Pillow.
    python tools/make_stage.py [PREVIEW_FOLDER]"""
import io, json, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image
from scipy import ndimage

OUT = Path(__file__).resolve().parent.parent / "assets/models/menu"
rng = np.random.default_rng(7)

# ---- noise -------------------------------------------------------------------------------------------------------------------
_perm = rng.permutation(4096)
def _hash(i, j, k): return _perm[(_perm[(_perm[i & 4095] + j) & 4095] + k) & 4095]
def noise(p, wrap=None):
    """Smooth value noise in -1..1 at the points p[..., 3]; `wrap` repeats x and y after that many cells."""
    i = np.floor(p).astype(np.int64); f = p - i; f = f * f * (3 - 2 * f)
    out = 0
    for c in range(8):
        d = np.array([c & 1, c >> 1 & 1, c >> 2 & 1])
        q = i + d
        if wrap: q = np.stack([q[..., 0] % wrap, q[..., 1] % wrap, q[..., 2]], -1)
        w = np.prod(np.where(d, f, 1 - f), -1)
        out = out + w * _hash(q[..., 0], q[..., 1], q[..., 2])
    return out / 2047.5 - 1
def fbm(p, octaves=5, wrap=None):
    total, amp, out = 0, 1, 0
    for o in range(octaves): out = out + amp * noise(p * 2 ** o + 17.3 * o * (0 if wrap else 1), wrap * 2 ** o if wrap else None); total += amp; amp *= .5
    return out / total
def cells(p, wrap=None):
    """Distance to the nearest edge between the cells of a scattered lattice, and a number for each cell."""
    i = np.floor(p).astype(np.int64)
    near = np.full(p.shape[:-1], 9.); second = near.copy(); who = np.zeros(p.shape[:-1], np.int64)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            q = i + [dx, dy]
            w = q % wrap if wrap else q
            h, g = _hash(w[..., 0], w[..., 1], 5), _hash(w[..., 0], w[..., 1], 9)
            c = q + .5 + .42 * np.stack([h / 2047.5 - 1, g / 2047.5 - 1], -1)
            d = np.linalg.norm(p - c, axis=-1)
            closer = d < near
            second = np.where(closer, near, np.minimum(second, d)); who = np.where(closer, h, who); near = np.minimum(near, d)
    return second - near, who / 4095.
def step(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

# ---- maps ----------------------------------------------------------------------------------------------------------------------
def normals(h, du, dv, mode="nearest"):
    """h and the sizes of a texel in metres; v runs down the picture and away from the bitangent's sign the game expects."""
    gx = ndimage.convolve1d(h, [.5, 0, -.5], axis=1, mode=mode) / du
    gy = ndimage.convolve1d(h, [.5, 0, -.5], axis=0, mode=mode) / dv
    n = np.stack([-gx, gy, np.ones_like(h)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)
def cavity(h, size, mode="nearest"): return h - ndimage.gaussian_filter(h, size, mode=mode)
def picture(a): return Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8))
def srgb(a): return np.clip(a, 0, 1) ** (1 / 2.2)

# ---- glb -----------------------------------------------------------------------------------------------------------------------
def write(path, parts):
    """parts: (name, positions, normals, uvs, triangles, base, normal, orm); the maps are arrays in 0..1."""
    blob, views, accessors, images, textures, materials, prims = bytearray(), [], [], [], [], [], []
    def view(data, target=None):
        while len(blob) % 4: blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), **({"target": target} if target else {})}); blob.extend(data)
        return len(views) - 1
    def accessor(a, kind, comp, target):
        a = np.ascontiguousarray(a)
        accessors.append({"bufferView": view(a.tobytes(), target), "componentType": comp, "count": len(a) if kind != "SCALAR" else a.size, "type": kind,
                          **({"min": a.min(0).tolist(), "max": a.max(0).tolist()} if kind == "VEC3" else {})})
        return len(accessors) - 1
    def image(a, quality):
        out = io.BytesIO(); picture(a).save(out, "JPEG", quality=quality, subsampling=0)
        images.append({"bufferView": view(out.getvalue()), "mimeType": "image/jpeg"}); textures.append({"source": len(images) - 1, "sampler": 0})
        return {"index": len(textures) - 1}
    for name, pos, nor, uv, tri, base, normal, orm in parts:
        materials.append({"name": name, "pbrMetallicRoughness": {"baseColorTexture": image(srgb(base), 90), "metallicRoughnessTexture": image(orm, 90)},
                          "normalTexture": image(normal * .5 + .5, 93), "occlusionTexture": {"index": len(textures) - 2}})
        materials[-1]["occlusionTexture"] = {"index": materials[-1]["pbrMetallicRoughness"]["metallicRoughnessTexture"]["index"]}
        prims.append({"attributes": {"POSITION": accessor(pos.astype("<f4"), "VEC3", 5126, 34962), "NORMAL": accessor(nor.astype("<f4"), "VEC3", 5126, 34962),
                                     "TEXCOORD_0": accessor(uv.astype("<f4"), "VEC2", 5126, 34962)},
                      "indices": accessor(tri.astype("<u4").reshape(-1), "SCALAR", 5125, 34963), "material": len(materials) - 1})
    doc = {"asset": {"version": "2.0", "generator": "voracity make_stage.py"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}], "meshes": [{"primitives": prims}],
           "materials": materials, "textures": textures, "images": images, "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}],
           "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
    j = json.dumps(doc, separators=(",", ":")).encode(); j += b" " * (-len(j) % 4)
    while len(blob) % 4: blob.append(0)
    path.write_bytes(struct.pack("<4sIIII", b"glTF", 2, 28 + len(j) + len(blob), len(j), 0x4E4F534A) + j + struct.pack("<II", len(blob), 0x004E4942) + bytes(blob))
    print(path, f"{path.stat().st_size / 1e6:.1f} MB")

def grid_triangles(rows, columns, closed):
    r, c = np.meshgrid(np.arange(rows - 1), np.arange(columns - (0 if closed else 1)), indexing="ij")
    a = r * columns + c; b = r * columns + (c + 1) % columns; d = a + columns; e = b + columns
    return np.stack([np.stack([a, d, b], -1), np.stack([b, d, e], -1)], 2).reshape(-1, 3)

# ---- the dais ------------------------------------------------------------------------------------------------------------------
HALF = 3.1                    # metres from the middle to the edge of its texture
TOP, STEP = 2.05, 2.62        # radii
def dais_height(r): return .30 * step(TOP + .05, TOP, r) * .5 + .15 * step(STEP + .05, STEP, r)
def dais():
    N = 2048
    v, u = np.meshgrid(np.arange(N) + .5, np.arange(N) + .5, indexing="ij")
    x, z = (u / N * 2 - 1) * HALF, (v / N * 2 - 1) * HALF
    r, a = np.hypot(x, z), np.arctan2(x, z)
    p = np.stack([x, z, np.zeros_like(x)], -1)
    grain, broad = fbm(p * 26, 4), fbm(p * 1.7 + 3, 5)
    crack, stone = cells(p[..., :2] * 1.15 + .22 * np.stack([fbm(p * 2.1, 3), fbm(p * 2.1 + 40, 3)], -1))
    fine, _ = cells(p[..., :2] * 5.2 + .3 * fbm(p * 5, 2)[..., None])
    # The top is one round slab with a ring of fangs let into it that point at whoever stands in the middle.
    teeth = 16
    turn = (a / (2 * np.pi) * teeth) % 1 - .5
    inner, outer = 1.12, 1.62
    along = (r - inner) / (outer - inner)            # 0 at the points
    half = .43 * np.clip(along, 0, 1) ** 1.25
    fang = step(.004, -.004, np.maximum(np.abs(turn) - half, np.maximum(-along, along - 1)) * 2 * np.pi * np.maximum(r, .3) / teeth)
    ring = lambda at, w: step(w, w - .006, np.abs(r - at))
    brass = np.clip(fang + ring(1.70, .022) + ring(1.80, .010) + ring(.86, .012) + ring(.93, .005), 0, 1)
    brass *= 1 - .9 * step(.18, .42, fbm(p * 5.5 + 9, 4))                                    # half of it is worn away
    joints = np.maximum(ring(2.0, .012) * 0, step(.02, .0, np.abs((a / (2 * np.pi) * 18) % 1 - .5) * 2 * np.pi * r / 18) * (r > TOP + .05) * (r < STEP))
    on_top = step(TOP + .02, TOP, r)
    cracks = step(.045, .0, crack) * step(-.1, .35, broad + .15) * (.4 + .6 * step(.3, 1.4, r))
    chips = step(.10, .0, np.abs(r - TOP)) * step(.15, .5, fbm(p * 7 + 60, 3)) + step(.08, .0, np.abs(r - STEP)) * step(.1, .5, fbm(p * 6 + 90, 3))
    sunk = np.clip(fang + ring(1.70, .022) + ring(1.80, .010) + ring(.86, .012) + ring(.93, .005), 0, 1)
    h = .0035 * grain + .010 * broad - .016 * cracks - .003 * step(.03, 0, fine) * step(0, .5, broad) - .007 * sunk + .004 * brass - .022 * joints - .02 * chips
    n = normals(h, 2 * HALF / N, 2 * HALF / N)
    dent = np.clip(cavity(h, 14) / .012, -1, 1)
    puddle = step(.12, .42, fbm(p * .9 + 21, 4)) * on_top * (1 - sunk)
    tone = .034 * (1 + .35 * broad + .30 * grain + .55 * dent + .25 * (stone - .5))
    base = np.stack([tone * 1.02, tone, tone * .97], -1)
    base = base * (1 - .75 * cracks[..., None]) * (1 - .45 * puddle[..., None])
    metal = np.array([.62, .42, .19]) * (1 + .22 * grain + .3 * dent)[..., None]
    base = base * (1 - brass[..., None]) + metal * brass[..., None]
    rough = np.clip(.62 + .12 * grain - .10 * broad - .34 * puddle, .1, 1) * (1 - brass) + np.clip(.34 + .2 * fbm(p * 9, 4), .16, .8) * brass
    ao = np.clip(1 + .8 * np.minimum(dent, 0) - .5 * cracks, .2, 1) * (1 - .45 * step(.16, 0, r - TOP) * (r > TOP)) * (1 - .45 * step(.16, 0, r - STEP) * (r > STEP))
    orm = np.stack([ao, rough, brass], -1)
    # Rings that follow the profile
    radii = [0, .4, .9, 1.4, 1.8, TOP - .03, TOP, TOP + .02, TOP + .05, 2.2, 2.4, STEP - .03, STEP, STEP + .02, STEP + .05, 2.8, HALF - .02]
    around = 128
    ang = np.arange(around) / around * 2 * np.pi
    pos = np.array([[R * np.sin(t), dais_height(np.float64(R)), R * np.cos(t)] for R in radii for t in ang])
    slope = [(dais_height(np.float64(R + .004)) - dais_height(np.float64(R - .004))) / .008 for R in radii]
    nor = np.array([[-s * np.sin(t), 1, -s * np.cos(t)] for s in slope for t in ang]); nor /= np.linalg.norm(nor, axis=1, keepdims=True)
    uv = np.stack([pos[:, 0] / HALF * .5 + .5, pos[:, 2] / HALF * .5 + .5], -1)
    tri = grid_triangles(len(radii), around, True)
    return ("dais", pos, nor, uv, tri, base, n, orm)

def floor():
    N, tile, wrap = 1024, 5.0, 5
    v, u = np.meshgrid((np.arange(N) + .5) / N, (np.arange(N) + .5) / N, indexing="ij")
    p = np.stack([u * wrap, v * wrap, np.zeros_like(u)], -1)
    broad, grain = fbm(p, 5, wrap), fbm(p * 12, 3, wrap * 12)
    bend = np.stack([noise(p * 2, wrap * 2), noise(p * 2 + [0, 0, 7], wrap * 2)], -1)
    edge, stone = cells(p[..., :2] + .14 * bend, wrap)
    gap = step(.07, .015, edge)
    h = .004 * grain + .012 * broad + .02 * (stone - .5) - .045 * gap
    n = normals(h, tile / N, tile / N, "wrap")
    dent = np.clip(cavity(h, 10, "wrap") / .014, -1, 1)
    wet = step(.02, .38, fbm(p + [0, 0, 3.7], 4, wrap)) * (1 - gap)
    tone = .026 * (1 + .35 * broad + .3 * grain + .5 * dent + .5 * (stone - .5))
    base = np.stack([tone, tone, tone * .99], -1) * (1 - .7 * gap[..., None]) * (1 - .4 * wet[..., None])
    orm = np.stack([np.clip(1 + .7 * np.minimum(dent, 0) - .5 * gap, .2, 1), np.clip(.66 + .12 * grain - .48 * wet + .1 * gap, .12, 1), np.zeros_like(u)], -1)
    radii = [HALF - .05, 4, 6, 9, 14, 22]
    around = 64
    ang = np.arange(around) / around * 2 * np.pi
    pos = np.array([[R * np.sin(t), 0 if R > HALF else -.004, R * np.cos(t)] for R in radii for t in ang])
    nor = np.tile([0., 1, 0], (len(pos), 1))
    return ("floor", pos, nor, pos[:, [0, 2]] / tile, grid_triangles(len(radii), around, True), base, n, orm)

# ---- a fang --------------------------------------------------------------------------------------------------------------------
def spine(t): return np.stack([np.zeros_like(t), 5.2 * np.sin(t * 1.25) / np.sin(1.25) * (1 - .06 * t), 2.05 * t ** 2.1], -1)     # leans towards +z
def fang_point(a, t):
    d = 1e-3
    c, forward = spine(t), spine(np.minimum(t + d, 1)) - spine(np.maximum(t - d, 0))
    forward /= np.linalg.norm(forward, axis=-1, keepdims=True)
    side = np.broadcast_to([1., 0, 0], forward.shape); out = np.cross(side, forward)
    radius = .74 * (1 - t) ** .72 * (1 + .30 * np.exp(-t * 14))
    round_ = 1 - .10 * np.cos(2 * a) + .07 * np.maximum(0, np.cos(a)) ** 6                       # flattened, with a ridge along its back
    lump = .055 * fbm(np.stack([np.sin(a) * 1.4, np.cos(a) * 1.4, t * 6], -1), 4) * (1 - .5 * t)
    R = (radius * (round_ + lump) + .004)[..., None]
    return c + R * (np.sin(a)[..., None] * side * .82 + np.cos(a)[..., None] * out)
def fang():
    W, H = 1024, 2048
    t, a = np.meshgrid(1 - (np.arange(H) + .5) / H, (np.arange(W) + .5) / W * 2 * np.pi, indexing="ij")
    p = np.stack([np.sin(a) * 1.1, np.cos(a) * 1.1, t * 7.5], -1)
    broad, grain = fbm(p * 1.3, 5), fbm(p * 14, 3)
    strands = noise(np.stack([np.sin(a) * 9, np.cos(a) * 9, t * 5 + broad], -1))                    # the growth of a tooth runs lengthwise
    rings = noise(np.stack([np.zeros_like(t), np.zeros_like(t), t * 46 + 2.2 * broad], -1))
    crack = step(.10, .0, np.abs(fbm(np.stack([np.sin(a) * 2.3, np.cos(a) * 2.3, t * 2.4 + 5], -1), 5))) * step(-.05, .3, fbm(p * .8 + 30, 3))
    h = .006 * grain + .020 * broad + .010 * strands + .005 * rings * step(.75, .2, t) - .030 * crack
    around = np.maximum(.10, .74 * (1 - t) ** .72) * 2 * np.pi / W
    n = normals(np.pad(h, ((0, 0), (8, 8)), "wrap"), 1, 5.6 / H)[:, 8:-8]
    n[..., 0] /= around; n /= np.linalg.norm(n, axis=-1, keepdims=True)
    dent = np.clip(cavity(h, (18, 18), ("nearest", "wrap")) / .02, -1, 1)
    # Dark stone at the foot, worn to bone towards the point
    age = np.clip(step(.30, .98, t + .18 * broad), 0, 1)
    dark, bone = np.array([.036, .035, .035]), np.array([.30, .245, .175])
    base = (dark * (1 - age[..., None]) + bone * age[..., None]) * (1 + .30 * broad + .22 * grain + .16 * strands + .55 * dent)[..., None] * (1 - .8 * crack[..., None])
    rough = np.clip(.66 - .22 * age + .12 * grain - .1 * strands, .2, 1)
    orm = np.stack([np.clip(1 + .8 * np.minimum(dent, 0) - .4 * crack, .2, 1) * (.35 + .65 * step(-.02, .10, t)), rough, np.zeros_like(t)], -1)
    rows, cols = 72, 40
    tt = (np.arange(rows) / (rows - 1)) ** .9 * .995
    aa = np.arange(cols + 1) / cols * 2 * np.pi
    T, A = np.meshgrid(tt, aa, indexing="ij")
    pos = fang_point(A, T); d = 2e-3
    nor = np.cross(fang_point(A, np.minimum(T + d, 1)) - fang_point(A, np.maximum(T - d, 0)), fang_point(A + d, T) - fang_point(A - d, T))
    nor /= np.maximum(1e-9, np.linalg.norm(nor, axis=-1, keepdims=True))
    out = pos - spine(T)
    if (np.sum(nor * out, -1) < 0).mean() > .5: nor = -nor
    pos[..., 1] -= .25                          # roots in the ground
    uv = np.stack([A / (2 * np.pi), 1 - T], -1)
    tri = grid_triangles(rows, cols + 1, False)
    P, Q = pos.reshape(-1, 3), nor.reshape(-1, 3)
    face = np.cross(P[tri[:, 1]] - P[tri[:, 0]], P[tri[:, 2]] - P[tri[:, 0]])
    if (np.sum(face * Q[tri[:, 0]], -1) < 0).mean() > .5: tri = tri[:, ::-1]
    return ("fang", P, Q, uv.reshape(-1, 2), tri, base, n, orm)

if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    parts = [dais(), floor()]
    for i, part in enumerate(parts):
        name, pos, nor, uv, tri = part[:5]
        face = np.cross(pos[tri[:, 1]] - pos[tri[:, 0]], pos[tri[:, 2]] - pos[tri[:, 0]])
        if (face[:, 1] < 0).mean() > .5: parts[i] = part[:4] + (tri[:, ::-1],) + part[5:]
    write(OUT / "dais.glb", parts)
    one = fang()
    write(OUT / "fang.glb", [one])
    if len(sys.argv) > 1:
        for part in parts + [one]:
            picture(srgb(part[5])).resize((700, 700)).save(Path(sys.argv[1]) / f"stage_{part[0]}.png"); picture(part[6] * .5 + .5).resize((700, 700)).save(Path(sys.argv[1]) / f"stage_{part[0]}_n.png")
