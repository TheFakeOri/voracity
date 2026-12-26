"""The pieces of the quarters around the abbey: village, foundry, wood, market, graves, light tower, fallen giant and boatyard.
As in kit.py every function returns a Mesh that stands on y = 0 around the origin."""
import numpy as np
from kit import ashlar, broken_top, lantern, low_wall, rnd, rows_to, rubble, voussoirs
from mesh import Mesh, box, hewn, lathe, rot, stone_tint, surface, tube, unit

PLASTER = np.array([1.22, 1.12, .95])
OAK = np.array([.62, .54, .47])


def beam(m, a, b, thick, g, tint=OAK, chips=1, mat="wood"):
    """A squared timber from a to b."""
    a, b = np.array(a, float), np.array(b, float)
    d = b - a; l = np.linalg.norm(d); d /= l
    side = unit(np.cross([0, 1, 0] if abs(d[1]) < .9 else [1, 0, 0], d)); up = np.cross(d, side)
    t = np.stack([side, up, d], -1)
    w = np.broadcast_to(np.asarray(thick, float), 2) / 2
    hewn(m, mat, box((a + b) / 2, (w[0], w[1], l / 2), t), min(w) * .22, g, chips, tint * g.uniform(.8, 1.2), grain=d)
    return m


# ---- the drowned village ----
def house_wall(seed, length=4.0, height=2.7, window=False):
    """Timber frame on a stone foot, along x. Part of the clay between the posts has fallen out."""
    g, m = rnd(seed), Mesh()
    foot = .62
    ashlar(m, length, .50, rows_to(foot, g, .26, .34), g, width=(.35, .7))
    n = max(2, round(length / 1.0)); xs = np.linspace(-length / 2 + .10, length / 2 - .10, n + 1)
    top = broken_top(length, height, g, .55)
    tops = [max(1.25, float(top(x))) for x in xs]
    tops[int(g.integers(len(tops)))] = height
    hole = int(g.integers(n)) if window else -1
    beam(m, (-length / 2, foot + .07, 0), (length / 2, foot + .07, 0), (.24, .15), g)
    for x, t in zip(xs, tops): beam(m, (x + g.normal(0, .015), foot + .12, 0), (x + g.normal(0, .03), t, g.normal(0, .03)), (.18, .20), g, chips=2)
    for i in range(n):
        a, b, h = xs[i], xs[i + 1], min(tops[i], tops[i + 1])
        mid = 1.62
        if h > mid + .15: beam(m, (a, mid, 0), (b, mid, 0), (.15, .13), g)
        if h > height - .35: beam(m, (a - .12, h - .02, 0), (b + .12, h - .05, 0), (.22, .17), g)
        for y0, y1 in ((foot + .15, mid - .07), (mid + .07, h - .12)):
            if y1 - y0 < .25: continue
            if i == hole and y0 > 1.5: y1 = min(y1, 2.45); frame(m, g, (a + b) / 2, (y0 + y1) / 2, (b - a) / 2 - .12, (y1 - y0) / 2); continue
            gone = g.random()
            if gone > .45:                                          # clay on wattle, chipped at the edges
                cut = 0 if gone > .72 else g.uniform(.2, .55) * (y1 - y0)
                pts = np.array([[x, y, z] for x, y in ((a + .10, y0), (b - .10, y0), (b - .10, y1 - cut * g.random()), (a + .10, y1 - cut)) for z in (-.065, .065)])
                hewn(m, "earth", pts, .015, g, 2, PLASTER * g.uniform(.85, 1.1), rough=0, tile=1.6)
            if gone < .72:                                          # the bare sticks
                for y in np.arange(y0 + .06, y1, .125):
                    tube(m, "wood", [[a + .09, y, g.normal(0, .01)], [(a + b) / 2, y + g.normal(0, .012), .02 * (-1) ** int(y * 8)], [b - .09, y + g.normal(0, .01), 0]], .014, 4, (.8, .7, .55), caps=False)
        if g.random() < .5 and h > 2.2: beam(m, (a + .08, foot + .18, .01), (b - .08, mid - .08, .01), (.13, .11), g)
    rubble(m, g, (length * .5, .75), 12, (.06, .22), around=lambda x, z: abs(z) < .3)
    return m.shade()


def frame(m, g, x, y, w, h):
    """A small window with a shutter that hangs open."""
    for s in (-1, 1): beam(m, (x + s * w, y - h, 0), (x + s * w, y + h, 0), (.07, .16), g, chips=0)
    for s in (-1, 1): beam(m, (x - w, y + s * h, 0), (x + w, y + s * h, 0), (.18, .07), g, chips=0)
    beam(m, (x, y - h, 0), (x, y + h, 0), (.035, .035), g, chips=0); beam(m, (x - w, y, 0), (x + w, y, 0), (.035, .035), g, chips=0)
    t = rot(118 + g.normal(0, 8)); c = np.array([x - w, y, .10])
    hewn(m, "wood", box((0, 0, 0), (w * .5, h, .018)) @ t.T + c + t[:, 0] * w * .5 * -1, .008, g, 1, (.55, .62, .60), grain=(0, 1, 0))


def corner(seed, height=2.5, half=.34):
    """The quoins where two walls of a house meet."""
    g, m = rnd(seed), Mesh()
    y = 0
    for i, h in enumerate(rows_to(height, g, .26, .36)):
        if i > 4 and g.random() < .25: break
        k = half * (1.12 if i == 0 else 1)
        hewn(m, "stone", box((g.normal(0, .012), y + h / 2, g.normal(0, .012)), (k * (1 if i % 2 else .86), h / 2 - .006, k * (.86 if i % 2 else 1)), rot(g.normal(0, 1.5))), .03, g, 1 + int(g.random() < .4), stone_tint(g))
        y += h
    rubble(m, g, (.75, .75), 7, (.06, .2), around=lambda x, z: max(abs(x), abs(z)) < half)
    return m.shade()


def rafters(seed, long=8.0, deep=6.0, eaves=2.7):
    """What is left of a roof, its ridge along x: bare rafters, a few of them with shingles, most of it open."""
    g, m = rnd(seed), Mesh()
    ridge = eaves + deep * .36
    a, b = -long / 2, long * g.uniform(.12, .3)
    beam(m, (a, ridge, 0), (b, ridge - .12, .05), (.17, .22), g, chips=2)
    for s in (-1, 1): beam(m, (a, eaves + .08, s * deep / 2), (b * g.uniform(.6, 1.1), eaves + .06, s * deep / 2), (.20, .18), g)
    beam(m, (a + .1, eaves + .1, -deep / 2), (a + .1, eaves + .1, deep / 2), (.2, .2), g)
    beam(m, (a + .1, eaves + .1, 0), (a + .1, ridge, 0), (.18, .18), g)
    for x in np.arange(a + .1, b, .95):
        for s in (-1, 1):
            if g.random() < .18: continue
            f = 1 if g.random() < .7 else g.uniform(.4, .75)
            top, low = np.array([x, ridge + .05, 0]), np.array([x + g.normal(0, .03), eaves + .10, s * (deep / 2 + .28)])
            beam(m, top, top + (low - top) * f, (.11, .13), g, chips=2)
    slope = np.degrees(np.arctan2(ridge - eaves, deep / 2 + .28))
    for s in (-1, 1):                                               # a patch of oak shingles low on each side
        x0, wide, rows = a + g.uniform(0, 1.2), g.uniform(1.6, 2.8), int(g.integers(4, 7))
        for r in range(rows):
            t = .06 + r * .105
            y, z = eaves + .20 + (ridge - eaves) * t, s * (deep / 2 + .28) * (1 - t)
            x = x0 + g.uniform(0, .2)
            while x < x0 + wide * (1 - .5 * r / rows):
                w = g.uniform(.14, .26)
                if g.random() < .88: hewn(m, "wood", box((0, 0, 0), (w / 2 - .004, .014, .23), rot(0, 0, g.normal(0, 1.5))) @ rot(0, s * slope + g.normal(0, 2)).T + [x + w / 2, y, z], .006, g, 0, np.array([.60, .58, .56]) * g.uniform(.75, 1.25), grain=(0, 0, 1))
                x += w
    return m.shade(floor=False)


def well(seed):
    """The village well under its little roof."""
    g, m = rnd(seed), Mesh()
    for r0, r1, y, h in ((1.05, 1.62, .0, .20), (.78, 1.12, .20, .30), (.78, 1.10, .50, .28)):
        n = int(2 * np.pi * r1 / .55)
        for i in range(n):
            a0, a1 = 2 * np.pi * (i + y) / n, 2 * np.pi * (i + 1 + y) / n
            hewn(m, "stone", [[k * np.sin(a), yy, k * np.cos(a)] for a in (a0 + .01, a1 - .01) for k in (r0, r1) for yy in (y + .004, y + h - .004)], .035, g, 1, stone_tint(g))
    lathe(m, "earth", [(.80, .15), (0, .15)], 20, (.12, .12, .13), sharp=80)
    for s in (-1, 1): beam(m, (s * .98, .7, 0), (s * .98, 2.35, 0), (.15, .15), g)
    tube(m, "wood", [[-1.05, 1.55, 0], [1.05, 1.55, 0]], .085, 10, OAK)
    tube(m, "wood", [[.35 + .05 * np.sin(t * .5), 1.55 + .10 * np.cos(t), .10 * np.sin(t)] for t in np.linspace(0, 25, 80)], .016, 4, (1.3, 1.15, .9), tile=.4)
    tube(m, "wood", [[.33, 1.47, .1], [.33, 1.05, .1]], .014, 4, (1.3, 1.15, .9), tile=.4)
    b = Mesh(); lathe(b, "wood", [(.13, 0), (.16, .26), (.145, .26), (.12, .04), (0, .04)], 14, (.8, .7, .6), sharp=50); lathe(b, "iron", [(.150, .17), (.156, .17), (.158, .21), (.150, .21)], 14); m.join(b, (.33, .80, .1), rot(0, 4, 6))
    tube(m, "iron", [[1.05, 1.55, 0], [1.20, 1.55, 0], [1.20, 1.28, .05], [1.36, 1.28, .05]], .018, 6)
    for s in (-1, 1):
        beam(m, (s * .98, 2.3, -.85), (s * .98, 2.88, 0), (.09, .10), g); beam(m, (s * .98, 2.3, .85), (s * .98, 2.88, 0), (.09, .10), g)
        for r in range(5):
            x = -1.2
            while x < 1.2:
                w = g.uniform(.15, .27)
                if g.random() < .93: hewn(m, "wood", box((0, 0, 0), (w / 2 - .004, .013, .15)) @ rot(0, s * 34 + g.normal(0, 2)).T + [x + w / 2, 2.36 + .118 * r, s * (.86 - .175 * r)], .005, g, 0, np.array([.58, .56, .54]) * g.uniform(.75, 1.25), grain=(0, 0, 1))
                x += w
    beam(m, (-1.25, 2.96, 0), (1.25, 2.96, 0), (.14, .07), g)
    rubble(m, g, (2.1, 2.1), 14, (.05, .18), around=lambda x, z: np.hypot(x, z) < 1.65)
    return m.shade()


def chimney(seed, height=4.3):
    """All that a fire left of a house: hearth and chimney. The hearth opens to +Z."""
    g, m = rnd(seed), Mesh()
    ashlar(m, 2.1, 1.5, rows_to(1.5, g, .26, .34), g, z=-.1, width=(.35, .6), hole=lambda a, b, y0, y1: False)
    hewn(m, "earth", box((0, .55, .60), (.55, .50, .08)), .03, g, 0, (.05, .045, .04), rough=0)                      # soot
    for s in (-1, 1): hewn(m, "stone", box((s * .72, .60, .72), (.16, .60, .10)), .03, g, 1, stone_tint(g))
    hewn(m, "stone", box((0, 1.28, .74), (.98, .13, .16)), .03, g, 2, stone_tint(g) * 1.05)
    ashlar(m, 1.5, 1.05, rows_to(.6, g, .28, .32), g, y0=1.5, z=-.25, width=(.3, .5))
    top = broken_top(1.0, height - 2.1, g, .7)
    ashlar(m, .98, .82, rows_to(height - 2.1, g, .24, .32), g, y0=2.1, z=-.3, width=(.28, .5), top=lambda x: 2.1 + top(x))
    for k in range(5): tube(m, "wood", [[g.uniform(-.4, .4), .08 + .05 * k, g.uniform(.72, 1.0)], [g.uniform(-.4, .4), .10 + .05 * k, g.uniform(.72, 1.05)]], g.uniform(.03, .05), 6, (.10, .09, .09))
    rubble(m, g, (1.6, 1.4), 26, (.08, .32), around=lambda x, z: abs(x) < 1.0 and -.85 < z < .8)
    return m.shade()


def wheel(m, at, r, g, turn, tint=OAK):
    w = Mesh()
    tube(w, "wood", [[r * np.cos(a), r * np.sin(a), 0] for a in np.linspace(0, 2 * np.pi, 25)], .045, 6, tint, caps=False)
    tube(w, "iron", [[(r + .035) * np.cos(a), (r + .035) * np.sin(a), 0] for a in np.linspace(0, 2 * np.pi, 25)], .022, 4, caps=False)
    for a in np.arange(8) * np.pi / 4:
        if g.random() < .9: tube(w, "wood", [[.05 * np.cos(a), .05 * np.sin(a), 0], [r * np.cos(a), r * np.sin(a), 0]], .024, 5, tint, caps=False)
    tube(w, "wood", [[0, 0, -.12], [0, 0, .12]], .085, 9, tint * .9)
    m.join(w, at, turn)


def cart(seed):
    """A two-wheeled cart that lost its horse, along x, tipped onto its shafts."""
    g, m = rnd(seed), Mesh()
    b = Mesh()
    for i in range(7): beam(b, (-1.0, .02, -.54 + .18 * i), (1.0, .02, -.54 + .18 * i), (.165, .04), g, (.8, .7, .62) * np.ones(3))
    for s in (-1, 1):
        beam(b, (-1.0, .25, s * .62), (1.0, .28, s * .62), (.03, .32), g, (.75, .66, .58) * np.ones(3)); beam(b, (-1.05, -.06, s * .45), (2.25, -.10, s * .36), (.09, .10), g)
        for x in (-.9, 0, .9): beam(b, (x, -.05, s * .65), (x, .50, s * .70), (.06, .06), g)
    beam(b, (-1.0, .2, -.6), (-1.0, .2, .6), (.03, .30), g)
    for k in range(4):                                              # sacks
        q = Mesh(); lathe(q, "cloth", [(0, 0), (.24, .04), (.27, .18), (.22, .36), (.10, .46), (.12, .52), (0, .53)], 14, np.array([.15, .115, .07]) * g.uniform(.8, 1.2), sharp=80, wobble=lambda a, y: 1 + .06 * np.cos(a * 3 + k))
        b.join(q, (-.65 + .42 * k, .05, g.uniform(-.2, .2)), rot(g.uniform(0, 360), g.uniform(-12, 12), g.uniform(-60, 60) * (k == 3)))
    m.join(b, (-.05, .66, 0), rot(0, 0, -11))
    beam(m, (0, .56, -.78), (0, .56, .78), (.09, .09), g)
    for s in (-1, 1): wheel(m, (0, .56, s * .82), .52, g, rot(0, 0, g.uniform(0, 40)))
    return m.shade()


def fence(seed, length=3.2):
    """Split poles and woven sticks, along x."""
    g, m = rnd(seed), Mesh()
    n = int(length / .55); xs = np.linspace(-length / 2 + .06, length / 2 - .06, n + 1)
    for x in xs: tube(m, "wood", [[x, -.1, 0], [x + g.normal(0, .03), g.uniform(.85, 1.12), g.normal(0, .03)]], [.045, .032], 6, OAK * g.uniform(.8, 1.3))
    for r, y in enumerate(np.arange(.10, .82, .085)):
        if g.random() < .12: continue
        a, b = (0, n) if g.random() < .75 else sorted(g.choice(n + 1, 2, replace=False))
        if b - a < 1: continue
        tube(m, "wood", [[xs[i] + (.04 if i in (0, n) else 0), y + g.normal(0, .012), .045 * (-1) ** (i + r)] for i in range(a, b + 1)] if b - a > 1 else [[xs[a], y, .04], [xs[b], y, -.04]], .017, 4, OAK * g.uniform(.9, 1.6), caps=False)
    return m.shade()


# ---- the bell foundry ----
def casting(seed):
    """The last bell that was poured here, still head down in its ring of stones."""
    g, m = rnd(seed), Mesh()
    n = 13
    for y, r0, r1, h in ((0, 1.15, 1.66, .34), (.34, 1.15, 1.58, .30)):
        for i in range(n):
            a0, a1 = 2 * np.pi * (i + y) / n, 2 * np.pi * (i + 1 + y) / n
            if y and g.random() < .15: continue
            hewn(m, "stone", [[k * np.sin(a), yy, k * np.cos(a)] for a in (a0 + .01, a1 - .01) for k in (r0, r1) for yy in (y + .004, y + h - .004)], .04, g, 1, stone_tint(g) * (.9, .82, .78))
    lathe(m, "earth", [(1.2, .30), (.9, .42), (0, .42)], 24, (.35, .30, .26), sharp=80)
    b = Mesh()                                                      # mouth up, a crack through its lip
    lathe(b, "bronze", [(0, 0), (.30, .02), (.42, .14), (.47, .40), (.55, .80), (.70, 1.12), (.93, 1.36), (.96, 1.42), (.90, 1.45), (.82, 1.36), (.60, 1.08), (.45, .70), (.38, .30), (0, .22)], 40, (1.05, .95, .85), sharp=50)
    for y, r in ((.46, .487), (.52, .50), (1.16, .74), (1.24, .81)): tube(b, "bronze", [[r * np.sin(a), y, r * np.cos(a)] for a in np.linspace(0, 6.2832, 41)], .014, 5, caps=False)
    m.join(b, (0, .36, 0), rot(20, 9, -6))
    for a in (.4, 2.5, 4.6): beam(m, (1.3 * np.sin(a), .5, 1.3 * np.cos(a)), (.62 * np.sin(a), 1.15, .62 * np.cos(a)), (.14, .14), g)
    rubble(m, g, (2.2, 2.2), 20, (.05, .2), around=lambda x, z: np.hypot(x, z) < 1.7)
    return m.shade()


def furnace(seed, height=3.7):
    """A round furnace of dark stone. Its mouth glows towards +Z."""
    g, m = rnd(seed), Mesh()
    y = 0
    for r, h in enumerate(rows_to(height, g, .26, .34)):
        size = lambda q: 1.34 - .52 * (q / height) ** 1.4 + (.10 if r == 0 else 0)
        R = size(y)
        n = max(9, int(2 * np.pi * R / .46))
        for i in range(n):
            a0, a1 = 2 * np.pi * (i + .5 * (r % 2)) / n, 2 * np.pi * (i + 1 + .5 * (r % 2)) / n
            mid = np.remainder((a0 + a1) / 2 + np.pi, 2 * np.pi) - np.pi
            if y < 1.15 and abs(mid) < .36 or y > height * .86 and g.random() < .4: continue
            hewn(m, "stone", [[(size(yy) - k) * np.sin(a), yy, (size(yy) - k) * np.cos(a)] for a in (a0 + .006, a1 - .006) for k in (.36, 0) for yy in (y + .005, y + h - .005)], .028, g, int(g.random() < .4), stone_tint(g) * (.72, .62, .57))
        y += h
    for y0 in (.55 * height, .80 * height):
        R = 1.34 - .52 * (y0 / height) ** 1.4 + .012
        tube(m, "iron", [[R * np.sin(a), y0, R * np.cos(a)] for a in np.linspace(0, 6.2832, 33)], .03, 5, caps=False)
    lathe(m, "earth", [(.98, .02), (.7, .2), (0, .3)], 16, (.10, .08, .07), sharp=80)
    for _ in range(26):                                             # embers
        a, r = g.normal(0, .35), g.uniform(.55, 1.15); s = g.uniform(.05, .12)
        hewn(m, "glow" if g.random() < .5 else "stone", box((r * np.sin(a), .16 + .2 * (1.2 - r), r * np.cos(a)), (s, s * .7, s), rot(g.uniform(0, 360), 20, 30)), .02, g, 1, (.8, .5, .35) if g.random() < .9 else (.2, .2, .2), rough=0)
    hewn(m, "iron", box((0, 1.26, 1.22), (.62, .10, .12)), .02, g, 0, (1, 1, 1))
    for s in (-1, 1): hewn(m, "stone", box((s * .60, .58, 1.2), (.15, .57, .16)), .03, g, 1, stone_tint(g) * (.75, .65, .6))
    ashlar(m, 1.2, .9, [.16], g, z=1.75, tint=.6)
    rubble(m, g, (1.9, 1.9), 16, (.06, .2), around=lambda x, z: np.hypot(x, z) < 1.4 or z > 1)
    return m.shade()


def anvil(seed):
    """A trough, an anvil on its block and bars of bell metal, along x."""
    g, m = rnd(seed), Mesh()
    b = Mesh(); hewn(b, "stone", box((0, .28, 0), (.72, .28, .36)), .05, g, 2, stone_tint(g)); hewn(b, "earth", box((0, .565, 0), (.58, .012, .24)), .01, g, 0, (.08, .09, .10), rough=0); m.join(b, (-.70, 0, 0), rot(3))
    lathe_ = Mesh(); lathe(lathe_, "wood", [(.30, 0), (.27, .1), (.26, .46), (.24, .48), (0, .49)], 14, (.8, .7, .6), wobble=lambda a, y: 1 + .05 * np.cos(3 * a)); m.join(lathe_, (.55, 0, 0))
    a = Mesh()
    hewn(a, "iron", box((0, .05, 0), (.20, .05, .13)), .02, g, 0); hewn(a, "iron", box((0, .15, 0), (.10, .07, .07)), .02, g, 0)
    hewn(a, "iron", box((-.02, .27, 0), (.24, .06, .09)), .015, g, 0); tube(a, "iron", [[.20, .28, 0], [.34, .29, 0], [.47, .32, 0]], [.075, .05, .012], 10)
    m.join(a, (.55, .48, 0), rot(12), 1.15)
    for i in range(9): hewn(m, "bronze", box((1.08 + .02 * (i % 2), .05 + .095 * (i // 3), -.24 + .22 * (i % 3) + .02 * (i // 3)), (.27, .042, .075), rot(g.normal(0, 3))), .014, g, 0, np.ones(3) * g.uniform(.8, 1.1))
    return m.shade()


def crane(seed, height=4.4):
    """A wooden crane on a post; its arm reaches out along +X with a chain."""
    g, m = rnd(seed), Mesh()
    for a in (0, 90): t = rot(a); beam(m, t @ [-1.0, .10, 0], t @ [1.0, .10, 0], (.22, .20), g)
    beam(m, (0, 0, 0), (0, height, 0), (.28, .28), g, chips=2)
    for a in (0, 90, 180, 270): t = rot(a); beam(m, t @ [.85, .15, 0], t @ [.10, 1.2, 0], (.12, .13), g)
    beam(m, (-1.1, height - .25, 0), (2.7, height + .25, 0), (.20, .24), g, chips=2); beam(m, (.05, height - 1.5, 0), (1.55, height - .02, 0), (.14, .15), g)
    tube(m, "iron", [[2.5, height + .10, 0], [2.52, 2.2, 0]], .022, 5)
    for i in range(int((height - 2.2) / .11)): tube(m, "iron", [[2.51 + .035 * np.cos(a) * (i % 2), 2.2 + .11 * i + .06 * np.sin(a), .035 * np.cos(a) * ((i + 1) % 2)] for a in np.linspace(0, 6.283, 9)], .010, 4, caps=False)
    tube(m, "iron", [[2.52, 2.2, 0], [2.52, 2.05, 0], [2.62, 1.93, 0], [2.52, 1.84, 0], [2.42, 1.92, 0]], .026, 6)
    q = Mesh(); tube(q, "wood", [[0, 0, -.42], [0, 0, .42]], .13, 10, OAK); tube(q, "iron", [[0, 0, .42], [0, 0, .55], [.26, .05, .55], [.26, .05, .72]], .02, 5); m.join(q, (.0, 1.35, 0), rot(90))
    return m.shade()


# ---- the wood ----
def menhir(seed, height=2.9):
    """A standing stone that was there before the abbey, with a carved bell nobody can date."""
    g, m = rnd(seed), Mesh()
    k = g.uniform(.85, 1.1)
    pts = []
    for y, w, d in ((-.3, .50, .36), (.5, .52, .37), (height * .6, .44, .31), (height * .88, .33, .24), (height, .17, .12)):
        for a in np.arange(7) * 2 * np.pi / 7 + g.uniform(0, 1): pts.append([w * k * np.cos(a) * g.uniform(.86, 1.08), y + g.normal(0, .05), d * k * np.sin(a) * g.uniform(.86, 1.08)])
    b = Mesh(); hewn(b, "stone", np.array(pts), .05, g, 3, stone_tint(g) * .95, rough=0)
    for i in range(3): tube(b, "stone", [[(.15 + .07 * i) * np.cos(a), height * .55 + (.15 + .07 * i) * np.sin(a), .33 * k - .012 * i] for a in np.linspace(.4, 5.4, 15)], .014, 4, (.5, .5, .5), caps=False)
    m.join(b, (0, 0, 0), rot(0, g.normal(0, 3), g.normal(0, 4)))
    rubble(m, g, (.9, .8), 9, (.08, .26), around=lambda x, z: np.hypot(x, z) < .5)
    return m.shade()


def dolmen(seed):
    """A flat stone on three others, offerings on top."""
    g, m = rnd(seed), Mesh()
    for a, r in ((.3, .75), (2.5, .8), (4.4, .72)): hewn(m, "stone", box((r * np.cos(a), .32, r * np.sin(a) * .7), (.24, .40, .20), rot(np.degrees(-a), 0, 6)), .06, g, 2, stone_tint(g) * .92, rough=0)
    n = 9; pts = [[1.42 * g.uniform(.85, 1.08) * np.cos(a), y, .98 * g.uniform(.85, 1.08) * np.sin(a)] for a in np.arange(n) * 2 * np.pi / n for y in (.72, 1.02)]
    hewn(m, "stone", np.array(pts), .06, g, 3, stone_tint(g), rough=0)
    for i in range(9):
        x, z, h = g.uniform(-.8, .8), g.uniform(-.5, .5), g.uniform(.06, .22)
        c = Mesh(); lathe(c, "wax", [(.045, 0), (.038, h), (0, h)], 8, sharp=40); lathe(c, "glow", [(.012, h), (.017, h + .03), (0, h + .09)], 6, sharp=80); m.join(c, (x, 1.01, z))
    rubble(m, g, (1.8, 1.4), 16, (.06, .24), around=lambda x, z: np.hypot(x, z * 1.3) < 1.1)
    return m.shade()


def log(seed, length=2.8, radius=.42):
    """A fallen trunk along x with the stubs of its branches."""
    g, m = rnd(seed), Mesh()
    xs = np.linspace(-length / 2, length / 2, 10)
    p = np.stack([xs, radius * .82 + .05 * np.sin(xs * 1.3 + seed), .08 * np.sin(xs * .9 + seed)], -1)
    tube(m, "bark", p, radius * np.linspace(1.08, .82, 10) * (1 + g.normal(0, .025, 10)), 14, (.95, .92, .88))
    for s, x in ((1, length / 2), (-1, -length / 2)):               # pale splintered ends
        for i in range(12):
            a, r = g.uniform(0, 6.283), radius * .75 * np.sqrt(g.random())
            tube(m, "wood", [[x - s * .1, p[0][1] + r * np.sin(a), r * np.cos(a)], [x + s * g.uniform(.03, .28), p[0][1] + r * np.sin(a), r * np.cos(a)]], [.07, .02], 5, (1.25, 1.05, .8))
    for i in range(4):
        x, a = g.uniform(-length * .4, length * .4), g.uniform(-.2, 1.9) * g.choice([-1, 1]); d = np.array([g.uniform(-.4, .4), np.cos(a), np.sin(a)]); d = d / np.linalg.norm(d)
        o = np.array([x, p[0][1], 0]); l = g.uniform(.7, 1.15); tube(m, "bark", [o + d * radius * .6, o + d * l * .6, o + d * l + [.05, .04, 0]], [.10, .07, .03], 7, (.9, .88, .85))
    return m.shade()


# ---- the fish market ----
def stall(seed, colour=(.13, .035, .03)):
    """A market table with fish crates under a torn awning, along x, open towards +Z."""
    g, m = rnd(seed), Mesh()
    for i in range(4): beam(m, (-1.3, .80, -.42 + .27 * i), (1.3, .80 + g.normal(0, .01), -.42 + .27 * i), (.25, .045), g, np.array([.9, .8, .7]))
    for x in (-1.2, 1.2):
        for z in (-.42, .42): beam(m, (x, 0, z), (x, .80, z), (.09, .09), g)
        beam(m, (x, .3, -.42), (x, .3, .42), (.05, .10), g)
        beam(m, (x * 1.06, 0, -.62), (x * 1.06, 2.45, -.62), (.09, .09), g); beam(m, (x * 1.06, 0, .72), (x * 1.06, 2.05, .72), (.08, .08), g)
    beam(m, (-1.4, 2.42, -.62), (1.4, 2.42, -.62), (.08, .08), g); beam(m, (-1.4, 2.02, .72), (1.4, 2.02, .72), (.07, .07), g)
    nx, nz = 33, 15
    u, v = np.meshgrid(np.linspace(0, 1, nx), np.linspace(0, 1, nz))
    x, z = (u - .5) * 2.9, -.72 + v * 1.75
    y = 2.50 - .40 * v - .10 * np.sin(np.pi * v) * (.6 + .4 * np.cos(u * 12.6)) - np.maximum(v - .90, 0) * 2.6
    x0, z0, r = g.uniform(-.7, .7), g.uniform(-.2, .4), g.uniform(.25, .42)
    hole = np.hypot(x - x0, (z - z0) * .8) < r * (1 + .25 * np.sin(np.arctan2(z - z0, x - x0) * 5))
    p = np.stack([x, y, z], -1); n = unit(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)))
    stripe = (np.floor(u * 9) % 2)[..., None]
    c = np.where(stripe > 0, np.array([.24, .205, .15]), np.array(colour)) * (.8 + .2 * np.sin(u * 40 + v * 9))[..., None]
    i = (np.arange(nz - 1)[:, None] * nx + np.arange(nx - 1)).ravel(); i = i[~(hole.ravel()[i] | hole.ravel()[i + 1] | hole.ravel()[i + nx])]
    tri = np.stack([i, i + nx, i + 1, i + 1, i + nx, i + nx + 1], -1).reshape(-1, 3)
    m.add("cloth", p, n, np.stack([u, v], -1), tri, np.concatenate([c.reshape(-1, 3), np.zeros((nx * nz, 1))], 1))
    for k in range(3):                                              # crates of fish
        x, w = -.85 + .85 * k, .34
        for s in (-1, 1): beam(m, (x - w, .90, s * .25), (x + w, .90, s * .25), (.02, .15), g, np.array([1.1, .95, .8])); beam(m, (x + s * w, .90, -.25), (x + s * w, .90, .25), (.02, .15), g, np.array([1.1, .95, .8]))
        for i in range(7):
            f, a = Mesh(), g.normal(0, 14)
            tube(f, "iron", [[-.17, 0, 0], [-.10, .01, 0], [0, .015, 0], [.10, .01, 0], [.15, 0, 0]], [.008, .035, .045, .03, .008], 7, np.array([1.5, 1.6, 1.7]) * g.uniform(.7, 1.1), settle=0)
            m.join(f, (x + g.uniform(-.1, .1), .87 + .02 * (i // 3), -.18 + .06 * i), rot(a), (1, .6, 1))
    return m.shade()


def fountain(seed):
    """The market fountain, dry for years: a basin and a stone fish that stands on its tail."""
    g, m = rnd(seed), Mesh()
    n = 8
    for y, r0, r1, h in ((0, 1.0, 1.72, .18), (.18, 1.16, 1.48, .44)):
        for i in range(n):
            a = [2 * np.pi * (i + k) / n for k in (.004, .996)]
            hewn(m, "stone", [[k * np.sin(t), yy, k * np.cos(t)] for t in a for k in (r0, r1) for yy in (y + .004, y + h)], .04, g, 1, stone_tint(g))
    lathe(m, "stone", [(1.3, .22), (0, .22)], 16, (.6, .62, .6), sharp=80)
    lathe(m, "stone", [(.50, .20), (.42, .30), (.28, .42), (.26, .74), (.36, .84), (.42, .92), (.30, .98), (0, 1.0)], 20, stone_tint(g))
    t = np.linspace(0, 1, 22)
    path = np.stack([.30 * np.sin(t * 6.5) * (1 - t * .4), .95 + 1.35 * t, .26 * np.cos(t * 6.5) * (1 - t * .4)], -1)
    tube(m, "stone", path, np.interp(t, [0, .1, .45, .75, .9, 1], [.07, .10, .20, .24, .19, .10]), 12, (1.06, 1.04, 1.0))
    for s, a in ((1, 20), (-1, 160)): hewn(m, "stone", np.array([[0, 0, -.03], [0, 0, .03], [.36, .20, 0], [.40, -.05, 0], [.12, -.12, 0], [.12, .16, 0]]) @ rot(a).T + path[14], .012, g, 1, (1.05, 1.03, 1))
    hewn(m, "stone", np.array([[-.32, .15, 0], [.32, .15, 0], [0, -.12, -.05], [0, -.12, .05], [0, .10, .04], [0, .10, -.04]]) + path[0] + [0, .06, 0], .012, g, 1, (1.05, 1.03, 1))
    rubble(m, g, (2.2, 2.2), 10, (.05, .16), around=lambda x, z: np.hypot(x, z) < 1.75)
    return m.shade()


def market_pillar(seed, height=3.1, broken=0.0):
    """One of the round posts that carried the market roof."""
    g, m = rnd(seed), Mesh()
    hewn(m, "stone", box((0, .17, 0), (.44, .17, .44)), .04, g, 1, stone_tint(g))
    hewn(m, "stone", box((0, .41, 0), (.36, .08, .36)), .05, g, 1, stone_tint(g))
    y, h = .49, broken or height - .28
    while y < h - .05:
        d = min(g.uniform(.42, .62), h - y); t = stone_tint(g)
        c = Mesh(); lathe(c, "stone", [(0, 0), (.255, .0), (.275, .02), (.268, d - .03), (.25, d - .004), (0, d - .004)], 16, t, sharp=40, seed=int(y * 100)); m.join(c, (g.normal(0, .006), y, g.normal(0, .006)), rot(g.uniform(0, 360)))
        y += d
    if not broken:
        lathe(m, "stone", [(.27, h), (.30, h + .05), (.40, h + .16), (.40, h + .19)], 16, stone_tint(g)); hewn(m, "stone", box((0, h + .23, 0), (.44, .06, .44)), .02, g, 1, stone_tint(g))
    rubble(m, g, (.9, .9), 14 if broken else 5, (.06, .28), around=lambda x, z: max(abs(x), abs(z)) < .45)
    return m.shade()


def lintel(seed, length=3.4, height=3.1):
    """The beam between two of them, along x, with stubs of rafters."""
    g, m = rnd(seed), Mesh()
    beam(m, (-length / 2, height + .20, 0), (length / 2, height + .20, 0), (.24, .26), g, chips=2)
    for x in np.arange(-length / 2 + .4, length / 2, .72):
        if g.random() < .8: l = g.uniform(.4, 1.9); beam(m, (x, height + .27, .45), (x, height + .32 + l * .42, .1 - l), (.10, .12), g, chips=2)
    return m.shade(floor=False)


def barrels(seed, radius=.9):
    """A heap of casks and baskets as wide as a boulder."""
    g, m = rnd(seed), Mesh()
    def cask(at, turn, k=1.0):
        c = Mesh()
        for i in range(12):
            a0, a1 = 2 * np.pi * (i + .03) / 12, 2 * np.pi * (i + .97) / 12
            ys = np.linspace(0, .82, 5); rs = .27 + .055 * np.sin(np.pi * ys / .82)
            surface(c, "wood", [[[r * np.sin(a), y, r * np.cos(a)] for a in (a0, a1)] for y, r in zip(ys, rs)], [[(q, y) for q in (0, .12)] for y in ys], False, OAK * g.uniform(1.0, 1.7), sharp=80, flip=True)
        lathe(c, "wood", [(.262, .79), (0, .79)], 12, OAK * 1.4, sharp=80); lathe(c, "wood", [(0, .02), (.262, .02)], 12, OAK, sharp=80)
        for y in (.09, .24, .58, .73): r = .278 + .055 * np.sin(np.pi * y / .82); lathe(c, "iron", [(r - .004, y - .022), (r + .006, y - .022), (r + .006, y + .022), (r - .004, y + .022)], 16, sharp=30)
        m.join(c, at, turn, k)
    cask((-.42, 0, -.30), rot(10)); cask((.32, 0, -.42), rot(50)); cask((-.02, 0, .34), rot(80), .95); cask((-.08, .80, -.16), rot(20, 4, 3), .9)
    cask((.62, .29, .52), rot(35, 90, 0))
    for x, z in ((-.62, .42),):
        b = Mesh(); lathe(b, "wood", [(.20, 0), (.27, .30), (.25, .30), (.19, .03), (0, .03)], 16, (1.3, 1.05, .7), sharp=50)
        for y in np.arange(.03, .30, .045): r = .20 + .07 * y / .30 + .008; tube(b, "wood", [[r * np.sin(a), y, r * np.cos(a)] for a in np.linspace(0, 6.283, 19)], .014, 4, np.array([1.4, 1.15, .8]) * g.uniform(.8, 1.1), caps=False)
        m.join(b, (x, 0, z))
    return m.shade()


# ---- the graves of the abbots ----
def mausoleum(seed, radius=3.2):
    """A round tomb with pillars; its dome fell in."""
    g, m = rnd(seed), Mesh()
    def ring(r0, r1, y, h, size=.8, gone=0.0, tint=1.0, chips=1):
        n = max(8, int(2 * np.pi * r1 / size)); o = g.random()
        for i in range(n):
            if g.random() < gone: continue
            a0, a1 = 2 * np.pi * (i + o) / n, 2 * np.pi * (i + 1 + o) / n
            hewn(m, "stone", [[k * np.sin(a), yy, k * np.cos(a)] for a in (a0 + .004, a1 - .004) for k in (r0, r1) for yy in (y + .004, y + h - .004)], .03, g, int(g.random() < .4) * chips, stone_tint(g) * tint)
    ring(radius - .9, radius, 0, .24, .9); ring(radius - 1.1, radius - .22, .24, .22, .9)
    R = radius - 1.0; y = .46
    for h in rows_to(2.75, g, .34, .46): ring(R - .4, R, y, h, .7); y += h
    for i in range(10):                                             # pillars
        a = 2 * np.pi * (i + .5) / 10; c = Mesh(); b = i in (3, 7); h = 1.5 if b else 2.35
        lathe(c, "stone", [(.24, 0), (.24, .08), (.19, .14), (.17, .20), (.155, h - .2), (.17, h - .14)] + ([(.10, h), (0, h)] if b else [(.25, h - .02), (.25, h), (0, h)]), 14, stone_tint(g))
        m.join(c, ((radius - .52) * np.sin(a), .46, (radius - .52) * np.cos(a)))
    ring(R - .3, radius - .22, 2.83, .30, 1.0, .08, 1.04); ring(R - .3, radius - .08, 3.13, .15, .8, .15, 1.08)
    y, r = 3.28, R + .15                                            # the drum, and what still stands of the dome
    for k, h in enumerate((.36, .36, .34, .32, .30, .28)):
        n = int(2 * np.pi * r / .7)
        nr = r - (.02, .10, .22, .30, .40, .48)[k]
        for i in range(n):
            a0, a1 = 2 * np.pi * (i + .5 * (k % 2)) / n, 2 * np.pi * (i + 1 + .5 * (k % 2)) / n; mid = (a0 + a1) / 2
            if k > 1.6 + 3.6 * (.5 + .5 * np.cos(mid - 3.4)) + g.normal(0, .3): continue
            hewn(m, "stone", [[q * np.sin(a), yy, q * np.cos(a)] for a in (a0 + .004, a1 - .004) for q, yy in ((r - .34, y + .004), (r, y + .004), (nr - .34, y + h - .004), (nr, y + h - .004))], .03, g, 1, stone_tint(g) * 1.02)
        y += h; r = nr
    hewn(m, "bronze", box((0, 1.35, R - .05), (.62, .92, .10)), .03, g, 0, (.7, .75, .7))              # the door
    for s in (-1, 1):
        hewn(m, "stone", box((s * .80, 1.42, R - .02), (.16, .98, .20)), .03, g, 1, stone_tint(g)); hewn(m, "bronze", box((s * .30, 1.35, R + .06), (.24, .78, .03)), .012, g, 0, (.8, .85, .8))
        tube(m, "bronze", [[s * .08 + .06 * np.cos(a), 1.3 + .06 * np.sin(a), R + .11] for a in np.linspace(0, 6.283, 13)], .012, 5, caps=False)
    hewn(m, "stone", box((0, 2.50, R + .02), (1.02, .14, .26)), .03, g, 1, stone_tint(g) * 1.05)
    rubble(m, g, (radius + 1, radius + 1), 50, (.10, .45), around=lambda x, z: np.hypot(x, z) < radius + .05)
    return m.shade(1.2)


def skull(m, at, turn, g):
    s = Mesh(); t = np.array([.95, .86, .68]) * g.uniform(.7, 1.1)
    lathe(s, "wax", [(0, -.095), (.055, -.085), (.082, -.03), (.085, .02), (.06, .075), (0, .098)], 9, t * 1.2, sharp=90)
    for x in (-.034, .034): lathe_ = Mesh(); lathe(lathe_, "earth", [(.024, 0), (0, .004)], 6, (.02, .02, .02), sharp=90); s.join(lathe_, (x, -.005, .074), rot(0, 90))
    hewn(s, "wax", box((0, -.085, .035), (.040, .030, .040)), .012, g, 0, t, rough=0)
    m.join(s, at, turn)


def bone_wall(seed, length=4.0, height=2.3):
    """A wall with deep shelves full of skulls towards +Z."""
    g, m = rnd(seed), Mesh()
    top = broken_top(length, height, g, .8)
    lo, hi = .62, 1.62
    def hole(a, b, y0, y1): return False
    ashlar(m, length, .80, [.34], g, bevel=.035)
    ashlar(m, length, .34, rows_to(height - .34, g), g, top=top, y0=.34, z=-.20)
    n = max(1, round(length / 1.35)); w = length / n
    for i in range(n + 1): hewn(m, "stone", box((np.clip(-length / 2 + i * w, -length / 2 + .10, length / 2 - .10), .98, .12), (.10, .64, .24)), .025, g, 1, stone_tint(g))
    for y in (.38, .92, 1.46): hewn(m, "stone", box((0, y, .13), (length / 2, .045, .25)), .02, g, 2, stone_tint(g))
    ashlar(m, length, .72, [.28], g, y0=1.51, z=-.0, top=lambda x: top(x) + .1)
    for y in (.43, .97):
        for x in np.arange(-length / 2 + .24, length / 2 - .2, .185):
            for k in range(2):
                if g.random() < .16 or abs((x + length / 2) % w) < .13 or abs((x + length / 2) % w) > w - .13: continue
                skull(m, (x + g.normal(0, .015), y + .095 + .165 * k, .20 + g.normal(0, .02)), rot(g.normal(0, 16), g.normal(6, 8), g.normal(0, 7)), g)
    rubble(m, g, (length * .5, .95), 14, around=lambda x, z: abs(z) < .45)
    return m.shade()


# ---- the light tower ----
def beacon(seed, radius=3.2, height=6.3):
    """A broad old tower. The fire on it can be seen from everywhere."""
    g, m = rnd(seed), Mesh()
    y = 0; H = height - 1.0
    for r, h in enumerate(rows_to(H, g, .38, .52)):
        size = lambda q: radius - .75 * max(0, q / H) ** .8 + (.12 if r == 0 else 0)
        R = size(y)
        n = int(2 * np.pi * R / .78)
        for i in range(n):
            a0, a1 = 2 * np.pi * (i + .5 * (r % 2)) / n, 2 * np.pi * (i + 1 + .5 * (r % 2)) / n
            mid = np.remainder((a0 + a1) / 2 + np.pi, 2 * np.pi) - np.pi
            if y < 1.9 and abs(mid) < .17 or 2.6 < y < 3.3 and min(abs(mid - 1.2), abs(mid + 1.2), abs(abs(mid) - np.pi)) < .10: continue
            hewn(m, "stone", [[(size(yy) - k) * np.sin(a), yy, (size(yy) - k) * np.cos(a)] for a in (a0 + .004, a1 - .004) for k in (.45, 0) for yy in (y + .005, y + h - .005)], .035, g, int(g.random() < .45), stone_tint(g))
        y += h
    R = radius - .75
    lathe(m, "earth", [(R - .3, .1), (R - .3, H - .2)], 12, (.03, .03, .035), sharp=80)
    for i in range(18):                                             # corbels, the platform and its parapet
        a = 2 * np.pi * i / 18; hewn(m, "stone", box((0, H - .02, R + .10), (.11, .16, .24)) @ rot(np.degrees(a)).T, .03, g, 1, stone_tint(g))
    lathe(m, "stone", [(0, H + .14), (R + .34, H + .14)][::-1], 30, (.9, .9, .9), sharp=80); lathe(m, "stone", [(R - .2, H + .1), (R + .36, H + .1), (R + .38, H + .26), (R + .30, H + .26)], 30, (1.02, 1, .98), sharp=30)
    for i in range(12):
        a = 2 * np.pi * i / 12
        if g.random() < .85: hewn(m, "stone", box((0, H + .50, R + .18), (.36, .26, .14)) @ rot(np.degrees(a)).T, .03, g, 2, stone_tint(g))
    for i in range(6): a = 2 * np.pi * i / 6; tube(m, "iron", [[.55 * np.sin(a), H + .2, .55 * np.cos(a)], [.42 * np.sin(a), H + .75, .42 * np.cos(a)], [.80 * np.sin(a), H + 1.35, .80 * np.cos(a)], [.86 * np.sin(a), H + 1.65, .86 * np.cos(a)]], .04, 6)
    for y0, r in ((H + .75, .43), (H + 1.05, .61), (H + 1.40, .82)): tube(m, "iron", [[r * np.sin(a), y0, r * np.cos(a)] for a in np.linspace(0, 6.2832, 25)], .03, 5, caps=False)
    for i in range(16): a = g.uniform(0, 6.28); r = g.uniform(0, .4); tube(m, "bark", [[r * np.cos(a), H + .85 + .02 * i, r * np.sin(a)], [-(.5) * np.cos(a + .3), H + 1.05 + .03 * i, -.5 * np.sin(a + .3)]], .07, 6, (.35, .28, .25))
    for i in range(14):                                             # flames
        a, r, l = g.uniform(0, 6.28), .5 * np.sqrt(g.random()), g.uniform(.5, 1.15); f = Mesh()
        lathe(f, "glow", [(.02, 0), (.15, .15), (.12, .38), (.05, .75), (0, 1)], 7, (1, .85, .6), sharp=90, wobble=lambda q, y: 1 + .25 * np.sin(y * 7 + q)); m.join(f, (r * np.cos(a), H + 1.15, r * np.sin(a)), rot(g.uniform(0, 360), g.normal(0, 9), g.normal(0, 9)), (l * .9, l, l * .9))
    for s in (-1, 1): hewn(m, "stone", box((s * .62, .95, radius - .12), (.16, .95, .26)), .03, g, 1, stone_tint(g) * 1.05)
    voussoirs_ = Mesh(); voussoirs(voussoirs_, .47, 0, g, .5, .26, k=1.0, count=9); m.join(voussoirs_, (0, 1.86, radius - .22), None, (1, .8, 1))
    for i in range(7): beam(m, (-.42 + .14 * i, .05, radius - .32), (-.42 + .14 * i, 1.95, radius - .36), (.135, .05), g)
    rubble(m, g, (radius + 1, radius + 1), 34, (.08, .4), around=lambda x, z: np.hypot(x, z) < radius + .15)
    return m.shade(1.2)


# ---- the fallen giant ----
def giant_body(seed, length=12.4, half=1.7):
    """The robe of a stone giant that lies on its side, along x, its head end at +X."""
    g, m = rnd(seed), Mesh()
    t = np.linspace(0, 1, 44); a = np.linspace(-.12 * np.pi, 1.12 * np.pi, 61)
    A, T = np.meshgrid(a, t)
    wide = np.interp(t, [0, .04, .35, .62, .80, .92, 1], [1.02, 1.12, 1.0, .88, 1.04, .98, .55])[:, None] * half
    tall = np.interp(t, [0, .04, .35, .62, .80, .92, 1], [1.45, 1.6, 1.55, 1.45, 1.85, 1.65, .85])[:, None]
    fold = .11 * np.cos(A * 13 + 2.2 * np.sin(T * 6)) + .07 * np.cos(A * 23 + T * 9) + .05 * np.sin(T * 17 + A * 3)
    fold = fold * np.clip(1.25 - T * .8, .3, 1)
    p = np.stack([(T - .5) * length + .15 * np.sin(A * 3), np.sin(A) * tall * (1 + fold * .8), np.cos(A) * wide * (1 + fold * .6)], -1)
    surface(m, "stone", p, np.stack([A * 1.0, T * length / 2.5], -1), False, (1.04, 1.03, 1.0), sharp=180)
    for x in (-length * .22, length * .17):                          # where it broke
        w = np.interp(x / length + .5, t, wide[:, 0]); h = np.interp(x / length + .5, t, tall[:, 0])
        tube(m, "stone", [[x + .12 * np.sin(q * 9) + g.normal(0, .05), np.sin(q) * h * 1.02, np.cos(q) * w * 1.02] for q in np.linspace(-.1, np.pi + .1, 26)], .05, 5, (.35, .35, .35), caps=False)
        for _ in range(7): s = g.uniform(.2, .55); hewn(m, "stone", box((x + g.normal(0, .5), s * .3, g.choice([-1, 1]) * (w + g.uniform(.0, .5))), (s, s * .6, s * .7), rot(g.uniform(0, 360), 15, 20)), .04, g, 2, stone_tint(g))
    rubble(m, g, (length / 2, half + 1.1), 40, (.1, .4), around=lambda x, z: abs(z) < half)
    return m.shade(1.3)


def giant_head(seed, r=1.5):
    """Its hood, on the side; what was in it is gone."""
    g, m = rnd(seed), Mesh()
    v, u = np.meshgrid(np.linspace(0, np.pi, 34), np.linspace(-np.pi, np.pi, 57), indexing="ij")
    d = np.stack([np.sin(v) * np.sin(u), np.cos(v), np.sin(v) * np.cos(u)], -1)
    face = np.exp(-(u / .62) ** 2) * np.exp(-((v - 1.62) / .55) ** 2)
    rad = r * (1 + .10 * np.cos(v * 2)) * (1 + .035 * np.cos(u * 11 + 2 * np.sin(v * 4)) * np.sin(v)) * (1 - .22 * face)
    p = d * rad[..., None] * [.92, 1.14, 1.0]
    q = Mesh(); surface(q, "stone", p, np.stack([u * r / 2.5, v * r / 2.5], -1), True, (1.05, 1.03, 1.0), sharp=180)
    tube(q, "stone", [[r * .60 * np.sin(a), -.04 + r * .74 * np.cos(a), r * (.80 - .10 * np.cos(a) ** 2)] for a in np.linspace(0, 6.2832, 33)], r * .10, 9, (1.06, 1.04, 1.01), caps=False)
    m.join(q, (0, r * .84, 0), rot(0, -38, 0) @ rot(0, 0, 74))
    rubble(m, g, (r + .9, r + .9), 24, (.08, .4), around=lambda x, z: np.hypot(x, z) < r * .9)
    return fixed(m).shade(1.3)


def fixed(m):
    from mesh import fix_winding
    return fix_winding(m)


def giant_hand(seed):
    """A hand as long as a man, palm up, holding rain water; wrist at -X."""
    g, m = rnd(seed), Mesh()
    lathe_ = Mesh(); lathe(lathe_, "stone", [(.62, 0), (.66, .25), (.55, .9), (.60, 1.25), (.72, 1.5), (.55, 1.55), (0, 1.5)], 22, (1.04, 1.03, 1), sharp=60, wobble=lambda a, y: 1 + .06 * np.cos(9 * a) * np.clip(1.2 - y, 0, 1)); m.join(lathe_, (-1.75, .42, 0), rot(90, 90, 0) @ rot(0, 0, 0), (1, 1, .72))
    hewn(m, "stone", np.array([[x, y, z] for x, w in ((-.45, .40), (.10, .62), (.62, .60)) for z in (-w, w) for y in (.12, .52)]), .12, g, 0, (1.05, 1.04, 1.01), rough=0)
    for i, (z, l) in enumerate(((-.46, .95), (-.16, 1.12), (.15, 1.05), (.44, .82))):
        c = [.0, .35, .62, .95][i % 4] * .2 + .55
        tube(m, "stone", [[.50, .36, z], [.50 + l * .45, .44, z * 1.08], [.50 + l * .80, .44 + c * .55, z * 1.10], [.50 + l * .92, .44 + c * 1.0, z * 1.08]], [.17, .16, .14, .09], 11, (1.05, 1.04, 1.01))
    tube(m, "stone", [[-.15, .34, .52], [.12, .48, .86], [.42, .72, .96], [.60, .92, .90]], [.19, .17, .15, .09], 11, (1.05, 1.04, 1.01))
    rubble(m, g, (1.9, 1.2), 18, (.08, .3), around=lambda x, z: abs(z) < .7 and x < 1.4)
    return m.shade()


# ---- the boatyard ----
def hull(seed, length=12.4, half=1.7):
    """A ship on the stocks along x, planked on one side only; you see its ribs."""
    g, m = rnd(seed), Mesh()
    def section(t, k):                                              # t -1..1 along the keel, k 0 keel .. 1 rail
        beam_ = half * (1 - abs(t) ** 2.6) ** .7 + .04; rise = .75 * abs(t) ** 3
        a = k * np.pi / 2
        return np.array([t * length / 2 * (1 + .04 * k), .55 + rise + (1.75 + .45 * t * t) * (1 - np.cos(a)) ** .9, beam_ * np.sin(a) ** .72])
    beam(m, (-length / 2, .45, 0), (length / 2, .45, 0), (.26, .30), g, chips=0)
    for s in (-1, 1): tube(m, "wood", [[s * length * .47, .5, 0], [s * length * .515, 1.3, 0], [s * length * .535, 2.75 + .3 * (s > 0), 0]], [.15, .13, .11], 7, OAK)
    for t in np.linspace(-.90, .90, 17):
        for s in (-1, 1):
            top = 1 if g.random() < .8 else g.uniform(.6, .9)
            tube(m, "wood", [section(t, k * top) * [1, 1, s] for k in np.linspace(.04, 1, 8)], .065, 6, OAK * g.uniform(.9, 1.4))
    zs = np.linspace(-.97, .97, 27)
    for s, rows in ((-1, 9), (1, 4)):
        for i in range(rows):
            if s > 0 and i == 3: a, b = 0, 15
            else: a, b = 0, len(zs)
            k0, k1 = .04 + i / 9.4, .04 + (i + 1.1) / 9.4
            tint = np.array([1, .95, .88]) * g.uniform(.65, 1.15)
            for off, inside in ((.10, False), (.065, True)):
                grid = [[section(t, k) * [1, 1, s] + [0, 0, s * off] for t in zs[a:b]] for k in (k0, k1)]
                surface(m, "wood", grid, [[(kk * 1.6, t * length / 3.2) for t in zs[a:b]] for kk in (k0, k1)], False, tint * (.75 if inside else 1), sharp=80, flip=(s > 0) == inside)
    for s in (-1, 1): tube(m, "wood", [section(t, 1.0) * [1, 1, s] + [0, .03, 0] for t in zs[: 27 if s < 0 else 20]], .07, 6, OAK * 1.2)
    for t in (-.55, -.2, .2, .55): p = section(t, .75); beam(m, (p[0], p[1], -p[2]), (p[0], p[1], p[2]), (.16, .10), g)
    for x in np.linspace(-length * .40, length * .40, 6):           # stocks and shores
        beam(m, (x, .12, -1.0), (x, .12, 1.0), (.26, .24), g); beam(m, (x, .30, -.5), (x, .30, .5), (.22, .14), g)
        for s in (-1, 1): p = section(2 * x / length, .55); beam(m, (x, .02, s * (half + .55)), (x, p[1], s * (p[2] + .08)), (.11, .11), g)
    for i in range(12): tube(m, "wood", [[g.uniform(-5, 5), .03, g.uniform(-1.6, 1.6)], [g.uniform(-5, 5), .03, g.uniform(-1.6, 1.6)]], .025, 4, (1.2, 1.05, .85)) if i < 3 else None
    return fixed(m).shade(1.2)


def capstan(seed):
    """The winch that pulls ships up the slip, with rope around it and bars to push."""
    g, m = rnd(seed), Mesh()
    lathe(m, "stone", [(1.52, 0), (1.52, .22), (1.44, .26), (0, .26)], 10, (.95, .94, .92), sharp=20)
    lathe(m, "wood", [(.62, .26), (.62, .38), (.40, .46), (.36, .95), (.44, 1.10), (.56, 1.14), (.58, 1.40), (.50, 1.46), (0, 1.48)], 16, OAK * 1.2, sharp=30)
    for i in range(8): a = i * np.pi / 4; hewn(m, "wood", box((.42 * np.sin(a), .70, .42 * np.cos(a)), (.05, .26, .07), rot(np.degrees(a))), .012, g, 0, OAK, grain=(0, 1, 0))
    tube(m, "wood", [[(.46 + .02 * np.sin(t * 2)) * np.cos(t), .52 + .012 * t, (.46 + .02 * np.sin(t * 2)) * np.sin(t)] for t in np.linspace(0, 31, 110)], .038, 5, (1.35, 1.2, .95), tile=.4)
    for i in range(4):
        a = i * np.pi / 2 + .3
        if i == 2: continue
        tube(m, "wood", [[.2 * np.cos(a), 1.27, .2 * np.sin(a)], [1.75 * np.cos(a), 1.25, 1.75 * np.sin(a)]], [.055, .042], 7, OAK * 1.3)
    tube(m, "wood", [[(.95 + .05 * k + .02 * np.sin(5 * t)) * np.cos(t), .30 + .05 * (k % 2), (.95 + .05 * k) * np.sin(t)] for k in range(4) for t in np.linspace(.2, 5.8, 22)], .034, 5, (1.35, 1.2, .95), tile=.4)
    return m.shade()


def timber(seed, length=4.4, half=.75):
    """Sawn planks and trunks for the yard, stacked along x."""
    g, m = rnd(seed), Mesh()
    for x in (-length * .3, length * .3): beam(m, (x, .09, -half), (x, .09, half), (.18, .18), g)
    for r in range(5):
        n = 4
        for i in range(n):
            if r == 4 and g.random() < .5: continue
            z = -half + (i + .5) * 2 * half / n; l = length * g.uniform(.86, 1.0); o = g.normal(0, .10)
            beam(m, (o - l / 2, .27 + .19 * r, z), (o + l / 2, .27 + .19 * r, z + g.normal(0, .015)), (2 * half / n - .02, .17), g, np.array([1.15, .98, .80]))
    return m.shade()


def trestle(seed):
    """A saw horse with a plank and shavings under it, along x."""
    g, m = rnd(seed), Mesh()
    for x in (-.8, .8):
        for s in (-1, 1): beam(m, (x + .1 * s, 0, s * .34), (x - .05 * s, .82, -s * .08), (.08, .08), g)
    beam(m, (-1.4, .86, 0), (1.4, .86, .02), (.30, .06), g, np.array([1.2, 1.02, .85]))
    for _ in range(40): x, z, a = g.normal(0, .7), g.normal(0, .35), g.uniform(0, 360); hewn(m, "wood", box((x, .012, z), (.07, .006, .02), rot(a, g.normal(0, 12), g.normal(0, 12))), .003, g, 0, (1.7, 1.45, 1.1), rough=0)
    return m.shade()


# ---- along the roads ----
def signpost(seed):
    """A milestone with a leaning finger post."""
    g, m = rnd(seed), Mesh()
    beam(m, (0, 0, 0), (.10, 2.3, .05), (.13, .13), g, chips=2)
    for y, a in ((2.05, 20), (1.75, 205), (1.45, 100)):
        t = rot(a, 0, g.normal(0, 4)); hewn(m, "wood", np.array([[-.1, -.09, -.02], [-.1, .09, -.02], [.62, .09, -.02], [.62, -.09, -.02], [.76, 0, -.02], [-.1, -.09, .02], [-.1, .09, .02], [.62, .09, .02], [.62, -.09, .02], [.76, 0, .02]]) @ t.T + [.09, y, .04], .008, g, 1, (.85, .76, .66), grain=t[:, 0])
    rubble(m, g, (.45, .45), 9, (.08, .22), around=lambda x, z: np.hypot(x, z) < .1)
    return m.shade()


def cairn(seed):
    """Stones that travellers have piled up, with a lantern in the middle."""
    g, m = rnd(seed), Mesh()
    for r, n, y in ((.42, 8, 0), (.32, 7, .20), (.22, 5, .39), (.10, 3, .55)):
        for i in range(n): a = 2 * np.pi * i / n + y * 5; hewn(m, "stone", box((r * np.sin(a), y + .11, r * np.cos(a)), (.15, .10, .12), rot(np.degrees(a), g.normal(0, 6), g.normal(0, 6))), .035, g, 2, stone_tint(g), rough=0)
    lantern(m, (0, .72, 0), .7)
    return m.shade()
