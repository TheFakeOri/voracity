#!/usr/bin/env python3
"""Turns the character artists' .glb files into the smaller ones the game ships, following tools/character_models.json.
Usage: python tools/import_models.py ART_FOLDER [name ...]
Textures are scaled down and stored as JPEG, unused clips can be dropped, and every model is checked against the rules in DESIGN.md.
Needs Pillow. Run it again whenever the art changes; the results are committed, so building the game doesn't need it."""
import io, json, pathlib, struct, sys
from concurrent.futures import ProcessPoolExecutor
from PIL import Image

root = pathlib.Path(__file__).resolve().parent.parent
UNREADABLE = {"KHR_draco_mesh_compression", "EXT_meshopt_compression", "KHR_texture_basisu", "EXT_texture_webp"}


def read_glb(path):
    data = path.read_bytes()
    if data[:4] != b"glTF":
        sys.exit(f"{path} is not a .glb file")
    n = struct.unpack_from("<I", data, 12)[0]
    return json.loads(data[20:20 + n]), data[20 + n + 8:]


def convert(job):
    src, dst, opt = job
    g, blob = read_glb(src)
    view = lambda i: blob[g["bufferViews"][i].get("byteOffset", 0):][:g["bufferViews"][i]["byteLength"]]
    notes = [f"uses {e}" for e in g.get("extensionsRequired", []) if e in UNREADABLE]
    notes += [f"has {len(s['joints'])} joints" for s in g.get("skins", []) if len(s["joints"]) > 128]
    prims = [p for m in g["meshes"] for p in m["primitives"]]
    notes += ["has more than 4 weights per vertex"] * any("JOINTS_1" in p["attributes"] for p in prims)
    notes += ["has morph targets, which are ignored"] * any("targets" in p for p in prims)

    if "clips" in opt:
        have = {a["name"] for a in g.get("animations", [])}
        notes += [f"has no clip {c}" for c in opt["clips"] if c not in have]
        g["animations"] = [a for a in g["animations"] if a["name"] in opt["clips"]]
        if not g["animations"]:
            del g["animations"]
    for m in g.get("materials", []):
        glow = m.get("extensions", {}).get("KHR_materials_emissive_strength")
        if glow and "emissive" in opt:
            glow["emissiveStrength"] = opt["emissive"]
        if m.get("name") in opt.get("tone", {}):        # the game's daylight is brighter than the artist's
            pbr = m.setdefault("pbrMetallicRoughness", {})
            pbr["baseColorFactor"] = [c * opt["tone"][m["name"]] for c in pbr.get("baseColorFactor", [1, 1, 1, 1])[:3]] + [1]

    images = {}
    for i, im in enumerate(g.get("images", [])):
        px = Image.open(io.BytesIO(view(im["bufferView"])))
        cut = px.mode in ("RGBA", "LA", "PA") and px.convert("RGBA").getextrema()[3][0] < 250
        px = px.convert("RGBA" if cut else "RGB")
        k = opt.get("texture", 1024) / max(px.size)
        if k >= 1 and im.get("mimeType") == "image/jpeg":
            continue  # already as wanted; encoding it again would only cost quality
        if k < 1:
            px = px.resize([max(1, round(v * k)) for v in px.size], Image.LANCZOS)
        out = io.BytesIO()
        if cut:
            px.save(out, "PNG", optimize=True)
        else:
            px.save(out, "JPEG", quality=opt.get("quality", 88), subsampling=0, optimize=True)
        im["mimeType"] = "image/png" if cut else "image/jpeg"
        images[im["bufferView"]] = out.getvalue()

    # Keep only what is still referred to, in the old order.
    accessors = {a for p in prims for a in [*p["attributes"].values(), *([p["indices"]] if "indices" in p else [])]}
    accessors |= {s["inverseBindMatrices"] for s in g.get("skins", []) if "inverseBindMatrices" in s}
    accessors |= {a for c in g.get("animations", []) for s in c["samplers"] for a in (s["input"], s["output"])}
    views = {g["accessors"][a]["bufferView"] for a in accessors if "bufferView" in g["accessors"][a]} | {im["bufferView"] for im in g.get("images", [])}
    amap = {a: i for i, a in enumerate(sorted(accessors))}
    vmap = {v: i for i, v in enumerate(sorted(views))}
    out, new_views = bytearray(), []
    for v in sorted(views):
        old = g["bufferViews"][v]
        data = images.get(v) or view(v)
        out += b"\0" * (-len(out) % 4)
        new_views.append({**{k: x for k, x in old.items() if k in ("byteStride", "target")}, "buffer": 0, "byteOffset": len(out), "byteLength": len(data)})
        out += data
    g["accessors"] = [{**a, **({"bufferView": vmap[a["bufferView"]]} if "bufferView" in a else {})} for a in (g["accessors"][i] for i in sorted(accessors))]
    g["bufferViews"] = new_views
    for p in prims:
        p["attributes"] = {k: amap[a] for k, a in p["attributes"].items()}
        if "indices" in p:
            p["indices"] = amap[p["indices"]]
        p.pop("targets", None)
    for s in g.get("skins", []):
        if "inverseBindMatrices" in s:
            s["inverseBindMatrices"] = amap[s["inverseBindMatrices"]]
    for c in g.get("animations", []):
        for s in c["samplers"]:
            s["input"], s["output"] = amap[s["input"]], amap[s["output"]]
    for im in g.get("images", []):
        im["bufferView"] = vmap[im["bufferView"]]
    out += b"\0" * (-len(out) % 4)
    g["buffers"] = [{"byteLength": len(out)}]
    text = json.dumps(g, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(out)) + struct.pack("<I4s", len(text), b"JSON") + text
                    + struct.pack("<I4s", len(out), b"BIN\0") + out)
    tris = sum(g["accessors"][p["indices"]]["count"] // 3 for p in prims if "indices" in p)
    return f"{dst.relative_to(root)}  {src.stat().st_size / 1e6:.1f} -> {dst.stat().st_size / 1e6:.1f} MB, {tris} triangles" + "".join(f"\n  WARNING: {n}" for n in notes)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    art = pathlib.Path(sys.argv[1])
    jobs = []
    for name, kit in json.loads((root / "tools" / "character_models.json").read_text()).items():
        if len(sys.argv) > 2 and name not in sys.argv[2:]:
            continue
        for file, opt in kit["files"].items():
            src = art / kit["from"] / (opt.get("source", file) + ".glb")
            if not src.exists():
                print(f"WARNING: {src} does not exist")
                continue
            jobs.append((src, root / "assets" / "models" / name / (pathlib.Path(file).name + ".glb"), {**kit.get("defaults", {}), **opt}))
    with ProcessPoolExecutor() as pool:
        for line in pool.map(convert, jobs):
            print(line)


if __name__ == "__main__":
    main()
