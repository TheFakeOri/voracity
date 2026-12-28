#!/usr/bin/env python3
"""Gives the fighters' models eyelids, so that they can blink. Changes the .glb files in assets/models in place.
Usage: python tools/make_lids.py [ID ...]
Run it once after tools/import_models.py has made a model anew; a model that already has eyelids is left alone. Needs numpy.

Every eye gets joints below the head, lid.L and lid.R, and the clip "Blink" says how they go from open eyes to shut ones. The game takes that
clip out of the list and shows as much of it as Instance::blink says. There are three ways to a lid, see EYES:
  skin     the face has an eyeball and skin around it: the skin above the eye goes down around the eyeball, with its lashes
  slide    the eye is only painted on: a patch of skin slides down in front of it, out of the brow or the helmet above
  shell    the eyeball sticks out: a bowl around it turns down from above
"""
import json, pathlib, struct, sys
import numpy as np

MODELS = pathlib.Path(__file__).resolve().parent.parent / "assets" / "models"
# All positions are metres in the model's space, x to the fighter's left, y up, z forward. One entry stands for both eyes: x changes its sign.
EYES = {
    # lift: how far a lid turns up on its way down, in radians, more = brighter; longest: edges of the skin around the eye that are longer than this are halved, for faces made of few triangles
    "grudge": {"file": "grudge.glb", "kind": "skin", "at": [[-.026, 1.757], [.036, 1.757]], "over": .16, "grow": 1.05},
    "halden": {"file": "halden/halden.glb", "kind": "skin", "at": [[-.031, 1.681], [.030, 1.681]]},
    "hask": {"file": "hask/hask.glb", "kind": "skin", "at": [[-.029, 1.697], [.029, 1.697]], "longest": .006, "over": .1, "grow": 1.04},
    "tack": {"file": "tack/tack.glb", "kind": "skin", "at": [[-.033, 1.734], [.032, 1.734]], "longest": .005, "over": .1, "grow": 1.03, "lift": 1},
    "pell": {"file": "pell/pell.glb", "kind": "skin", "at": [[-.032, 1.787], [.032, 1.787]]},
    "ismene": {"file": "ismene/ismene.glb", "kind": "skin", "at": [[-.031, 1.624], [.031, 1.624]]},
    "orsin": {"file": "orsin/orsin.glb", "kind": "skin", "at": [[-.032, 1.738], [.032, 1.738]]},
    # top, foot: the outline of the lid, for the eye at the left; before: how far it stands in front of the eye; up: from there to where it waits; out: how far it swings forward on its way; like: whose skin it takes;
    # z: how deep the eye lies, and how much that may differ
    "orrek": {"file": "hero.glb", "kind": "slide", "at": [[.037, 1.795], [-.037, 1.795]], "before": .005, "up": .022, "out": 0, "like": [.003, 1.772], "fine": .15, "z": [.039, .010],
              "top": [[.016, 1.796], [.032, 1.803], [.056, 1.809]], "foot": [[.016, 1.785], [.034, 1.780], [.058, 1.787]]},
    "holgrun": {"file": "rival.glb", "kind": "slide", "at": [[.050, 1.907], [-.050, 1.907]], "before": .004, "up": .026, "out": .004, "like": [.052, 1.870], "fine": 1, "z": [.118, .015],
                "top": [[.028, 1.911], [.050, 1.920], [.074, 1.915]], "foot": [[.028, 1.901], [.050, 1.895], [.074, 1.903]]},
    # turn: how far the bowl turns back over the eyeball
    "vorago": {"file": "vorago/vorago.glb", "kind": "shell", "at": [[.230, .738, .355], [-.230, .738, .355]], "turn": 2.2, "like": [.290, .800, .45]},
    "paradox": {"file": "paradox/paradox.glb", "kind": "skin", "at": [[-.032, 1.758], [.032, 1.758]]},
    "maud": {"file": "maud/maud.glb", "kind": "skin", "at": [[-.031, 1.622], [.031, 1.622]]},
}
TYPES = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


class Glb:
    def __init__(self, path):
        data = path.read_bytes()
        n = struct.unpack_from("<I", data, 12)[0]
        self.g = json.loads(data[20:20 + n])
        blob = data[20 + n + 8:]
        self.views = [blob[v.get("byteOffset", 0):][:v["byteLength"]] for v in self.g["bufferViews"]]

    def read(self, i):
        a = self.g["accessors"][i]
        dt, k = np.dtype(TYPES[a["componentType"]]), WIDTH[a["type"]]
        step = self.g["bufferViews"][a["bufferView"]].get("byteStride", 0) or dt.itemsize * k
        raw = np.frombuffer(self.views[a["bufferView"]], np.uint8)[a.get("byteOffset", 0):]
        return np.lib.stride_tricks.as_strided(raw, (a["count"], dt.itemsize * k), (step, 1)).copy().view(dt)

    def write(self, values, kind, like=None, target=None):
        """A new accessor. like: the one it takes the place of."""
        a = {k: v for k, v in (self.g["accessors"][like] if like is not None else {}).items() if k in ("componentType", "normalized", "name")}
        a.setdefault("componentType", next(c for c, t in TYPES.items() if np.dtype(t) == values.dtype))
        values = np.asarray(values, TYPES[a["componentType"]])
        a.update(bufferView=len(self.views), count=len(values), type=kind)
        if like is None or "min" in self.g["accessors"][like]:
            a.update(min=values.min(0).tolist(), max=values.max(0).tolist())
        self.views.append(values.tobytes())
        self.g["bufferViews"].append({"buffer": 0, "byteLength": len(self.views[-1])} | ({"target": target} if target else {}))
        self.g["accessors"].append(a)
        return len(self.g["accessors"]) - 1

    def save(self, path):
        """Leaves out whatever nothing refers to any more."""
        g, used = self.g, {}
        def keep(holder, key):
            holder[key] = used.setdefault(holder[key], len(used))
        for m in g["meshes"]:
            for p in m["primitives"]:
                for k in p["attributes"]:
                    keep(p["attributes"], k)
                if "indices" in p:
                    keep(p, "indices")
        for s in g.get("skins", []):
            keep(s, "inverseBindMatrices")
        for a in g.get("animations", []):
            for s in a["samplers"]:
                keep(s, "input"), keep(s, "output")
        g["accessors"] = [g["accessors"][i] for i in used]
        views, used = g["bufferViews"], {}
        for holder in g["accessors"] + [i for i in g.get("images", []) if "bufferView" in i]:
            keep(holder, "bufferView")
        out, g["bufferViews"] = bytearray(), []
        for i in used:
            out += b"\0" * (-len(out) % 4)
            g["bufferViews"].append({**views[i], "buffer": 0, "byteOffset": len(out), "byteLength": len(self.views[i])})
            out += self.views[i]
        out += b"\0" * (-len(out) % 4)
        g["buffers"] = [{"byteLength": len(out)}]
        text = json.dumps(g, separators=(",", ":"), ensure_ascii=False).encode()
        text += b" " * (-len(text) % 4)
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(out)) + struct.pack("<I4s", len(text), b"JSON") + text
                         + struct.pack("<I4s", len(out), b"BIN\0") + out)

    def places(self):
        """Where every node is at rest."""
        nodes = self.g["nodes"]
        parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
        done = {}
        def at(i):
            if i not in done:
                n = nodes[i]
                own = np.array(n["matrix"], float).reshape(4, 4).T if "matrix" in n else trs(n.get("translation", [0, 0, 0]), n.get("rotation", [0, 0, 0, 1]), n.get("scale", [1, 1, 1]))
                done[i] = at(parent[i]) @ own if i in parent else own
            return done[i]
        return [at(i) for i in range(len(nodes))]


def trs(t, r, s):
    x, y, z, w = r
    m = np.eye(4)
    m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                          [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * np.array(s, float)
    m[:3, 3] = t
    return m


def parts(m):
    """Translation, rotation and scale of a matrix."""
    s = np.linalg.norm(m[:3, :3], axis=0)
    r = m[:3, :3] / s
    w = np.sqrt(max(0, 1 + np.trace(r))) / 2
    if w > 1e-3:
        q = [(r[2, 1] - r[1, 2]) / (4 * w), (r[0, 2] - r[2, 0]) / (4 * w), (r[1, 0] - r[0, 1]) / (4 * w), w]
    else:
        values, vectors = np.linalg.eigh(r + r.T)
        q = [*vectors[:, 2], 0]
    return m[:3, 3], np.array(q) / np.linalg.norm(q), s


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


class Model:
    """One primitive after another as plain arrays, with the vertices where they are at rest."""
    def __init__(self, path):
        self.path, self.glb = path, Glb(path)
        g = self.g = self.glb.g
        self.places = self.glb.places()
        self.skin = g["skins"][0]
        self.head = next(i for i in self.skin["joints"] if g["nodes"][i].get("name") == "head")
        self.binds = list(self.glb.read(self.skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float))
        self.prims = []
        for i, m in enumerate(g["meshes"]):
            for p in m["primitives"]:
                a = {k: self.glb.read(v) for k, v in p["attributes"].items()}
                self.prims.append({"p": p, "a": a, "tris": self.glb.read(p["indices"]).reshape(-1, 3).astype(int), "new": False})
                self.prims[-1]["at"] = self.where(self.prims[-1])
        self.lids = None                        # the part that patch() adds to
        self.keys = []                          # (node, its matrices below the head while the eyes shut)

    def weights(self, q):
        w = q["a"]["WEIGHTS_0"].astype(float)
        return w / np.maximum(w.sum(1, keepdims=True), 1e-9)

    def where(self, q):
        """Vertices at rest, in the model's space."""
        moves = np.stack([self.places[j] @ b for j, b in zip(self.skin["joints"], self.binds)])
        at = np.c_[q["a"]["POSITION"], np.ones(len(q["a"]["POSITION"]))]
        return np.einsum("nk,nkij,nj->ni", self.weights(q), moves[q["a"]["JOINTS_0"].astype(int)], at)[:, :3]

    def joint(self, name, rest, keys, made=None):
        """A new joint below the head. keys: where it goes from `rest` as the eye shuts. made: where it is when the vertices bound to it are where the file has them, `rest` if left out."""
        nodes, below = self.g["nodes"], np.linalg.inv(self.places[self.head])
        t, r, s = parts(below @ rest)
        nodes.append({"name": name, "translation": t.tolist(), "rotation": r.tolist(), "scale": s.tolist()})
        nodes[self.head].setdefault("children", []).append(len(nodes) - 1)
        self.places.append(rest)
        self.skin["joints"].append(len(nodes) - 1)
        self.binds.append(np.linalg.inv(rest if made is None else made) @ self.places[self.head] @ self.binds[self.skin["joints"].index(self.head)])
        self.keys.append((len(nodes) - 1, [below @ k for k in keys]))
        return len(self.skin["joints"]) - 1

    def bind(self, q, joints, shares):
        """Lets `joints` move the vertices by `shares`, one column each, and takes that from the joints they hung on."""
        old = self.weights(q)
        free = 4 - len(joints)
        order = np.argsort(-old, 1)[:, :free]
        w = np.take_along_axis(old, order, 1)
        w *= (1 - shares.sum(1, keepdims=True)) / np.maximum(w.sum(1, keepdims=True), 1e-9)
        j = np.take_along_axis(q["a"]["JOINTS_0"].astype(int), order, 1)
        touched = shares.sum(1) > 1e-4
        nj, nw = q["a"]["JOINTS_0"].astype("<u2"), old.astype("<f4")
        nj[touched] = np.c_[j, np.tile(joints, (len(j), 1))][touched]
        nw[touched] = np.c_[w, shares][touched]
        q["a"]["JOINTS_0"], q["a"]["WEIGHTS_0"], q["new"] = nj, nw, True

    def patch(self, q, at, tris, joint, like, fine=1):
        """Adds a piece of skin at `at` that hangs on one joint. It is a part of its own, or else the game would simplify the rest of the model differently. Its texture is that around the point `like`, as if it had been moved from there.
        fine: how much of it, for places where something else is close by."""
        a = q["a"]
        root = int(np.argmin(np.linalg.norm(q["at"] - like, axis=1)))
        around = {root}
        for _ in range(3):                      # neighbours in the same piece of the texture
            around |= set(q["tris"][np.isin(q["tris"], list(around)).any(1)].ravel().tolist())
        around = np.array(sorted(around))
        sides = np.linalg.svd(q["at"][around] - q["at"][around].mean(0))[2][:2]       # the two directions the skin goes there
        away = (q["at"][around] - q["at"][root]) @ sides.T
        uv = a["TEXCOORD_0"].astype(float)
        slope = np.linalg.lstsq(away, uv[around] - uv[root], rcond=None)[0]
        flat = np.linalg.svd(at - at.mean(0))[2][:2]
        reach = np.abs(away).max()
        own = (at - at.mean(0)) @ flat.T
        own *= min(1, .8 * reach / np.abs(own).max()) * fine
        normal = np.zeros_like(at)
        for k in range(3):
            np.add.at(normal, tris[:, k], np.cross(at[tris[:, 1]] - at[tris[:, 0]], at[tris[:, 2]] - at[tris[:, 0]]))
        normal /= np.linalg.norm(normal, axis=1, keepdims=True)
        base = np.linalg.inv(self.places[self.head] @ self.binds[self.skin["joints"].index(self.head)])
        back = base[:3, :3] / np.linalg.norm(base[:3, 0])
        values = {"POSITION": (np.c_[at, np.ones(len(at))] @ base.T)[:, :3], "NORMAL": normal @ back.T, "TEXCOORD_0": uv[root] + own @ slope,
                  "JOINTS_0": np.tile([joint, 0, 0, 0], (len(at), 1)), "WEIGHTS_0": np.tile([1., 0, 0, 0], (len(at), 1))}
        own = {k: values.get(k, np.repeat(v[root:root + 1], len(at), 0)).astype({"WEIGHTS_0": "<f4", "JOINTS_0": "<u2"}.get(k, v.dtype)) for k, v in a.items()}
        if self.lids is None:
            p = {**q["p"], "attributes": dict(q["p"]["attributes"])}
            next(m for m in self.g["meshes"] if any(k is q["p"] for k in m["primitives"]))["primitives"].append(p)
            self.lids = {"p": p, "a": own, "at": at, "tris": tris, "new": True}
            self.prims.append(self.lids)
        else:
            l, n = self.lids, len(self.lids["at"])
            l["a"] = {k: np.concatenate([v, own[k]]) for k, v in l["a"].items()}
            l["at"], l["tris"] = np.concatenate([l["at"], at]), np.concatenate([l["tris"], tris + n])

    def save(self):
        glb, g = self.glb, self.g
        for q in self.prims:
            if not q["new"]:
                continue
            for k, v in q["a"].items():
                kind = {1: "SCALAR", 2: "VEC2", 3: "VEC3", 4: "VEC4"}[v.shape[1]]
                bound = k in ("JOINTS_0", "WEIGHTS_0")
                q["p"]["attributes"][k] = glb.write(v, kind, None if bound else q["p"]["attributes"][k], 34962)
                if bound:
                    glb.g["accessors"][-1].pop("min"), glb.g["accessors"][-1].pop("max")
            flat = q["tris"].reshape(-1, 1)
            q["p"]["indices"] = glb.write(flat.astype("<u2" if flat.max() < 65535 else "<u4"), "SCALAR", None, 34963)
        self.skin["inverseBindMatrices"] = glb.write(np.stack(self.binds).transpose(0, 2, 1).reshape(-1, 16).astype("<f4"), "MAT4")
        clip = {"name": "Blink", "samplers": [], "channels": []}
        times = {n: glb.write(np.linspace(0, .1, n + 1).astype("<f4")[:, None], "SCALAR") for n in {len(k) for _, k in self.keys}}
        for node, keys in self.keys:
            n = g["nodes"][node]
            for path, *values in zip(("translation", "rotation", "scale"), *map(parts, keys)):
                clip["channels"].append({"sampler": len(clip["samplers"]), "target": {"node": node, "path": path}})
                clip["samplers"].append({"input": times[len(keys)], "output": glb.write(np.array([n[path], *values], "<f4"), "VEC4" if path == "rotation" else "VEC3"), "interpolation": "LINEAR"})
        g.setdefault("animations", []).append(clip)
        glb.save(self.path)


def islands(at, tris):
    """Which vertices hang together, where those at the same place count as one. Returns the welded triangles too."""
    _, weld = np.unique(np.round(at, 5), axis=0, return_inverse=True)
    weld = weld.ravel()
    t = weld[tris]
    root = np.arange(weld.max() + 1)
    while True:
        low = root[t].min(1)
        new = root.copy()
        for k in range(3):
            np.minimum.at(new, t[:, k], low)
        new = new[new]
        if (new == root).all():
            return root[weld]
        root = new


def picture(tris, x0, y0, half, size):
    """Depth of the nearest surface that faces forward, seen from the front."""
    out = np.full((size, size), -np.inf)
    px = (tris[:, :, :2] - [x0 - half, y0 - half]) * size / (2 * half)
    for p, z in zip(px, tris[:, :, 2]):
        area = (p[1, 0] - p[0, 0]) * (p[2, 1] - p[0, 1]) - (p[2, 0] - p[0, 0]) * (p[1, 1] - p[0, 1])
        lo, hi = np.maximum(np.floor(p.min(0)).astype(int), 0), np.minimum(np.ceil(p.max(0)).astype(int) + 1, size)
        if area <= 1e-9 or (hi <= lo).any():
            continue
        y, x = np.mgrid[lo[1]:hi[1], lo[0]:hi[0]] + .5
        b = ((p[2, 0] - p[1, 0]) * (y - p[1, 1]) - (p[2, 1] - p[1, 1]) * (x - p[1, 0])) / area
        c = ((p[0, 0] - p[2, 0]) * (y - p[2, 1]) - (p[0, 1] - p[2, 1]) * (x - p[2, 0])) / area
        a = 1 - b - c
        inside = (a >= -1e-6) & (b >= -1e-6) & (c >= -1e-6)
        part = out[lo[1]:hi[1], lo[0]:hi[0]]
        # b weighs corner 0, c corner 1, a corner 2
        part[inside] = np.maximum(part, b * z[0] + c * z[1] + a * z[2])[inside]
    return out


def split(q, near, longest):
    """Halves the edges near an eye that are longer than that, in every triangle that has them, so no gaps open."""
    for _ in range(3):
        at, tris = q["at"], q["tris"]
        _, weld = np.unique(np.round(at, 5), axis=0, return_inverse=True)
        weld = weld.ravel()
        cut = np.zeros(tris.shape, bool)
        for k in range(3):
            a, b = at[tris[:, k]], at[tris[:, (k + 1) % 3]]
            cut[:, k] = near((a + b) / 2) & (np.linalg.norm(a - b, axis=1) > longest)
        if not cut.any():
            return
        middle, more, out = {}, [], []
        def between(i, j):
            key = (min(i, j), max(i, j))
            if key not in middle:
                middle[key] = len(at) + len(more)
                more.append(key)
            return middle[key]
        for t, c in zip(tris, cut):
            if not c.any():
                out.append(t)
                continue
            n = int(c.sum())
            k = int(np.argmax(c)) if n == 1 else int(np.argmin(c)) + 1 if n == 2 else 0      # with two cuts, turn so that the whole edge comes last
            a, b, d = t[k % 3], t[(k + 1) % 3], t[(k + 2) % 3]
            ab = between(a, b)
            if n == 1:
                out += [(a, ab, d), (ab, b, d)]
                continue
            bd = between(b, d)
            if n == 2:
                out += [(ab, b, bd), (a, ab, bd), (a, bd, d)]
                continue
            da = between(d, a)
            out += [(a, ab, da), (ab, b, bd), (da, bd, d), (ab, bd, da)]
        pairs = np.array(more)
        for name, v in q["a"].items():
            if name == "JOINTS_0":
                new = v[pairs[:, 0]]
            elif name == "WEIGHTS_0":
                new = v[pairs[:, 0]]
            else:
                new = (v[pairs[:, 0]].astype(float) + v[pairs[:, 1]]) / 2
                if name in ("NORMAL", "TANGENT"):
                    new[:, :3] /= np.maximum(np.linalg.norm(new[:, :3], axis=1, keepdims=True), 1e-9)
                if name == "TANGENT":
                    new[:, 3] = v[pairs[:, 0], 3]
            q["a"][name] = np.concatenate([v, new.astype(v.dtype)])
        q["at"] = np.concatenate([at, (at[pairs[:, 0]] + at[pairs[:, 1]]) / 2])
        q["tris"], q["new"] = np.array(out, int), True


def skin_lid(m, side, x0, y0, opt):
    size, half = 240, .024
    # The eyeball is the round thing at that place, the face the largest thing around it.
    ball = face = None
    for q in m.prims:
        q["island"] = islands(q["at"], q["tris"])
        near = np.abs(q["at"] - [x0, y0, 0])[:, :2].max(1) < .03
        near &= q["at"][:, 2] > 0
        for i in np.unique(q["island"][near]):
            of = q["island"] == i
            lo, hi = q["at"][of].min(0), q["at"][of].max(0)
            if np.abs((lo + hi)[:2] / 2 - [x0, y0]).max() < .003 and .029 < (hi - lo)[:2].min() and (hi - lo).max() < .039:
                ball = (q, i, lo, hi)
            count = int((of & near).sum())
            if (hi - lo).max() > .1 and (face is None or count > face[2]):
                face = (q, i, count)
    if not ball or not face:
        sys.exit(f"{m.path.name}: no {'eyeball' if not ball else 'face'} at {x0}, {y0}")
    q, lo, hi = ball[0], ball[2], ball[3]
    pupil = int(np.argmax(q["island"] == ball[1]))
    r = (hi - lo)[:2].mean() / 2
    c = np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, hi[2] - r])
    f, one = face[0], int(np.argmax(face[0]["island"] == face[1]))              # a vertex of it: splitting only adds more at the end
    if "longest" in opt:
        split(f, lambda p: (np.linalg.norm(p - c, axis=1) < 1.4 * r) & (p[:, 2] > c[2]) & (p[:, 1] > c[1]), opt["longest"])
    f["island"] = islands(f["at"], f["tris"])
    skin = f["island"] == f["island"][one]
    white = q["island"][pupil]

    # How far the eye is open, column by column. Angles are around the line through the middle of the eyeball from side to side.
    eye_tris = q["at"][q["tris"][q["island"][q["tris"][:, 0]] == white]]
    skin_tris = f["at"][f["tris"][skin[f["tris"][:, 0]]]]
    seen = picture(eye_tris, c[0], c[1], half, size)
    open_ = (seen > c[2] + .4 * r) & (seen > picture(skin_tris[np.linalg.norm(skin_tris.mean(1) - c, axis=1) < .06], c[0], c[1], half, size))
    xs = (np.arange(size) + .5) / size * 2 * half - half
    up, down, across = [], [], []
    for k in range(size):
        rows = np.where(open_[:, k])[0]
        if len(rows) < 2:
            continue
        rows = max(np.split(rows, np.where(np.diff(rows) > 1)[0] + 1), key=len)
        across.append(xs[k])
        for row, into in ((rows[-1], up), (rows[0], down)):
            into.append(np.arctan2(xs[row], seen[row, k] - c[2]))
    across, up, down = map(np.array, (across, up, down))
    def lid(at):
        """The angle each vertex goes down by when the eye shuts."""
        p = at - c
        phi = np.arctan2(p[:, 1], p[:, 2])
        top, foot = np.interp(p[:, 0], across, up), np.interp(p[:, 0], across, down)
        gap = np.where((p[:, 0] > across[0]) & (p[:, 0] < across[-1]), top - foot, 0)
        gap = gap + opt.get("over", .05) * np.minimum(1, gap / .2)
        fold = np.maximum(0, phi - top) / opt.get("reach", .6)                      # 0 at the edge of the lid, 1 where the skin stays where it is
        share = 1 - smooth(fold)
        share *= 1 - smooth((np.linalg.norm(p, axis=1) / r - 1.12) / .4)             # skin that isn't on the eyeball, such as the brow, stays as well
        inward = np.minimum(p[:, 0] - across[0], across[-1] - p[:, 0]) / (across[-1] - across[0])
        share *= 1 - smooth(fold / .35) * (1 - smooth(inward / .35))                 # narrower towards the brow, or the skin would tear at the corners
        share[(phi < (top * .55 + foot * .45)) | (np.linalg.norm(p, axis=1) > 2.4 * r) | (p[:, 2] < 0)] = 0
        return gap * share
    most = (up - down).max() + opt.get("over", .05)
    turned = []                                 # (primitive, how far each of its vertices goes, which are lashes)
    for q2 in m.prims:
        close = np.linalg.norm(q2["at"] - c, axis=1) < 2.4 * r
        if not close.any():
            continue
        q2["island"] = islands(q2["at"], q2["tris"])
        angle, lash = np.zeros(len(q2["at"])), np.zeros(len(q2["at"]), bool)
        for i in np.unique(q2["island"][close]):
            if q2 is ball[0] and i == white:
                continue
            of = np.where(q2["island"] == i)[0]
            if q2 is f and skin[of[0]]:
                angle[of] = lid(q2["at"][of])
            elif np.ptp(q2["at"][of], axis=0).max() < .02:                          # a lash or a hair goes as a whole, with the skin that it grows from
                foot = of[np.argmin(np.linalg.norm(q2["at"][of] - c, axis=1))]
                angle[of], lash[of] = lid(q2["at"][foot:foot + 1]), True
        if (angle > 1e-3).any():
            turned.append((q2, angle, lash))

    # What the skin does isn't what a bone does: it comes out of the fold below the brow and stretches over the eye. So its joints go down with it, but
    # turn up a little on the way, or it would keep the shade of the fold and look like a hole. All of this happens in the plane of y and z, and two
    # joints that go different ways there, mixed, take every vertex to its place. Lashes simply turn down around the eyeball.
    def ways(part):
        out = []
        for q2, angle, _ in turned:
            t, p = angle * part, q2["at"] - c
            k = 1 + (opt.get("grow", 1.015) - 1) * np.minimum(1, 4 * angle / most) * part
            out.append(np.c_[(p[:, 1] * np.cos(t) - p[:, 2] * np.sin(t)) * k - p[:, 1], (p[:, 1] * np.sin(t) + p[:, 2] * np.cos(t)) * k - p[:, 2]])
        return out
    edge = np.interp(0, across, up)
    pivot = c + r * np.array([0, np.sin(edge), np.cos(edge)])
    turn = lambda angle: np.array([[np.cos(angle), -np.sin(angle)], [np.sin(angle), np.cos(angle)]])
    lift = opt.get("lift", .7)
    shut, half_way = ways(1), ways(.5)
    own = [(q2["at"] - pivot)[:, 1:] @ (turn(-lift) - np.eye(2)).T for q2, _, _ in turned]      # where the turning alone takes them
    skins = [(angle > 1e-3) & ~lash for _, angle, lash in turned]
    every = np.concatenate([d[k] for d, k in zip(shut, skins)])
    slant = np.arctan2(every[:, 1], -every[:, 0])[np.linalg.norm(every, axis=1) > 1e-3]        # 0 = straight down, more = forward
    pair = np.array([[-np.cos(s), np.sin(s)] for s in (slant.min() - .5, slant.max() + .5)])
    def mix(size):
        """The shares of both joints, and by how much that misses."""
        shares, wrong = [], 0
        for d, o, k in zip(shut, own, skins):
            both = np.stack([o + pair[0] * size, o + pair[1] * size], -1)
            w = np.zeros(d.shape)
            w[k] = np.linalg.solve(both[k], d[k][:, :, None])[:, :, 0]
            w = np.clip(w, 0, 1)
            w /= np.maximum(1, w.sum(1, keepdims=True))
            wrong = max(wrong, np.linalg.norm(np.einsum("nij,nj->ni", both, w) - d, axis=1)[k].max(initial=0))
            shares.append(w)
        return shares, wrong
    size = min(np.linspace(.004, .04, 73), key=lambda s: mix(s)[1] + .02 * s)
    mixes, wrong = mix(size)
    # Half way they have turned half as far, and stand where that takes everybody as near as can be to where they should be.
    w, d = np.concatenate(mixes), np.concatenate(half_way)
    o = np.concatenate([(q2["at"] - pivot)[:, 1:] @ (turn(-lift / 2) - np.eye(2)).T for q2, _, _ in turned])
    on = w.sum(1) > 0
    middle = np.linalg.lstsq(w[on], (d - o * w.sum(1, keepdims=True))[on], rcond=None)[0]
    def place(at, angle=0, way=(0, 0), grow=1):
        m4 = np.eye(4)
        m4[1:3, 1:3] = turn(angle) * grow
        m4[:3, 3] = at + [0, *way]
        return m4
    names = [m.joint(f"lid.{side}{n}", place(pivot), [place(pivot, -lift / 2, middle[k]), place(pivot, -lift, pair[k] * size)]) for k, n in enumerate(("", ".fold"))]
    if any((lash & (angle > 1e-3)).any() for _, angle, lash in turned):
        names.append(m.joint(f"lid.{side}.lash", place(c), [place(c, most / 2), place(c, most, grow=opt.get("grow", 1.015))]))
    for (q2, angle, lash), k in zip(turned, mixes):
        m.bind(q2, names, np.c_[k, np.where(lash, np.clip(angle / most, 0, 1), 0)][:, :len(names)])
    return f"{np.degrees(most):.0f} degrees, eyeball {r * 1000:.1f} mm, off by {wrong * 1000:.1f} mm at most"


def grid(points):
    """Triangles between points in rows and columns that face the side from which rows go up and columns go right."""
    h, w = points.shape[:2]
    i = np.arange(h * w).reshape(h, w)
    a, b, c, d = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, 1:].ravel(), i[1:, :-1].ravel()
    return points.reshape(-1, 3), np.r_[np.c_[a, b, c], np.c_[a, c, d]]


def slide_lid(m, side, x0, y0, opt):
    one = np.sign(x0)
    top, foot = np.array(opt["top"], float), np.array(opt["foot"], float)
    across, v = np.linspace(0, 1, 17), np.linspace(0, 1, 9)[:, None]
    knots = np.linspace(0, 1, len(top))
    bend = lambda line, k: np.polyval(np.polyfit(knots, line[:, k], 2), across)
    x, y = [bend(foot, k) * (1 - v) + bend(top, k) * v for k in (0, 1)]
    x = x * one
    # As deep as the eye behind it, but smooth.
    size, half = 200, .045
    best = None
    for q in m.prims:
        near = q["at"][q["tris"]]
        near = near[(np.linalg.norm(near.mean(1)[:, :2] - [x0, y0], axis=1) < .06) & (near.mean(1)[:, 2] > -.05)]
        depth = picture(near, x0, y0, half, size)
        if np.isfinite(depth).sum() > size and (best is None or depth[size // 2, size // 2] > best[1][size // 2, size // 2]):
            best = (q, depth)
    q, depth = best
    z = depth[np.clip(((y - y0 + half) / (2 * half) * size).astype(int), 0, size - 1), np.clip(((x - x0 + half) / (2 * half) * size).astype(int), 0, size - 1)]
    u, w = np.broadcast_to(across, z.shape).ravel() - .5, np.broadcast_to(v, z.shape).ravel() - .5
    form = np.c_[np.ones_like(u), u, w, u * u, w * w, u * w]
    used = np.abs(z.ravel() - opt["z"][0]) < opt["z"][1]         # without what hangs in front of it, such as the brow
    fit = np.linalg.lstsq(form[used], z.ravel()[used], rcond=None)[0]
    z = (form @ fit).reshape(z.shape) + opt["before"]
    points = np.stack([x, y, z], -1)[:, ::int(one)]
    at, tris = grid(points)
    shut = np.eye(4)
    shut[:3, 3] = [x0, bend(top, 1).max(), z.mean()]
    rest = shut.copy()
    rest[1, 3] += opt["up"]
    middle = (rest + shut) / 2                  # on its way it swings out over the eye
    middle[2, 3] += opt["out"]
    joint = m.joint(f"lid.{side}", rest, [middle, shut], shut)
    like = np.array([opt["like"][0] * one, opt["like"][1], z.mean()])
    m.patch(q, at, tris, joint, like, opt["fine"])
    return f"a patch {np.ptp(at[:, 0]) * 1000:.0f} by {np.ptp(at[:, 1]) * 1000:.0f} mm"


def shell_lid(m, side, x0, y0, z0, opt):
    one = np.sign(x0)
    for q in m.prims:
        q["island"] = islands(q["at"], q["tris"])
        for i in np.unique(q["island"]):
            of = q["at"][q["island"] == i]
            c = (of.min(0) + of.max(0)) / 2
            if np.abs(c - [x0, y0, z0]).max() < .01 and np.ptp(of, axis=0).max() < .2:
                break
        else:
            continue
        break
    else:
        sys.exit(f"{m.path.name}: no eyeball at {x0}, {y0}, {z0}")
    r = np.linalg.norm(of - c, axis=1).max() * opt.get("grow", 1.03)
    # The bowl opens to the side, around a line from the snout to the neck.
    along, about = np.linspace(-1.35, 1.35, 19), np.linspace(-1.0, 1.45, 17)[:, None]
    points = np.stack([one * np.cos(along) * np.cos(about), np.cos(along) * np.sin(about), -one * np.sin(along) * np.ones_like(about)], -1) * r + c
    at, tris = grid(points)
    middle = np.eye(4)
    middle[:3, 3] = c
    turn = one * opt["turn"]
    back = np.eye(4)
    back[:2, :2] = [[np.cos(turn), -np.sin(turn)], [np.sin(turn), np.cos(turn)]]
    joint = m.joint(f"lid.{side}", middle @ back, [middle], middle)
    m.patch(q, at, tris, joint, np.array(opt["like"]) * [one, 1, 1])
    return f"a bowl around an eyeball of {r * 1000:.0f} mm"


def main():
    for name in sys.argv[1:] or EYES:
        opt = EYES[name]
        m = Model(MODELS / opt["file"])
        if any(n.get("name", "").startswith("lid.") for n in m.g["nodes"]):
            print(f"{name}: has eyelids already")
            continue
        make = {"skin": skin_lid, "slide": slide_lid, "shell": shell_lid}[opt["kind"]]
        for at in opt["at"]:
            side = "LR"[at[0] < 0]
            print(name, side, make(m, side, *at, opt))
        m.save()


if __name__ == "__main__":
    main()
