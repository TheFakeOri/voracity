"""What lies around the abbey, across its moat: a drowned village (west) and the bell foundry (east), the old wood (north) and the fish market (south),
the tomb of the abbots (north-west) and the light tower (south-east), the fallen giant (north-east) and the boatyard (south-west).
Quarters that face each other across the bell have the same footprint, so that nobody starts from the better side."""
import numpy as np
import kit
import town
from ground import ABBEY, EDGE, LAKE, MOAT
from plan import env, g, lamp, light, pair, put, wall
from shapely.geometry import LineString, Point, box as rect
from shapely.ops import unary_union

# ---- the moat and the ways across ----
NORTH = (-18.6, -5.2, 13.7)                     # x of the bridges on the north side; those on the south side are their twins
WEST = ((0, 4.4), (13.5, 2.7))                  # z and width of those on the west side
MID = ((ABBEY[0] + MOAT[0]) / 2, (ABBEY[1] + MOAT[1]) / 2)
SPAN = MOAT[0] - ABBEY[0]
MOAT_WATER = rect(-MOAT[0], -MOAT[1], MOAT[0], MOAT[1]).difference(rect(-ABBEY[0], -ABBEY[1], ABBEY[0], ABBEY[1]))
POOLS = [(44.6, -42.2, 2.7, 1.5), (61.2, -23.6, 2.3, 1.6)]
POOL_WATER = unary_union([rect(s * x - hx, s * z - hz, s * x + hx, s * z + hz) for x, z, hx, hz in POOLS for s in (1, -1)])


def low(x0, z0, x1, z1, height=.15):
    """Water or a railing: nobody walks there, but shots pass."""
    if x1 - x0 > .05 and z1 - z0 > .05: wall((x0 + x1) / 2, (z0 + z1) / 2, round((x1 - x0) / 2, 3), round((z1 - z0) / 2, 3), low=True, height=height)


def moat():
    cuts = [-MOAT[0]] + [v for x in NORTH for v in (x - 1.34, x + 1.34)] + [MOAT[0]]
    for a, b in zip(cuts[::2], cuts[1::2]): low(a, -MOAT[1], b, -ABBEY[1])
    cuts = [-ABBEY[1]] + [v for z, w in WEST for v in (z - w / 2 + .01, z + w / 2 - .01)] + [ABBEY[1]]
    for a, b in zip(cuts[::2], cuts[1::2]): low(-MOAT[0], a, -ABBEY[0], b)
    for s in (1, -1):
        for i, x in enumerate(NORTH):
            put((kit.bridge, 183 + i % 2, round(SPAN, 2), 2.7), s * x, -s * MID[1], 90)
            put((kit.lantern_stone, 1), s * (x + 1.52), -s * (MOAT[1] + .1)); light(s * (x + 1.52), 1.12, -s * (MOAT[1] + .1), .6, 5.0)
        put((kit.bridge, 185, round(SPAN, 2), 4.4), -s * MID[0], 0); put((kit.bridge, 183, round(SPAN, 2), 2.7), -s * MID[0], s * WEST[1][0])
        for z in (-2.35, 2.35): put((kit.lantern_stone, 1), -s * (MOAT[0] + .1), z); light(-s * (MOAT[0] + .1), 1.12, z, .6, 5.0)


def precinct():
    """The walls between the abbey and its moat. They used to stand in the lake; now somebody may come from there."""
    N, W = -22.25, -31.3
    for a, b in ((-30.0, -20.2), (-17.0, -7.35), (6.65, 12.1), (15.3, 30.2)): wall((a + b) / 2, N, round((b - a) / 2, 3), .4, height=2.4)
    wall(W, -14.25, .4, 7.65, height=2.4)                              # behind the altar, and its twin behind the graves
    for a, b in ((-21.9, -15.1), (-11.9, -7.4)): wall(-W, (a + b) / 2, .38, round((b - a) / 2, 3), height=2.0)
    for a, b in ((-7.35, -6.55), (-3.85, 3.7), (6.3, 6.65)): low(a, -22.6, b, -22.1, 1.0)
    for a, b in ((-6.6, -2.25), (2.25, 7.4)): low(-31.65, a, -31.15, b, 1.0)
    # south: the wall of the graveyard and that of the quay
    for i, (x, l) in enumerate(((22.6, 4.9), (27.5, 4.9), (9.75, 4.8), (14.55, 4.8))): put((kit.wall, 300 + i % 3, l, 2.3, .74, .72), x, 22.25, (i % 2) * 180, thin=True)
    for i, z in enumerate((9.15, 14.25, 19.35)): put((kit.wall, 303 + i % 2, 5.1, 2.4, .74, .7), 31.3, z, 90 + 180 * (i % 2), thin=True)
    put((kit.arch, 306, 1.6), 18.6, 22.3, thin=True)
    for i, (x, z, yaw) in enumerate(((-9.4, 22.25, 0), (-17.8, 22.25, 0), (-22.75, 22.25, 180), (-27.7, 22.25, 0), (-31.3, 9.65, 90), (-31.3, 18.5, 90))):
        put((kit.wall, 307 + i % 3, (5.4, 5.0, 5.0, 5.0, 4.5, 6.8)[i], 2.2, .72, .66), x, z, yaw, thin=True)
    for x, z in ((-12.1, 22.25), (-15.3, 22.25), (-31.3, 12.0), (-31.3, 15.0)): put((kit.post, 1), x, z, scale=1.25)
    put((kit.arch, 160, 1.6), 31.3, -13.5, 90, thin=True)


# ---- west: the village; east: the foundry ----
def house(cx, cz, doors, seed, roof=(False, False), long=8.0, deep=6.0):
    """Four walls with openings of 2 m, once in timber and clay, once in stone."""
    n = seed
    def side(x, z, l, yaw, door):
        nonlocal n
        half = l / 2; piece = (l - 2.0) / 2 if door else half
        for q in (-1, 1):
            n += 1; o = q * (half - piece / 2); a = np.radians(yaw); dx, dz = o * np.cos(a), -o * np.sin(a)
            wall(cx + x + dx, cz + z + dz, piece / 2, .26, yaw, height=2.2)
            pair(cx + x + dx, cz + z + dz, (town.house_wall, 1 + n % 3, piece, 2.7, n % 2 == 0), (kit.wall, 320 + n % 3, piece, 2.6, .52, .58), (yaw + 180 * (n % 2), yaw + 180 * (n % 2)), (True, True))
    side(0, -deep / 2, long, 0, "N" in doors); side(0, deep / 2, long, 0, "S" in doors)
    side(-long / 2, 0, deep, 90, "W" in doors); side(long / 2, 0, deep, 90, "E" in doors)
    for i, (x, z) in enumerate(((-1, -1), (1, -1), (1, 1), (-1, 1))):
        wall(cx + x * long / 2, cz + z * deep / 2, .33, .33, height=2.2)
        pair(cx + x * long / 2, cz + z * deep / 2, (town.corner, 1 + i % 3), (town.corner, 1 + (i + 1) % 3), (90 * i, 90 * i), (True, True))
    for s, on in zip((1, -1), roof):
        if on: put((town.rafters, 1 + seed % 2, long, deep), s * cx, s * cz, 180 * (seed % 2), thin=True)


HOUSES = [(-43.6, -9.0, "SW", 0, (True, True)), (-43.6, 9.2, "NE", 10, (False, True)), (-58.4, -9.6, "SE", 20, (False, False)), (-58.4, 9.6, "NE", 31, (True, False))]


def village():
    wall(-50.6, 0, 1.62, height=1.0)
    pair(-50.6, 0, (town.well, 1), (town.casting, 1), (20, 0), (True, True))
    for h in HOUSES: house(*h)
    for x, z, yaw in ((-61.0, -9.6, 90), (-63.2, .2, 90), (-46.2, -17.2, 0)):
        wall(x, z, 1.2, height=2.6)
        pair(x, z, (town.chimney, 1 + int(x < -62)), (town.furnace, 1 + int(x < -62)), (yaw, 0 if yaw == 0 else -90), (True, True)); light(-x - (1.4 if yaw else 0), .8, -z + (0 if yaw else 1.4), 1.1, 6.0, False, (7.5, 2.9, .8))
    for x, z, yaw in ((-45.4, 3.4, 18), (-55.4, -3.7, -40), (-53.6, 17.4, 80)):
        wall(x, z, 1.25, .62, yaw, True, .8); pair(x, z, (town.cart, 1 + int(x < -50)), (town.anvil, 1), (yaw, yaw))
    for i, (x, z, yaw) in enumerate(((-51.0, -14.4, 0), (-51.0, 14.4, 0), (-37.4, 5.6, 90), (-37.6, -5.0, 90), (-64.2, 5.2, 90), (-64.0, -15.2, 90), (-38.4, 15.8, 0))):
        wall(x, z, 1.6, .2, yaw, True, .8); pair(x, z, (town.fence, 1 + i % 3), (kit.low_wall, 340 + i % 2, 3.2, .42), (yaw, yaw))
    for i, (x, z) in enumerate(((-39.2, -4.4), (-53.4, 10.6), (-62.8, -4.6), (-46.4, 13.6), (-54.0, -13.2))):
        wall(x, z, .88, height=1.0); pair(x, z, (town.barrels, 1 + i % 2), (town.barrels, 1 + (i + 1) % 2) if i % 2 else (town.timber, 2, 1.7, .62), (i * 70, i * 50), (False, False))
    for i, (x, z) in enumerate(((-39.6, -17.6), (-57.4, -18.0), (-41.6, 18.6), (-58.4, 18.4))):
        wall(x, z, .46, height=2.6)
        put((kit.tree, 250 + i % 3, 6.2, 2.9, .30, 1.0, False, .85, 520), x, z, 80 * i, thin=True); put((kit.fallen_leaves, 1 + i), x + .8, z + .6, reach=45)
        put((town.crane, 1 + i % 2), -x, -z, 90 * i + 30, thin=True)
    lamp(-47.0, 5.2, 90, seed=2); lamp(-53.8, 5.6, 90, seed=3); lamp(-39.4, 3.0, 180, seed=2); lamp(-61.8, -3.9, -20)
    lamp(47.0, -5.2, -90, seed=2); lamp(39.4, 3.0, 0, seed=3); lamp(56.8, 4.8, 90, seed=2); lamp(39.6, -17.4, 0)
    put((town.signpost, 1), -36.0, 3.4, 40); put((town.signpost, 1), 36.0, -3.4, 220)
    for x, z, k in ((-41.4, -10.8, "barrel_a"), (-46.4, 11.0, "crate"), (-60.8, 11.6, "barrel_broken"), (-56.0, 7.6, "crate")): put(env(k), x, z, g.uniform(0, 360))
    for x, z, yaw in ((47.0, -11.4, 0), (41.0, 7.0, 0), (60.4, -7.4, 90)): put((town.trestle, 1), x, z, yaw)


# ---- north: the wood; south: the market ----
TRUNKS = [(-30.4, -31.0), (-25.2, -39.4), (-21.6, -33.6), (-15.6, -42.4), (-12.4, -30.2), (-9.4, -39.6), (11.2, -42.6), (12.6, -33.4), (18.6, -38.6), (22.2, -30.4), (26.8, -42.4), (30.6, -35.2), (-31.2, -43.0), (6.4, -28.6)]
HEAPS = [(-27.6, -35.4), (-18.4, -28.4), (-17.8, -38.2), (16.4, -29.2), (24.8, -36.4), (31.0, -28.8), (4.2, -44.0), (-5.6, -28.6)]
LOGS = [(-24.4, -29.0, 6), (-13.6, -35.6, -8), (16.0, -43.6, 0), (20.6, -34.0, 86), (-28.4, -40.0, -84), (28.2, -31.4, 4), (-6.6, -43.4, -6), (8.0, -36.8, 90)]


def wood():
    wall(0, -36, 1.5, low=True, height=.9)
    put((town.dolmen, 1), 0, -36, 15); put((town.fountain, 1), 0, 36, 10); light(0, 1.7, -36, .8, 6.0, True); light(0, 2.9, 36, .3, 5)
    for i in range(8):
        a = i * np.pi / 4 + .39; x, z = 5.3 * np.sin(a), 5.3 * np.cos(a)
        wall(x, -36 + z, .46, height=2.4)
        put((town.menhir, 1 + i % 4, (2.9, 2.4, 3.2, 2.0)[i % 4]), x, -36 + z, np.degrees(a) + g.normal(0, 14), thin=True)
        put((town.market_pillar, 1 + i % 2, 3.1, 1.6 if i == 2 else 0.0), -x, 36 - z, 22.5, thin=True)
        if i not in (2, 1, 5):
            b = a + np.pi / 8; r = 5.3 * np.cos(np.pi / 8); put((town.lintel, 1 + i % 2, 4.0, 3.1), -r * np.sin(b), 36 - r * np.cos(b), np.degrees(b), thin=True)
    for i, (x, z) in enumerate(TRUNKS):
        wall(x, z, .46, height=2.6)
        put((kit.tree, 250 + i % 3, 6.2, 2.9, .30, 1.0, False, .85, 520), x, z, 47 * i, scale=(1.1, 1.0, 1.18)[i % 3], thin=True)
        put((kit.fallen_leaves, 1 + i % 8), x + g.normal(0, .8), z + g.normal(0, .8), 70 * i, reach=45)
        put((town.market_pillar, 3 + i % 2, 3.1, 1.3 + .5 * (i % 2)) if i % 3 else (kit.pier, 236, 4.6, 2.2), -x, -z, 90 * (i % 4), thin=True)
    for i, (x, z) in enumerate(HEAPS):
        wall(x, z, .9, height=1.0)
        put((kit.boulder, 240 + i % 4), x, z, 80 * i, scale=1.2); put((town.barrels, 1 + i % 2), -x, -z, 75 * i)
    for i, (x, z, yaw) in enumerate(LOGS):
        wall(x, z, 1.4, .5, yaw, True, .9)
        put((town.log, 1 + i % 2), x, z, yaw + 180 * (i % 2)); put((town.stall, 1 + i % 3, ((.13, .035, .03), (.05, .075, .09), (.12, .09, .03))[i % 3]), -x, -z, yaw, thin=True)
    for x, z in ((-4.2, -30.4), (4.4, -41.4)): put((town.cairn, 1), x, z); light(x, 1.0, z, .6, 5.0)
    for x, z, yaw, s in ((-9.2, 28.2, 0, 2), (9.4, 41.6, 180, 3), (-22.0, 37.6, 0, 2), (22.8, 33.6, 180, 3), (-30.8, 41.8, 0, 2), (26.0, 27.4, 180, 2), (.6, 27.4, 90, 2), (-14.0, 44.6, 90, 3)): lamp(x, z, yaw, seed=s)
    for x, z in ((-27.0, -26.8), (-9.2, -26.6), (24.0, -27.0), (-20.0, -44.8), (22.4, -44.6)): lamp(x, z, 60, seed=4, power=.8)
    for i in range(26):                                                # what grows and lies below the trees
        x, z = g.uniform(-33, 33), g.uniform(-45, -26.6)
        if np.hypot(x, z + 36) < 4 or FOOTPATHS.contains(Point(x, z)): continue
        put(env(("fern_large", "fern_small", "shrub", "ivy_mound", "stump")[i % 5 if i % 10 != 9 else 4]), x, z, g.uniform(0, 360), reach=55)
    for x, z, k in ((-12.0, 33.4, "crate"), (-12.8, 34.0, "barrel_a"), (19.8, 40.6, "crate"), (30.6, 38.8, "barrel_broken"), (-26.6, 31.6, "crate"), (7.4, 28.4, "barrel_a"), (-3.6, 44.8, "crate")): put(env(k), x, z, g.uniform(0, 360))


# ---- the corners ----
def abbots():
    """North-west: the tomb of the abbots in its court of bones. South-east: the light tower and its walls."""
    X, Z = -50.5, -34.0
    wall(X, Z, 3.2, height=3.0)
    put((town.mausoleum, 1), X, Z, thin=True); put((town.beacon, 1), -X, -Z, thin=True); light(-X, 7.2, -Z, 3.2, 15.0, True); light(X, 1.7, Z + 3.4, .6, 5.5, True)
    k = 0
    for z in (Z - 8.5, Z + 8.5):
        for x in (X - 9, X - 5, X + 5, X + 9):
            k += 1; wall(x, z, 2.0, .38, height=2.0)
            yaw = 0 if z < Z or k % 2 else 180
            put((town.bone_wall, 1 + k % 3), x, z, yaw, thin=True); put((kit.wall, 303 + k % 2, 4.0, 2.3, .74, .74), -x, -z, 180 * (k % 2), thin=True)
    for x in (X - 11, X + 11):
        for z in (Z - 6.5, Z + 6.5):
            k += 1; wall(x, z, 2.0, .38, 90, height=2.0)
            put((town.bone_wall, 1 + k % 3), x, z, 90 if x < X else -90, thin=True); put((kit.wall, 303 + k % 2, 4.0, 2.3, .74, .74), -x, -z, 90, thin=True)
    for i, (x, z) in enumerate(((X - 7, Z - 4.4), (X - 7, Z + 4.4), (X + 7, Z - 4.4), (X + 7, Z + 4.4), (X, Z - 6.0), (X, Z + 6.2))):
        a = 90 if i > 3 else 0
        wall(x, z, .58, 1.1, a, True, .85); put((kit.tomb, 80 + i % 3, i % 3 == 0), x, z, a); put((kit.cargo, 176 + i % 2, 2.2), -x, -z, a + 90)
        if i % 2: put((kit.candles, 60 + i % 4), x + 1.0, z + .7, reach=50); light(x + 1.0, .8, z + .7, .4, 4.5, True)
    for i, (x, z) in enumerate(((X - 13.6, Z + 1.0), (X + 13.2, Z + .4), (X + 4.2, Z + 11.6), (X - 6.0, Z + 11.0))):
        wall(x, z, .62, height=2.4, core=.7); put((kit.mourner, 71 + 2 * (i % 2)), x, z, (90, -90, 0, 0)[i], thin=True); put((kit.pier, 231 + i % 2, 4.6, 2.6 - .7 * (i % 2)), -x, -z, 45 * i, thin=True)
    lamp(X - 3.2, Z + 8.0, 0, seed=2); lamp(X + 3.2, Z - 8.0, 180, seed=2); lamp(-X - 3.2, -Z + 8.0, 0, seed=3); lamp(-X + 3.2, -Z - 8.0, 180, seed=2); lamp(X + 10.2, Z, 180); lamp(-X - 10.2, -Z, 0, seed=2)
    for i in range(14):
        x, z = X + g.uniform(-15, 14), Z + g.choice([-10.6, 10.8]) + g.normal(0, .5); put((kit.headstone, i % 6, i % 3), x, z, g.normal(0, 9), reach=70)


def giant():
    """North-east: a stone giant that fell long ago. South-west: a ship on the stocks."""
    X, Z, a = 49.6, -33.4, 18
    d = np.array([np.cos(np.radians(a)), -np.sin(np.radians(a))])
    wall(X, Z, 6.0, 1.65, a, height=1.9)
    put((town.giant_body, 1), X, Z, a, thin=True); put((town.hull, 1), -X, -Z, a, thin=True)
    hx, hz = np.array([X, Z]) + d * 8.6
    wall(round(hx, 3), round(hz, 3), 1.5, height=1.6); put((town.giant_head, 1), hx, hz, a - 10, thin=True); put((town.capstan, 1), -hx, -hz, 20)
    for x, z, yaw in ((46.4, -27.6, -28), (57.6, -28.4, 24)):
        wall(x, z, 1.75, .74, yaw, True, .95); pair(x, z, (town.giant_hand, 1) if x < 50 else (kit.fallen_pier, 21, 3.5), (town.timber, 1, 3.5), (yaw, yaw))
    for i, (x, z) in enumerate(((39.6, -37.6), (63.4, -31.4), (53.4, -41.8), (38.8, -28.0), (52.0, -23.6))):
        wall(x, z, .9, height=1.0); put((kit.boulder, 240 + i % 4), x, z, 70 * i, scale=1.2); put((town.barrels, 1 + i % 2), -x, -z, 60 * i)
    for i, (x, z) in enumerate(((37.2, -43.0), (63.8, -39.4), (44.0, -36.2), (57.0, -20.4))):
        wall(x, z, .6, height=2.6); put((kit.pier, 235, 4.6) if i % 2 else (kit.pier, 238, 4.6, 2.0), x, z, 45 * i, thin=True); put((town.crane, 1 + i % 2), -x, -z, (0, 90, 40, 200)[i], thin=True)
    for x, z, hx, hz in POOLS:
        wall(x, z, hx, hz, low=True, height=.15)
        for i in range(3): put((kit.lilies, 1 + i), x + g.uniform(-1, 1) * (hx - 1.1), z + g.uniform(-.4, .4), y=LAKE + .01)
        put((kit.boat, 4), -x, -z, 90, y=LAKE + .16)
        for i in range(4): put((kit.reeds, 1 + i % 3), x + (hx - .3) * (-1) ** i, z + g.uniform(-1, 1) * (hz - .3), y=LAKE)
    for x, z, yaw in ((-43.0, 38.0, 20), (-54.6, 31.0, 70), (-61.6, 35.4, 0)): put((town.trestle, 1), x, z, yaw)
    for x, z in ((41.6, -24.4), (56.0, -38.6)): put((town.cairn, 1), x, z); light(x, 1.0, z, .6, 5.0)
    lamp(-40.2, 30.0, 0, seed=2); lamp(-57.4, 38.6, 180, seed=3); lamp(-48.6, 25.8, 90, seed=2); lamp(-62.4, 27.6, 0, seed=2); lamp(48.0, -39.4, 0, seed=4); lamp(63.8, -34.8, 180, seed=4)
    for x, z, k in ((-37.4, 35.0, "barrel_a"), (-38.0, 35.8, "crate"), (-55.6, 42.4, "barrel_a"), (-64.0, 41.0, "crate")): put(env(k), x, z, g.uniform(0, 360))
    for i, (x, z) in enumerate(((-62.6, 24.0), (-58.8, 22.2), (-45.8, 40.4), (-43.4, 43.8))): put((kit.pile, 3 + i % 2), x, z)


# ---- where people walked, for the paving ----
ROADS = unary_union([LineString(p).buffer(w, join_style="mitre") for p, w in (
    ([(-66, 0), (-34, 0)], 2.6), ([(34, 0), (66, 0)], 2.6), ([(-51, -46), (-51, -25)], 1.6), ([(-51, -20), (-51, 46)], 1.7), ([(51, -46), (51, 20)], 1.7), ([(51, 25), (51, 46)], 1.6),
    ([(-66, 23), (-34, 23)], 1.5), ([(34, -23), (66, -23)], 1.5), ([(-35, 13.5), (-38, 13.5), (-38, 23)], 1.4), ([(35, -13.5), (38, -13.5), (38, -23)], 1.4), ([(-66, -22.6), (-34, -22.6)], 1.3), ([(34, 22.6), (66, 22.6)], 1.3))])
FOOTPATHS = unary_union([LineString(p).buffer(w) for p, w in (
    ([(-18.6, -25), (-19.6, -31), (-8, -34.4), (0, -36)], .9), ([(-5.2, -25), (-3.6, -31), (0, -36)], .9), ([(13.7, -25), (13.9, -31), (5.4, -34), (0, -36)], .9), ([(-34, -36.6), (-21, -36.4), (-8, -34.4)], .8),
    ([(5, -37), (14, -39.4), (22, -40.4), (34, -38)], .8))])


def build():
    precinct(); moat(); village(); wood(); abbots(); giant()
