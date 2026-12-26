"""Makes the pictures of the items, assets/ui/items/<id>.png: a 3D model, built in weapon.py, body.py and abilities.py out of kit.py and parts.py or downloaded by models.py, is rendered with
Blender's Cycles and redrawn as an ink drawing by ink.py. Needs Python 3.13 and: pip install bpy==5.3.1 scipy scikit-image shapely Pillow opencv-python-headless, and once: python models.py
    python make.py [--size 640] [--out folder] [ids...]        no ids: all of them, about five minutes on four cores
To add an item, model it below @item("its_id") in the file of its group; the group and the label on it come from assets/items.json."""
import argparse, json, os, re, sys, tempfile, time
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, "..", "..")
sys.path.insert(0, HERE)
import numpy as np
from PIL import Image
import ink, kit
from book import BOOK
import weapon, body, abilities

def shop():
    t = re.sub(r"^\s*//.*$", "", open(os.path.join(ROOT, "assets", "items.json"), encoding="utf-8").read(), flags=re.M)
    return {i["id"]: i for i in json.loads(re.sub(r",(\s*[\]}])", r"\1", t))["items"]}
def draw(id, n, samples, items):
    b = dict(BOOK[id]); make = b.pop("make"); i = items.get(id, {"group": "abilities"}); view = {k: b.pop(k) for k in ("tilt", "turn", "room") if k in b}
    label = "imbue" in i or i.get("power", {}).get("when") == "key"          # the game writes ACTIVE or IMBUE over the bottom of these, so they are drawn higher up
    if label: view["room"] = view.get("room", .86) * .93
    kit.reset(); make(); c, a, N, glow = kit.shoot(os.path.join(tempfile.gettempdir(), "%s-%d.exr" % (id, os.getpid())), n, samples, **view)
    if label: up = max(0, min(int(.07 * n), int(np.argmax(a.max(1) > .5)) - int(.022 * n))); c, a, N, glow = (np.concatenate([v[up:], v[:up] * 0]) for v in (c, a, N, glow))
    return ink.draw(c, a, N, glow, i["group"], sum(ord(c) * (k + 1) for k, c in enumerate(id)), bare=id.startswith("fx_"), **b)
if __name__ == "__main__":
    a = argparse.ArgumentParser(); a.add_argument("ids", nargs="*"); a.add_argument("--size", type=int, default=640); a.add_argument("--samples", type=int, default=32); a.add_argument("--save", type=int, default=256); a.add_argument("--out", default=os.path.join(ROOT, "assets", "ui", "items")); a = a.parse_args()
    items = shop(); os.makedirs(a.out, exist_ok=True)
    for id in a.ids or BOOK:
        t = time.time(); p = draw(id, a.size, a.samples, items)
        if p.shape[-1] == 3: p = np.dstack([p, np.ones(p.shape[:2])])
        Image.fromarray((p * 255 + .5).astype(np.uint8), "RGBA").resize((a.save, a.save), Image.LANCZOS).save(os.path.join(a.out, id + ".png")); print("made %s, %.0f s" % (id, time.time() - t), flush=True)
