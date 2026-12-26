"""Geometry for Knellwater: hewn blocks, turned shapes, bars and cards, baked shade, and a small .glb writer.
Metres, +Y up. Colours are linear and carry the baked shade; their alpha says how much moss and water may settle (0..1)."""
import json, struct
import numpy as np
from scipy.spatial import ConvexHull, HalfspaceIntersection

TILE = dict(stone=2.5, flag=2.5, earth=3.0, wood=1.6, bark=1.6, bronze=2.0, iron=1.0)
TEX = "../tex/"


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def rot(yaw=0, pitch=0, roll=0):
    """Turns about y, then x, then z, in degrees. Yaw is the game's: 0 looks along +Z, 90 along +X."""
    a, b, c = np.radians([yaw, pitch, roll])
    ry = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])
    rx = np.array([[1, 0, 0], [0, np.cos(b), -np.sin(b)], [0, np.sin(b), np.cos(b)]])
    rz = np.array([[np.cos(c), -np.sin(c), 0], [np.sin(c), np.cos(c), 0], [0, 0, 1]])
    return ry @ rx @ rz


class Mesh:
    """Triangles by material."""
    def __init__(self): self.parts = {}

    def add(self, mat, pos, nor, uv, tri, col=(1, 1, 1, 1)):
        pos = np.asarray(pos, float).reshape(-1, 3)
        col = np.broadcast_to(np.asarray(col, float), (len(pos), 4))
        self.parts.setdefault(mat, []).append((pos, np.asarray(nor, float).reshape(-1, 3), np.asarray(uv, float).reshape(-1, 2), np.asarray(tri, int).reshape(-1, 3), col))
        return self

    def join(self, other, move=(0, 0, 0), turn=None, scale=1.0, tint=None):
        m = np.eye(3) if turn is None else turn
        s = np.broadcast_to(np.asarray(scale, float), 3)
        for mat, list_ in other.parts.items():
            for p, n, u, t, c in list_:
                q = (p * s) @ m.T + np.asarray(move, float)
                k = unit((n / s) @ m.T)
                self.parts.setdefault(mat, []).append((q, k, u, t if np.prod(s) > 0 else t[:, ::-1], c * [*tint, 1] if tint is not None else c))
        return self

    def move(self, how):
        """Sends every position through a function; normals are kept."""
        self.parts = {m: [(how(p), n, u, t, c) for p, n, u, t, c in l] for m, l in self.parts.items()}
        return self

    def merged(self):
        out = {}
        for mat, list_ in self.parts.items():
            at = np.cumsum([0] + [len(p[0]) for p in list_[:-1]])
            out[mat] = tuple([np.concatenate([p[i] for p in list_]) for i in range(3)] + [np.concatenate([p[3] + a for p, a in zip(list_, at)]), np.concatenate([p[4] for p in list_])])
        return out

    def flat(self):
        self.parts = {m: [v] for m, v in self.merged().items()}
        return self

    def triangles(self): return sum(len(p[3]) for l in self.parts.values() for p in l)

    def bounds(self):
        p = np.concatenate([q[0] for l in self.parts.values() for q in l])
        return p.min(0), p.max(0)

    def shade(self, reach=.9, rays=48, strength=.85, floor=True, skip=("leaves", "blade", "water", "glow", "glass"), seed=1):
        """Bakes how much of the sky each corner sees within `reach` into the colours."""
        import trimesh
        from trimesh.ray.ray_pyembree import RayMeshIntersector
        self.flat()
        ps, ts, at = [], [], 0
        for m, l in self.parts.items():
            if m in skip: continue
            ps.append(l[0][0]); ts.append(l[0][3] + at); at += len(l[0][0])
        if floor:
            lo, hi = self.bounds()
            ps.append(np.array([[lo[0] - 3, 0, lo[2] - 3], [hi[0] + 3, 0, lo[2] - 3], [hi[0] + 3, 0, hi[2] + 3], [lo[0] - 3, 0, hi[2] + 3]]))
            ts.append(np.array([[0, 2, 1], [0, 3, 2]]) + at)
        scene = RayMeshIntersector(trimesh.Trimesh(np.concatenate(ps), np.concatenate(ts), process=False))
        g = np.random.default_rng(seed)
        z = g.random(rays); a = g.random(rays) * 2 * np.pi; r = np.sqrt(z)
        local = np.stack([r * np.cos(a), np.sqrt(1 - z), r * np.sin(a)], -1)                     # cosine weighted
        for m, l in self.parts.items():
            if m in skip: continue
            p, n, u, t, c = l[0]
            helper = np.where(np.abs(n[:, 1:2]) < .9, [[0, 1., 0]], [[1., 0, 0]])
            tx = unit(np.cross(helper, n)); tz = np.cross(tx, n)
            open_ = np.zeros(len(p))
            for d in local:
                w = tx * d[0] + n * d[1] + tz * d[2]
                o = p + n * .012 + w * .004
                hit, who, _ = scene.intersects_location(o, w, multiple_hits=False)
                away = np.full(len(p), np.inf)
                if len(hit): away[who] = np.linalg.norm(hit - o[who], axis=1)
                open_ += np.clip(away / reach, 0, 1) ** .7
            ao = 1 - strength * (1 - open_ / rays)
            c = c.copy(); c[:, :3] *= ao[:, None]
            l[0] = (p, n, u, t, c)
        return self


# ---- hewn blocks ----
def facets(points):
    """Planes of a convex body, one per flat side."""
    eq = ConvexHull(points).equations
    out = []
    for e in eq:
        if not any(np.dot(e[:3], o[:3]) > .9995 and abs(e[3] - o[3]) < 1e-4 for o in out): out.append(e)
    return np.array(out)


def body(planes, inside):
    """Corners and sides (outward polygons) of the space behind all planes."""
    h = HalfspaceIntersection(planes, inside)
    p = np.round(h.intersections, 6)
    p = p[np.isfinite(p).all(1)]
    p = np.unique(p, axis=0)
    sides = []
    for e in planes:
        on = np.where(np.abs(p @ e[:3] + e[3]) < 2e-4)[0]
        if len(on) < 3: sides.append(None); continue
        c = p[on].mean(0)
        x = unit(p[on[0]] - c); y = np.cross(e[:3], x)
        ang = np.arctan2((p[on] - c) @ y, (p[on] - c) @ x)
        sides.append(on[np.argsort(ang)])
    return p, sides


def hewn(mesh, mat, points, bevel=.02, g=None, chips=0, tint=(1, 1, 1), settle=1.0, grain=None, hide=(), rough=.012, tile=None):
    """A stone or beam: the convex hull of `points` with worn edges, slightly crooked sides and a few broken corners.
    `grain` is the direction wood fibres run. `hide` lists directions whose sides are never seen."""
    g = g or np.random.default_rng(0)
    pts = np.asarray(points, float)
    mid = pts.mean(0)
    main = facets(pts)
    size = np.ptp(pts, axis=0).min()
    bevel = min(bevel, size * .3)
    if rough:
        for e in main:
            n = unit(e[:3] + g.normal(0, rough, 3))
            on = np.abs(pts @ e[:3] + e[3]) < 1e-3
            c = pts[on].mean(0)
            e[:3] = n; e[3] = -np.dot(n, c)
    extra = []
    k = len(main)
    for i in range(k):
        for j in range(i + 1, k):
            on = (np.abs(pts @ main[i][:3] + main[i][3]) < 2.5 * rough * np.ptp(pts, 0).max() + 1e-3) & (np.abs(pts @ main[j][:3] + main[j][3]) < 2.5 * rough * np.ptp(pts, 0).max() + 1e-3)
            if on.sum() < 2 or np.dot(main[i][:3], main[j][:3]) > .97: continue
            n = main[i][:3] + main[j][:3]
            if np.linalg.norm(n) < .1: continue
            half = np.linalg.norm(n) / 2
            n = unit(n)
            top = (pts[on] @ n).max()
            extra.append([*n, -(top - bevel * g.uniform(.7, 1.35) * half)])
    for v in pts:
        n = unit(v - mid)
        near = [e[:3] for e in main if abs(v @ e[:3] + e[3]) < 2.5 * rough * np.ptp(pts, 0).max() + 1e-3]
        if len(near) >= 3: n = unit(np.sum(near, 0))
        extra.append([*n, -(v @ n - bevel * g.uniform(1.0, 1.7))])
    for _ in range(chips):
        v = pts[g.integers(len(pts))]
        n = unit(unit(v - mid) + g.normal(0, .45, 3))
        extra.append([*n, -(v @ n - size * g.uniform(.10, .30))])
    planes = np.vstack([main, extra])
    try: p, sides = body(planes, mid)
    except Exception: return mesh
    normals = {}
    for i in range(k):
        if sides[i] is not None:
            for v in sides[i]: normals.setdefault(v, []).append(main[i][:3])
    tile = tile or TILE.get(mat, 1.0)
    off = g.random(2) * 7
    flip = g.integers(4)
    pos, nor, uv, tri = [], [], [], []
    for i, s in enumerate(sides):
        if s is None: continue
        n = planes[i][:3]
        if i < k and any(np.dot(n, h) > .9 for h in hide): continue
        q = p[s]
        axis = np.abs(n).argmax()
        if grain is not None:
            v = np.asarray(grain, float); a = np.cross(n, v)
            if np.linalg.norm(a) < .3: a = np.cross(n, [.3, .5, .8])
            a = unit(a); t = np.stack([q @ a, q @ v], -1)
        else:
            t = np.delete(q, axis, 1)
            if axis == 0: t = t[:, ::-1]
            for _ in range(flip): t = np.stack([t[:, 1], -t[:, 0]], -1)
        b = len(pos)
        for v, w in zip(s, t):
            pos.append(p[v]); uv.append(w / tile + off)
            nor.append(n if i < k or v not in normals else unit(np.sum(normals[v], 0)))
        tri += [[b, b + j, b + j + 1] for j in range(1, len(s) - 1)]
    if not pos: return mesh
    return mesh.add(mat, pos, nor, uv, tri, [*tint, settle])


def box(centre, half, turn=None):
    c = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float) * half
    return (c if turn is None else c @ turn.T) + centre


def stone_tint(g, spread=.10, warm=.03):
    """Neighbouring blocks never have quite the same colour."""
    v = 1 + g.normal(0, spread)
    w = g.normal(0, warm)
    return np.clip([v * (1 + w), v, v * (1 - w)], .4, 1.35)


# ---- turned and swept shapes ----
def surface(mesh, mat, grid, uv, closed=False, tint=(1, 1, 1), settle=1.0, sharp=35, flip=False):
    """A sheet of points, rows x columns x 3. Creases steeper than `sharp` degrees along the rows stay hard."""
    grid = np.asarray(grid, float); uv = np.asarray(uv, float)
    r, c = grid.shape[:2]
    # split rows at creases
    d = unit(np.diff(grid, axis=0)).mean(1) if False else unit(np.diff(grid, axis=0))
    breaks = [0]
    for i in range(1, r - 1):
        if np.degrees(np.arccos(np.clip((d[i - 1] * d[i]).sum(-1).mean(), -1, 1))) > sharp: breaks.append(i)
    breaks.append(r - 1)
    for a, b in zip(breaks[:-1], breaks[1:]):
        g, t = grid[a:b + 1], uv[a:b + 1]
        dv = np.gradient(g, axis=0) if len(g) > 2 else np.repeat(np.diff(g, axis=0), 2, 0)
        if closed:
            e = np.concatenate([g[:, -2:-1], g, g[:, 1:2]], 1); du = (e[:, 2:] - e[:, :-2]) / 2
        else: du = np.gradient(g, axis=1)
        n = unit(np.cross(dv, du))
        flat = np.linalg.norm(du, axis=-1) < 1e-6                     # at a pole
        if flat.any(): n[flat] = unit(np.nanmean(n[~flat].reshape(-1, 3), 0)) if (~flat).any() else [0, 1, 0]
        if flip: n = -n
        h, w = g.shape[:2]
        i = np.arange((h - 1) * w).reshape(h - 1, w)[:, :-1].ravel()
        q = np.stack([i, i + w, i + 1, i + 1, i + w, i + w + 1], -1).reshape(-1, 3)
        if flip: q = q[:, ::-1]
        mesh.add(mat, g, n, t, q, [*tint, settle])
    return mesh


def lathe(mesh, mat, profile, around=24, tint=(1, 1, 1), settle=1.0, sharp=35, wobble=None, start=0, sweep=360, tile=None, seed=0):
    """Turns (radius, height) points, listed from the bottom up on the outside, about the y axis."""
    prof = np.asarray(profile, float)
    a = np.radians(start + np.linspace(0, sweep, around + 1))
    r = np.repeat(prof[:, :1], around + 1, 1)
    y = np.repeat(prof[:, 1:], around + 1, 1)
    if wobble is not None: r = r * wobble(a[None], y)
    grid = np.stack([r * np.sin(a), y, r * np.cos(a)], -1)
    tile = tile or TILE.get(mat, 1.0)
    along = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(prof, axis=0), axis=1))])
    big = np.max(prof[:, 0]) * np.radians(sweep)
    turns = max(1, round(big / tile)) if sweep >= 360 else big / tile
    off = np.random.default_rng(seed).random(2)
    uv = np.stack([np.broadcast_to(np.linspace(0, turns, around + 1), r.shape) + off[0], np.repeat(-along[:, None] / tile, around + 1, 1) + off[1]], -1)
    return surface(mesh, mat, grid, uv, sweep >= 360, tint, settle, sharp, flip=True)


def tube(mesh, mat, path, radius, around=8, tint=(1, 1, 1), settle=1.0, caps=True, tile=None):
    """A round bar along a path; `radius` may change along it."""
    path = np.asarray(path, float)
    n = len(path)
    rad = np.broadcast_to(np.asarray(radius, float), n)
    d = unit(np.gradient(path, axis=0))
    side = unit(np.cross(d[0], [0, 1, 0] if abs(d[0][1]) < .9 else [1, 0, 0]))
    rings = []
    for i in range(n):
        side = unit(side - d[i] * np.dot(side, d[i]))
        up = np.cross(d[i], side)
        a = np.linspace(0, 2 * np.pi, around + 1)
        rings.append(path[i] + rad[i] * (np.cos(a)[:, None] * side + np.sin(a)[:, None] * up))
    tile = tile or TILE.get(mat, 1.0)
    along = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    turns = max(1, round(2 * np.pi * rad.max() / tile * 2)) / 1
    uv = np.stack([np.broadcast_to(np.linspace(0, turns, around + 1), (n, around + 1)), np.repeat(along[:, None] / tile, around + 1, 1)], -1)
    surface(mesh, mat, rings, uv, True, tint, settle, 80, flip=True)
    if caps:
        for i, s in ((0, -1), (n - 1, 1)):
            ring = np.array(rings[i])[:-1]
            k = len(ring)
            t = [[0, j, j + 1] if s < 0 else [0, j + 1, j] for j in range(1, k - 1)]
            mesh.add(mat, ring, np.repeat(d[i:i + 1] * s, k, 0), ring[:, [0, 2]] / tile, t, [*tint, settle])
    return mesh


def fix_winding(mesh):
    """Turns triangles round whose corners' normals look the other way."""
    for l in mesh.parts.values():
        for i, (p, n, u, t, c) in enumerate(l):
            f = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
            bad = (f * n[t].sum(1)).sum(1) < 0
            if bad.any(): t = t.copy(); t[bad] = t[bad][:, ::-1]; l[i] = (p, n, u, t, c)
    return mesh


def card(mesh, mat, centre, right, up, cell=None, tint=(1, 1, 1), normal=None, bend=0.0, settle=1.0):
    """A leaf card. `cell` picks (column, row, columns, rows) of the picture."""
    c, r, u = np.asarray(centre, float), np.asarray(right, float), np.asarray(up, float)
    n = unit(np.cross(r, u)) if normal is None else unit(np.asarray(normal, float))
    x, y, w, h = cell or (0, 0, 1, 1)
    f = unit(np.cross(r, u)) * bend
    p = [c - r - u - f, c - u, c + r - u - f, c - r + u - f, c + u, c + r + u - f]
    t = [[(x + a) / w, (y + b) / h] for b in (1, 0) for a in (0, .5, 1)]
    k = np.array([n - unit(r) * .4, n, n + unit(r) * .4] * 2)
    return mesh.add(mat, p, unit(k), t, [[0, 1, 4], [0, 4, 3], [1, 2, 5], [1, 5, 4]], [*tint, settle])


# ---- materials and files ----
def _tex(name, metal=1.0, **more):
    base = f"{name}_base." + ("png" if name == "leaves" else "jpg")
    return dict(textures=(base, f"{name}_orm.jpg", f"{name}_normal.jpg"), metallic=metal, **more)


MATERIALS = {n: _tex(n) for n in ("stone", "flag", "earth", "wood", "bark", "bronze", "iron")}
MATERIALS["leaves"] = _tex("leaves", 0, alphaMode="MASK", alphaCutoff=.42, doubleSided=True)
MATERIALS["glow"] = dict(colour=(1, .62, .30, 1), metallic=0, roughness=.6, emissive=(1, .50, .18), strength=5.0)     # flames and lit panes
MATERIALS["wax"] = dict(colour=(.62, .55, .42, 1), metallic=0, roughness=.45)
MATERIALS["glass"] = dict(colour=(1, 1, 1, 1), metallic=0, roughness=.18, doubleSided=True, emissive=(.16, .16, .16))
MATERIALS["cloth"] = dict(colour=(1, 1, 1, 1), metallic=0, roughness=.92, doubleSided=True)
MATERIALS["blade"] = dict(colour=(1, 1, 1, 1), metallic=0, roughness=.75, alphaMode="MASK", alphaCutoff=.1, doubleSided=True)     # sways
MATERIALS["water"] = dict(colour=(.02, .05, .055, .9), metallic=0, roughness=.05, alphaMode="BLEND")


def write_glb(path, mesh, nodes=None):
    """`nodes` is a list of (name, Mesh) for models with several parts; otherwise everything is one node."""
    blob, views, access, meshes, node_list, mats, mat_at, images, textures = bytearray(), [], [], [], [], [], {}, [], []

    def view(data, target):
        while len(blob) % 4: blob.append(0)
        views.append(dict(buffer=0, byteOffset=len(blob), byteLength=len(data), target=target))
        blob.extend(data)
        return len(views) - 1

    def texture(file):
        for i, im in enumerate(images):
            if im["uri"] == TEX + file: return i
        images.append(dict(uri=TEX + file)); textures.append(dict(source=len(images) - 1, sampler=0))
        return len(images) - 1

    def material(name):
        if name in mat_at: return mat_at[name]
        d = MATERIALS[name]
        m = dict(name=name, pbrMetallicRoughness=dict(baseColorFactor=list(d.get("colour", (1, 1, 1, 1))), metallicFactor=d.get("metallic", 0), roughnessFactor=d.get("roughness", 1.0)))
        if "textures" in d:
            b, o, n = d["textures"]
            m["pbrMetallicRoughness"]["baseColorTexture"] = dict(index=texture(b))
            m["pbrMetallicRoughness"]["metallicRoughnessTexture"] = dict(index=texture(o))
            m["occlusionTexture"] = dict(index=texture(o)); m["normalTexture"] = dict(index=texture(n))
        if "emissive" in d:
            m["emissiveFactor"] = list(d["emissive"])
            if "strength" in d: m["extensions"] = dict(KHR_materials_emissive_strength=dict(emissiveStrength=d["strength"]))
        for k in ("alphaMode", "alphaCutoff", "doubleSided"):
            if k in d: m[k] = d[k]
        mats.append(m)
        mat_at[name] = len(mats) - 1
        return mat_at[name]

    for name, part in nodes or [("mesh", mesh)]:
        prims = []
        for mat, (p, n, u, t, c) in fix_winding(part).merged().items():
            pf = p.astype("<f4")
            nb = np.zeros((len(n), 4), "i1"); nb[:, :3] = np.round(unit(n) * 127)
            cb = np.round(np.clip(c * ([.75, .75, .75, 1] if "textures" in MATERIALS[mat] else 1), 0, 1) * 255).astype("u1")
            keys = np.concatenate([np.ascontiguousarray(pf).view("u1").reshape(len(p), -1), nb.view("u1"), np.ascontiguousarray(u.astype("<f4")).view("u1").reshape(len(p), -1), cb], 1)
            _, first, back = np.unique(np.ascontiguousarray(keys).view(np.dtype((np.void, keys.shape[1]))).ravel(), return_index=True, return_inverse=True)
            t = back.ravel()[t]
            t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]
            pf, nb, uf, cb = pf[first], nb[first], u.astype("<f4")[first], cb[first]
            wide = len(pf) > 65535

            def acc(data, comp, type_, norm=False, **k):
                access.append(dict(bufferView=view(data.tobytes(), 34962), componentType=comp, count=len(data), type=type_, **(dict(normalized=True) if norm else {}), **k))
                return len(access) - 1
            attr = dict(POSITION=acc(pf, 5126, "VEC3", min=[float(x) for x in pf.min(0)], max=[float(x) for x in pf.max(0)]))
            views_before = len(views)
            attr["NORMAL"] = acc(nb, 5120, "VEC3", True); views[views_before]["byteStride"] = 4
            attr["TEXCOORD_0"] = acc(uf, 5126, "VEC2")
            attr["COLOR_0"] = acc(cb, 5121, "VEC4", True)
            i = t.astype("<u4" if wide else "<u2").ravel()
            access.append(dict(bufferView=view(i.tobytes(), 34963), componentType=5125 if wide else 5123, count=len(i), type="SCALAR"))
            prims.append(dict(attributes=attr, indices=len(access) - 1, material=material(mat)))
        meshes.append(dict(primitives=prims))
        node_list.append(dict(name=name, mesh=len(meshes) - 1))
    doc = dict(asset=dict(version="2.0", generator="Voracity tools/knellwater"), extensionsUsed=["KHR_mesh_quantization", "KHR_materials_emissive_strength"], extensionsRequired=["KHR_mesh_quantization"],
               scene=0, scenes=[dict(nodes=list(range(len(node_list))))], nodes=node_list, meshes=meshes, materials=mats, accessors=access, bufferViews=views)
    if images: doc.update(images=images, textures=textures, samplers=[dict(wrapS=10497, wrapT=10497, magFilter=9729, minFilter=9987)])
    while len(blob) % 4: blob.append(0)
    doc["buffers"] = [dict(byteLength=len(blob))]
    j = json.dumps(doc, separators=(",", ":")).encode()
    j += b" " * (-len(j) % 4)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(struct.pack("<III", 0x46546C67, 2, 28 + len(j) + len(blob)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(blob), 0x004E4942) + bytes(blob))
