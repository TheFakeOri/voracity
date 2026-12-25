"""The pieces Knellwater is built from. Every function returns a Mesh that stands on y = 0 around the origin."""
import numpy as np
from mesh import Mesh, box, card, hewn, lathe, rot, stone_tint, surface, tube, unit


def rnd(seed): return np.random.default_rng(seed)


def ashlar(m, length, depth, rows, g, x0=None, top=None, gap=.012, width=(.42, .85), hole=None, bevel=.022, y0=0.0, tint=1.0, chips=.35, z=0.0):
    """Courses of cut stone along x. `top(x)` is where the wall breaks off, `hole(x0, x1, y0, y1)` leaves stones out."""
    x0 = -length / 2 if x0 is None else x0
    y = y0
    for r, h in enumerate(rows):
        x = x0 - (g.uniform(.1, .4) if r % 2 else 0)
        while x < x0 + length - .02:
            w = g.uniform(*width)
            a, b = max(x, x0), min(x + w, x0 + length)
            if x0 + length - b < .2: b = x0 + length
            x = b
            if b - a < .06: continue
            mid = (a + b) / 2
            if top is not None and y + h * .55 > top(mid): continue
            if hole is not None and hole(a, b, y, y + h): continue
            loose = top is not None and y + h * 1.6 > top(mid)
            d = depth / 2 + g.normal(0, .010)
            turn = rot(g.normal(0, 3.0), 0, g.normal(0, 1.8)) if loose else None
            pts = box(((a + b) / 2, y + h / 2, z + g.normal(0, .008)), ((b - a) / 2 - gap / 2, h / 2 - gap / 2, d), None)
            if turn is not None: c = pts.mean(0); pts = (pts - c) @ turn.T + c
            hewn(m, "stone", pts, bevel, g, chips=int(g.random() < chips) + int(loose), tint=stone_tint(g) * tint)
        y += h
    return y


def rows_to(height, g, lo=.26, hi=.40):
    out = []
    while sum(out) < height - lo * .6: out.append(g.uniform(lo, hi))
    k = height / sum(out)
    return [r * k for r in out]


def broken_top(length, height, g, low=.55, waves=3):
    a, p = g.uniform(.3, 1, waves), g.uniform(0, 6.3, waves)
    def top(x):
        s = sum(a[i] * np.sin(x * (1.1 + 1.3 * i) + p[i]) for i in range(waves)) / a.sum()
        return height * (1 - (1 - low) * np.clip(.5 + .75 * s, 0, 1))
    return top


def rubble(m, g, area, count, size=(.08, .30), mat="stone", around=None):
    """Loose stones on the ground; `area` is half x, half z."""
    for _ in range(count):
        s = g.uniform(*size) * np.array([1, g.uniform(.5, .8), g.uniform(.6, 1)])
        x, z = g.uniform(-1, 1, 2) * area
        if around is not None and around(x, z): continue
        pts = box((0, 0, 0), s / 2, rot(g.uniform(0, 360), g.uniform(-25, 25), g.uniform(-25, 25))) + g.normal(0, .06, (8, 3)) * s
        pts[:, 1] -= pts[:, 1].min() + s[1] * .15
        hewn(m, mat, pts + [x, 0, z], .02, g, chips=1, tint=stone_tint(g) * .95, rough=0)
    return m


# ---- walls ----
def wall(seed, length=4.0, height=2.7, depth=.72, low=.6, plinth=True):
    g, m = rnd(seed), Mesh()
    if plinth: ashlar(m, length, depth + .16, [.34], g, bevel=.035)
    y = .34 if plinth else 0
    top = broken_top(length, height, g, low)
    ashlar(m, length, depth, rows_to(height - y, g), g, top=top, y0=y)
    rubble(m, g, (length * .5, depth * .5 + .55), 16, around=lambda x, z: abs(z) < depth * .5 + .05)
    return m.shade()


def low_wall(seed, length=3.2, depth=.62, height=.82):
    g, m = rnd(seed), Mesh()
    ashlar(m, length, depth, rows_to(height - .17, g, .24, .3), g, top=lambda x: height - .1 if abs(x) < length * .42 else height * .6)
    x = -length / 2 + .02
    while x < length / 2 - .1:                                     # coping
        w = min(g.uniform(.6, .95), length / 2 - x)
        if g.random() < .86 and abs(x + w / 2) < length * .43:
            hewn(m, "stone", box((x + w / 2, height - .085 + g.normal(0, .008), g.normal(0, .015)), (w / 2 - .008, .085, depth / 2 + .07), rot(g.normal(0, 1.5), 0, g.normal(0, 1))), .03, g, 1, stone_tint(g) * 1.05)
        x += w
    rubble(m, g, (length * .5, depth * .5 + .4), 9, around=lambda x, z: abs(z) < depth * .5 + .03)
    return m.shade()


def pointed(half, spring, k=1.25):
    """A pointed arch: the height of the opening above x, or 0 outside. k > 1 makes it steeper."""
    r = half * 2 * k / 1.25
    def at(x):
        x = np.abs(np.asarray(x, float))
        c = r - half                                                # circles centred beyond the middle
        return np.where(x < half, spring + np.sqrt(np.maximum(r * r - (x + c) ** 2, 0)), 0)
    return at


def voussoirs(m, half, spring, g, depth, band=.30, k=1.25, z=0.0, mat="stone", tint=1.0, bevel=.02, missing=(), count=None):
    """The ring of wedge stones around a pointed arch."""
    r = half * 2 * k / 1.25
    c = r - half
    end = np.arccos(np.clip(c / r, -1, 1))
    n = count or max(4, int(r * end / .34))
    for s in (-1, 1):
        for i in range(n):
            if (s, i) in missing: continue
            a, b = end * i / n + .004, end * (i + 1) / n - .004
            out = r + band * (1.06 if i % 2 else 1)
            q = [[s * (np.cos(t) * q_ - c), spring + np.sin(t) * q_] for t in (a, b) for q_ in (r, out)]
            pts = np.array([[x, y, z + d] for x, y in q for d in (-depth / 2, depth / 2)])
            if i == n - 1: pts = np.concatenate([pts, [[s * .004, spring + np.sqrt((r + band) ** 2 - c * c), z + d] for d in (-depth / 2, depth / 2)]])
            pts[:, 0] = np.maximum(s * pts[:, 0], .004) * s
            hewn(m, mat, pts, bevel, g, chips=int(g.random() < .25), tint=stone_tint(g) * tint, rough=.006)
    return r + band


def tracery(m, half, spring, g, depth, k=1.25, z=0.0, sill=0.0, bar=.055, broken=.0, panes=0.0):
    """Two lancets under a ring, in stone bars; `panes` is the share of glass that is still there."""
    top = float(pointed(half, spring, k)(0))
    parts = []
    parts.append([[0, y, z] for y in np.linspace(sill, spring + .12 * half, 8)])
    sub = half / 2
    arch = pointed(sub, spring * .97, k)
    for s in (-1, 1):
        t = np.linspace(-sub * .999, sub * .999, 17)
        parts.append([[s * sub + x, max(float(arch(x)), spring * .97), z] for x in t])
    cy, cr = spring + (top - spring) * .56, half * .33
    parts.append([[cr * np.cos(a), cy + cr * np.sin(a), z] for a in np.linspace(0, 2 * np.pi, 25)])
    for i in range(5):                                             # cusps in the ring
        a0 = np.pi / 2 + i * 2 * np.pi / 5
        parts.append([[cr * .55 * np.cos(a0) + cr * .40 * np.cos(a), cy + cr * .55 * np.sin(a0) + cr * .40 * np.sin(a), z] for a in np.linspace(a0 - 1.9, a0 + 1.9, 9)])
    for i, p in enumerate(parts):
        if i and g.random() < broken: continue
        p = np.array(p)
        if i == 0 and broken > .5: p = p[: 4]
        tube(m, "stone", p, bar if i < 4 else bar * .6, 6, stone_tint(g, .05))
    if panes:                                                       # leaded glass, in the abbey's red, amber and lake blue
        colours = [(.50, .05, .035), (.72, .34, .06), (.05, .16, .30), (.10, .24, .20), (.60, .50, .30)]
        step = .17
        for ix in np.arange(-half + step / 2, half, step):
            for y in np.arange(sill + step / 2, top, step):
                if y + step / 2 > float(pointed(half, spring, k)(abs(ix) + step / 2)): continue
                keep = panes * (1.6 - (y - sill) / (top - sill))
                if g.random() > keep * (.4 + .6 * (np.sin(ix * 5 + y * 3.1) > -.2)): continue
                c = colours[int((np.sin(ix * 9.1) + np.cos(y * 6.3) + 2) * 1.24) % 5]
                c = np.array(c) * g.uniform(.6, 1.3)
                h = step / 2 * .94
                m.add("glass", [[ix - h, y - h, z], [ix + h, y - h, z], [ix + h, y + h, z], [ix - h, y + h, z]], [[0, 0, 1]] * 4, [[0, 0], [1, 0], [1, 1], [0, 1]], [[0, 1, 2], [0, 2, 3]], [*c, 0])
    return m


def window_wall(seed, length=4.4, height=6.2, depth=.8, half=1.15, sill=1.1, spring=3.1, broken=.0, low=.86, panes=.35):
    """A tall bay with a traceried window. Light falls through it."""
    g, m = rnd(seed), Mesh()
    open_ = pointed(half + .30, spring)
    def hole(a, b, y0, y1):
        c = (a + b) / 2
        return y1 > sill + .05 and (y0 + y1) / 2 < float(open_(c)) + .06 and abs(c) < half + .26
    ashlar(m, length, depth + .22, [.42], g, bevel=.04)
    ashlar(m, length, depth, rows_to(sill - .42, g), g, y0=.42)
    top = broken_top(length, height, g, low)
    # stones beside the opening end at its edge
    y = sill
    for h in rows_to(height - sill, g, .30, .42):
        reach = half + .30 if y + h / 2 < spring else float(half + .30) * np.sqrt(max(0, 1 - ((y + h / 2 - spring) / (float(open_(0)) - spring + .1)) ** 1.6))
        for s in (-1, 1):
            a, b = (reach, length / 2) if s > 0 else (-length / 2, -reach)
            if b - a > .1: ashlar(m, b - a, depth, [h], g, x0=a, top=top, y0=y, width=(.5, .95))
        y += h
    for s in (-1, 1):                                              # jambs, in two orders
        yy = sill
        for h in rows_to(spring - sill, g, .34, .5):
            for d, off in ((depth + .06, .15), (depth * .5, -.02)):
                if off > 0: hewn(m, "stone", box((s * (half + .16), yy + h / 2, 0), (.145, h / 2 - .006, d / 2)), .035, g, int(g.random() < .25), stone_tint(g) * 1.06)
            yy += h
    hewn(m, "stone", box((0, sill - .02, .10), (half + .34, .11, depth / 2 + .10)), .05, g, 2, stone_tint(g) * 1.05)
    gone = {(1, i) for i in range(5)} if broken > .6 else set()
    voussoirs(m, half, spring, g, depth + .06, .32, missing=gone, tint=1.06)
    voussoirs(m, half + .33, spring, g, depth + .30, .13, tint=1.0, bevel=.03, missing=gone)     # hood mould
    tracery(m, half, spring, g, depth, sill=sill, z=-.05, broken=broken, panes=panes)
    rubble(m, g, (length * .5, depth * .5 + .8), 14, around=lambda x, z: abs(z) < depth * .5 + .1)
    return m.shade(1.2)


def buttress(seed, height=4.6, width=.95):
    g, m = rnd(seed), Mesh()
    y = 0
    for h, d in ((height * .42, 1.35), (height * .30, 1.0), (height * .28, .66)):
        ashlar(m, width, d, rows_to(h - .22, g, .30, .42), g, y0=y, z=d / 2 - .3, width=(.45, .6))
        y += h - .22
        s = box((0, y + .11, d / 2 - .3), (width / 2 + .04, .11, d / 2 + .05))
        s[(s[:, 1] > y + .11) & (s[:, 2] > 0), 2] -= .34          # weathered slope
        hewn(m, "stone", s, .025, g, 1, stone_tint(g) * 1.05)
        y += .22
    return m.shade()


def arch(seed, half=1.75, spring=2.3, depth=.95, pier=1.0):
    """A free-standing gate to walk through. Its piers stand at x = -(half + pier / 2) and x = half + pier / 2."""
    g, m = rnd(seed), Mesh()
    for s in (-1, 1):
        c = s * (half + pier / 2)
        ashlar(m, pier + .22, depth + .22, [.40], g, x0=c - pier / 2 - .11, bevel=.045, width=(.6, .9))
        ashlar(m, pier, depth, rows_to(spring - .40 - .16, g, .30, .42), g, x0=c - pier / 2, y0=.40, width=(.45, .7))
        hewn(m, "stone", box((c, spring - .08, 0), (pier / 2 + .10, .085, depth / 2 + .10)), .04, g, 1, stone_tint(g) * 1.08)
        for z in (-1, 1):                                          # shafts in the corners of the opening
            lathe_ = Mesh(); lathe(lathe_, "stone", [(.13, 0), (.13, .10), (.085, .16), (.085, spring - .75), (.12, spring - .66), (.15, spring - .56)], 12, stone_tint(g, .05))
            m.join(lathe_, (s * (half - .02), .40, z * (depth / 2 - .16)))
    r = voussoirs(m, half, spring, g, depth, .36, tint=1.06)
    voussoirs(m, half + .37, spring, g, depth + .16, .14, bevel=.03, missing={(1, 1), (-1, 4)})
    peak = float(pointed(half, spring)(0))
    outer = pointed(half + .40, spring)
    y = spring
    for h in rows_to(peak + .75 - spring, g, .30, .40):            # stones above the arch
        inner = 0 if y + h * .5 > float(outer(0)) else float(max([x for x in np.linspace(0, half + .4, 60) if float(outer(x)) > y + h * .4] or [0]))
        for s in (-1, 1):
            a, b = sorted((s * inner, s * (half + pier - max(0, (y - spring - .5)) * .42)))
            if b - a > .15: ashlar(m, b - a, depth * .92, [h], g, x0=a, y0=y, width=(.4, .75), top=(lambda x, y=y, h=h: y + h + (.3 if g.random() < .93 else -.3)))
        y += h
    x = -(half + pier) * .62
    while x < (half + pier) * .62:                                 # coping on top
        w = g.uniform(.5, .8)
        if g.random() < .8: hewn(m, "stone", box((x + w / 2, y + .09, 0), (w / 2 - .01, .10, depth / 2 + .08), rot(g.normal(0, 2), 0, g.normal(0, 1.5))), .035, g, 1, stone_tint(g) * 1.04)
        x += w
    return m.shade(1.2)


# ---- columns ----
def cluster(core=.40, shaft=.135, n=8):
    """Outline of a pier with slim shafts around it."""
    def wobble(a, y): return 1 + .16 * np.abs(np.cos(a * n / 2)) ** .55 * (np.cos(a * n / 2) ** 2 > .02)
    return wobble


def pier(seed, height=4.6, broken=None):
    g, m = rnd(seed), Mesh()
    oct_ = [[np.cos(a), np.sin(a)] for a in np.linspace(0, 2 * np.pi, 9)[:-1] + np.pi / 8]
    for r, y0, y1 in ((.86, 0, .26), (.74, .26, .46)):
        hewn(m, "stone", [[x * r, y, z * r] for x, z in oct_ for y in (y0, y1 - .006)], .045, g, 2, stone_tint(g) * 1.04)
    base = [(.68, .455), (.69, .52), (.64, .58), (.55, .62), (.55, .66), (.60, .70), (.57, .76), (.50, .80)]
    lathe(m, "stone", base, 40, stone_tint(g, .04), sharp=50)
    top = broken or height - .75
    y = .80
    while y < top - .05:                                            # drums
        h = min(g.uniform(.55, .85), top - y)
        t = stone_tint(g, .08)
        d = Mesh()
        grid = [(.462, 0), (.475, .015), (.475, h - .02), (.462, h - .005)]
        lathe(d, "stone", grid, 64, t, wobble=cluster(), sharp=60, seed=int(g.integers(99)))
        lathe(d, "stone", [(.472, h - .006), (0, h - .004)], 24, t * .9, wobble=cluster(), sharp=20)
        m.join(d, (g.normal(0, .008), y, g.normal(0, .008)), rot(g.normal(0, 1.2)))
        y += h
    if broken:
        pts = [[np.cos(a) * .50, y + (.12 + .42 * max(0, np.cos(a - 1))), np.sin(a) * .50] for a in np.linspace(0, 6.283, 10)[:-1]] + [[np.cos(a) * .51, y - .02, np.sin(a) * .51] for a in np.linspace(0, 6.283, 10)[:-1]]
        hewn(m, "stone", pts, .03, g, 5, stone_tint(g), rough=0)
        rubble(m, g, (1.5, 1.5), 16, (.12, .42), around=lambda x, z: x * x + z * z < .8)
    else:
        cap = [(.50, 0), (.60, .03), (.60, .08), (.53, .12), (.56, .30), (.70, .48), (.80, .54), (.80, .60)]
        lathe(m, "stone", [(r, y + h) for r, h in cap], 40, stone_tint(g, .04) * 1.05, sharp=50)
        for i in range(16):                                         # leaves under the capital
            a = i * np.pi / 8
            for r, yy, s in ((.60, .22, 1.), (.69, .37, .85)):
                b = a + (np.pi / 16 if s < 1 else 0)
                d = np.array([np.sin(b), 0, np.cos(b)]); e = np.array([d[2], 0, -d[0]])
                c = d * r + [0, y + yy, 0]
                pts = [c - d * .07 - [0, .12, 0], c + e * .07 * s, c - e * .07 * s, c + d * .055 + [0, .085, 0], c + d * .10 + [0, .03, 0], c - d * .10 + [0, .06, 0]]
                hewn(m, "stone", pts, .012, g, 0, stone_tint(g, .05) * 1.05, rough=0)
        hewn(m, "stone", [[x * .86, yy, z * .86] for x, z in oct_ for yy in (y + .605, y + .76)], .04, g, 2, stone_tint(g) * 1.06)
        for i in range(5):                                          # springing of the lost vault
            a = g.uniform(0, 360)
            pts = box((0, y + .76 + .22, .22), (.17, .24, .28)); pts[(pts[:, 1] > y + 1) & (pts[:, 2] > 0), 2] += .30; pts[pts[:, 1] > y + 1, 1] -= g.uniform(0, .25)
            hewn(m, "stone", pts @ rot(i * 72 + 20).T, .04, g, 3, stone_tint(g))
    return m.shade()


def fallen_pier(seed, length=3.6):
    """Three drums of a pier that came down, along x."""
    g, m = rnd(seed), Mesh()
    x = -length / 2
    for i, h in enumerate((1.05, .9, .8)):
        d = Mesh(); t = stone_tint(g, .06)
        lathe(d, "stone", [(.40, 0), (.475, .02), (.475, h - .02), (.40, h)], 56, t, wobble=cluster(), sharp=60, seed=i)
        lathe(d, "stone", [(.42, h - .004), (0, h + .015)], 24, t * 1.05, wobble=cluster(), sharp=20)
        e = Mesh(); lathe(e, "stone", [(0, -.0), (.42, .004)], 24, t * 1.05, wobble=cluster(), sharp=20); d.join(e)
        m.join(d, (x, .42 + g.normal(0, .02), g.normal(0, .05)), rot(90 + g.normal(0, 7), 90, 0) @ rot(g.uniform(0, 45)))
        x += h + g.uniform(.10, .38)
    rubble(m, g, (length * .55, .95), 18, (.08, .30), around=lambda x, z: abs(z) < .5)
    return m.shade()


def arcade(seed, length=4.0, bays=3, height=3.0, ruined=0.0):
    """A stretch of cloister: a parapet, twin colonnettes and pointed arches."""
    g, m = rnd(seed), Mesh()
    ashlar(m, length, .58, rows_to(.66, g, .28, .36), g)
    x = -length / 2
    while x < length / 2 - .05:
        w = min(g.uniform(.7, 1.1), length / 2 - x)
        hewn(m, "stone", box((x + w / 2, .72, 0), (w / 2 - .006, .065, .36)), .03, g, 1, stone_tint(g) * 1.07); x += w
    bay = length / bays
    ends = [i for i in range(bays + 1)]
    gone = {i for i in range(bays) if g.random() < ruined}
    for i in ends:
        cx = -length / 2 + i * bay
        if i in (0, bays):
            s = 1 if i == 0 else -1
            ashlar(m, .34, .56, rows_to(1.18, g, .28, .36), g, x0=cx - (0 if s > 0 else .34), y0=.785, width=(.4, .5))
            continue
        if i - 1 in gone and i in gone:
            if g.random() < .6: lathe(m, "stone", [(.10, .785), (.10, .84), (.062, .88), (.062, 1.0 + g.uniform(0, .35)), (0, 1.06)], 10, stone_tint(g))
            continue
        for z in (-.15, .15):
            c = Mesh()
            lathe(c, "stone", [(.115, 0), (.115, .05), (.085, .08), (.066, .12), (.062, .55), (.066, .92), (.085, .95), (.07, .98), (.10, 1.08), (.135, 1.13)], 14, stone_tint(g, .06), sharp=60)
            m.join(c, (cx, .785, z))
        hewn(m, "stone", box((cx, 1.94, 0), (.17, .035, .32)), .015, g, 0, stone_tint(g) * 1.05)
    y0 = 1.97
    half = bay / 2 - .13
    for i in range(bays):
        if i in gone: continue
        part = Mesh()
        voussoirs(part, half, 0, g, .46, .20, k=1.05, bevel=.014, count=5)
        m.join(part, (-length / 2 + (i + .5) * bay, y0, 0))
    peak = float(pointed(half, 0, 1.05)(0)) + .2
    line = pointed(half + .19, 0, 1.05)
    yy = 0
    for h in rows_to(max(.3, height - y0 - .12), g, .20, .28):       # spandrels and the course above
        for i in range(bays):
            if i in gone: continue
            cx = -length / 2 + (i + .5) * bay
            inner = max([x for x in np.linspace(0, half + .19, 40) if float(line(x)) > yy + h * .35] or [0])
            for s in (-1, 1):
                a, b = sorted((cx + s * inner, cx + s * bay / 2))
                if b - a > .05: ashlar(m, b - a, .44, [h], g, x0=a, y0=y0 + yy, width=(.35, .6), bevel=.014)
        yy += h
    for i in range(bays):
        if i in gone: continue
        cx = -length / 2 + (i + .5) * bay
        for s in (-.5, .5):
            if g.random() < .9: hewn(m, "stone", box((cx + s * bay / 2, y0 + yy + .06, 0), (bay / 4 - .008, .07, .34)), .025, g, 1, stone_tint(g) * 1.07)
    if gone: rubble(m, g, (length * .45, .9), 22, (.10, .34), around=lambda x, z: abs(z) < .32)
    return m.shade()


# ---- the bell ----
def bell(seed=3):
    """The Knell: a bell taller than a man that came down with its tower and stayed where it fell."""
    g = rnd(seed)
    b = Mesh()
    R, H = 1.72, 2.75
    prof = [(1.0, 0), (1.0, .015), (.985, .05), (.945, .10), (.90, .155), (.80, .27), (.715, .40), (.655, .55), (.615, .70), (.59, .82), (.565, .89), (.53, .945), (.45, .985), (.30, 1.005), (.0, 1.01)]
    rings = ((.050, .04), (.085, .04), (.20, .034), (.235, .034), (.55, .032), (.585, .032), (.725, .03), (.755, .03))
    t = np.linspace(0, 1, 150)
    pr = np.array(prof); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pr, axis=0), axis=1))]); s /= s[-1]
    r = np.interp(t, s, pr[:, 0]); y = np.interp(t, s, pr[:, 1])
    for band, h in rings:  # raised rings
        r = r + h * np.exp(-((y - band) / .0075) ** 2)
    crack = lambda a, yy: 1 - .0 * a
    lathe(b, "bronze", np.stack([r * R, y * H], -1), 96, settle=.12, sharp=70, tile=2.0, wobble=crack, start=8, sweep=344)
    worn = np.clip(sum(np.exp(-((y - q) / .010) ** 2) for q, _ in rings), 0, 1)   # the rings are rubbed clean
    b.parts["bronze"] = [(p, n, u, t_, c * np.stack([np.interp(p[:, 1], y[:140] * H, 1 + w * worn[:140]) for w in (1.3, .9, .35, 0)], -1)) for p, n, u, t_, c in b.parts["bronze"]]
    inner = np.stack([r[::-1] * R - .13, y[::-1] * H - .05], -1); inner[:, 0] = np.maximum(inner[:, 0], 0)
    lathe(b, "bronze", inner[16::3], 64, (.35, .33, .32), sharp=70, start=8, sweep=344)
    for side, flip in ((8, True), (352, False)):                   # the torn edges
        d = np.array([np.sin(np.radians(side)), 0, np.cos(np.radians(side))])
        n = 118
        grid = np.stack([d * k[:n, None] + [0, 1, 0] * h[:n, None] for k, h in ((r * R, y * H), (np.maximum(r * R - .13, 0), y * H - .03))], 1)
        uv = np.stack([np.stack([k, y[:n] * H / 2], -1) for k in (np.zeros(n), np.full(n, .065))], 1)
        surface(b, "bronze", grid, uv, False, (1.0, .82, .58), sharp=60, flip=flip)
    # relief: a ring of mourners' arches and drops around the waist, and an inscription in signs of our own
    def on(a, yy, out=0.0):
        k = np.interp(yy, y[:135], r[:135]) * R + out
        return np.array([np.sin(a) * k, yy * H, np.cos(a) * k])
    for i in range(22):
        a0 = np.radians(16 + i * 15)
        w = np.radians(5.2)
        pts = [on(a0 + w * u, .28 + .235 * v, .008) for u, v in ((-1, 0), (-1, .55), (-.62, .84), (0, 1.02), (.62, .84), (1, .55), (1, 0))]
        tube(b, "bronze", pts, .017, 5, (2.1, 1.6, 1.05), settle=.12)
        tube(b, "bronze", [on(a0, .30, .01), on(a0, .38, .014), on(a0, .44, .010)], [.030, .040, .016], 6, (2.2, 1.65, 1.05), settle=.12)
        tube(b, "bronze", [on(a0, .458, .012), on(a0, .477, .012)], [.026, .018], 6, (2.2, 1.65, 1.05), settle=.12)
    for i in range(58):
        a0 = np.radians(14 + i * 5.8)
        k = g.integers(5)
        if k == 4: continue
        w = np.radians(1.4)
        strokes = [[(-1, 0), (-1, 1)], [(1, 0), (1, 1)], [(-1, 1), (1, .5)], [(-1, 0), (1, .5)], [(0, 0), (0, 1)], [(-1, .5), (1, .5)]]
        for s_ in g.choice(len(strokes), 3, replace=False):
            tube(b, "bronze", [on(a0 + w * u, .635 + .055 * v, .004) for u, v in strokes[s_]], .011, 4, (2.2, 1.7, 1.1), settle=.12)
    # crown and yoke
    for i in range(6):
        a = i * np.pi / 3
        d = np.array([np.sin(a), 0, np.cos(a)])
        tube(b, "bronze", [d * .34 + [0, H * .985, 0], d * .46 + [0, H + .16, 0], d * .40 + [0, H + .33, 0], d * .16 + [0, H + .42, 0]], .062, 8, (1.7, 1.6, 1.5), settle=.12)
    tube(b, "bronze", [[0, H, 0], [0, H + .46, 0]], .13, 10, (1.6, 1.5, 1.4), settle=.12)
    def tear(p):                                                    # the crack closes towards the shoulder
        a = np.degrees(np.arctan2(p[:, 0], p[:, 2])) % 360
        k = np.clip(1 - p[:, 1] / (H * .74), 0, 1)
        w = 5.5 * k ** .8 + 1.3 * np.sin(p[:, 1] * 9 + 1) * k + .9 * np.sin(p[:, 1] * 23) * k
        q = np.radians(180 + (a - 180) * (180 - np.maximum(w, 0)) / 172); rr = np.hypot(p[:, 0], p[:, 2])
        return np.stack([rr * np.sin(q), p[:, 1], rr * np.cos(q)], -1)
    b.move(tear)
    m = Mesh()
    m.join(b, (0, -.42, 0), rot(-24, 0, 0) @ rot(0, 0, -17))
    # the paving it broke, and what is left of its frame
    for i in range(26):
        a = i * 2 * np.pi / 26 + g.normal(0, .08); q = g.uniform(1.72, 2.25)
        s = np.array([g.uniform(.22, .48), g.uniform(.08, .16), g.uniform(.18, .36)])
        pts = box((0, .03, 0), s, rot(np.degrees(a) + g.normal(0, 14), g.uniform(8, 34), g.normal(0, 8)))
        hewn(m, "flag", pts + [np.sin(a) * q, g.uniform(-.02, .07), np.cos(a) * q], .03, g, 2, stone_tint(g))
    rubble(m, g, (2.6, 2.6), 50, (.08, .28), around=lambda x, z: not 1.7 < np.hypot(x, z) < 2.6)
    hewn(m, "wood", box((1.32, .30, 1.62), (1.15, .16, .15), rot(28, 0, 9)), .02, g, 2, (.8, .78, .75), grain=rot(28, 0, 9)[:, 0])
    hewn(m, "wood", box((-1.75, .22, 1.25), (.95, .13, .14), rot(-52, 0, -7)), .02, g, 2, (.75, .73, .7), grain=rot(-52, 0, -7)[:, 0])
    for x in (.55, 1.9): tube(m, "iron", [[x, .47, 1.75 - x * .1] + np.array([np.cos(a) * .02, np.sin(a) * .19 - .16, np.cos(a) * .19 - .15]) for a in np.linspace(0, 6.28, 14)], .022, 6, caps=False)
    return m.shade(1.3)


# ---- water's edge ----
def kerb(seed, length=3.0, drop=1.15):
    """The edge of a canal or basin, along x; the water is on the +Z side."""
    g, m = rnd(seed), Mesh()
    x = -length / 2
    while x < length / 2 - .02:
        w = g.uniform(.55, .95)
        w = length / 2 - x if length / 2 - x - w < .3 else w
        hewn(m, "stone", box((x + w / 2, -.055 + g.normal(0, .006), -.17 + g.normal(0, .006)), (w / 2 - .007, .105, .27), rot(0, g.normal(0, .8), g.normal(0, .5))), .03, g, int(g.random() < .5), stone_tint(g) * 1.04)
        x += w
    ashlar(m, length, .34, rows_to(drop - .16, g, .26, .34), g, y0=-drop, z=-.12)
    return m.shade(floor=False)


def bridge(seed, span=3.4, width=2.7):
    """Flat stone bridge along x, level with the ground, between low parapets."""
    g, m = rnd(seed), Mesh()
    n = 6
    for i in range(n):
        x = -span / 2 + (i + .5) * span / n
        z = -width / 2
        while z < width / 2 - .05:
            w = min(g.uniform(.6, 1.1), width / 2 - z)
            hewn(m, "flag", box((x, -.09, z + w / 2), (span / n / 2 - .007, .10, w / 2 - .007), rot(0, g.normal(0, .4), g.normal(0, .4))), .022, g, int(g.random() < .4), stone_tint(g))
            z += w
    for s in (-1, 1):
        part = Mesh()
        ashlar(part, span + .3, .30, [.30, .27], g, y0=-.02)
        x = -span / 2 - .2
        while x < span / 2 + .1:
            w = min(g.uniform(.6, .9), span / 2 + .2 - x)
            hewn(part, "stone", box((x + w / 2, .61, 0), (w / 2 - .006, .06, .20)), .03, g, 1, stone_tint(g) * 1.06); x += w
        m.join(part, (0, 0, s * (width / 2 + .15)))
        lo = Mesh(); voussoirs(lo, span / 2 - .25, 0, g, .32, .24, k=1.0, count=9); m.join(lo, (0, -1.05, s * (width / 2 + .15)), scale=(1, .42, 1))
        for x in (-1, 1): hewn(m, "stone", box((x * (span / 2 + .22), .40, s * (width / 2 + .15)), (.20, .42, .21)), .04, g, 1, stone_tint(g) * 1.05)
    return m.shade(floor=False)


def balustrade(seed, length=3.0, gone=.12):
    """The railing above the lake, along x."""
    g, m = rnd(seed), Mesh()
    ashlar(m, length, .46, [.20], g, y0=0, bevel=.03)
    n = int(length / .30)
    for i in range(n):
        if g.random() < gone: continue
        c = Mesh(); lathe(c, "stone", [(.075, 0), (.075, .04), (.045, .07), (.085, .20), (.075, .27), (.04, .40), (.05, .46), (.075, .49), (.075, .53)], 12, stone_tint(g), sharp=60)
        m.join(c, (-length / 2 + (i + .5) * length / n, .20, 0))
    x = -length / 2
    while x < length / 2 - .02:
        w = min(g.uniform(.7, 1.1), length / 2 - x)
        if g.random() > gone * .8: hewn(m, "stone", box((x + w / 2, .795, 0), (w / 2 - .006, .065, .21)), .03, g, 1, stone_tint(g) * 1.07)
        x += w
    return m.shade()


def post(seed, height=1.15):
    g, m = rnd(seed), Mesh()
    hewn(m, "stone", box((0, .12, 0), (.33, .12, .33)), .035, g, 1, stone_tint(g))
    hewn(m, "stone", box((0, .24 + (height - .24) / 2, 0), (.25, (height - .24) / 2, .25)), .03, g, 1, stone_tint(g))
    hewn(m, "stone", box((0, height + .06, 0), (.32, .06, .32)), .03, g, 1, stone_tint(g) * 1.07)
    lathe(m, "stone", [(.12, height + .11), (.09, height + .15), (.19, height + .27), (.20, height + .35), (.13, height + .47), (0, height + .52)], 18, stone_tint(g) * 1.05)
    return m.shade()


# ---- graves and stone figures ----
def slab_outline(kind):
    if kind == 0: return [(-.36, 0), (.36, 0), (.36, .72), (.27, .92), (0, 1.05), (-.27, .92), (-.36, .72)]
    if kind == 1: return [(-.33, 0), (.33, 0), (.30, .80), (.15, .96), (-.15, .96), (-.30, .80)]
    return [(-.30, 0), (.30, 0), (.34, .62), (0, 1.12), (-.34, .62)]


def headstone(seed, kind=0):
    g, m = rnd(seed), Mesh()
    o = np.array(slab_outline(kind)) * g.uniform(.92, 1.12)
    pts = np.array([[x, y, z] for x, y in o for z in (-.085, .085)])
    s = Mesh(); hewn(s, "stone", pts, .025, g, 2, stone_tint(g))
    top = o[:, 1].max()
    if kind == 0:                                                   # a small bell carved into the face
        for z in (-.088, .088): tube(s, "stone", [[-.13, top * .52, z], [-.10, top * .58, z], [-.075, top * .72, z], [0, top * .80, z], [.075, top * .72, z], [.10, top * .58, z], [.13, top * .52, z]], .016, 5, (.95, .95, .95))
    for i in range(3 if kind else 2):
        for z in (-.086, .086): hewn(s, "stone", box((0, top * (.40 - .09 * i), z), (.20 - .03 * i, .012, .006)), .003, g, 0, (.55, .55, .55), rough=0)
    m.join(s, (0, -.06, 0), rot(g.normal(0, 6), g.normal(0, 6), g.normal(0, 5)))
    hewn(m, "stone", box((0, .03, 0), (.48, .07, .20)), .03, g, 1, stone_tint(g) * .95)
    rubble(m, g, (.6, .4), 5, (.05, .14), around=lambda x, z: abs(z) < .16)
    return m.shade()


def cross_stone(seed, height=2.5):
    """A tall grave cross with a bell in its ring."""
    g, m = rnd(seed), Mesh()
    for r, y0, y1 in ((.62, 0, .20), (.46, .20, .40), (.33, .40, .60)): hewn(m, "stone", box((0, (y0 + y1) / 2, 0), (r, (y1 - y0) / 2 - .004, r)), .04, g, 1, stone_tint(g))
    c = height - .52
    shaft = box((0, .60 + (height - .60) / 2, 0), (.15, (height - .60) / 2, .11)); shaft[shaft[:, 1] > 1, 0] *= .72
    hewn(m, "stone", shaft, .03, g, 1, stone_tint(g) * 1.04)
    hewn(m, "stone", box((0, c, 0), (.46, .105, .10)), .03, g, 1, stone_tint(g) * 1.04)
    tube(m, "stone", [[.34 * np.cos(a), c + .34 * np.sin(a), 0] for a in np.linspace(0, 2 * np.pi, 29)], .055, 7, stone_tint(g), caps=False)
    lathe(m, "stone", [(.11, c - .10), (.085, c - .05), (.06, c + .05), (.04, c + .10), (0, c + .12)], 14, (1.05, 1.03, 1))
    return m.shade()


def tomb(seed, open_=False):
    """A table tomb with a coped lid, 2.1 m along z."""
    g, m = rnd(seed), Mesh()
    hewn(m, "stone", box((0, .09, 0), (.60, .09, 1.14)), .04, g, 2, stone_tint(g))
    hewn(m, "stone", box((0, .46, 0), (.44, .29, .97)), .03, g, 1, stone_tint(g))
    for z in np.linspace(-.72, .72, 4):
        for s in (-1, 1):
            tube(m, "stone", [[s * .452, .20, z - .15], [s * .452, .50, z - .15], [s * .452, .64, z], [s * .452, .50, z + .15], [s * .452, .20, z + .15]], .022, 5, stone_tint(g, .05) * 1.05)
    pts = np.array([[x, y, z] for z in (-1.08, 1.08) for x, y in ((-.54, .75), (.54, .75), (.54, .85), (.12, 1.03), (-.12, 1.03), (-.54, .85))])
    turn = rot(17, 0, 0) if open_ else rot(g.normal(0, 1.5))
    lid = Mesh(); hewn(lid, "stone", pts, .03, g, 2, stone_tint(g) * 1.06)
    tube(lid, "stone", [[0, 1.035, -.42], [0, 1.035, .85]], .045, 6, (1.05, 1.04, 1.02))
    tube(lid, "stone", [[.17 * np.sin(a), 1.035 - .22 * max(0, abs(.17 * np.sin(a)) - .12), -.60 + .19 * np.cos(a)] for a in np.linspace(0, 6.283, 17)], .035, 6, (1.05, 1.04, 1.02), caps=False)
    m.join(lid, (.16 if open_ else 0, 0, 0), turn)
    return m.shade()


def mourner(seed, height=2.15):
    """A hooded figure holding a hand bell, on a plinth."""
    g, m = rnd(seed), Mesh()
    hewn(m, "stone", box((0, .16, 0), (.56, .16, .56)), .045, g, 2, stone_tint(g))
    hewn(m, "stone", box((0, .56, 0), (.43, .24, .43)), .03, g, 1, stone_tint(g))
    hewn(m, "stone", box((0, .84, 0), (.50, .05, .50)), .03, g, 1, stone_tint(g) * 1.05)
    H = height
    t = np.linspace(0, 1, 34)
    rad = np.interp(t, [0, .05, .30, .52, .68, .76, .81, .86, .92, .97, 1], [.40, .385, .315, .285, .295, .25, .165, .172, .155, .09, 0])
    a = np.linspace(0, 2 * np.pi, 73)
    A, T = np.meshgrid(a, t)
    fold = (.055 * np.cos(A * 9 + 1.5 * np.sin(T * 5)) + .035 * np.cos(A * 17 + 2)) * np.clip(1.1 - T * 1.35, 0, 1) + .012 * np.cos(A * 5) * (T > .5) * (T < .8)
    r = np.repeat(rad[:, None], 73, 1) + fold * .9
    x, z = r * np.sin(A) * 1.12, r * np.cos(A) * .88
    face = np.exp(-(A - 2 * np.pi * (A > np.pi)) ** 2 / .30) * np.exp(-((T - .885) / .055) ** 2)      # the dark of the hood
    x, z = x * (1 - .25 * face), z - .24 * face + .20 * np.clip(T - .74, 0, 1) + .05 * np.exp(-((T - .95) / .04) ** 2) * np.cos(A) - .07 * np.exp(-((T - .74) / .09) ** 2) * np.clip(np.cos(A), 0, 1)                    # head bowed
    grid = np.stack([x, .89 + T * H * (1 - .012 * face), z], -1)
    uv = np.stack([A / (2 * np.pi), T * 1.0], -1)
    surface(m, "stone", grid, uv, True, (1.06, 1.05, 1.03), sharp=180, flip=True)
    for s in (-1, 1):                                               # sleeves meeting in front
        p = np.array([[s * .27, .89 + H * .70, .02], [s * .34, .89 + H * .60, .14], [s * .22, .89 + H * .53, .30], [s * .05, .89 + H * .52, .37]])
        q = np.array([[np.interp(k, [0, .33, .66, 1], p[:, i]) for i in range(3)] for k in np.linspace(0, 1, 9)])
        tube(m, "stone", q, np.linspace(.115, .085, 9), 12, (1.05, 1.04, 1.02))
    b = Mesh(); lathe(b, "bronze", [(.115, 0), (.105, .03), (.075, .10), (.06, .16), (.03, .19), (0, .195)], 18); m.join(b, (0, .89 + H * .52 - .27, .42))
    return m.shade()


def mourner_solid(seed): return mourner(seed)


def altar(seed):
    """The high altar, 3 m along z, with what was left on it."""
    g, m = rnd(seed), Mesh()
    hewn(m, "stone", box((0, .09, 0), (.95, .09, 1.75)), .04, g, 1, stone_tint(g))
    ashlar_ = Mesh(); ashlar(ashlar_, 2.7, .78, [.36, .34], g, y0=0); m.join(ashlar_, (0, .18, 0), rot(90))
    hewn(m, "stone", box((0, .95, 0), (.52, .07, 1.52)), .03, g, 1, stone_tint(g) * 1.08)
    for z, h in ((-1.15, .30), (-1.0, .19), (-.82, .25), (.85, .22), (1.02, .33), (1.18, .16), (.1, .12)):
        candle(m, (g.normal(0, .12), 1.02, z), h, g)
    return m.shade()


def candle(m, at, h, g, flame=True):
    c = Mesh()
    lathe(c, "wax", [(.045, 0), (.040, .02), (.034, h * .8), (.036, h), (.02, h - .006), (0, h - .01)], 10, tile=1)
    lathe(c, "wax", [(.075, 0), (.06, .012), (.03, .02)], 10, tile=1)
    if flame: lathe(c, "glow", [(0, h + .005), (.013, h + .025), (.009, h + .05), (0, h + .085)], 7, tile=1)
    m.join(c, at)
    return m


def candles(seed, count=14, radius=.55):
    """Votive candles burnt down on the ground."""
    g, m = rnd(seed), Mesh()
    hewn(m, "stone", box((0, .06, 0), (.42, .07, .30), rot(g.uniform(0, 90))), .03, g, 2, stone_tint(g))
    for _ in range(count):
        a, r = g.uniform(0, 6.283), radius * np.sqrt(g.random())
        x, z = r * np.cos(a), r * np.sin(a)
        candle(m, (x, .125 if abs(x) < .28 and abs(z) < .2 else 0, z), g.uniform(.06, .26), g, g.random() < .8)
    return m.shade()


# ---- iron and wood ----
def lantern(m, at, size=1.0):
    c = Mesh()
    s = .15
    lathe(c, "iron", [(.02, 0), (.10, .015), (.19, .03), (.19, .055)], 6, start=30, tile=1, sharp=20)
    lathe(c, "iron", [(.20, .40), (.21, .42), (.10, .52), (.035, .56), (.035, .60), (0, .60)], 6, start=30, tile=1, sharp=20)
    lathe(c, "glow", [(.135, .055), (.145, .40)], 6, (1, .92, .80), start=30, tile=1, sharp=20)
    for i in range(6):
        a = np.radians(30 + i * 60)
        tube(c, "iron", [[.165 * np.sin(a), .05, .165 * np.cos(a)], [.165 * np.sin(a), .41, .165 * np.cos(a)]], .012, 4)
    tube(c, "iron", [[.045 * np.cos(a), .64 + .045 * np.sin(a), 0] for a in np.linspace(0, 6.28, 11)], .009, 5, caps=False)
    m.join(c, at, scale=size)
    return m


def lantern_stone(seed):
    """A lantern standing by itself; put it on a post of the bridge."""
    m = Mesh(); lantern(m, (0, .82, 0), 1.0); return m.shade(floor=False)


def lamp_post(seed, height=2.75):
    """A bent iron post; its lantern hangs towards +X at 0.62 m."""
    g, m = rnd(seed), Mesh()
    hewn(m, "stone", box((0, .10, 0), (.24, .14, .24)), .04, g, 2, stone_tint(g))
    lathe(m, "iron", [(.10, .23), (.10, .28), (.06, .34), (.045, .42)], 10)
    a = np.linspace(0, np.pi * .92, 13)
    hook = [[.31 - .31 * np.cos(t), height + .31 * np.sin(t), 0] for t in a]
    tube(m, "iron", [[0, .30, 0], [.012, height * .5, .008], [0, height, 0]] + hook[1:], .034, 8)
    tube(m, "iron", [[0, height - .55, 0], [.13, height - .42, 0], [.24, height - .12, 0], [.20, height + .06, 0], [.12, height + .02, 0]], .016, 6)
    lathe(m, "iron", [(.055, height * .45), (.065, height * .45 + .03), (.055, height * .45 + .06)], 8)
    lantern(m, (.62, height - .62, 0), .92)
    return m.shade()


def pew(seed, length=2.0, broken=False):
    """An oak bench along z, its back towards +X."""
    g, m = rnd(seed), Mesh()
    n = length / 2
    parts = [((0, .44, 0), (.21, .025, n)), ((.23, .74, 0), (.025, .19, n)), ((.225, .96, 0), (.045, .035, n + .02)), ((-.02, .20, 0), (.018, .07, n * .97))]
    for c, h in parts:
        t = rot(g.normal(0, 1), g.normal(0, 1.5) - (6 if broken else 0), 0)
        hewn(m, "wood", box(c, h, t), .012, g, 1, (.85, .74, .65), grain=t[:, 2])
    for z in (-n, n):
        pts = np.array([[x, y, z + d] for x, y in ((-.24, 0), (.29, 0), (.29, 1.04), (.18, 1.10), (.10, .62), (-.24, .56)) for d in (-.035, .035)])
        if broken and z > 0: pts = (pts - [0, 0, z]) @ rot(0, 12, 14).T + [0, -.02, z]
        hewn(m, "wood", pts, .015, g, 1, (.75, .66, .58), grain=(0, 1, 0))
    return m.shade()


def planks(seed, length=2.0, width=2.4, thick=.05):
    """Deck boards across x, level with the ground."""
    g, m = rnd(seed), Mesh()
    x = -length / 2
    while x < length / 2 - .05:
        w = g.uniform(.17, .27)
        t = rot(g.normal(0, .8), g.normal(0, .5), g.normal(0, 1))
        hewn(m, "wood", box((x + w / 2, -.03 + g.normal(0, .005), g.normal(0, .05)), (w / 2 - .008, thick / 2, width / 2 + g.normal(0, .05)), t), .010, g, int(g.random() < .4), np.full(3, g.uniform(.65, 1.05)), grain=t[:, 2])
        for z in (-width * .42, width * .42): lathe(m, "iron", [(.014, -.004), (.010, .002), (0, .003)], 6) if False else None
        x += w
    for z in (-width * .36, width * .36): hewn(m, "wood", box((0, -.13, z), (length / 2, .07, .09)), .015, g, 0, (.6, .58, .55), grain=(1, 0, 0))
    return m.shade(floor=False)


def pile(seed, height=1.35):
    """A mooring post with rope around it."""
    g, m = rnd(seed), Mesh()
    lathe(m, "wood", [(.15, -1.3), (.15, height - .06), (.12, height), (0, height + .02)], 12, (.62, .58, .55), wobble=lambda a, y: 1 + .05 * np.cos(a * 3 + y * 2))
    lathe(m, "iron", [(.158, height - .24), (.162, height - .23), (.162, height - .15), (.158, height - .14)], 12)
    rope = [[(.17 + .012 * np.sin(t * 3)) * np.cos(t), height * .50 + t * .0075, (.17 + .012 * np.sin(t * 3)) * np.sin(t)] for t in np.linspace(0, 6.283 * 4, 70)]
    tube(m, "wood", rope, .022, 5, (1.35, 1.2, .95), tile=.4)
    return m.shade(floor=False)


def boat(seed, length=4.2):
    """A clinker-built rowing boat along z; its waterline is y = 0."""
    g, m = rnd(seed), Mesh()
    n = 15
    z = np.linspace(-1, 1, n)
    def section(t, k):                                              # t along the keel, k 0 keel .. 1 gunwale
        beam = .74 * (1 - abs(t) ** 2.4) ** .75 + .012
        sheer = .40 + .20 * t * t
        ang = k * np.pi / 2
        return np.array([beam * np.sin(ang) ** .8, -.20 + (sheer + .20) * (1 - np.cos(ang)) ** .85 + .06 * t ** 4, t * length / 2])
    strakes = 6
    for s in (-1, 1):
        for i in range(strakes):
            k0, k1 = i / strakes, (i + 1.12) / strakes
            tint = np.full(3, g.uniform(.6, .95)) * [1, .97, .92]
            for off, flip in ((.018, s > 0), (-.012, s < 0)):
                grid = []
                for k in (k0, k1):
                    row = []
                    for t in z:
                        p = section(t, min(k, 1.03)); lift = off + (.016 if k == k0 else 0) * np.sign(off)
                        row.append([s * (p[0] + lift), p[1], p[2]])
                    grid.append(row)
                uv = [[(kk * .9 + i * .37, t * length / 2 / 1.6) for t in z] for kk in (k0, k1)]
                surface(m, "wood", grid, uv, False, tint * (1 if off > 0 else .8), sharp=60, flip=not flip)
        tube(m, "wood", [section(t, 1.0) * [s, 1, 1] + [0, .01, 0] for t in z], .032, 6, (.75, .7, .65))
    for t in (-.55, .0, .48):
        p = section(t, .62); hewn(m, "wood", box((0, p[1] + .02, t * length / 2), (p[0], .018, .13)), .008, g, 0, (.95, .9, .82), grain=(1, 0, 0))
    for t in np.linspace(-.8, .8, 9):
        for s in (-1, 1): tube(m, "wood", [section(t, k) * [s, 1, 1] - [s * .02, 0, 0] for k in np.linspace(.03, .97, 6)], .016, 4, (.7, .65, .6))
    for s, a in ((-.30, 3), (.22, -4)): tube(m, "wood", [[s, .20, -1.5], [s + .05, .26, 1.2]], .021, 6, (1.2, 1.12, 1.0))
    tube(m, "wood", [[0, -.20, -length / 2 * .96], [0, .05, -length / 2 * 1.01], [0, .62, -length / 2 * 1.03]], .04, 6, (.6, .56, .52))
    tube(m, "wood", [[0, -.20, length / 2 * .96], [0, .05, length / 2 * 1.01], [0, .66, length / 2 * 1.04]], .04, 6, (.6, .56, .52))
    return m.shade(floor=False)


def net_rack(seed, length=4.0, height=1.9):
    """Poles with drying nets, along x. Stops shots, but you can look through it."""
    g, m = rnd(seed), Mesh()
    for x in (-length / 2 + .1, 0, length / 2 - .1):
        for s in (-1, 1): tube(m, "wood", [[x + g.normal(0, .04), 0, s * .30], [x, height + .1, -s * .05]], [.05, .038], 7, np.full(3, g.uniform(.6, .9)))
    tube(m, "wood", [[-length / 2 - .25, height, 0], [0, height - .03, 0], [length / 2 + .25, height + .02, 0]], .045, 7, (.8, .75, .7))
    n, k = 26, 10
    def at(u, v):
        x = -length / 2 + u * length
        sag = .22 * np.sin(u * np.pi * 3 + 1) ** 2 * v
        return np.array([x + .05 * np.sin(v * 5 + u * 20), height - .03 - v * (height - .35) - sag * .4, .10 + .25 * v * v + .07 * np.sin(u * 17 + v * 3)])
    for i in range(n + 1): tube(m, "wood", [at(np.clip(i / n + (.02 if j % 2 else 0), 0, 1), j / k) for j in range(k + 1)], .008, 3, (.95, .85, .65), caps=False)
    for j in range(1, k + 1): tube(m, "wood", [at(i / n, j / k) for i in range(n + 1)], .008, 3, (.95, .85, .65), caps=False)
    for i in range(0, n, 3): lathe_ = Mesh(); lathe(lathe_, "wood", [(0, 0), (.05, .02), (.05, .08), (0, .10)], 8, (1.2, .55, .30)); m.join(lathe_, at(i / n, 1) - [0, .05, 0])
    return m.shade()


def cargo(seed, length=4.0):
    """Stacked crates and sacks for the quay, along x, about waist-high to head-high."""
    g, m = rnd(seed), Mesh()
    x = -length / 2
    while x < length / 2 - .3:
        w = min(g.uniform(.75, 1.05), length / 2 - x); h = g.uniform(.62, .85); d = g.uniform(.34, .40)
        for level in range(1 + int(g.random() < .30)):
            c = Mesh(); W, D = w / 2 - .03, d
            for s in (-1, 1):
                for i in range(4):
                    hh = h / 4
                    hewn(c, "wood", box((0, hh * (i + .5), s * D), (W, hh / 2 - .006, .014)), .006, g, 0, np.full(3, g.uniform(.85, 1.25)), grain=(1, 0, 0))
                    hewn(c, "wood", box((s * W, hh * (i + .5), 0), (.014, hh / 2 - .006, D)), .006, g, 0, np.full(3, g.uniform(.85, 1.25)), grain=(0, 0, 1))
                for t in (-1, 1): hewn(c, "wood", box((s * (W - .03), h / 2, t * (D + .02)), (.045, h / 2, .018)), .008, g, 0, (.85, .78, .7), grain=(0, 1, 0))
            for i in range(5): hewn(c, "wood", box((-W + W * 2 * (i + .5) / 5, h + .012, 0), (W / 5 - .006, .014, D + .02)), .006, g, 0, np.full(3, g.uniform(.85, 1.25)), grain=(0, 0, 1))
            m.join(c, (x + w / 2 + g.normal(0, .02), level * h, g.normal(0, .03)), rot(g.normal(0, 4)), scale=1 if level == 0 else (.8, .8, .85))
        x += w
    return m.shade()


# ---- the living part ----
def leaf_tint(gold):
    """From deep red to old gold."""
    return np.array([.92, .80, .80]) * (1 - gold) + np.array([.88, 1.28, .62]) * gold


def tree(seed, height=7.5, spread=3.6, trunk=.42, leafy=1.0, kerb_ring=False, card_size=.85, cards=900, fill=.55):
    """An old maple in autumn. Branches grow towards points spread through the crown."""
    g, m = rnd(seed), Mesh()
    crown = []
    while len(crown) < 430:
        p = g.uniform(-1, 1, 3)
        d = np.linalg.norm(p)
        if .45 < d < 1 and p[1] > -.45: crown.append(p * [spread, height * .30, spread] + [0, height * .70, 0])
    crown = np.array(crown)
    lean = g.normal(0, .35, 2)
    nodes = [np.array([0., 0, 0])]; parent = [-1]
    for i in range(1, 9):
        t = i / 8
        nodes.append(np.array([lean[0] * t * t + .10 * np.sin(t * 5), t * height * .40, lean[1] * t * t + .10 * np.cos(t * 4) - .10])); parent.append(i - 1)
    alive = np.ones(len(crown), bool)
    step = .27
    for _ in range(70):                                            # space colonisation
        N = np.array(nodes)
        d = np.linalg.norm(crown[:, None] - N[None], axis=-1)
        near = d.argmin(1); dist = d.min(1)
        alive &= dist > .32
        if not alive.any(): break
        pull = {}
        for i in np.where(alive)[0]: pull.setdefault(near[i], []).append(unit(crown[i] - N[near[i]]))
        for k, v in pull.items():
            w = unit(np.sum(v, 0) + g.normal(0, .18, 3) + [0, .05, 0])
            q = nodes[k] + w * step
            if np.linalg.norm(N - q, axis=1).min() < .10: continue
            nodes.append(q); parent.append(k)
    n = len(nodes)
    area = np.zeros(n)
    kids = [[] for _ in range(n)]
    for i in range(1, n): kids[parent[i]].append(i)
    for i in range(n - 1, -1, -1): area[i] = max(.011 ** 2.05, sum(area[c] for c in kids[i]))
    rad = area ** (1 / 1.78); rad = np.clip(rad * trunk / rad[0], .012, None)
    P = np.array(nodes)
    starts = [(0, 0)] + [(i, c) for i in range(n) for c in sorted(kids[i], key=lambda c: -area[c])[1:]]
    for a, first in starts:                                          # one tube per limb
        path = [a] if first != 0 else []
        i = first
        while True:
            path.append(i)
            if not kids[i]: break
            i = max(kids[i], key=lambda c: area[c])
        if len(path) < 2: continue
        r = rad[path].copy(); r[0] = min(r[0], r[1] * 1.25) if first != 0 else r[0]
        r[-1] *= .5
        if first == 0: r[0] *= 1.65; r[1] *= 1.18
        tube(m, "bark", P[path], r, 12 if r.max() > .15 else 7 if r.max() > .04 else 5, np.full(3, g.uniform(.85, 1.1)), caps=False)
    for i in range(7):                                             # roots
        a = i * 2 * np.pi / 7 + g.normal(0, .2); l = g.uniform(.9, 1.7) * trunk / .42
        d = np.array([np.cos(a), 0, np.sin(a)]); e = np.array([-d[2], 0, d[0]]) * g.normal(0, .3)
        tube(m, "bark", [d * trunk * .4 + [0, .55, 0], d * trunk * 1.1 + [0, .20, 0], d * l * .75 + e * .5 + [0, .05, 0], d * l * 1.15 + e + [0, -.10, 0]], [trunk * .45, trunk * .38, trunk * .22, .05], 8, caps=False)
    m.shade()
    if leafy > 0:
        tips = [i for i in range(n) if rad[i] < max(.05, np.quantile(rad, .6)) and P[i][1] > height * .38]
        c0 = np.array([0, height * .62, 0])
        for _ in range(int(cards * leafy)):
            p = P[tips[g.integers(len(tips))]] + g.normal(0, .20, 3)
            out = unit((p - c0) * [1, 1.5, 1] + [0, .6, 0])
            f = unit(out + g.normal(0, .55, 3))
            r = unit(np.cross(f, unit(g.normal(0, 1, 3)))); u = np.cross(f, r)
            s = card_size * g.uniform(.7, 1.15)
            depth = np.clip(np.linalg.norm((p - c0) / [spread, height * .34, spread]), 0, 1.1)
            tone = g.uniform(.78, 1.08) * (.42 + .62 * depth)
            gold = np.clip(g.beta(1.3, 1.6) + .25 * (p[1] / height - .7), 0, 1)
            card(m, "leaves", p, r * s * .5, u * s * .5, (int(g.integers(2)), int(g.integers(2)), 2, 2), tone * leaf_tint(gold), normal=unit(out * .75 + f * .35), bend=.08)
    return m


def fallen_leaves(seed, radius=1.7, count=85):
    """Leaves lying on the ground."""
    g, m = rnd(seed), Mesh()
    for i in range(count):
        a, r = g.uniform(0, 6.283), radius * g.random() ** .62
        s = g.uniform(.10, .21)
        t = rot(g.uniform(0, 360), g.normal(0, 5), g.normal(0, 5))
        tone = g.uniform(.45, .95)
        card(m, "leaves", (r * np.cos(a), .022 + .012 * g.random(), r * np.sin(a)), t[:, 0] * s, -t[:, 2] * s, (int(g.integers(2)), int(g.integers(2)), 2, 2), tone * leaf_tint(g.random()), normal=(0, 1, 0))
    return m


def blades(seed, count=46, radius=.7, height=1.5, foot=-.5, colour=(.33, .30, .13), wide=.014, heads=.28, lean=.22):
    """Reeds or grass, blades with real shape."""
    g, m = rnd(seed), Mesh()
    for _ in range(count):
        a, r = g.uniform(0, 6.283), radius * np.sqrt(g.random())
        b = np.array([r * np.cos(a), foot, r * np.sin(a)])
        h = height * g.uniform(.55, 1.1) - min(foot, 0) * .6
        tip = g.normal(0, lean, 2) + np.array([np.cos(a), np.sin(a)]) * lean * .5 * r / radius
        d = unit(np.array([g.normal(), 0, g.normal()])) * wide * g.uniform(.7, 1.3)
        rows = [b + np.array([tip[0] * t * t * h, t * h, tip[1] * t * t * h]) for t in (0, .35, .7, 1)]
        col = np.array(colour) * g.uniform(.7, 1.2) * [1 + g.normal(0, .12), 1, 1]
        p = [q + s * d * k for q, k in zip(rows, (1, .95, .65, .05)) for s in (-1, 1)]
        nn = unit(np.cross(d, [0, 1, 0]) * .5 + [0, 1, 0])
        m.add("blade", p, [nn] * 8, [[0, 0]] * 8, [[0, 1, 3], [0, 3, 2], [2, 3, 5], [2, 5, 4], [4, 5, 7], [4, 7, 6]], [[*np.clip(col * k, 0, 1), 1] for k in (.30, .30, .65, .65, 1, 1, 1.15, 1.15)])
        if g.random() < heads:
            c = Mesh(); lathe(c, "bark", [(0, 0), (.021, .02), (.021, .15), (0, .18)], 6, (.9, .6, .4)); m.join(c, rows[3] - [0, .10, 0])
    return m


def reeds(seed): return blades(seed)
def grass(seed, height=.30): return blades(seed, 44, .30, height, -.02, (.115, .150, .045), .0085, 0, .55)
def dry_grass(seed, height=.42): return blades(seed, 34, .26, height, -.02, (.36, .29, .13), .007, 0, .5)


def lilies(seed, count=11, radius=1.1):
    """Lily pads; they float at y = 0."""
    g, m = rnd(seed), Mesh()
    put = []
    for _ in range(count * 6):
        if len(put) >= count: break
        a, r, s = g.uniform(0, 6.283), radius * np.sqrt(g.random()), g.uniform(.10, .24)
        x, z = r * np.cos(a), r * np.sin(a)
        if any((x - q[0]) ** 2 + (z - q[1]) ** 2 < (s + q[2]) ** 2 * .9 for q in put): continue
        put.append((x, z, s))
        n, rim = 18, g.uniform(0, 6.283)
        t = np.linspace(rim + .22, rim + 6.283 - .22, n)
        col = np.array([.13, .20, .065]) * g.uniform(.7, 1.3) if g.random() < .8 else np.array([.30, .19, .06])
        p = [[x, .010, z]] + [[x + s * np.cos(q), .012 + .012 * np.sin(q * 5), z + s * np.sin(q)] for q in t]
        m.add("cloth", p, [[0, 1, 0]] * (n + 1), [[0, 0]] * (n + 1), [[0, i + 1, i] for i in range(1, n)], [[*(col * k), 0] for k in [1.25] + [1.0] * n])
        if g.random() < .22:
            for ring, (k, up, rr) in enumerate(((8, .35, .085), (6, .8, .06))):
                for i in range(k):
                    q = i * 6.283 / k + ring * .4; d = np.array([np.cos(q), up, np.sin(q)]); e = np.array([-np.sin(q), 0, np.cos(q)]) * .022
                    c = np.array([x, .03, z]); mm = c + d * rr * .55
                    m.add("cloth", [c, mm + e, c + d * rr, mm - e], [unit(d + [0, 1, 0])] * 4, [[0, 0]] * 4, [[0, 1, 2], [0, 2, 3]], [[.62, .50, .52, 0], [.75, .66, .67, 0], [.80, .74, .74, 0], [.75, .66, .67, 0]])
    return m


def banner(seed, width=.95, length=2.3):
    """A torn banner hanging from a bar at y = 0, facing +Z."""
    g, m = rnd(seed), Mesh()
    tube(m, "iron", [[-width / 2 - .1, 0, 0], [width / 2 + .1, 0, 0]], .02, 6)
    nx, ny = 45, 66
    k = np.linspace(0, 1, nx)
    cut = length * (.84 + .10 * np.sin(k * 7 + g.uniform(0, 6)) + .05 * np.sin(k * 23 + g.uniform(0, 6)) + g.normal(0, .012, nx))
    p, c = [], []
    for j in range(ny):
        for i in range(nx):
            u, v = i / (nx - 1), j / (ny - 1)
            x = (u - .5) * width * (1 - .06 * v)
            p.append([x, -v * cut[i], .05 * np.sin(u * 9 + v * 2) * v + .03 * np.sin(u * 21) * v + .02])
            edge = min(u, 1 - u)
            q = (v - .26) / .30                                       # a bell with its clapper
            bellish = 0 < q < 1 and abs(u - .5) < .10 + .06 * min(q * 4, 1) + .13 * max(q - .55, 0) / .45 or np.hypot((u - .5) * .95, (v - .60) * 2.0) < .055 or .20 < v < .26 and abs(u - .5) < .035
            col = np.array([.62, .44, .16]) if bellish or .045 < edge < .085 else np.array([.27, .035, .035])
            c.append([*(col * (.75 + .35 * np.sin(u * 9 + v * 2 + 1.2)) * (1 - .45 * v * v)), 0])
    p = np.array(p)
    gp = p.reshape(ny, nx, 3); n = unit(np.cross(np.gradient(gp, axis=1), -np.gradient(gp, axis=0))).reshape(-1, 3)
    i = (np.arange(ny - 1)[:, None] * nx + np.arange(nx - 1)).ravel()
    m.add("cloth", p, n, np.zeros((len(p), 2)), np.concatenate([np.stack([i, i + nx, i + 1], -1), np.stack([i + 1, i + nx, i + nx + 1], -1)]), c)
    return m


def stump_tower(seed, radius=2.75, height=2.0):
    """What is left of the bell tower: a round stub filled with its own rubble."""
    g, m = rnd(seed), Mesh()
    y = 0
    prof = lambda a: height * (.62 + .30 * np.sin(a + .6) + .16 * np.sin(3 * a))
    for r, h in enumerate(rows_to(height * 1.1, g, .30, .40)):
        R = radius + (.14 if r == 0 else 0)
        n = int(2 * np.pi * R / .62)
        for i in range(n):
            a0, a1 = 2 * np.pi * (i + .5 * (r % 2)) / n, 2 * np.pi * (i + 1 + .5 * (r % 2)) / n
            mid = (a0 + a1) / 2
            if y + h * .5 > prof(mid) + g.normal(0, .08): continue
            q = [[k * np.sin(a), k * np.cos(a)] for a in (a0 + .004, a1 - .004) for k in (R - .62, R)]
            hewn(m, "stone", [[x, yy, z] for x, z in q for yy in (y + .006, y + h - .006)], .028, g, int(g.random() < .4), stone_tint(g))
        y += h
    for _ in range(95):                                             # rubble, heaped towards the middle
        a, q = g.uniform(0, 6.283), (radius - .7) * np.sqrt(g.random())
        s = g.uniform(.22, .62) * np.array([1, .65, .8])
        pts = box((0, 0, 0), s / 2, rot(g.uniform(0, 360), g.uniform(-30, 30), g.uniform(-30, 30)))
        hewn(m, "stone", pts + [q * np.sin(a), .25 + 1.05 * (1 - q / radius) + g.uniform(-.2, .15), q * np.cos(a)], .03, g, 2, stone_tint(g) * .95)
    for yaw, pitch, l in ((35, -16, 1.6), (100, -22, 1.3), (-60, -14, 1.45)):
        t = rot(yaw, pitch, 0); hewn(m, "wood", box((t[0, 2] * .7, 1.25, t[2, 2] * .7), (.13, .13, l), t), .02, g, 2, (.6, .56, .52), grain=t[:, 2])
    rubble(m, g, (radius + 1, radius + 1), 60, (.10, .36), around=lambda x, z: not radius + .1 < np.hypot(x, z) < radius + .85)
    return m.shade()


def planter(seed, radius=2.75, height=.5):
    """A ring of kerb stones around the great tree, with earth inside."""
    g, m = rnd(seed), Mesh()
    for r, (h, out) in enumerate(((.26, .10), (.24, 0))):
        n = int(2 * np.pi * radius / .75)
        for i in range(n):
            a0, a1 = 2 * np.pi * (i + .5 * r) / n, 2 * np.pi * (i + 1 + .5 * r) / n
            if r and g.random() < .06: continue
            q = [[k * np.sin(a), k * np.cos(a)] for a in (a0 + .004, a1 - .004) for k in (radius - .42, radius + out)]
            hewn(m, "stone", [[x, y, z] for x, z in q for y in (r * .26 + .004, r * .26 + h - .004)], .035, g, int(g.random() < .4), stone_tint(g) * 1.03)
    prof = [(radius - .36, .36), (radius * .7, .46), (radius * .3, .62), (0, .70)]
    lathe(m, "earth", prof, 36, sharp=80, wobble=lambda a, y: 1 + .02 * np.sin(a * 5))
    return m.shade()


def boulder(seed, size=(1.5, 1.2, 1.3)):
    """A weathered rock."""
    g, m = rnd(seed), Mesh()
    p = unit(g.normal(0, 1, (34, 3))) * g.uniform(.80, 1.05, (34, 1)) * np.array(size) / 2 * [1, 1, 1]
    p[:, 1] += size[1] * .30
    hewn(m, "stone", p, .06, g, 0, stone_tint(g) * .9, rough=0)
    rubble(m, g, (size[0] * .75, size[2] * .75), 14, (.08, .3), around=lambda x, z: (x / size[0]) ** 2 + (z / size[2]) ** 2 < .2)
    return m.shade()
