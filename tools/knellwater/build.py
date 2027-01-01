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
import outskirts
from plan import MODELS, env, g, lamp, light, lights, pieces, props, put, wall, walls
from ground import ABBEY, EDGE, HALF, LAKE, MOAT, Chunks, cracked, courses, field, parts, rings, slab, smooth, voronoi
from mesh import Mesh, box, hewn, stone_tint, write_glb
from shapely import contains_xy, prepare
from shapely.geometry import LineString, Point, box as rect
from shapely.ops import unary_union

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")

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
        if i == 2: put((kit.arch, 160, 1.6), -18.6, -22.3, thin=True); continue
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
        if abs(x - 18.6) < 2.6: continue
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
    put((kit.wall, 161, 5.6, 2.4, .72, .5), 31.3, -18.7, 90); put((kit.wall, 163, 4.2, 1.9, .72, .5), 31.3, -9.6, 90)


def quay():
    """South-west: boats and cargo around a basin."""
    p = [((kit.cargo, 170, 3.8), 0), ((kit.net_rack, 171, 3.8), 0), ((kit.low_wall, 172, 3.8), 0), ((kit.cargo, 173, 3.8), 0), ((kit.net_rack, 174, 4.4), 90), ((kit.cargo, 175, 4.4), 90)]
    for (piece, yaw), (x, z) in zip(p, ((-14.2, 9.3), (-22.8, 9.3), (-14.2, 17.7), (-22.8, 17.7), (-25.4, 13.5), (-11.6, 13.5))): put(piece, x, z, yaw)
    put((kit.boat, 1), -19.4, 13.3, 78, y=LAKE + .16); put((kit.boat, 2, 3.6), -16.6, 14.9, 25, y=LAKE + .14)
    for x, z in ((-22.4, 10.6), (-14.6, 10.6), (-22.4, 16.4), (-14.6, 16.4)): put((kit.pile, 1 + int(x < -20)), x, z, g.uniform(0, 360))
    for x, z, k in ((-28.9, 10.2, "barrel_a"), (-28.2, 10.6, "barrel_a"), (-29.1, 11.1, "barrel_a"), (-27.9, 19.9, "barrel_broken"), (-9.3, 20.5, "barrel_a"), (-8.6, 20.2, "barrel_a")): put(env(k), x, z, g.uniform(0, 360))
    lamp(-29.3, 17.0, 0, seed=3); lamp(-12.7, 20.9, 60, seed=2); lamp(-10.4, 9.0, 160, 2.6)


def between():
    """Canals, the great tree and the fallen tower."""
    wall(5, -19.52, 1.3, 3.18, low=True, height=.15); wall(5, -12.33, 1.3, 1.33, low=True, height=.15)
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
    lamp(-7.0, -20.9, -30, seed=4); lamp(-3.0, 20.7, 160); lamp(2.4, -9.6, 90, 2.6, seed=4) if False else None


def shore():
    """The rim of the platform and what stands in the lake."""
    s = 0
    def edge(x0, z0, x1, z1, make, step=3.0):
        nonlocal s
        a, b = np.array([x0, z0], float), np.array([x1, z1], float); l = np.linalg.norm(b - a); n = max(1, round(l / step)); yaw = np.degrees(np.arctan2(-(b - a)[1], (b - a)[0]))
        for i in range(n):
            s += 1; c = a + (b - a) * (i + .5) / n; put(make(s, round(l / n, 2)), *c, yaw)
    kerbs = lambda k, l: (kit.kerb, 200 + k % 5, l)
    for X, Z in (EDGE, ABBEY):                                                                  # water lies to the right of the way round
        edge(X, Z, X, -Z, kerbs); edge(-X, -Z, -X, Z, kerbs); edge(-X, Z, X, Z, kerbs); edge(X, -Z, -X, -Z, kerbs)
    def around(x0, z0, x1, z1):
        edge(x0, z0, x1, z0, kerbs, 2.6); edge(x1, z1, x0, z1, kerbs, 2.6); edge(x0, z1, x0, z0, kerbs, 2.6); edge(x1, z0, x1, z1, kerbs, 2.6)
    around(-MOAT[0], -MOAT[1], MOAT[0], MOAT[1])
    for q in (1, -1):
        a = lambda x0, z0, x1, z1: around(*(np.sort([q * x0, q * x1])[[0]]), *(np.sort([q * z0, q * z1])[[0]]), *(np.sort([q * x0, q * x1])[[1]]), *(np.sort([q * z0, q * z1])[[1]]))
        a(14.9, -16.1, 22.1, -10.9)
        for x, z, hx, hz in outskirts.POOLS: a(x - hx, z - hz, x + hx, z + hz)
        for x, d in ((3.7, 1), (6.3, -1)):                                                     # canal: two long sides and the end
            z0, z1 = -ABBEY[1], -11.0
            if d > 0: edge(q * x, q * z1, q * x, q * z0, kerbs, 2.7)
            else: edge(q * x, q * z0, q * x, q * z1, kerbs, 2.7)
        edge(q * 6.3, -11 * q, q * 3.7, -11 * q, kerbs, 2.6)
    rail = lambda k, l: (kit.balustrade, 220 + k % 4, l, (.05, .15, .3, .1)[k % 4])
    for q in (1, -1):
        edge(-31.4 * q, -6.6 * q, -31.4 * q, -2.5 * q, rail, 3.3); edge(-31.4 * q, 2.5 * q, -31.4 * q, 7.4 * q, rail, 3.3); edge(-3.6 * q, -22.35 * q, 3.4 * q, -22.35 * q, rail, 3.3)
        for x, z in ((-31.4, -2.6), (-31.4, 2.6), (-6.9, -22.35), (-3.75, -22.35)): put((kit.post, 1), q * x, q * z)
        X, Z = EDGE[0] - .3, EDGE[1] - .3                                                       # above the lake
        edge(-X * q, -21 * q, -X * q, 21 * q, rail, 3.3); edge(-30 * q, Z * q, 30 * q, Z * q, rail, 3.3); edge(X * q, -46 * q, 38 * q + (X - 66.6) * q, -46.6 * q, rail, 3.3) if False else None
    # drowned walls, islets and boats, as far out from the shore as they were when this was all there was
    near = put
    def out(piece, x, z, *a, **k):
        for s, t in ((1, 1), (-1, 1)):
            q = x * s + 9 * (s < 0)
            near(piece, q * EDGE[0] / 30.9 if abs(x) < 30.9 else np.sign(q) * (EDGE[0] + max(1.2, abs(q) - 30.9)), z * EDGE[1] / 21.9 if abs(z) < 21.9 else np.sign(z) * (EDGE[1] + abs(z) - 21.9), *a, **k)
    out((kit.arch, 230, 2.1), -4.2, -28.6, 12, y=-1.3); out((kit.pier, 231, 4.6, 2.6), 2.6, -26.8, y=-1.2); out((kit.pier, 232, 4.6, 1.9), 6.4, -29.4, y=-1.1); out((kit.stump_tower, 233, 2.6, 2.6), 13.5, -29, y=-1.2)
    out((kit.window_wall, 234, 4.4, 6.2, .8, 1.15, 1.1, 3.1, .9, .5, 0), -14, -29.5, -8, y=-1.6); out((kit.pier, 235, 4.6), -21.5, -28.4, y=-1.4); out((kit.pier, 236, 4.6, 2.2), -27.5, -29.4, y=-1.2)
    out((kit.arch, 237, 1.9), 38.5, -3.5, 78, y=-1.4); out((kit.pier, 238, 4.6, 2.0), 36.6, 3.8, y=-1.2); out((kit.wall, 239, 5, 2.6, .8, .5), -38.6, -4.6, 84, y=-1.4)
    out((kit.boat, 3, 4.6), -34.0, 12.4, 8, y=LAKE + .16); out((kit.boat, 4), -33.6, 17.6, -14, y=LAKE + .16); out((kit.boat, 5), -17.5, 25.2, 84, y=LAKE + .16); out((kit.boat, 3, 4.6), 34.4, -1.6, 24, y=LAKE + .16)
    isles = [(34.6, -20.2, 1.5, 1), (35.6, 11.5, 1.2, 1), (-36.5, -16.5, 1.4, 1), (21, -28.5, 1.4, 1), (30.5, -28.2, 1.3, 1), (-36.4, 3.2, 1.0, 1), (12, 26.6, 1.0, 0), (24.5, 27.4, 1.2, 0), (0, 27.6, .9, 0), (-28, 27.4, 1.1, 0), (36, 20, 1.2, 0), (-8.6, -27.4, 1.0, 0), (39, -11.5, 1.2, 1)]
    for i, (x, z, k, tree) in enumerate(isles):
        for j in range(4): a = j * 1.7 + i; out((kit.boulder, 240 + (i + j) % 4), x + 1.5 * k * np.cos(a) * (j > 0), z + 1.4 * k * np.sin(a) * (j > 0), g.uniform(0, 360), y=-.55 if j else -.35, scale=k * (1.7 if j == 0 else g.uniform(.6, 1.1)))
        if tree: out((kit.tree, 250 + i % 3, 6.2, 2.9, .30, 1.0, False, .85, 520), x, z, g.uniform(0, 360), y=.15, scale=g.uniform(.9, 1.15), thin=True)
        for j in range(5): a = j * 1.26 + i; out((kit.reeds, 1 + (i + j) % 3), x + 2.3 * k * np.cos(a), z + 2.2 * k * np.sin(a), g.uniform(0, 360), y=LAKE)
        out((kit.lilies, 1 + i % 3), x + 3.1 * k, z + 1.2, g.uniform(0, 360), y=LAKE + .01)
    for x, z in ((-10.6, -23.0), (3.0, -23.2), (7.4, -23.4), (32.4, -4.4), (32.2, 4.2), (32.3, 16), (-32.2, -4.2), (-32.6, 2.0), (-7.4, 23), (4.4, 23.1), (15, 23), (27.6, 23), (-25.2, 23.1), (32.3, 21), (-32.4, 21.6)):
        for j in range(2): out((kit.reeds, 1 + int(g.integers(3))), x + g.normal(0, .5), z + g.normal(0, .35), g.uniform(0, 360), y=LAKE)
    for x, z in ((-34, -8), (34, 7.6), (-2, -25), (20, 25), (9, -25.4), (-20, 24.4), (33.4, -13)): out((kit.lilies, 1 + int(g.integers(3))), x, z, y=LAKE + .01)


# ---- the ground ----
RAMP = 5.2
WATER = unary_union([outskirts.MOAT_WATER, outskirts.POOL_WATER, rect(3.7, -23, 6.3, -11), rect(-6.3, 11, -3.7, 23), rect(14.9, -16.1, 22.1, -10.9), rect(-22.1, 10.9, -14.9, 16.1)])
ISLAND = rect(-EDGE[0], -EDGE[1], EDGE[0], EDGE[1])
INNER = rect(-ABBEY[0], -ABBEY[1], ABBEY[0], ABBEY[1])
PATHS = unary_union([LineString(p).buffer(w) for p, w in (([(8.2, 8), (9, 13.9), (29, 13.9)], .95), ([(18, 7), (18, 21)], .75), ([(9, 13.9), (8.6, 20.5)], .7), ([(28.6, 8), (28.4, 13.9)], .7))])


def zone(x, z, x0, z0, x1, z1, soft=2.0):
    """1 inside a rectangle, 0 outside, with a soft edge."""
    return smooth(x0 - soft, x0 + soft, x) * (1 - smooth(x1 - soft, x1 + soft, x)) * smooth(z0 - soft, z0 + soft, z) * (1 - smooth(z1 - soft, z1 + soft, z))


def around_walls(reach, fine=.125):
    """How far every place is from the next wall, up to `reach`, as something that can be asked."""
    n = [int(2 * (e + 4) / fine) for e in EDGE]
    d = np.full((n[1], n[0]), float(reach))
    for q in walls:
        if q["height"] < .5: continue
        c, h = q["center"], max(q["half"]) * 1.5 + reach
        i0, i1 = [int(np.clip((c[0] + s * h + EDGE[0] + 4) / fine, 0, n[0])) for s in (-1, 1)]; j0, j1 = [int(np.clip((c[1] + s * h + EDGE[1] + 4) / fine, 0, n[1])) for s in (-1, 1)]
        x, z = np.meshgrid((np.arange(i0, i1) + .5) * fine - EDGE[0] - 4 - c[0], (np.arange(j0, j1) + .5) * fine - EDGE[1] - 4 - c[1])
        if q["circle"]: e = np.hypot(x, z) - q["half"][0]
        else:
            t = np.radians(q["angle"]); u, v = x * np.cos(t) - z * np.sin(t), x * np.sin(t) + z * np.cos(t)
            e = np.hypot(np.maximum(np.abs(u) - q["half"][0], 0), np.maximum(np.abs(v) - q["half"][1], 0))
        d[j0:j1, i0:i1] = np.minimum(d[j0:j1, i0:i1], e)
    return lambda x, z: ndimage.map_coordinates(d, [(z + EDGE[1] + 4) / fine - .5, (x + EDGE[0] + 4) / fine - .5], order=1, mode="nearest")


# How green each quarter is, compared to the abbey.
QUARTERS = [(-70, -21, -33, 21, .44), (33, -21, 70, 21, .20), (-34, -50, 34, -24, .62), (-34, 24, 34, 50, .10), (-70, -50, -34, -21, .32), (34, 21, 70, 50, .22), (34, -50, 70, -21, .52), (-70, 21, -34, 50, .40)]


def wild():
    a, b, c = field(1, 5.5), field(2, 2.0), field(3, .7)
    near = around_walls(3.0)
    roads = unary_union([outskirts.ROADS, outskirts.FOOTPATHS]); prepare(roads)
    def at(x, z):
        """0 where the stones are swept clean, 1 where the green has won."""
        single = np.isscalar(x)
        x, z = np.atleast_1d(x).astype(float), np.atleast_1d(z).astype(float)
        w = .5 + .30 * a(x, z) + .16 * b(x, z) + .08 * c(x, z)
        rim = np.maximum(np.abs(x) / 30, np.abs(z) / 21)
        here = zone(x, z, -MOAT[0], -MOAT[1], MOAT[0], MOAT[1], 1.0)
        far = sum(zone(x, z, *q[:4]) * q[4] for q in QUARTERS)
        w = w - .62 + .42 * smooth(.62, 1.0, rim) * here + far
        garden = smooth(6.2, 8.2, x) * smooth(7.6, 9.2, z) * here
        w = np.maximum(w, garden * (.75 + .14 * b(x, z)))
        w = np.where(contains_xy(roads, x, z), w - .22, w)
        w = w + .48 * np.exp(-np.maximum(near(x, z), 0) / .42)
        middle = 1 - smooth(5.0, 9.5, np.hypot(x, z))
        w = np.clip(w * (1 - .55 * middle), 0, 1)
        return float(w[0]) if single else w
    return at


def around(pave, taken):
    """The streets, floors and yards outside the moat. Larger stones than in the abbey, and more bare earth."""
    for k, (cx, cz, doors, seed, roof) in enumerate(outskirts.HOUSES):
        for s in (1, -1):
            floor = rect(s * cx - 3.75, s * cz - 2.75, s * cx + 3.75, s * cz + 2.75)
            pave(floor, courses(floor, (.62, .80), (.7, 1.2), g, (k % 2) * 90), .80, .22, tint=.92 if s > 0 else .80, spread=.13); taken.append(floor)
    ring = Point(0, -36).buffer(6.4, 32)
    for r, w, n in ((1.75, 1.1, 14), (4.55, 1.5, 26)):
        for s in (1, -1): stones = list(rings(r, [w], [n], g, (0, 36 * s))); pave(Point(0, 36 * s).buffer(r + w, 32).difference(Point(0, 36 * s).buffer(r, 32)), stones, .80 if s > 0 else .70, .2, tint=1.06)
    taken += [Point(0, 36 * s).buffer(6.05, 32).difference(Point(0, 36 * s).buffer(4.55, 32)) for s in (1, -1)]
    for s in (1, -1): taken.append(Point(0, 36 * s).buffer(2.85, 32))
    west, east = rect(-67, -21.3, -34, 21.3), rect(34, -21.3, 67, 21.3)
    pave(outskirts.ROADS.intersection(rect(-67, -47, 34, 47)), voronoi(rect(-67, -47, -34, 47), .95, g, .22), .74, .10, tint=.96, joint=.016, spread=.13)
    pave(outskirts.ROADS.intersection(rect(34, -47, 67, 47)), courses(rect(34, -47, 67, 47), (.78, 1.0), (.9, 1.7), g), .74, .16, tint=.94, spread=.12)
    taken.append(outskirts.ROADS)
    pave(outskirts.FOOTPATHS, voronoi(rect(-34, -47, 34, -25), 1.05, g, .26), .95, .08, y=.03, sunk=.4, joint=.045)
    taken.append(outskirts.FOOTPATHS)
    market = rect(-34, 25.5, 34, 47); pave(market, voronoi(market, 1.0, g, .20), .60, .10, tint=.94, joint=.014, spread=.14); taken.append(market)
    pave(east, courses(east, (.85, 1.1), (1.0, 1.9), g), .46, .20, tint=.86, spread=.13); taken.append(east)
    court = rect(-61, -42, -40, -26); pave(court, courses(court, (.9, 1.15), (.95, 1.6), g, 45), .58, .18, tint=1.05, spread=.15); taken.append(court)
    keep = rect(34, 21.3, 66.5, 46.5); pave(keep, courses(keep, (.9, 1.2), (1.0, 1.9), g, 4), .50, .20, tint=.98, spread=.12); taken.append(keep)
    yard = rect(-66.5, 22.7, -34, 46.5); pave(yard, voronoi(yard, 1.15, g, .2), .42, .12, tint=.90, joint=.02); taken.append(yard)
    pave(rect(34, -46.5, 66.5, -21.3), courses(rect(34, -46.5, 66.5, -21.3), (1.1, 1.5), (1.2, 2.2), g, -18), .44, .25, tint=1.04, spread=.12)
    pave(west, voronoi(west, 1.1, g, .24), .34, .1, tint=.95, joint=.02)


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
    rest = INNER
    pave(rest, courses(rest, (.52, .98), (.60, 1.55), g, -9), .60, .22, joint=.010, spread=.12)
    taken.append(rect(-MOAT[0] + .46, -MOAT[1] + .46, MOAT[0] - .46, MOAT[1] - .46))
    around(pave, taken)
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
    lx = [3.4, 3.7, 6.3, 6.6, 14.6, 14.9, 22.1, 22.4]; lz = [10.7, 11.0, 10.6, 10.9, 16.1, 16.4]
    for own, rims in ((lx, (ABBEY[0], MOAT[0] + .26, EDGE[0])), (lz, (ABBEY[1], MOAT[1] + .26, EDGE[1]))): own += [v for q in rims for v in (q - .26, q)]
    for x, z, hx, hz in outskirts.POOLS:
        lx += [v for q in (x - hx, x + hx) for v in (q - .3 * (q < x), q + .3 * (q > x))]; lz += [v for q in (z - hz, z + hz) for v in (abs(q) - .3 * (q > z), abs(q) + .3 * (q < z))]
    G.earth(c, height, colour, sorted(lx + [-v for v in lx]), sorted(lz + [-v for v in lz]))
    return c


def green(W):
    """Grass, weeds and leaves where nothing is paved. Small things, so they are only drawn from nearby."""
    clear = [(w["center"], max(w["half"]) + .05) for w in walls if w["height"] > .5]
    wet = WATER.buffer(.55); prepare(wet); prepare(PATHS)
    def weeds(many, x1, z1, inside):
        keep = tries = 0
        while keep < many and tries < 60000:
            tries += 1
            x, z = g.uniform(-x1, x1), g.uniform(-z1, z1)
            if inside == (abs(x) > MOAT[0] or abs(z) > MOAT[1]): continue
            w = float(W(x, z))
            if w < .52 or g.random() > (w - .45) * 2 or np.hypot(x, z) < 8.8 or contains_xy(wet, x, z): continue
            if contains_xy(PATHS, x, z) and g.random() < .85: continue
            keep += 1
            k = g.random()
            put((kit.grass, 1 + keep % 4, .24) if k < .62 else (kit.dry_grass, 1 + keep % 3) if k < .84 else env("weed") if k < .90 else env("fern_small") if k < .97 else env("groundcover"), x, z, g.uniform(0, 360), y=-.01, scale=g.uniform(.75, 1.3 if inside else 1.7), shadow=False, reach=REACH)
    weeds(520, 30.6, 21.6, True); weeds(1500, 66, 46, False)
    for n in range(420):                                               # the graveyard is long unmown
        x, z = g.uniform(7.2, 30.6), g.uniform(8.9, 21.7)
        if contains_xy(PATHS, x, z) and g.random() < .93: continue
        if any(np.hypot(x - c[0], z - c[1]) < r for c, r in clear): continue
        put((kit.grass, 1 + n % 4, .24) if n % 3 else (kit.dry_grass, 1 + n % 3), x, z, g.uniform(0, 360), y=-.01, scale=g.uniform(.8, 1.7), shadow=False, reach=REACH)
    for n in range(46):
        a, r = g.uniform(0, 6.283), 3.2 + abs(g.normal(0, 4.2)); x, z = -1.5 + r * np.cos(a) + 1.5, -17 + r * np.sin(a) * .8 + 1.2
        if abs(x) < 30 and -21 < z < 21 and not contains_xy(WATER, x, z): put((kit.fallen_leaves, 1 + n % 8), x, z, g.uniform(0, 360), shadow=False, reach=REACH)
    for n in range(40):
        x, z = g.uniform(-30, 30), g.uniform(-20.5, 20.5)
        if float(W(x, z)) > .34 and not contains_xy(WATER, x, z): put((kit.fallen_leaves, 1 + n % 8), x, z, g.uniform(0, 360), shadow=False, reach=REACH)
    for n in range(120):                                               # and in the wood
        x, z = g.uniform(-34, 34), g.uniform(-46, -26)
        put((kit.fallen_leaves, 1 + n % 8), x, z, g.uniform(0, 360), shadow=False, reach=REACH)


REACH = 42                                                             # metres from which grass and leaves are drawn


COVER = (70.0, 50.0)


def cover(W):
    """What the shaders lay over the ground, one picture for the whole map: red moss, green water, blue mist, alpha how open the sky is."""
    n = (2240, 1600)
    x, z = np.meshgrid((np.arange(n[0]) + .5) / n[0] * 2 * COVER[0] - COVER[0], (np.arange(n[1]) + .5) / n[1] * 2 * COVER[1] - COVER[1])
    w = W(x.ravel(), z.ravel()).reshape(x.shape)
    ask = lambda f: f(x.ravel(), z.ravel()).reshape(x.shape)
    a, b, c = (ask(field(31, 3.2)), ask(field(32, 1.2)), ask(field(33, .45)))
    px = n[0] / (2 * COVER[0])
    here = zone(x, z, -MOAT[0], -MOAT[1], MOAT[0], MOAT[1], .8)
    moss = smooth(.18, .80, w + .05 * b + .05 * c)
    moss = moss * (1 - .72 * contains_xy(PATHS, x, z)) * (1 - .55 * contains_xy(unary_union([outskirts.ROADS, outskirts.FOOTPATHS]), x, z))
    off = lambda poly: ndimage.distance_transform_edt(~contains_xy(poly, x, z)) / px
    shore = np.minimum(off(WATER), np.minimum(EDGE[0] - np.abs(x), EDGE[1] - np.abs(z)).clip(0))
    r = np.hypot(x, z)
    wet = smooth(.55, 1.25, .55 * a + .32 * b + .10 * c + .9 * np.exp(-shore / .8) + .55 * np.exp(-np.maximum(r - 5.2, 0) / 1.4))
    dock = smooth(-6, -8, x) * smooth(8, 10, z) * here + zone(x, z, -34, 26, 34, 47) * .8 + zone(x, z, -67, 23, -35, 47) * .7; wet = np.clip(wet + .22 * dock, 0, 1)
    wet = np.where(r < 5.15, 1.0, wet)
    garden = smooth(6, 9, x) * smooth(7, 10, z) * here; trees = zone(x, z, -34, -47, 34, -26)
    wet = wet * (1 - .75 * garden) * (1 - .6 * smooth(-6, -9, x) * smooth(-8, -9.5, z) * (z > -21) * here) * (1 - .6 * trees)
    mist = np.clip(.95 * np.exp(-np.maximum(shore - .1, 0) / 1.7) + .55 * garden + .42 * trees + .30 * zone(x, z, -62, -43, -39, -25) + .28 * zone(x, z, 36, -46, 66, -22) + .35 * np.exp(-((r - 3.6) / 2.2) ** 2) + .10 + .10 * a, 0, 1)
    tall = np.zeros(x.shape)                                           # soft shade below walls and crowns
    for q in walls:
        if q["height"] <= .5: continue
        h = max(q["half"]) * 1.5; i0, i1 = [int(np.clip((q["center"][0] + s * h + COVER[0]) * px, 0, n[0])) for s in (-1, 1)]; j0, j1 = [int(np.clip((q["center"][1] + s * h + COVER[1]) * px, 0, n[1])) for s in (-1, 1)]
        at = np.s_[j0:j1, i0:i1]
        t = np.radians(q["angle"]); dx, dz = x[at] - q["center"][0], z[at] - q["center"][1]; u, v = dx * np.cos(t) - dz * np.sin(t), dx * np.sin(t) + dz * np.cos(t)
        inside = np.hypot(dx, dz) < q["half"][0] if q["circle"] else (np.abs(u) < q["half"][0]) & (np.abs(v) < q["half"][1])
        tall[at] = np.where(inside, np.maximum(tall[at], q["height"]), tall[at])
    tall = np.maximum(tall, np.where((np.abs(z + 22.25) < .4) & (tall > 0), 5.0, 0)); tall = np.maximum(tall, np.where((np.abs(x + 31.3) < .4) & (z < -6.5) & (tall > 0), 5.0, 0))
    near = ndimage.gaussian_filter(np.minimum(tall, 1.4), .55 * px) * .42 + ndimage.gaussian_filter(tall, 1.8 * px) * .17
    near += .35 * np.exp(-(((x + 1.5) ** 2 + (z + 17) ** 2) / 3.6 ** 2))
    for tx, tz in outskirts.TRUNKS: near += .30 * np.exp(-((x - tx) ** 2 + (z - tz) ** 2) / 3.0 ** 2)
    open_ = np.clip(1 - near * smooth(2.6, 5.0, r), .42, 1)          # the bell itself stays free
    out = np.stack([moss, wet, mist, open_], -1)
    return Image.fromarray((np.clip(out, 0, 1) * 255 + .5).astype(np.uint8))


def chart():
    """The map in the corner of the screen, as an engraving: water, ground, roads, crowns, and the walls lighter the taller they are."""
    n, over = (1024, 768), 2
    w, h = n[0] * over, n[1] * over
    x, z = np.meshgrid((np.arange(w) + .5) / w * 2 * HALF[0] - HALF[0], (np.arange(h) + .5) / h * 2 * HALF[1] - HALF[1])
    kx, kz = w / (2 * HALF[0]), h / (2 * HALF[1])
    colour = lambda c: np.asarray(c, float)
    out = np.empty((h, w, 3)); out[:] = colour((.185, .180, .178))
    grain = field(57, 2.2)(x.ravel(), z.ravel()).reshape(x.shape); out *= (1 + .10 * grain)[..., None]
    def lay_on(mask, c, a=1.0): m = (np.clip(mask, 0, 1) * a)[..., None]; out[:] = out * (1 - m) + colour(c) * m
    inside = zone(x, z, -ABBEY[0], -ABBEY[1], ABBEY[0], ABBEY[1], .3)
    lay_on(inside, (.262, .250, .236), .9)
    lay_on(contains_xy(unary_union([PATHS, outskirts.ROADS, outskirts.FOOTPATHS]), x, z).astype(float), (.385, .352, .295), .8)
    for tx, tz in outskirts.TRUNKS: lay_on(smooth(3.4, 1.2, np.hypot(x - tx, z - tz) + .5 * grain), (.140, .215, .135), .9)
    tall = np.zeros(x.shape)
    for q in walls:
        r = max(q["half"]) * 1.5; i0, i1 = [int(np.clip((q["center"][0] + s * r + HALF[0]) * kx, 0, w)) for s in (-1, 1)]; j0, j1 = [int(np.clip((q["center"][1] + s * r + HALF[1]) * kz, 0, h)) for s in (-1, 1)]
        at = np.s_[j0:j1, i0:i1]
        t = np.radians(q["angle"]); dx, dz = x[at] - q["center"][0], z[at] - q["center"][1]; u, v = dx * np.cos(t) - dz * np.sin(t), dx * np.sin(t) + dz * np.cos(t)
        here = np.hypot(dx, dz) < max(.4, q["half"][0]) if q["circle"] else (np.abs(u) < max(.32, q["half"][0])) & (np.abs(v) < max(.32, q["half"][1]))
        tall[at] = np.where(here, np.maximum(tall[at], .40 if q["low"] else .85), tall[at])
    water = contains_xy(WATER, x, z)
    lay_on(water & (tall == 0), (.420, .385, .325))                    # what nothing keeps anybody out of is a bridge
    water &= tall > 0
    lay_on(water, (.060, .125, .170))
    shore = ndimage.distance_transform_edt(water) / kx
    lay_on(water * (np.abs((shore % .9) - .45) < .10) * np.exp(-shore / 1.6), (.30, .42, .47), .4)
    tall[water & (tall < .5)] = 0
    lay_on(ndimage.gaussian_filter((tall > .5).astype(float), .7 * kx), (.02, .02, .025), .55)
    lay_on((tall > 0) * tall, (.80, .745, .640))
    out[:] *= (1 - .45 * np.clip(np.maximum(np.abs(x) / HALF[0], np.abs(z) / HALF[1]) - .86, 0, 1) / .14)[..., None]
    return Image.fromarray((np.clip(out * 1.25, 0, 1) * 255 + .5).astype(np.uint8)).resize(n, Image.LANCZOS)


def make(job):
    name, f, a = job
    m = f(*a)
    write_glb(ROOT / "assets" / MODELS / f"{name}.glb", m)
    return name, m.triangles()


def main():
    out = ROOT / "assets" / MODELS
    out.mkdir(parents=True, exist_ok=True)
    for f in out.glob("*.glb"): f.unlink()
    middle(); nave(); garden(); cloister(); quay(); between(); outskirts.build(); shore()
    W = wild()
    green(W)
    count = 0
    for i, m in enumerate(lay(W).all()):
        write_glb(out / f"ground_{i}.glb", m); count += m.triangles()
        props.append(dict(model=f"{MODELS}/ground_{i}.glb", pos=[0, 0, 0]))
    print("ground", count, "triangles", flush=True)
    w = Mesh(); G.sheet(w, rect(-210, -190, 210, 190), LAKE, 5); write_glb(out / "lake.glb", w)
    w = Mesh(); G.sheet(w, Point(0, 0).buffer(5.22, 24), -.004, 1); write_glb(out / "pond.glb", w)
    for n in ("lake", "pond"): props.append(dict(model=f"{MODELS}/{n}.glb", pos=[0, 0, 0], shadow=False))
    cover(W).save(ROOT / "assets" / MODELS / "cover.png", optimize=True)
    chart().save(ROOT / "assets" / MODELS / "chart.png", optimize=True)
    with multiprocessing.Pool(4) as pool: made = dict(pool.map(make, [(n, f, a) for n, (f, a) in pieces.items()], chunksize=4))
    print(len(made), "pieces", sum(made.values()), "triangles;", "placed", sum(made.get(p["model"].split("/")[-1][:-4], 0) for p in props), "in", len(props), "props")
    # Where the tollcrabs live, each group with its twin on the other side of the bell.
    camps = [dict(at=[s * x, s * y], who=who) for x, y, who in (
        (0, -8.9, ["tollcrab", "tollcrab", "great_tollcrab"]), (-14.2, -13.9, ["tollcrab"] * 4), (8.8, -15.2, ["tollcrab"] * 3),
        (-51, -17.4, ["tollcrab"] * 3), (-8.6, -34.6, ["tollcrab", "tollcrab", "great_tollcrab"]), (60.6, -26.8, ["tollcrab"] * 3)) for s in (1, -1)]
    arena = dict(name="Knellwater", title="Knellwater", environment="env/knellwater.hdr", half=list(HALF),
                 look=dict(chart=f"{MODELS}/chart.png", cover=f"{MODELS}/cover.png", coverHalf=list(COVER), sunDir=[.55, -.62, .46], sunColor=[13.2, 9.9, 6.7], ambient=.78, skyTint=[.80, .97, 1.24], canopy=.40,
                           fogColor=[.075, .095, .135], fogDensity=.007, mist=.30, shafts=.32, lake=LAKE),
                 walls=walls, props=props, lights=lights, camps=camps, prize=dict(at=[0, 0], radius=5, height=3.1, first=30, every=45), crates=dict(start=26, most=30, every=6), stride=.35, limit=150, spawns=[[-41, 0], [41, 0]])
    def rows(v): return "[\n" + ",\n".join("    " + json.dumps(x) for x in v) + "\n  ]"
    text = "{\n" + ",\n".join(f'  "{k}": {rows(v) if k in ("walls", "props", "lights", "camps") else json.dumps(v)}' for k, v in arena.items()) + "\n}\n"
    (ROOT / "assets/arena/knellwater.json").write_text(text)


if __name__ == "__main__": main()
