"""Builds the map Knellwater: build.py REPOSITORY [TEXTURES]. Writes the models, the textures they share and the arena file."""
import json
import multiprocessing
import pathlib
import sys
import numpy as np
from PIL import Image
from scipy import ndimage
import ground as G
import kit
from ground import EDGE, HALF, LAKE, Chunks, cracked, courses, field, parts, rings, slab, smooth, voronoi
from mesh import Mesh, box, hewn, stone_tint, write_glb
from shapely import contains_xy, prepare
from shapely.geometry import LineString, Point, box as rect
from shapely.ops import unary_union

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
MODELS = "models/knellwater"
g = np.random.default_rng(1207)

walls, props, lights, pieces = [], [], [], {}


# ---- how the plan is written down ----
def wall(x, z, hx, hz=None, angle=0, low=False, height=2.0, core=None):
    """Collision, always together with its twin on the other side of the bell: the fight is fair from both ends."""
    for s in ((1,) if x == z == 0 else (1, -1)):
        w = dict(center=[round(s * x, 3), round(s * z, 3)], half=[hx, hz if hz is not None else hx], angle=angle, circle=hz is None, low=low, height=height)
        if core: w["core"] = core
        walls.append(w)


def put(piece, x, z, yaw=0.0, y=0.0, scale=1.0, **flags):
    """`piece` is a function of kit.py with its arguments, or the path of a model that is already there."""
    if isinstance(piece, str): model = piece
    else:
        f, *a = piece
        name = f.__name__ + "".join("_" + str(v).replace("-", "m").replace(".", "p").replace(" ", "") for v in a)
        pieces[name] = (f, a); model = f"{MODELS}/{name}.glb"
    p = dict(model=model, pos=[round(float(x), 3), round(float(y), 3), round(float(z), 3)], yaw=round(float(yaw), 1) % 360)
    if scale != 1: p["scale"] = round(scale, 3) if np.isscalar(scale) else [round(float(v), 3) for v in scale]
    p.update(flags); props.append(p)


def lamp(x, z, yaw=0, height=2.75, power=1.0, seed=1, y=0.0):
    put((kit.lamp_post, seed, height), x, z, yaw, y)
    a = np.radians(yaw)
    light(x + .62 * np.cos(a), y + height - .42, z - .62 * np.sin(a), power)


def light(x, y, z, power=1.0, radius=7.0, flicker=False, colour=(6.2, 3.3, 1.35)):
    lights.append(dict(pos=[round(float(x), 3), round(float(y), 3), round(float(z), 3)], color=[round(c * power, 3) for c in colour], radius=radius, flicker=flicker))


def env(name): return f"models/env/{name}.glb"


# ---- the plan ----
def middle():
    wall(0, 0, 1.9, height=2.6, core=.85)
    put((kit.bell, 3), 0, 0, 12, y=-.03)
    q = 6.6 / np.sqrt(2)
    for x, z in ((q, -q), (-q, -q)):
        wall(x, z, .44, height=1.1)
        for s in (1, -1):
            put(env("brazier"), s * x, s * z, g.uniform(0, 360)); light(s * x, 1.4, s * z, 1.5, 8.5, True)
    wall(-8.5, -5.6, 1.6, .36, 40, True, .8)
    for s, seed in ((1, 11), (-1, 12)): put((kit.low_wall, seed, 3.2), -8.5 * s, -5.6 * s, 40)
    wall(7.5, -6.3, 1.85, .5, -14, True, .8)
    for s, seed in ((1, 21), (-1, 22)): put((kit.fallen_pier, seed, 3.5), 7.5 * s, -6.3 * s, -14 + (180 if s < 0 else 0))
    wall(9.9, -3.6, .74, height=2.6, core=.7)
    put((kit.pier, 31, 4.6, 2.9), 9.9, -3.6, thin=True); put((kit.pier, 32, 4.6, 2.4), -9.9, 3.6, 50, thin=True)
    # the gates
    for z in (-2.4, 2.4): wall(-18, z, .5, .48, height=3)
    for s, seed in ((1, 41), (-1, 42)): put((kit.arch, seed, 1.9), -18 * s, 0, 90 * s, thin=True)
    # two who were left behind
    wall(-24.6, 0, .62, height=2.6, core=.7)
    for s, yaw in ((1, 90), (-1, -90)):
        put((kit.mourner, 51), -24.6 * s, 0, yaw, thin=True); put((kit.candles, 52 + s), -23.5 * s, .1 * s, 30); light(-23.5 * s, .8, .1 * s, .45, 4.5, True)
        put((kit.fallen_leaves, 3), -24.2 * s, 1.0)


def nave():
    """North-west: what still stands of the great church."""
    seed = 100
    for z in (-11.2, -16.6):
        for x in (-24.5, -20, -15.5, -11): wall(x, z, .74, height=2.4, core=.7)
    broken = {(-20, -11.2): 1.9, (-15.5, -16.6): 2.3, (-11, -11.2): 2.6, (-24.5, -16.6): None, (-15.5, -11.2): 2.2}
    for z in (-11.2, -16.6):
        for x in (-24.5, -20, -15.5, -11):
            seed += 1; b = broken.get((x, z)); put((kit.pier, seed, 4.7, b) if b else (kit.pier, seed, 4.7), x, z, g.integers(8) * 45, thin=True)
    wall(-27.6, -13.9, .62, 1.55, height=1.0)
    put((kit.altar, 1), -27.6, -13.9); light(-27.4, 1.8, -13.9, .8, 5.9, True)
    wall(-23.3, -8.55, 3.75, .40, height=2.0); wall(-14.2, -8.55, 2.3, .40, height=2.0)
    put((kit.wall, 111, 7.4, 2.7, .72, .72), -23.3, -8.55, thin=True); put((kit.wall, 112, 4.5, 2.6, .72, .66), -14.2, -8.55, thin=True)
    put(env("ivy_wall"), -21.4, -8.10, 0); put(env("ivy_low"), -13.2, -8.05, 0)
    wall(-22.2, -12.7, .42, 1.05, 90, True, .8); wall(-17.6, -15.1, .42, 1.05, 90, True, .8)
    put((kit.pew, 1, 2.0), -22.2, -12.7, 90); put((kit.pew, 2, 2.0, True), -17.6, -15.1, 84)
    # the north wall with its windows, and the great west window behind the altar
    for i in range(5):
        x = -27.6 + 4.5 * i
        put((kit.window_wall, 120 + i, 4.5, 6.4, .8, 1.2, 1.2, 3.2, (.0, .2, .9, .1, .6)[i], (.95, .9, .62, .88, .5)[i], (.6, .4, .1, .5, .15)[i]), x, -22.25, thin=True)
        if i in (0, 1, 3): put((kit.banner, 7 + i), x + 2.25, -21.72, y=4.3)
    put((kit.window_wall, 130, 6.6, 8.2, .9, 1.9, 1.3, 4.0, .1, .93, .55), -31.3, -13.9, 90, thin=True)
    put((kit.wall, 131, 4.2, 4.4, .8, .7), -31.3, -19.4, 90); put((kit.wall, 132, 4.0, 3.2, .8, .6), -31.3, -8.5, 90)
    put((kit.candles, 60), -28.9, -11.0, 0); put((kit.candles, 61), -28.8, -17.2, 0); light(-28.8, .85, -17.2, .5, 4.5, True)
    lamp(-9.0, -20.4, 200, seed=2); lamp(-29.6, -9.6, -20)


def garden():
    """South-east: the graveyard, on the footprint of the nave."""
    spots = {(24.5, 11.2): (kit.mourner, 71), (20, 11.2): (kit.cross_stone, 72, 2.7), (15.5, 11.2): (kit.mourner, 73), (11, 11.2): (kit.cross_stone, 74, 2.5),
             (24.5, 16.6): (kit.cross_stone, 75, 2.6), (20, 16.6): (kit.pier, 76, 4.7, 1.8), (15.5, 16.6): (kit.cross_stone, 77, 2.8), (11, 16.6): (kit.mourner, 78)}
    for (x, z), p in spots.items():
        put(p, x, z, (0 if p[0] is not kit.mourner else 0 if z < 14 else 180) + g.normal(0, 5), thin=True)
        put(env("fern_small" if g.random() < .5 else "ivy_mound"), x + g.uniform(-.5, .5), z + .75, g.uniform(0, 360), scale=.8)
    put((kit.tomb, 80, True), 27.6, 13.9, 4); put((kit.tomb, 81), 22.2, 12.7, 90); put((kit.tomb, 82), 17.6, 15.1, 87)
    put((kit.wall, 83, 7.4, 2.5, .72, .62), 23.3, 8.55, thin=True); put((kit.wall, 84, 4.5, 2.6, .72, .62), 14.2, 8.55, thin=True)
    put(env("ivy_wall"), 25.0, 9.0, 0); put(env("ivy_wall"), 13.4, 9.0, 0); put(env("ivy_mound"), 21.4, 9.1, 0)
    k = 0                                                              # small stones where nobody walks into them: along the edges
    for x in np.arange(9.5, 30, 1.75):
        k += 1; put((kit.headstone, k % 6, k % 3), x + g.normal(0, .15), 21.45 + g.normal(0, .08), 180 + g.normal(0, 9))
    for z in np.arange(10.2, 21, 1.9):
        k += 1; put((kit.headstone, k % 6, k % 3), 30.5 + g.normal(0, .06), z, -90 + g.normal(0, 9))
    lamp(8.6, 20.6, 20, seed=2); lamp(29.4, 9.6, 180); light(24.5, 1.9, 12.0, .35, 4.0)
    for x, z, s in ((26.3, 11.4, 5), (18.2, 12.9, 6), (13.4, 14.2, 7)): put((kit.candles, 60 + s), x, z)
    light(18.2, .8, 12.9, .42, 4.5, True); light(13.4, .8, 14.2, .42, 4.5, True)


def cloister():
    """North-east: a walk of small arches around a pool."""
    wall(18.5, -13.5, 3.6, 2.6, low=True, height=.15)
    segs = [(14.2, -9.3, 1.9, .3, 0), (22.8, -9.3, 1.9, .3, 0), (14.2, -17.7, 1.9, .3, 0), (22.8, -17.7, 1.9, .3, 0), (25.4, -13.5, .3, 2.2, 90), (11.6, -13.5, .3, 2.2, 90)]
    for i, (x, z, hx, hz, yaw) in enumerate(segs):
        wall(x, z, hx, hz, height=1.0)
        put((kit.arcade, 140 + i, 2 * max(hx, hz), 3 if hx > 2 or hz > 2 else 3, 3.0, (.0, .35, .0, .3, .45, .0)[i]), x, z, yaw, thin=True)
    for i in range(5):
        x = 9.0 + 4.7 * i
        if i == 1: continue
        put((kit.window_wall, 150 + i, 4.7, 5.6, .8, 1.15, 1.2, 2.9, (.4, 0, .9, .3, .95)[i], (.7, 0, .5, .8, .42)[i], (.25, 0, 0, .35, 0)[i]), x, -22.25, thin=True)
    put((kit.arch, 160, 1.6), 13.7, -22.3, thin=True)
    for x, z, s in ((16.6, -12.2, 1), (20.6, -14.6, 2), (19.2, -11.9, 3)): put((kit.lilies, s), x, z, y=LAKE + .01)
    lamp(28.9, -20.2, 200); lamp(8.4, -10.0, 90, seed=2); put((kit.candles, 66), 18.5, -8.9)
    light(18.5, .8, -8.9, .42, 4.5, True)
    put(env("chest"), 28.9, -9.2, -60); put(env("fern_large"), 27.2, -17.9, 40); put(env("fern_large"), 9.3, -20.7, 200); put(env("ivy_mound"), 12.3, -16.6, 0)
    put((kit.wall, 161, 5.0, 2.4, .72, .5), 31.3, -18.9, 90); put((kit.low_wall, 162, 4.0), 31.3, -14.0, 90); put((kit.wall, 163, 4.2, 1.9, .72, .5), 31.3, -9.6, 90)


def quay():
    """South-west: boats and cargo around a basin."""
    p = [((kit.cargo, 170, 3.8), 0), ((kit.net_rack, 171, 3.8), 0), ((kit.low_wall, 172, 3.8), 0), ((kit.cargo, 173, 3.8), 0), ((kit.net_rack, 174, 4.4), 90), ((kit.cargo, 175, 4.4), 90)]
    for (piece, yaw), (x, z) in zip(p, ((-14.2, 9.3), (-22.8, 9.3), (-14.2, 17.7), (-22.8, 17.7), (-25.4, 13.5), (-11.6, 13.5))): put(piece, x, z, yaw)
    put((kit.boat, 1), -19.4, 13.3, 78, y=LAKE + .16); put((kit.boat, 2, 3.6), -16.6, 14.9, 25, y=LAKE + .14)
    for x, z in ((-22.4, 10.6), (-14.6, 10.6), (-22.4, 16.4), (-14.6, 16.4)): put((kit.pile, 1 + int(x < -20)), x, z, g.uniform(0, 360))
    for x, z, k in ((-28.9, 10.2, "barrel_a"), (-28.2, 10.6, "barrel_a"), (-29.1, 11.1, "barrel_a"), (-27.9, 19.9, "barrel_broken"), (-9.3, 20.5, "barrel_a"), (-8.6, 20.2, "barrel_a")): put(env(k), x, z, g.uniform(0, 360))
    lamp(-29.3, 17.0, 0, seed=3); lamp(-12.7, 20.9, 60, seed=2); lamp(-10.4, 9.0, 160, 2.6)
    for i, z in enumerate((10.4, 13.2, 16.0, 18.8)): put((kit.pile, 3 + i % 2), -31.1, z)
    for i, x in enumerate((-28, -23.5, -19, -14.5, -10)): put((kit.pile, 5 + i % 2, .9), x, 22.1)


def between():
    """Canals, the great tree and the fallen tower."""
    wall(5, -18.67, 1.3, 2.33, low=True, height=.15); wall(5, -12.33, 1.3, 1.33, low=True, height=.15)
    for z in (-16.5, -13.5): wall(5, z, 1.72, .18, low=True, height=.6)
    for s, seed in ((1, 181), (-1, 182)):
        put((kit.bridge, seed, 2.6, 2.7), 5 * s, -15 * s)
        put((kit.lantern_stone, 1), (5 + 1.52) * s, -16.5 * s); light((5 + 1.52) * s, 1.12, -16.5 * s, .6, 5.0)
    wall(-1.5, -17, 2.85, height=1.2, core=.9)
    put((kit.planter, 190, 2.75), -1.5, -17); put((kit.tree, 191, 7.6, 3.9, .46), -1.5, -17, 30, y=.55, thin=True)
    put((kit.stump_tower, 192, 2.75, 1.35), 1.5, 17)
    for a in range(9):
        q = a * .72 + g.normal(0, .2); r = g.uniform(1.2, 2.0)
        put(env(("fern_large", "fern_small", "ivy_mound")[a % 3]), -1.5 + r * np.cos(q), -17 + r * np.sin(q), g.uniform(0, 360), y=.40, scale=.9)
    for x, z, n in ((-3.8, -13.1, 1), (.6, -12.9, 2), (2.2, -15.0, 3), (-5.4, -15.4, 4), (1.4, -19.3, 5), (-1.6, -11.6, 6), (-5.0, -19.8, 7)): put((kit.fallen_leaves, n), x, z, g.uniform(0, 360))
    put(env("ivy_mound"), 3.6, 14.6, 40); put(env("ivy_low"), -.9, 18.9, 200)
    lamp(-5.6, -20.6, -30, seed=4); lamp(-3.0, 20.7, 160); lamp(2.4, -9.6, 90, 2.6, seed=4) if False else None


def shore():
    """The rim of the platform and what stands in the lake."""
    s = 0
    def edge(x0, z0, x1, z1, make, step=3.0):
        nonlocal s
        a, b = np.array([x0, z0], float), np.array([x1, z1], float); l = np.linalg.norm(b - a); n = max(1, round(l / step)); yaw = np.degrees(np.arctan2(-(b - a)[1], (b - a)[0]))
        for i in range(n):
            s += 1; c = a + (b - a) * (i + .5) / n; put(make(s, round(l / n, 2)), *c, yaw)
    kerbs = lambda k, l: (kit.kerb, 200 + k % 5, l)
    X, Z = EDGE
    edge(X, Z, X, -Z, kerbs); edge(-X, -Z, -X, Z, kerbs); edge(-X, Z, X, Z, kerbs)          # water lies to the right of the way round
    edge(X, -Z, -X, -Z, kerbs)
    def around(x0, z0, x1, z1):
        edge(x0, z0, x1, z0, kerbs, 2.6); edge(x1, z1, x0, z1, kerbs, 2.6); edge(x0, z1, x0, z0, kerbs, 2.6); edge(x1, z0, x1, z1, kerbs, 2.6)
    for q in (1, -1):
        a = lambda x0, z0, x1, z1: around(*(np.sort([q * x0, q * x1])[[0]]), *(np.sort([q * z0, q * z1])[[0]]), *(np.sort([q * x0, q * x1])[[1]]), *(np.sort([q * z0, q * z1])[[1]]))
        a(14.9, -16.1, 22.1, -10.9)
        for x, d in ((3.7, 1), (6.3, -1)):                                                     # canal: two long sides and the end
            z0, z1 = -21.9, -11.0
            if d > 0: edge(q * x, q * z1, q * x, q * z0, kerbs, 2.7)
            else: edge(q * x, q * z0, q * x, q * z1, kerbs, 2.7)
        edge(q * 6.3, -11 * q, q * 3.7, -11 * q, kerbs, 2.6)
    rail = lambda k, l: (kit.balustrade, 220 + k % 4, l, (.05, .15, .3, .1)[k % 4])
    edge(-30.6, -5.8, -30.6, 7.6, rail, 3.3); edge(30.6, 7.6, 30.6, -6.6, rail, 3.3)
    edge(-5.9, 21.65, 5.9, 21.65, rail, 2.95)
    edge(-6.9, -21.65, 3.2, -21.65, rail, 3.3)
    for x, z in ((-30.6, -5.9), (-30.6, 7.8), (30.6, -6.7), (30.6, 7.8), (-6.1, 21.65), (6.1, 21.65)): put((kit.post, 1), x, z)
    # drowned walls, islets and boats
    put((kit.arch, 230, 2.1), -4.2, -28.6, 12, y=-1.3); put((kit.pier, 231, 4.6, 2.6), 2.6, -26.8, y=-1.2); put((kit.pier, 232, 4.6, 1.9), 6.4, -29.4, y=-1.1); put((kit.stump_tower, 233, 2.6, 2.6), 13.5, -29, y=-1.2)
    put((kit.window_wall, 234, 4.4, 6.2, .8, 1.15, 1.1, 3.1, .9, .5, 0), -14, -29.5, -8, y=-1.6); put((kit.pier, 235, 4.6), -21.5, -28.4, y=-1.4); put((kit.pier, 236, 4.6, 2.2), -27.5, -29.4, y=-1.2)
    put((kit.arch, 237, 1.9), 38.5, -3.5, 78, y=-1.4); put((kit.pier, 238, 4.6, 2.0), 36.6, 3.8, y=-1.2); put((kit.wall, 239, 5, 2.6, .8, .5), -38.6, -4.6, 84, y=-1.4)
    put((kit.boat, 3, 4.6), -34.0, 12.4, 8, y=LAKE + .16); put((kit.boat, 4), -33.6, 17.6, -14, y=LAKE + .16); put((kit.boat, 5), -17.5, 25.2, 84, y=LAKE + .16); put((kit.boat, 3, 4.6), 34.4, -1.6, 24, y=LAKE + .16)
    isles = [(34.6, -20.2, 1.5, 1), (35.6, 11.5, 1.2, 1), (-36.5, -16.5, 1.4, 1), (21, -28.5, 1.4, 1), (30.5, -28.2, 1.3, 1), (-36.4, 3.2, 1.0, 1), (12, 26.6, 1.0, 0), (24.5, 27.4, 1.2, 0), (0, 27.6, .9, 0), (-28, 27.4, 1.1, 0), (36, 20, 1.2, 0), (-8.6, -27.4, 1.0, 0), (39, -11.5, 1.2, 1)]
    for i, (x, z, k, tree) in enumerate(isles):
        for j in range(4): a = j * 1.7 + i; put((kit.boulder, 240 + (i + j) % 4), x + 1.5 * k * np.cos(a) * (j > 0), z + 1.4 * k * np.sin(a) * (j > 0), g.uniform(0, 360), y=-.55 if j else -.35, scale=k * (1.7 if j == 0 else g.uniform(.6, 1.1)))
        if tree: put((kit.tree, 250 + i % 3, 6.2, 2.9, .30, 1.0, False, .85, 520), x, z, g.uniform(0, 360), y=.15, scale=g.uniform(.9, 1.15), thin=True)
        for j in range(5): a = j * 1.26 + i; put((kit.reeds, 1 + (i + j) % 3), x + 2.3 * k * np.cos(a), z + 2.2 * k * np.sin(a), g.uniform(0, 360), y=LAKE)
        put((kit.lilies, 1 + i % 3), x + 3.1 * k, z + 1.2, g.uniform(0, 360), y=LAKE + .01)
    for x, z in ((-7.6, -23.0), (3.0, -23.2), (7.4, -23.4), (32.4, -4.4), (32.2, 4.2), (32.3, 16), (-32.2, -4.2), (-32.6, 2.0), (-7.4, 23), (4.4, 23.1), (15, 23), (27.6, 23), (-25.2, 23.1), (17.2, -10.9 - .55), (21.7, -15.7), (-22.4, 13.8), (32.3, 21), (-32.4, 21.6)):
        for j in range(2): put((kit.reeds, 1 + int(g.integers(3))), x + g.normal(0, .5), z + g.normal(0, .35), g.uniform(0, 360), y=LAKE)
    for x, z in ((-34, -8), (34, 7.6), (-2, -25), (20, 25), (9, -25.4), (-20, 24.4), (33.4, -13)): put((kit.lilies, 1 + int(g.integers(3))), x, z, y=LAKE + .01)


# ---- the ground ----
RAMP = 5.2
WATER = unary_union([rect(3.7, -23, 6.3, -11), rect(-6.3, 11, -3.7, 23), rect(14.9, -16.1, 22.1, -10.9), rect(-22.1, 10.9, -14.9, 16.1)])
ISLAND = rect(-EDGE[0], -EDGE[1], EDGE[0], EDGE[1])
PATHS = unary_union([LineString(p).buffer(w) for p, w in (([(8.2, 8), (9, 13.9), (29, 13.9)], .95), ([(18, 7), (18, 21)], .75), ([(9, 13.9), (8.6, 20.5)], .7), ([(28.6, 8), (28.4, 13.9)], .7))])


def wild():
    a, b, c = field(1, 5.5), field(2, 2.0), field(3, .7)
    def at(x, z):
        """0 where the stones are swept clean, 1 where the green has won."""
        single = np.isscalar(x)
        x, z = np.atleast_1d(x).astype(float), np.atleast_1d(z).astype(float)
        w = .5 + .30 * a(x, z) + .16 * b(x, z) + .08 * c(x, z)
        rim = np.maximum(np.abs(x) / HALF[0], np.abs(z) / HALF[1])
        w = w - .62 + .42 * smooth(.62, 1.0, rim)
        garden = smooth(6.2, 8.2, x) * smooth(7.6, 9.2, z)
        w = np.maximum(w, garden * (.75 + .14 * b(x, z)))
        near = np.full(x.shape, 9.0)
        for q in walls:
            if q["height"] < .5: continue
            dx, dz = x - q["center"][0], z - q["center"][1]
            if q["circle"]: d = np.hypot(dx, dz) - q["half"][0]
            else:
                t = np.radians(q["angle"]); u, v = dx * np.cos(t) - dz * np.sin(t), dx * np.sin(t) + dz * np.cos(t)
                d = np.hypot(np.maximum(np.abs(u) - q["half"][0], 0), np.maximum(np.abs(v) - q["half"][1], 0))
            near = np.minimum(near, d)
        w = w + .48 * np.exp(-np.maximum(near, 0) / .42)
        middle = 1 - smooth(5.0, 9.5, np.hypot(x, z))
        w = np.clip(w * (1 - .55 * middle), 0, 1)
        return float(w[0]) if single else w
    return at


def lay(W):
    """All the paving, in chunks, and the earth below it."""
    c = Chunks()
    water = WATER.buffer(.46, join_style="mitre")
    inner = ISLAND.buffer(-.46, join_style="mitre")
    disc = Point(0, 0).buffer(8.75, 48)
    taken = [disc, water]
    broken = field(11, 1.1); low = field(12, 3.5)

    def pave(area, stones, missing=.60, crack=.12, y=0.0, own=True, sunk=1.0, **k):
        area = area.intersection(inner)
        for t in taken[(0 if own else 1):]: area = area.difference(t)
        prepare(area)
        for p in stones:
            if not area.intersects(p): continue
            for q in parts(p.intersection(area)) if not area.contains(p) else [p]:
                x, z = q.centroid.coords[0]
                w = float(W(x, z)); n = float(broken(x, z)[0])
                if w + .13 * n > missing: continue
                sink = -.020 * smooth(.25, .6, w) - .006 * float(low(x, z)[0] > 1.2)
                for r in (cracked(q, g) if g.random() < crack + .3 * (w > .35) and q.area > .16 else [q]):
                    slab(c.at(x, z), r, g, y + sunk * sink + (g.normal(0, .004) if r is not q else 0), tilt=.35 + 1.2 * w, **k)

    # the round of the bell: dark stones, pale border, a compass of worn inlay
    for i, (r, w, n, t) in enumerate(((5.62, .95, 34, 1.0), (6.57, .28, 60, .72), (6.85, 1.05, 38, 1.08), (7.90, .80, 52, .92))):
        for p in rings(r, [w], [n], g):
            x, z = p.centroid.coords[0]
            if float(W(x, z)) + .1 * float(broken(x, z)[0]) > .62: continue
            for q in (cracked(p, g) if g.random() < .16 else [p]): slab(c.at(x, z), q, g, -.012 * float(W(x, z)), tint=t, spread=.06)
    for p in rings(5.18, [.42], [30], g):                                # raised rim of the shallow pool
        x, z = p.centroid.coords[0]; slab(c.at(x, z), p, g, .035, bevel=.035, thick=.24, tint=1.10, spread=.06)
    for p in rings(1.4, [.85, .95, .95, 1.0], [12, 19, 26, 34], g):
        x, z = p.centroid.coords[0]
        if g.random() < .06: continue
        for q in (cracked(p, g) if g.random() < .3 else [p]): slab(c.at(x, z), q, g, -.085 + g.normal(0, .008), tint=.80, tilt=1.0)

    church, walk, dock, yard = rect(-31, -22, -6.9, -8.2), rect(6.9, -22, 31, -8.6), rect(-31, 8.7, -6.9, 22), rect(6.9, 8.4, 31, 22)
    aisle = rect(-26.6, -15.1, -7.2, -12.7)
    pave(aisle, courses(aisle.buffer(.6), (.62, .62), (.62, .62), g, 45), .75, .10, tint=1.10, spread=.16)            # two tones by chance, like a worn chequer
    for z in (-15.35, -12.70): pave(rect(-26.6, z, -7.2, z + .25), courses(rect(-26.6, z, -7.2, z + .25), (.26, .26), (.7, 1.2), g), .75, .05, tint=.70)
    taken.append(rect(-26.6, -15.35, -7.2, -12.45))
    pave(church, courses(church, (.80, 1.05), (.9, 1.7), g), .66, .18, tint=1.02)
    pool = rect(13.4, -16.9, 23.6, -10.1)
    pave(pool, courses(pool, (.40, .52), (.5, .95), g), .72, .10, tint=1.10)
    taken.append(pool)
    pave(walk, courses(walk, (.55, .75), (.6, 1.15), g), .64, .14, tint=1.0)
    deck = [rect(-24.4, 16.45, -12.6, 17.15), rect(-24.4, 9.85, -12.6, 10.5)]
    pave(dock, voronoi(dock, .40, g, .16), .66, 0, tint=.88, bevel=.045, worn=.004, joint=.010, spread=.15)
    pave(yard.intersection(PATHS), voronoi(yard, .62, g, .24), 1.2, .10, y=.034, sunk=.3, joint=.030, tint=1.0)
    taken += [church, walk, dock, yard]
    rest = ISLAND
    pave(rest, courses(rest, (.52, .98), (.60, 1.55), g, -9), .60, .22, joint=.010, spread=.12)
    # earth
    solid = WATER.union(Point(0, 0).buffer(5.0, 32)); prepare(solid)
    bump, fine = field(21, 1.6), field(22, .5)
    canal = WATER.buffer(.30, join_style="mitre"); prepare(canal)

    def height(x, z):
        w = W(x, z)
        y = -.036 + .030 * smooth(.40, .66, w) + .010 * bump(x, z) + .006 * fine(x, z)
        y = np.minimum(y, .012)
        y = np.where(contains_xy(canal, x, z), -1.0 + .10 * bump(x, z), y)
        y = np.where(np.hypot(x, z) < 5.3, -.14, y)
        rim = np.maximum(np.abs(x) - EDGE[0] + .26, np.abs(z) - EDGE[1] + .26) > 0
        return np.where(rim, np.minimum(y, -.12), y)

    def colour(x, z, y):
        w = W(x, z)
        dark = .62 + .30 * smooth(.35, .7, w)
        dark = np.where(y < -.5, .45, dark)
        return np.stack([dark, dark, dark * .98, np.ones_like(dark)], -1)
    lx = [3.4, 3.7, 6.3, 6.6, 14.6, 14.9, 22.1, 22.4, EDGE[0] - .26, EDGE[0]]; lz = [10.7, 11.0, 10.6, 10.9, 16.1, 16.4, EDGE[1] - .26, EDGE[1]]
    G.earth(c, height, colour, sorted(lx + [-v for v in lx]), sorted(lz + [-v for v in lz]))
    return c


def green(W):
    """Grass, weeds and leaves where nothing is paved."""
    keep = 0
    clear = [(w["center"], max(w["half"]) + .05) for w in walls if w["height"] > .5]
    wet = WATER.buffer(.55)
    while keep < 520:
        x, z = g.uniform(-30.6, 30.6), g.uniform(-21.6, 21.6)
        w = float(W(x, z))
        if w < .52 or g.random() > (w - .45) * 2 or np.hypot(x, z) < 8.8 or wet.contains(Point(x, z)): continue
        if PATHS.contains(Point(x, z)) and g.random() < .85: continue
        keep += 1
        k = g.random()
        put((kit.grass, 1 + keep % 4, .24) if k < .62 else (kit.dry_grass, 1 + keep % 3) if k < .84 else env("weed") if k < .90 else env("fern_small") if k < .97 else env("groundcover"), x, z, g.uniform(0, 360), y=-.01, scale=g.uniform(.75, 1.3), shadow=False)
    for n in range(420):                                               # the graveyard is long unmown
        x, z = g.uniform(7.2, 30.6), g.uniform(8.9, 21.7)
        if PATHS.contains(Point(x, z)) and g.random() < .93: continue
        if any(np.hypot(x - c[0], z - c[1]) < r for c, r in clear): continue
        put((kit.grass, 1 + n % 4, .24) if n % 3 else (kit.dry_grass, 1 + n % 3), x, z, g.uniform(0, 360), y=-.01, scale=g.uniform(.8, 1.7), shadow=False)
    for n in range(46):
        a, r = g.uniform(0, 6.283), 3.2 + abs(g.normal(0, 4.2)); x, z = -1.5 + r * np.cos(a) + 1.5, -17 + r * np.sin(a) * .8 + 1.2
        if abs(x) < 30 and -21 < z < 21 and not WATER.contains(Point(x, z)): put((kit.fallen_leaves, 1 + n % 8), x, z, g.uniform(0, 360), shadow=False)
    for n in range(40):
        x, z = g.uniform(-30, 30), g.uniform(-20.5, 20.5)
        if float(W(x, z)) > .34 and not WATER.contains(Point(x, z)): put((kit.fallen_leaves, 1 + n % 8), x, z, g.uniform(0, 360), shadow=False)


COVER = (34.0, 25.0)


def cover(W):
    """What the shaders lay over the ground, one picture for the whole map: red moss, green water, blue mist, alpha how open the sky is."""
    n = (1360, 1000)
    x, z = np.meshgrid((np.arange(n[0]) + .5) / n[0] * 2 * COVER[0] - COVER[0], (np.arange(n[1]) + .5) / n[1] * 2 * COVER[1] - COVER[1])
    w = W(x, z)
    a, b, c = field(31, 3.2), field(32, 1.2), field(33, .45)
    moss = smooth(.18, .80, w + .05 * b(x, z) + .05 * c(x, z))
    moss = moss * (1 - .72 * contains_xy(PATHS, x, z))
    off = lambda poly: ndimage.distance_transform_edt(~contains_xy(poly, x, z)) * (2 * COVER[0] / n[0])
    shore = np.minimum(off(WATER), np.minimum(EDGE[0] - np.abs(x), EDGE[1] - np.abs(z)).clip(0))
    r = np.hypot(x, z)
    wet = smooth(.55, 1.25, .55 * a(x, z) + .32 * b(x, z) + .10 * c(x, z) + .9 * np.exp(-shore / .8) + .55 * np.exp(-np.maximum(r - 5.2, 0) / 1.4))
    dock = smooth(-6, -8, x) * smooth(8, 10, z); wet = np.clip(wet + .22 * dock, 0, 1)
    wet = np.where(r < 5.15, 1.0, wet)
    garden = smooth(6, 9, x) * smooth(7, 10, z)
    wet = wet * (1 - .75 * garden) * (1 - .6 * smooth(-6, -9, x) * smooth(-8, -9.5, z) * (z > -21))
    mist = np.clip(.95 * np.exp(-np.maximum(shore - .1, 0) / 1.7) + .55 * garden + .35 * np.exp(-((r - 3.6) / 2.2) ** 2) + .10 + .10 * a(x, z), 0, 1)
    tall = np.zeros(x.shape)                                           # soft shade below walls and crowns
    for q in walls:
        t = np.radians(q["angle"]); dx, dz = x - q["center"][0], z - q["center"][1]; u, v = dx * np.cos(t) - dz * np.sin(t), dx * np.sin(t) + dz * np.cos(t)
        inside = np.hypot(dx, dz) < q["half"][0] if q["circle"] else (np.abs(u) < q["half"][0]) & (np.abs(v) < q["half"][1])
        tall = np.where(inside & (q["height"] > .5), np.maximum(tall, q["height"]), tall)
    tall = np.maximum(tall, np.where((z < -21.9) & ((x < -7.2) | (x > 7)), 5.0, 0)); tall = np.maximum(tall, np.where((x < -30.9) & (z < -6.5), 5.0, 0))
    px = n[0] / (2 * COVER[0])
    near = ndimage.gaussian_filter(np.minimum(tall, 1.4), .55 * px) * .42 + ndimage.gaussian_filter(tall, 1.8 * px) * .17
    near += .35 * np.exp(-(((x + 1.5) ** 2 + (z + 17) ** 2) / 3.6 ** 2))
    open_ = np.clip(1 - near * smooth(2.6, 5.0, r), .42, 1)          # the bell itself stays free
    out = np.stack([moss, wet, mist, open_], -1)
    return Image.fromarray((np.clip(out, 0, 1) * 255 + .5).astype(np.uint8))


def make(job):
    name, f, a = job
    m = f(*a)
    write_glb(ROOT / "assets" / MODELS / f"{name}.glb", m)
    return name, m.triangles()


def main():
    out = ROOT / "assets" / MODELS
    out.mkdir(parents=True, exist_ok=True)
    for f in out.glob("*.glb"): f.unlink()
    middle(); nave(); garden(); cloister(); quay(); between(); shore()
    W = wild()
    green(W)
    count = 0
    for i, m in enumerate(lay(W).all()):
        write_glb(out / f"ground_{i}.glb", m); count += m.triangles()
        props.append(dict(model=f"{MODELS}/ground_{i}.glb", pos=[0, 0, 0]))
    print("ground", count, "triangles")
    w = Mesh(); G.sheet(w, rect(-95, -75, 95, 75), LAKE, 5); write_glb(out / "lake.glb", w)
    w = Mesh(); G.sheet(w, Point(0, 0).buffer(5.22, 24), -.004, 1); write_glb(out / "pond.glb", w)
    for n in ("lake", "pond"): props.append(dict(model=f"{MODELS}/{n}.glb", pos=[0, 0, 0], shadow=False))
    cover(W).save(ROOT / "assets" / MODELS / "cover.png", optimize=True)
    with multiprocessing.Pool(4) as pool: made = dict(pool.map(make, [(n, f, a) for n, (f, a) in pieces.items()], chunksize=4))
    print(len(made), "pieces", sum(made.values()), "triangles;", "placed", sum(made.get(p["model"].split("/")[-1][:-4], 0) for p in props), "in", len(props), "props")
    # Where the tollcrabs live, each group with its twin on the other side of the bell.
    camps = [dict(at=[s * x, s * y], who=who) for x, y, who in (
        (0, -8.9, ["tollcrab", "tollcrab", "great_tollcrab"]), (-14.2, -13.9, ["tollcrab"] * 4), (8.8, -15.2, ["tollcrab"] * 3)) for s in (1, -1)]
    arena = dict(name="Knellwater", title="Knellwater", environment="env/knellwater.hdr", half=list(HALF),
                 look=dict(cover=f"{MODELS}/cover.png", coverHalf=list(COVER), sunDir=[.55, -.62, .46], sunColor=[13.2, 9.9, 6.7], ambient=.78, skyTint=[.80, .97, 1.24], canopy=.40,
                           fogColor=[.075, .095, .135], fogDensity=.007, mist=.30, shafts=.32, lake=LAKE),
                 walls=walls, props=props, lights=lights, camps=camps, spawns=[[-13, 0], [13, 0]])
    def rows(v): return "[\n" + ",\n".join("    " + json.dumps(x) for x in v) + "\n  ]"
    text = "{\n" + ",\n".join(f'  "{k}": {rows(v) if k in ("walls", "props", "lights", "camps") else json.dumps(v)}' for k, v in arena.items()) + "\n}\n"
    (ROOT / "assets/arena/knellwater.json").write_text(text)


if __name__ == "__main__": main()
