"""Makes Holgrun's stones: assets/models/holgrun/{boulder,pit_stone,morsel}.glb

    python3 tools/make_boulders.py

A stone is a block cut by planes and split into cells, one bone each, so that it can rise, crumble and burst.
The textures are the stones of the arena (assets/models/tex). Needs numpy and scipy.
"""
import json
import struct
from pathlib import Path

import numpy as np
from scipy.spatial import ConvexHull, HalfspaceIntersection

OUT = Path(__file__).resolve().parent.parent / "assets/models/holgrun"
FPS = 30


def unit(v):
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def noise(p, seed):
    """A smooth field of vectors; both sides of a cut see the same one, so that the cells fit together."""
    rng = np.random.default_rng(seed)
    out = np.zeros_like(p)
    for scale, much in ((2.3, .5), (5.1, .27), (10.7, .15), (19, .08)):
        for _ in range(5):
            out += much / 3 * np.sin(p @ (unit(rng.normal(size=3)) * scale) + rng.uniform(0, 6.28))[:, None] * unit(rng.normal(size=3))
    return out


def polygons(planes, inside):
    """The faces of the solid behind all planes (n, d with n·x + d <= 0): (index of the plane, corners in order)."""
    points = HalfspaceIntersection(planes, inside).intersections
    points = points[np.isfinite(points).all(1)]
    for i, plane in enumerate(planes):
        on = np.unique(points[np.abs(points @ plane[:3] + plane[3]) < 1e-6].round(7), axis=0)
        if len(on) < 3:
            continue
        x = unit(np.cross(plane[:3], [.31, .87, .39]))
        y = np.cross(plane[:3], x)
        q = on - on.mean(0)
        yield i, on[np.argsort(np.arctan2(q @ y, q @ x))]


def fill(corners, edge):
    """Triangles no longer than `edge`, the same along a border from both sides."""
    middle = corners.mean(0)
    todo = [np.array([middle, corners[i], corners[(i + 1) % len(corners)]]) for i in range(len(corners))]
    done = []
    while todo:
        t = todo.pop()
        sides = [np.linalg.norm(t[i] - t[(i + 1) % 3]) for i in range(3)]
        i = int(np.argmax(sides))
        if sides[i] <= edge:
            done.append(t)
            continue
        a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]
        m = (a + b) / 2
        todo += [np.array([a, m, c]), np.array([m, b, c])]
    return done


def stone(size, seed, cuts, cells, edge=.13, rough=.075, round_=.38, tint=(.61, .56, .49)):
    """size: half the width, height and depth. Returns the vertices, each with its cell, and the middles of the cells."""
    rng = np.random.default_rng(seed)
    size = np.array(size)
    middle = np.array([0, size[1] * .8, 0])
    normals = unit(rng.normal(size=(cuts * 6, 3)))
    chosen = [normals[0]]
    while len(chosen) < cuts:            # spread out, so that no side stays round
        chosen.append(max(normals, key=lambda n: -max(n @ c for c in chosen)))
    chosen = np.array(chosen)
    reach = np.linalg.norm(chosen * size, axis=1) * rng.uniform(.84, 1.0, cuts)
    outer = np.c_[chosen, -reach - chosen @ middle]
    seeds = middle + unit(rng.normal(size=(cells, 3))) * size * rng.uniform(.35, .62, (cells, 1)) if cells > 1 else middle[None]
    for _ in range(12):                  # the cells push each other apart until they are about the same size
        if cells > 1:
            d = seeds[:, None] - seeds[None]
            seeds = seeds + (d / (np.linalg.norm(d, axis=2, keepdims=True) ** 3 + 1e-3)).sum(1) * .004
            seeds = middle + (seeds - middle) * np.minimum(1, .66 / np.linalg.norm((seeds - middle) / size, axis=1))[:, None]
    P, N, C, B = [], [], [], []
    for c, s in enumerate(seeds):
        between = [np.r_[unit(o - s), -unit(o - s) @ ((o + s) / 2)] for i, o in enumerate(seeds) if i != c]
        planes = np.vstack([outer] + ([between] if between else []))
        tris, inner = [], []
        for face, corners in polygons(planes, s):
            for t in fill(corners, edge):
                if np.cross(t[1] - t[0], t[2] - t[0]) @ planes[face][:3] < 0:
                    t = t[::-1]
                tris.append(t), inner.append(face >= len(outer))
        p = np.array(tris).reshape(-1, 3)
        q = (p - middle) / size
        far = np.linalg.norm(q, axis=1, keepdims=True)
        p = middle + (p - middle) * (1 - round_ + round_ * np.minimum(1.25, .93 / np.maximum(far, .3))) ** np.clip(far * 1.6 - .5, 0, 1)
        p += noise(p, seed + 100) * rough
        t = p.reshape(-1, 3, 3)
        flat = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
        area = np.linalg.norm(flat, axis=1, keepdims=True)
        flat = flat / np.maximum(area, 1e-9)
        # smooth over gentle edges only
        key = np.unique(p.round(4), axis=0, return_inverse=True)[1].reshape(-1)
        own = np.repeat(flat, 3, 0)
        n = np.zeros_like(p)
        order = np.argsort(key)
        for group in np.split(order, np.flatnonzero(np.diff(key[order])) + 1):
            near = own[group] @ own[group].T > .80
            n[group] = near @ (own[group] * area[group // 3])
        shade = np.repeat(np.where(inner, 1.16, 1.0), 3)[:, None] * np.array(tint)
        low = np.clip(1 - p[:, 1:2] / (size[1] * .75), 0, 1) ** 1.5
        shade = shade * (1 - low * np.array([.42, .50, .58]))        # earth still sticks to it
        P.append(p), N.append(unit(n + 1e-9)), C.append(np.clip(shade, 0, 1)), B.append(np.full(len(p), c))
    return np.vstack(P), np.vstack(N), np.vstack(C), np.concatenate(B), seeds


def turned(axis, angle):
    axis = unit(np.asarray(axis, float))
    return np.r_[axis * np.sin(angle / 2), np.cos(angle / 2)]


def write(path, solid, clips):
    P, N, C, B, seeds = solid
    side = np.argmax(np.abs(np.repeat(np.cross(P[1::3] - P[::3], P[2::3] - P[::3]), 3, 0)), 1)
    U = np.where((side == 0)[:, None], P[:, [2, 1]], np.where((side == 1)[:, None], P[:, [0, 2]], P[:, [0, 1]])) * .62
    whole = np.c_[P, N, U, C, B].astype(np.float32).round(5)
    v, index = np.unique(whole, axis=0, return_inverse=True)
    data, views, accessors = bytearray(), [], []

    def add(a, kind, bounds=False):
        while len(data) % 4:
            data.append(0)
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": a.nbytes})
        data.extend(a.tobytes())
        types = {"float32": 5126, "uint16": 5123, "uint32": 5125, "uint8": 5121}
        accessors.append({"bufferView": len(views) - 1, "componentType": types[a.dtype.name], "count": len(a), "type": kind})
        if bounds:
            accessors[-1] |= {"min": np.atleast_1d(a.min(0)).tolist(), "max": np.atleast_1d(a.max(0)).tolist()}
        return len(accessors) - 1

    attributes = {"POSITION": add(v[:, :3], "VEC3", True), "NORMAL": add(v[:, 3:6], "VEC3"), "TEXCOORD_0": add(v[:, 6:8], "VEC2"), "COLOR_0": add(v[:, 8:11], "VEC3")}
    j = {
        "asset": {"version": "2.0", "generator": "tools/make_boulders.py"}, "scene": 0,
        "materials": [{"name": "stone", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 1}}, "occlusionTexture": {"index": 1}, "normalTexture": {"index": 2}}],
        "textures": [{"source": i, "sampler": 0} for i in range(3)], "samplers": [{"wrapS": 10497, "wrapT": 10497, "magFilter": 9729, "minFilter": 9987}],
        "images": [{"uri": f"../tex/stone_{k}.jpg"} for k in ("base", "orm", "normal")],
    }
    if clips:
        n = len(seeds)
        attributes["JOINTS_0"] = add(np.c_[v[:, 11] + 1, np.zeros((len(v), 3))].astype(np.uint8), "VEC4")
        attributes["WEIGHTS_0"] = add(np.tile(np.array([1, 0, 0, 0], np.float32), (len(v), 1)), "VEC4")
        bind = np.tile(np.eye(4, dtype=np.float32), (n + 1, 1, 1))
        bind[1:, 3, :3] = -seeds                        # by columns
        j["skins"] = [{"joints": list(range(1, n + 2)), "skeleton": 1, "inverseBindMatrices": add(bind.reshape(-1, 16), "MAT4")}]
        j["nodes"] = [{"name": "stone", "mesh": 0, "skin": 0}, {"name": "root", "children": list(range(2, n + 2))}]
        j["nodes"] += [{"name": f"cell{i}", "translation": s.tolist()} for i, s in enumerate(seeds)]
        j["scenes"] = [{"nodes": [0, 1]}]
        j["animations"] = []
        for name, (times, tracks) in clips.items():
            when = add(np.asarray(times, np.float32), "SCALAR", True)
            a = {"name": name, "channels": [], "samplers": []}
            for node, move, turn in tracks:
                for path_, values, kind in (("translation", move, "VEC3"), ("rotation", turn, "VEC4")):
                    a["samplers"].append({"input": when, "output": add(np.asarray(values, np.float32), kind), "interpolation": "LINEAR"})
                    a["channels"].append({"sampler": len(a["samplers"]) - 1, "target": {"node": node, "path": path_}})
            j["animations"].append(a)
    else:
        j["nodes"], j["scenes"] = [{"name": "stone", "mesh": 0}], [{"nodes": [0]}]
    j["meshes"] = [{"primitives": [{"attributes": attributes, "indices": add(index.reshape(-1).astype(np.uint32), "SCALAR"), "material": 0}]}]
    while len(data) % 4:
        data.append(0)
    j |= {"bufferViews": views, "accessors": accessors, "buffers": [{"byteLength": len(data)}]}
    text = json.dumps(j, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    path.write_bytes(struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(data)) + struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(data), 0x4E4942) + bytes(data))
    print(path.name, len(v), "vertices", len(index) // 3, "triangles", f"{path.stat().st_size / 1e6:.2f} MB")


def fall(solid, seconds, seed, out, up, spin, late=0.):
    """The cells come apart: thrown out and up, down again, one low bounce, and there they lie."""
    P, B, seeds = solid[0], solid[3], solid[4]
    rng = np.random.default_rng(seed)
    times = np.arange(0, seconds + 1e-6, 1 / FPS)
    middle = seeds.mean(0)
    tracks = [(1, np.zeros((len(times), 3)), np.tile([0, 0, 0, 1.], (len(times), 1)))]
    for c, s in enumerate(seeds):
        rest = max(.05, .55 * float(np.min(np.ptp(P[B == c], axis=0))) / 2)
        away = (s - middle) * [1, 0, 1]
        away = away / max(.15, np.linalg.norm(away)) + rng.normal(size=3) * [.25, 0, .25]
        speed = away * out * rng.uniform(.7, 1.3) + [0, up * rng.uniform(.6, 1.3) + .8 * up * (s[1] - middle[1]), 0]
        axis, rate, angle = unit(np.cross([0, 1, 0], away) + rng.normal(size=3) * .3), spin * rng.uniform(.6, 1.3), 0.
        wait, at, move, turn = late * rng.uniform(0, 1) * (s[1] > middle[1]), s.copy(), [], []
        for t in times:
            move.append(at.copy()), turn.append(turned(axis, angle))
            for _ in range(8):
                h = 1 / FPS / 8
                if t < wait:
                    continue
                speed[1] -= 13 * h
                at = at + speed * h
                angle += rate * h
                if at[1] < rest and speed[1] < 0:
                    at[1] = rest
                    speed = speed * [.55, -.24, .55] if speed[1] < -1 else speed * [.9, 0, .9]
                    rate *= .5 if speed[1] else .85
        tracks.append((c + 2, move, turn))
    return times, tracks


def rise(seconds, deep, over, lean):
    times = np.arange(0, seconds + 1e-6, 1 / FPS / 2)
    u = times / times[-1]
    high = np.where(u < .7, -deep * (1 - np.clip(u / .7, 0, 1)) ** 2 + over * np.clip(u / .7, 0, 1) ** 3, over * (1 - np.clip((u - .7) / .3, 0, 1) ** 2))
    return times, [(1, np.c_[0 * u, high, 0 * u], [turned([1, 0, .4], lean * (1 - x) ** 2) for x in u])]


def still():
    return [0, 1], [(1, np.zeros((2, 3)), np.tile([0, 0, 0, 1.], (2, 1)))]


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    boulder = stone((.80, .74, .80), 11, 17, 9)
    write(OUT / "boulder.glb", boulder, {"arm": rise(.25, 1.5, .10, .5), "idle": still(), "expire": fall(boulder, .7, 5, .9, .2, 2.2, .15), "destroyed": fall(boulder, .8, 6, 3.6, 2.6, 8)})
    tall = stone((.66, 1.20, .60), 29, 15, 8, rough=.09, round_=.22)
    write(OUT / "pit_stone.glb", tall, {"arm": rise(.3, 2.4, .16, .3), "idle": still(), "expire": fall(tall, .8, 7, .8, .1, 2, .2), "destroyed": fall(tall, .8, 8, 3.4, 2.4, 7)})
    write(OUT / "morsel.glb", stone((.17, .16, .15), 5, 12, 1, edge=.07, rough=.02), None)


if __name__ == "__main__":
    main()
