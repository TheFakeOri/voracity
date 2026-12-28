"""Writes into the arena files what can be broken: make_breakable.py [REPOSITORY]. Run it after tools/knellwater/build.py or tools/make_stage.py.

Every wall gets what it is made of ("stuff") and how much each part of it stands ("health"), every prop that shows a wall its material and the walls it belongs to ("on"),
props in nobody's way a material, health and size of their own, and every light the prop it goes out with ("of"). What isn't listed below can't be broken."""
import json
import math
import pathlib
import re
import sys

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")

# Kind of model: material, health of a part of the wall it shows, and, if it may stand on its own, health and radius then.
# A light rocket does 45 to stone and 60 to wood, a grenade about 80 and 105, a sword about 10 to wood and nothing to stone.
KINDS = {
    "wall": ("stone", 45, 60, 1.0), "corner": ("stone", 45), "window_wall": ("stone", 60), "arch": ("stone", 60), "low_wall": ("stone", 30), "arcade": ("stone", 40),
    "balustrade": ("stone", 25, 25, .9), "post": ("stone", 25, 20, .35), "pier": ("stone", 70, 70, .7), "market_pillar": ("stone", 60), "fallen_pier": ("stone", 60),
    "column_tall": ("stone", 75, 75, .6), "column_broken": ("stone", 60, 60, .6), "column_fallen": ("stone", 60, 60, .9), "wall_tall_a": ("stone", 60, 60, 1.0), "wall_tall_b": ("stone", 60, 60, 1.0),
    "wall_mid": ("stone", 45, 45, 1.0), "wall_low": ("stone", 30, 30, .9), "wall_low_broken": ("stone", 30, 30, .8), "pedestal": ("stone", 60, 60, .6), "statue": ("stone", 60, 60, .8), "bust": ("stone", 20, 20, .3),
    "gate": ("stone", 75, 75, 1.2), "rock_a": ("stone", 110), "rock_b": ("stone", 110), "rock_c": ("stone", 110),
    "mourner": ("stone", 45, 45, .5), "cross_stone": ("stone", 45, 45, .5), "headstone": ("stone", 45, 20, .4), "tomb": ("stone", 75), "altar": ("stone", 75), "menhir": ("stone", 60), "dolmen": ("stone", 75),
    "boulder": ("stone", 90), "cairn": ("stone", 45, 25, .4), "chimney": ("stone", 90), "furnace": ("stone", 100), "well": ("stone", 75), "fountain": ("stone", 90), "casting": ("stone", 100),
    "giant_body": ("stone", 150), "giant_head": ("stone", 150), "giant_hand": ("stone", 90), "bone_wall": ("bone", 40),
    "house_wall": ("wood", 70), "timber": ("wood", 45), "barrels": ("wood", 30), "barrel_a": ("wood", 20, 12, .4), "barrel_broken": ("wood", 20, 8, .4), "crate": ("wood", 20, 14, .45),
    "cargo": ("wood", 45), "net_rack": ("wood", 30), "stall": ("wood", 40), "fence": ("wood", 20), "cart": ("wood", 40), "log": ("wood", 70), "pew": ("wood", 30), "crane": ("wood", 60), "capstan": ("wood", 90),
    "tree": ("wood", 90), "hull": ("wood", 80), "trestle": ("wood", 45, 20, .6), "signpost": ("wood", 45, 12, .25), "stump": ("wood", 45, 45, .6), "dead_trunk": ("wood", 60, 60, .5), "pile": ("wood", 45, 30, .25),
    "anvil": ("iron", 60), "lamp_post": ("iron", 25, 10, .3), "brazier": ("iron", 30, 30, .45), "lantern_stone": ("iron", 12, 8, .25), "lantern": ("iron", 8, 8, .2), "candles": ("wood", 8, 6, .3),
}
HANGING = {"lintel", "rafters", "banner", "ivy_wall", "ivy_low"}             # falls with what holds it
SPARED = {"bell", "mausoleum", "beacon", "planter", "stump_tower", "bridge", "boat"}    # landmarks, and what the water keeps


def kind(model):
    name = model.split("/")[-1][:-4]
    if name in KINDS or name in HANGING: return name
    return re.match(r"[a-z]+(?:_(?=[a-z])[a-z]+)*", re.sub(r"_[\d(m].*$", "", name)).group(0)


def outside(w, p):
    """Metres from a place to the wall."""
    x, z = p[0] - w["center"][0], p[1] - w["center"][1]
    if w.get("circle"): return max(0, math.hypot(x, z) - w["half"][0])
    a = math.radians(w.get("angle", 0))
    u, v = x * math.cos(a) - z * math.sin(a), x * math.sin(a) + z * math.cos(a)
    return math.hypot(max(abs(u) - w["half"][0], 0), max(abs(v) - w["half"][1], 0))


def middle(p): return p["pos"][0], p["pos"][2]


def reaches(w, p, length):
    """Whether something this long that stands there lies over the wall anywhere."""
    a = math.radians(p.get("yaw", 0))
    return any(outside(w, (p["pos"][0] + math.cos(a) * length * s, p["pos"][2] - math.sin(a) * length * s)) < .12 for s in (-.5, -.25, 0, .25, .5))


def annotate(path):
    arena = json.loads(path.read_text())
    walls, props, lights = arena["walls"], arena["props"], arena.get("lights", [])
    for w in walls: w.pop("stuff", None), w.pop("health", None)
    for p in props: [p.pop(k, None) for k in ("stuff", "health", "size", "on")]
    for l in lights: l.pop("of", None)
    half = arena["half"]
    solid = [i for i, w in enumerate(walls) if w.get("height", .8 if w.get("low") else 2.5) > .2]
    shows, spared = {}, set()
    for p in props:
        k = kind(p["model"])
        near = [i for i in solid if outside(walls[i], middle(p)) < .1]
        if k in SPARED: spared.update(near); continue
        if k not in KINDS: continue
        length = {"wall": 2.0, "window_wall": 3.0, "arch": 4.2, "house_wall": 2.0, "balustrade": 2.4, "gate": 3.0}.get(k, 0)
        if length: near = [i for i in solid if reaches(walls[i], p, length)]
        if near: p["on"] = near; [shows.setdefault(i, []).append(k) for i in near]
    for i, kinds in shows.items():
        if i in spared: continue
        stuff, health = max((KINDS[k][:2] for k in kinds if k != "corner" or len(kinds) == 1), key=lambda s: s[1])
        walls[i]["stuff"], walls[i]["health"] = stuff, health
    at = {(round(w["center"][0], 2), round(w["center"][1], 2)): w for w in walls}
    for w in walls:                                                          # what stands on the other side of the map is as sturdy, so that the fight is fair from both ends
        twin = at.get((round(-w["center"][0], 2), round(-w["center"][1], 2)))
        if twin and "health" in w and twin.get("stuff") == w["stuff"]: w["health"] = twin["health"] = min(w["health"], twin["health"])
    for p in props:
        k = kind(p["model"])
        if "on" in p: p["on"] = [i for i in p["on"] if "health" in walls[i]]
        if not p.get("on"): p.pop("on", None)
        if k in HANGING:
            reach = {"lintel": 2.2, "rafters": 4.6}.get(k, .7)
            hold = [i for i in solid if "health" in walls[i] and outside(walls[i], middle(p)) < reach]
            if hold: p["on"], p["stuff"] = hold, "wood"
        elif "on" in p: p["stuff"] = KINDS[k][0]
        elif k in KINDS and len(KINDS[k]) > 2 and abs(p["pos"][0]) < half[0] and abs(p["pos"][2]) < half[1] and p["pos"][1] > -.6 and not any(outside(walls[i], middle(p)) < .1 for i in spared):
            p["stuff"], p["health"], p["size"] = KINDS[k][0], KINDS[k][2], KINDS[k][3]
    breaks = [i for i, p in enumerate(props) if "on" in p or "health" in p]
    for l in lights:
        def far(i): return math.dist(middle(props[i]), (l["pos"][0], l["pos"][2]))
        near = [i for i in breaks if kind(props[i]["model"]) in ("lamp_post", "brazier", "lantern_stone", "lantern", "candles", "altar", "furnace", "cairn", "dolmen", "mourner") and far(i) < 1.1]
        if near: l["of"] = min(near, key=far)

    def rows(v): return "[\n" + ",\n".join("    " + json.dumps(e) for e in v) + "\n  ]"
    path.write_text("{\n" + ",\n".join(f'  "{k}": {rows(v) if k in ("walls", "props", "lights", "camps") else json.dumps(v)}' for k, v in arena.items()) + "\n}\n")
    loose = sum("health" in p for p in props)
    print(f"{path.name}: {sum('health' in w for w in walls)} of {len(walls)} walls and {loose} loose props can be broken, {sum('of' in l for l in lights)} of {len(lights)} lights go out")
    print("  whole:", sorted({k for i in solid if "health" not in walls[i] for p in props if outside(walls[i], middle(p)) < .1 and not re.search("grass|fern|weed|leaves|ground|kerb|reeds", k := kind(p["model"]))} | set()),
          sum("health" not in walls[i] for i in solid))


if __name__ == "__main__":
    for name in ("knellwater", "ruins"): annotate(ROOT / "assets" / "arena" / f"{name}.json")
