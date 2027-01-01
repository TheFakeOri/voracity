"""Pictures of the group "body"."""
from parts import *
from book import item

MOSS = mat(rgb("5f7a34"), 0, .85, dark=.45, vary=.9, scale=6, bump=.3, fine=.4, sheen=.3)
LEAF = mat(rgb("6c9a3a"), 0, .45, dark=.5, vary=.7, scale=3, bump=.1, sub=.1, coat=.2)
CLOTH = mat(rgb("3c5a50"), 0, .8, dark=.5, vary=.6, scale=2, bump=.05, fine=.12, sheen=.6, grime=.8, wear=rgb("6c8c80"), wide=.05)
RIBBON = lambda c: mat(rgb(c), 0, .45, dark=.6, scale=2, bump=.03, sheen=.8)

def seal(m, trim=None, wax=True, ribbon=None, seed=3, R=1.):
    """The base of every seal: a pressed disc of wax with an uneven rim, on two ribbons. Its face is flat at y = -.2, .74 wide."""
    g = random.Random(seed); w = [(g.uniform(.02, .055), k, g.uniform(0, 6.28)) for k in (2, 3, 5, 7)]; edge = lambda a, t: 1 + (sum(q * math.sin(k * a + p) for q, k, p in w) if wax else 0) * min(1, max(0, (t - .30) * 3))
    prof = [(0, .20), (.72 * R, .20), (.745 * R, .24), (.78 * R, .33), (.86 * R, .37), (.96 * R, .31), (1.02 * R, .14), (1.0 * R, -.04), (.9 * R, -.14), (0, -.16)] if wax else [(0, .20), (.74 * R, .20), (.76 * R, .26), (.80 * R, .32), (.97 * R, .32), (1.0 * R, .28), (1.0 * R, -.08), (.96 * R, -.12), (0, -.12)]
    o = [lathe(prof, m, fold=edge, seg=160, sharp=0 if wax else 38, rot=(90, 0, 0), bevel=0 if wax else .015)]
    if trim: o.append(ring(.755 * R, .025, trim, at=(0, -.24, 0)))
    if ribbon:
        r = RIBBON(ribbon)
        for s in (-1, 1): e = plate([(-.24, 0), (.24, 0), (.27, -1.15), (.0, -.95), (-.27, -1.15)], .03, r, bevel=.01, at=(s * .32, .12 + .05 * s, -.62), rot=(0, s * -20, 0)); o.append(e)
    return o

@item("thick_hide")
def _():
    # a pelt with its fur, laced on a frame of branches
    skin = mat(rgb("a8703c"), 0, .65, dark=.45, vary=.9, scale=2, bump=.12, fine=.2, wear=rgb("d8a468"), wide=.05); g = random.Random(4)
    o = [(-.62, 1.0), (-.95, 1.22), (-1.12, 1.0), (-.80, .62), (-.72, .1), (-.78, -.45), (-1.15, -.92), (-.98, -1.2), (-.55, -.92), (-.2, -1.0), (0, -1.35), (.2, -1.0), (.55, -.92), (.98, -1.2), (1.15, -.92), (.78, -.45), (.72, .1), (.80, .62), (1.12, 1.0), (.95, 1.22), (.62, 1.0), (.25, .98), (.0, 1.12), (-.25, .98)]
    plate(o, .12, skin, curve=True, bevel=.05, res=4)
    line = smooth_line(o, 16, True); fur = [mat(rgb(c), 0, .75, bump=0, grime=.6, vary=.3, sheen=.4) for c in ("5c3517", "7a4a22", "3e2410")]; c = len(line)
    for layer, (l, inn, y) in enumerate(((.30, .02, .04), (.24, .10, -.045), (.20, .19, -.07))):
        for i in range(0, c, 2):
            x, z = line[i]; q = Vector((line[(i + 1) % c][0] - line[i - 1][0], line[(i + 1) % c][1] - line[i - 1][1])).normalized(); nx, nz = q.y * -1, q.x; L = l * g.uniform(.7, 1.2); a = g.uniform(-.4, .4)
            nx, nz = nx * math.cos(a) - nz * math.sin(a), nx * math.sin(a) + nz * math.cos(a); x, z = x - nx * inn, z - nz * inn
            sweep([(x, y, z), (x + nx * L * .5, y - .05, z + nz * L * .5 - .01), (x + nx * L, y - .02, z + nz * L - .07)], [(.045, 0), (0, .025), (-.045, 0), (0, -.025)], fur[(i // 2 + layer) % 3], radii=[1, .8, .05], n=3)
    for z in np.linspace(.7, -.75, 7): tube([(-.1, -.06, z + .05), (0, -.10, z), (.1, -.06, z - .05)], .02, ROPE); tube([(-.1, -.06, z - .05), (0, -.09, z), (.1, -.06, z + .05)], .02, ROPE)
    tube([(0, -.05, .8), (.02, -.055, 0), (0, -.05, -.85)], .014, DARKLEATHER)
item.pose(turn=-14, tilt=6)

@item("worn_boots")
def _():
    f = lambda: D.fused(.13, D.rod((0, 0, 1.25), (0, 0, .1), .37, .34), D.ball((-.02, 0, -.25), (.40, .34, .42)), D.line([(.0, 0, -.12), (.40, 0, -.32), (.80, 0, -.44), (1.05, 0, -.48)], [.36, .33, .30, .24]), D.ball((.88, 0, -.45), (.42, .36, .25)))
    def one(**k):
        d = f(); top = lambda p: np.maximum(np.maximum(d(p), p[..., 2] - 1.15), -.62 - p[..., 2]); hollow = D.cut(.02, top, D.rod((0, 0, 1.6), (0, 0, .35), .30, .27)); o = [cast(hollow, (-.6, -.55, -.8), (1.5, .55, 1.4), LEATHER, res=110, rough=.010, seed=5)]
        sole = [(-.42, .0), (-.38, .26), (-.1, .32), (.3, .30), (.8, .38), (1.14, .30), (1.33, .0), (1.14, -.30), (.8, -.38), (.3, -.30), (-.1, -.32), (-.38, -.26)]
        o += [plate(sole, .13, DARKLEATHER, curve=True, bevel=.03, rot=(90, 0, 0), at=(0, 0, -.70)), box(.56, .6, .24, DARKLEATHER, bevel=.05, at=(-.13, 0, -.84))]
        o += [ring(.375, .075, DARKLEATHER, at=(0, 0, 1.10), rot=(90, 0, 0), flat=1.6), strap([(-.40, -.02, .22), (-.2, -.34, .20), (.2, -.37, .16), (.42, -.12, .14), (.44, .1, .14)], .04, .17, DARKLEATHER, up=(0, 0, 1)), group([buckle(.10, .11, .028, BRASS)], at=(.02, -.40, .18), rot=(0, 0, 0))]
        for i in range(4):
            x, z = .345 + .02 * i * (i > 1), .94 - .19 * i
            if i < 3: o += [tube([(x - .03, -.20, z), (x + .06, 0, z + .03), (x - .03, .20, z)], .024, ROPE), tube([(x - .03, -.20, z), (x + .07, 0, z - .08), (x - .03, .20, z - .17)], .024, ROPE)]
        o.append(box(.24, .015, .22, mat(rgb("a87444"), 0, .6, fine=.2, bump=.1), bevel=.005, at=(.74, -.335, -.42), rot=(14, 12, 6))); [o.append(tube([(.74 + a, -.36, -.42 + b), (.74 + a * 1.5, -.35, -.42 + b * 1.5)], .012, ROPE)) for a, b in ((-.1, .1), (.1, .1), (-.1, -.08), (.1, -.08), (0, .11), (0, -.1))]
        return group(o, **k)
    one(rot=(0, 0, 0), at=(0, -.45, 0)); one(rot=(0, 0, 14), at=(-.35, .55, .02))
item.pose(turn=26, tilt=20)

@item("field_dressing")
def _():
    c = LINEN; turns = 2 * math.pi * 5.2; pts = [((.16 + .0205 * a) * math.cos(a), 0, (.16 + .0205 * a) * math.sin(a)) for a in np.linspace(0, turns, 170)]
    strap(pts, .062, 1.25, c, exact=True, up=(0, 1, 0)); cyl(.80, 1.2, c, rot=(90, 0, 0), bevel=.02); r = .16 + .0205 * turns
    a0 = turns; tail = [(r * math.cos(a0 + t), 0, r * math.sin(a0 + t)) for t in np.linspace(0, .2, 2)]
    low = [(-.02, 0, -r - .02), (.6, 0, -r - .03), (1.1, 0, -r + .02), (1.5, 0, -r + .16), (1.9, 0, -r + .08)]; strap(low, .035, 1.22, c, up=(0, 1, 0))
    for y in np.linspace(-.6, .6, 13): tube([(1.88, y, -r + .085), (2.02, y + .02, -r + .03)], .012, c)
    # the safety pin, and what it was needed for
    p = SILVER; group([tube([(-.32, 0, .09), (.25, 0, .09), (.36, 0, .02), (.36, 0, -.05), (.25, 0, -.08), (-.32, 0, -.05)], .022, p), ball(.09, p, at=(-.34, 0, .02), size=(1, .6, 1.1))], rot=(90, 0, 0), at=(.88, -.2, -r + .10), size=1.1)
    lathe([(0, 0), (.30, 0), (.27, .004), (0, .005)], mat(rgb("8c1512"), 0, .8, dark=.6, scale=6, bump=0, grime=0), at=(1.42, .22, -r + .165), size=(1, .8, 1), rot=(0, -14, 0), fold=lambda a, t: 1 + .16 * math.sin(3 * a) + .1 * math.sin(7 * a))
item.pose(turn=28, tilt=24)

@item("stubborn_root")
def _():
    bark = mat(rgb("6e4a2c"), 0, .8, dark=.35, vary=.9, scale=3, bump=.4, fine=.2, stretch=(3, 3, .8), wave=(1.5, 6, .6), wear=rgb("a87e50"), wide=.05); g = random.Random(11)
    fs = [D.line([(0, 0, 1.05), (.04, 0, .6), (0, 0, .2)], [.50, .40, .46])]
    for i in range(9):
        a = 2 * math.pi * i / 9 + g.uniform(-.2, .2); c, s = math.cos(a), math.sin(a) * .8; w = g.uniform(.85, 1.25)
        fs.append(D.line([(.18 * c, .18 * s, .45), (.55 * c * w, .55 * s, .05), (.80 * c * w, .75 * s, -.42), (1.18 * c * w, .95 * s, -.62 + g.uniform(-.2, .1)), (1.42 * c * w, 1.1 * s, -.95 + g.uniform(-.2, .3))], [.20, .19, .14, .09, .03]))
        if i % 2: fs.append(D.line([(.62 * c * w, .6 * s, -.05), (.55 * c * w + .1, .7 * s, -.6), (.70 * c * w - .1, .6 * s, -1.05)], [.10, .07, .025]))
    cast(D.fused(.12, *fs), (-1.95, -1.4, -1.5), (1.95, 1.4, 1.2), bark, res=105, rough=.03)
    cyl(.44, .06, mat(rgb("c99a5e"), 0, .7, dark=.6, scale=3, bump=.1, wave=None), at=(0, 0, 1.20), bevel=.02); [ring(r, .012, bark, at=(.02, 0, 1.23), rot=(90, 0, 0)) for r in (.12, .21, .30, .38)]
    cast(D.any(*[D.ball((.42 * math.cos(a) * r, .42 * math.sin(a) * r - .06, z), (.2, .16, .12)) for a, z, r in ((-1.9, .95, 1.1), (-1.4, .80, 1.12), (-2.4, 1.1, 1.1), (-.8, .55, 1.0), (-2.7, .55, 1.0), (-1.6, .4, 1.15))]), (-.9, -.9, .1), (.9, .3, 1.4), MOSS, res=80, rough=.06)
    tube([(.1, 0, 1.2), (.14, -.02, 1.5), (.08, -.05, 1.8)], .035, LEAF); leaf(.62, .36, LEAF, at=(.09, -.05, 1.82), rot=(10, 48, 0)); leaf(.55, .32, LEAF, at=(.08, -.05, 1.84), rot=(10, -46, 0)); leaf(.36, .2, LEAF, at=(.12, -.03, 1.62), rot=(16, 80, 0))
item.pose(tilt=16)

@item("iron_ribs")
def _():
    # a harness of iron ribs
    for i in range(6):
        z = .95 - .36 * i; w = [.72, .92, 1.0, .98, .88, .70][i]
        for s in (-1, 1):
            pts = [(s * .06, -.62 + .02 * i, z - .10), (s * w * .55, -.60, z - .14 + .02), (s * w * .95, -.25, z + .02), (s * w, .15, z + .20), (s * w * .7, .52, z + .32), (s * .12, .66, z + .36)]
            sweep(pts, [(x * .055, y * .115) for x, y in CIRCLE], IRON, up=(0, 0, 1), radii=[.7, 1, 1, 1, .9, .7]); rivet(.045, BRASS, at=(s * .20, -.70 + .015 * i, z - .11))
    plate([(-.20, 1.15), (.20, 1.15), (.24, .8), (.16, .2), (.17, -.5), (.10, -1.0), (0, -1.22), (-.10, -1.0), (-.17, -.5), (-.16, .2), (-.24, .8)], .14, IRON, curve=True, bevel=.045, at=(0, -.66, 0))
    ball(.10, BRASS, at=(0, -.72, .92), size=(1, .5, 1)); [box(.30, .24, .26, BLACK, bevel=.06, at=(0, .66, 1.25 - .29 * i)) for i in range(9)]
    for s in (-1, 1): strap([(s * .30, -.50, 1.05), (s * .52, -.22, 1.34), (s * .52, .25, 1.36), (s * .25, .6, 1.2)], .05, .2, LEATHER, up=(0, 0, 1)); tube([(s * .10, -.68, 1.02), (s * .55, -.46, 1.12), (s * .98, -.05, 1.16)], [.09, .07, .05], IRON)
item.pose(turn=22, tilt=10)

@item("warded_cloak")
def _():
    # an empty hooded cloak, held by its clasp
    dark = mat(rgb("16201e"), 0, .95, bump=0, grime=0); trim = GOLD
    folds = lambda a, t: 1 + (.055 * math.sin(11 * a + 2 * t) + .04 * math.sin(7 * a + 1)) * min(1, t * 1.6) * (1 if t > .05 else 0)
    lathe([(.36, .52), (.60, .40), (.86, .15), (.95, -.25), (1.02, -.8), (1.12, -1.35), (1.20, -1.75)], CLOTH, curve=True, seg=260, fold=folds, solid=.04, size=(1, .72, 1), sharp=0)
    hood = D.cut(.05, D.fused(.12, D.ball((0, .05, .85), (.56, .60, .62)), D.ball((0, .28, 1.12), (.32, .42, .36)), D.ball((0, .0, .42), (.60, .46, .26))), D.ball((0, -.42, .80), (.37, .62, .46)))
    cast(hood, (-.9, -.8, .0), (.9, 1.0, 1.7), CLOTH, res=110, rough=.015); ball(.44, dark, at=(0, .05, .80), size=(1, .9, 1.1))
    e = [(.385 * math.cos(a), -.50 + .22 * abs(math.cos(a)) , .80 + .475 * math.sin(a)) for a in np.linspace(-1.2, 4.34, 40)]; tube(e, .035, trim, exact=True)
    for s in (-1, 1): ball(.05, light(rgb("9ff0d8"), 6), at=(s * .13, -.40, .86), size=(1.3, .6, .6), seg=16)
    group([cyl(.19, .08, trim, rot=(90, 0, 0), bevel=.02), ball(.11, mat(rgb("2c9c84"), 0, .08, coat=.8, glow=rgb("30c0a0"), power=.5), at=(0, -.05, 0), size=(1, .6, 1))], at=(0, -.56, .22)); [tube([(s * .12, -.56, .22), (s * .32, -.56, .22), (s * .52, -.44, .30)], .03, trim) for s in (-1, 1)]
    r = light(rgb("7fe0c8"), 2.2)
    for i, a in enumerate(np.linspace(-2.65, -.49, 7)): x, y = 1.13 * math.cos(a), .82 * math.sin(a); group([box(.02, .02, .22, r, bevel=0), box(.02, .02, .13, r, bevel=0, at=(.05, 0, .05), rot=(0, 40 if i % 2 else -40, 0)), box(.02, .02, .11, r, bevel=0, at=(-.04, 0, -.05), rot=(0, 50 if i % 3 else -30, 0))], at=(x, y - .04, -1.38), rot=(0, 0, math.degrees(a) + 90))
item.pose(tilt=8, turn=14)

@item("runners_greaves")
def _():
    def greave(**k):
        rows = [(1.25, .50, .10), (1.0, .47, .0), (.5, .44, -.06), (0, .38, -.05), (-.5, .31, .02), (-.95, .30, .05), (-1.2, .36, .0)]; v, f = [], []; S = smooth_line(rows, 6); n = 32
        for z, r, y in S:
            for j in range(n + 1): a = math.radians(-205 + 230 * j / n); ridge = 1 + .16 * max(0, 1 - abs(j - n / 2) / 3.2); v.append((r * math.cos(a), y + r * math.sin(a) * ridge, z))
        for i in range(len(S) - 1):
            for j in range(n): f.append((i * (n + 1) + j, i * (n + 1) + j + 1, (i + 1) * (n + 1) + j + 1, (i + 1) * (n + 1) + j))
        o = [mesh(v, f, BRASS, solid=.05, sharp=0)]
        for z, r, y in ((1.22, .50, .09), (-1.17, .355, .0)): o.append(tube([(r * math.cos(a), y + r * math.sin(a) * 1.03, z) for a in np.linspace(-3.58, .44, 24)], .045, GOLD, exact=True))
        o += [lathe([(0, .14), (.12, .13), (.22, .06), (.25, 0), (.30, -.02), (.30, -.06), (0, -.06)], GOLD, rot=(90, 0, 0), at=(0, -.55, .90), size=(.85, .85, .8)), strap([(-.42, .1, .35), (-.2, .45, .35), (.2, .45, .35), (.42, .1, .35)], .05, .16, DARKLEATHER, up=(0, 0, 1)), strap([(-.30, .1, -.7), (-.15, .36, -.7), (.15, .36, -.7), (.30, .1, -.7)], .05, .14, DARKLEATHER, up=(0, 0, 1))]
        for s in ((-1, 1)):
            for i in range(5): q = [(0, 0), (.09, .10), (.075, .62 - .08 * i), (.0, .80 - .10 * i), (-.06, .5 - .06 * i), (-.045, .08)]; o += group([plate(q, .035, SILVER, curve=True, bevel=.012)], size=1.25, rot=(-18, s * (38 + 15 * i), 0), at=(s * (.42 - .01 * i), -.12 + .03 * i, .15 - .10 * i))
        return group(o, **k)
    greave(at=(-.62, -.25, 0), rot=(0, -5, 10)); greave(at=(.66, .35, .05), rot=(0, 6, -10))
item.pose(bright=0.12, tilt=12, turn=10)

@item("effect_veiler")
def _():
    # a still white face behind a veil
    china = mat(rgb("e8e4dc"), 0, .22, dark=.85, bump=.02, coat=.6, grime=.85, grimy=rgb("4a4a60"))
    face = D.fused(.10, D.ball((0, 0, .15), (.62, .46, .80)), D.ball((0, -.06, -.42), (.38, .36, .36)), D.rod((0, -.42, .16), (0, -.53, -.10), .045, .07), D.both(D.ball((.26, -.28, -.12), (.18, .15, .16))), D.both(D.line([(.07, -.44, .34), (.26, -.43, .42), (.46, -.27, .36)], [.05, .05, .03])))
    face = D.cut(.025, face, D.both(D.ball((.245, -.46, .20), (.145, .22, .052))), D.box((0, .8, 0), (2, .75, 2)))
    cast(face, (-.8, -.8, -1), (.8, .3, 1.1), china, res=130); ball(.4, mat(rgb("08080c"), 0, .9, bump=0, grime=0), at=(0, -.02, .15), size=(1, .7, 1))
    lips = china; cast(D.any(D.fused(.03, D.both(D.line([(0, -.455, -.36), (.06, -.45, -.345), (.15, -.40, -.375)], [.035, .035, .008]))), D.fused(.02, D.both(D.line([(0, -.45, -.425), (.07, -.435, -.42), (.14, -.395, -.385)], [.042, .035, .008])))), (-.3, -.6, -.55), (.3, -.2, -.2), lips, res=70)
    veil = mat(rgb("5a6cb0"), 0, .6, dark=.6, vary=.5, scale=2, bump=.03, sheen=1., grime=.4, alpha=.80, wear=rgb("b0bcf0"), wide=.04)
    v, f = [], []; m, n = 60, 34
    for i in range(n + 1):
        t = i / n
        for j in range(m + 1): a = math.radians(-24 + 228 * j / m); r = .74 + .10 * t + .30 * t * t; w = .06 * t * math.sin(13 * a) + .03 * t * math.sin(23 * a + 1); z = 1.06 * math.cos(min(1.4, t * 2.2)) if t < .30 else .80 - (t - .30) * 2.85; k = min(1, t / .30) ** .55 * (r + w); v.append((k * math.cos(a), .10 + k * .72 * math.sin(a), z))
    for i in range(n):
        for j in range(m): f.append((i * (m + 1) + j, i * (m + 1) + j + 1, (i + 1) * (m + 1) + j + 1, (i + 1) * (m + 1) + j))
    mesh(v, f, veil, solid=.02, sharp=0); tube([(.68 * math.cos(a), .08 + .60 * math.sin(a) * .95, .70 + .04 * math.cos(6 * a)) for a in np.linspace(math.pi, 2 * math.pi, 30)], .035, SILVER, exact=True)
    for a in np.linspace(math.pi * 1.12, math.pi * 1.88, 5): drip(.055, SILVER, at=(.70 * math.cos(a), .06 + .60 * math.sin(a), .58))
    ball(.09, mat(rgb("3c58d0"), 0, .08, coat=.9, glow=rgb("4060ff"), power=.3), at=(0, -.52, .70), size=(1, .6, 1.2))
item.pose(tilt=4, turn=-20)

@item("last_flask")
def _():
    a = np.linspace(0, 2 * math.pi, 64, endpoint=False); red = mat(rgb("c01418"), 0, .08, dark=.4, vary=.6, scale=1.5, bump=0, coat=1., glow=rgb("e01410"), power=.28, grime=.3)
    heart = lambda s: D.fused(.10, D.both(D.ball((.36 * s, 0, .20 * s), (.50 * s, .36 * s, .50 * s))), D.line([(0, 0, .1 * s), (0, 0, -.45 * s), (0, 0, -.92 * s)], [.56 * s, .34 * s, .06 * s]))
    cast(heart(1.), (-1.1, -.8, -1.2), (1.1, .8, 1.0), red, res=110)
    shell = mat(rgb("ffd8d0"), 0, .03, vary=0, bump=0, glass=1, grime=0, ior=1.18); cast(heart(1.10), (-1.1, -.8, -1.3), (1.1, .8, 1.0), shell, res=110)
    lathe([(.24, .55), (.20, .75), (.19, 1.0), (.27, 1.05), (.27, 1.12), (.17, 1.12), (.15, .6)], shell); cyl(.17, .40, mat(rgb("b08050"), 0, .8, dark=.5, scale=9, bump=.2, fine=.3), r2=.19, at=(0, 0, 1.22), bevel=.03)
    for s in (-1, 1): tube([(s * .24, -.05, .92), (s * .66, -.12, .80), (s * .98, -.10, .35), (s * .78, -.14, -.25), (s * .30, -.18, -.80), (0, -.12, -1.12)], .045, BRASS); tube([(s * .16, -.20, .86), (s * .36, -.46, .25), (s * .22, -.42, -.35), (0, -.18, -1.04)], .035, BRASS)
    ring(.235, .05, BRASS, at=(0, 0, .90), rot=(90, 0, 0), flat=1.6); drip(.09, BRASS, long=2.6, at=(0, -.10, -1.22), rot=(180, 0, 0)); group([ring(.10, .03, BRASS)], at=(0, -.1, -1.38))
item.pose(tilt=8, turn=-16)

@item("shackle_breaker")
def _():
    o = [ring(.72, .16, IRON, flat=2.2, arc=292, rot=(0, 34, 0)), group([box(.52, .74, .20, BLACK, bevel=.05, at=(.76, 0, .06)), cyl(.09, .86, BRASS, rot=(90, 0, 0), at=(.92, 0, .06), bevel=.02)], rot=(0, 34, 0)), group([box(.52, .74, .20, BLACK, bevel=.05, at=(.76, 0, -.06)), cyl(.09, .86, BRASS, rot=(90, 0, 0), at=(.92, 0, -.06), bevel=.02)], rot=(0, 102, 0))]
    o += [ring(.17, .065, IRON, at=(-.02, 0, .98), rot=(0, 0, 90))]; group(o, at=(-.55, 0, -.55), rot=(0, 20, 0))
    link(.24, .40, .085, at=(-.10, 0, .56), rot=(0, 30, 0)); link(.24, .40, .085, at=(.13, 0, .93), rot=(0, 32, 90)); link(.24, .40, .085, at=(.38, 0, 1.28), rot=(0, 40, 0), gap=(3, 24))
    link(.24, .40, .085, at=(1.02, -.05, .98), rot=(0, 118, 90)); link(.24, .40, .085, at=(1.22, 0, .52), rot=(0, 168, 0)); link(.24, .40, .085, at=(1.25, 0, .02), rot=(0, 182, 90)); link(.24, .40, .085, at=(1.20, -.02, -.46), rot=(0, 190, 0)); link(.24, .40, .085, at=(.78, -.08, 1.38), rot=(0, 70, 20), gap=(16, 26))
    for x, z, r in ((.62, 1.02, 20), (.42, .78, 70), (.95, 1.55, 140), (.60, 1.62, 200)): mesh([(-.07, -.03, 0), (.06, -.04, .02), (.0, .04, .10), (.01, -.02, -.09)], [(0, 1, 2), (0, 1, 3), (1, 2, 3), (0, 2, 3)], IRON, smooth=False, at=(x, -.15, z), rot=(r, r, 0))
item.pose(tilt=10, turn=-12, bright=0.2)

@item("grave_refusal")
def _():
    earth = mat(rgb("4a3524"), 0, .95, dark=.45, vary=.9, scale=5, bump=.6, fine=.5)
    s = [(-.72, -1.0), (-.74, .55)] + [(-.74 * math.cos(a), .55 + .66 * math.sin(a)) for a in np.linspace(.15, math.pi - .15, 18)] + [(.74, .55), (.72, -1.0)]; stone = mat(rgb("8b9288"), 0, .85, dark=.5, vary=.9, scale=3, bump=.35, fine=.25, wear=rgb("c0c6b8"), wide=.05, spots=(rgb("56702e"), .32, 2.2))
    t = [plate(s, .36, stone, bevel=.05), tube([(x * .82, -.185, z * .80 + .16) for x, z in s[1:-1]], .025, stone, exact=True)]
    t += skull(stone, jaw=False, size=.27, at=(0, -.10, .66))
    dark = mat(rgb("141612"), 0, .9, bump=0, grime=0); t += [box(w, .03, .045, dark, bevel=0, at=(0, -.185, z)) for w, z in ((.8, .22), (.62, .10), (.72, -.02))]; t += [tube([(.70, -.187, .42), (.46, -.19, .30), (.52, -.19, .08), (.30, -.19, -.15), (.36, -.188, -.4)], [.03, .024, .02, .014, .002], dark)]
    group(t, rot=(-6, 7, 0), at=(.12, .25, .1))
    cast(D.fused(.15, D.ball((0, 0, -1.25), (1.25, .85, .38)), D.ball((-.55, -.35, -1.10), (.5, .4, .28)), D.ball((.6, -.3, -1.15), (.5, .4, .25))), (-1.4, -1.0, -1.7), (1.4, 1., -.6), earth, res=100, rough=.06)
    # the hand that comes back
    def finger(pts, r): return [*[tube([a, tuple((np.array(a) + b) / 2), b], [r * 1.25, r * .8, r * 1.2], BONE, sharp=0) for a, b in zip(pts, pts[1:])], *[ball(r * 1.3, BONE, seg=16, at=q) for q in pts[:-1]], ball(r * 1.0, BONE, seg=16, at=pts[-1])]
    h = []
    for i, (x, l, k) in enumerate(((-.21, .92, -10), (-.07, 1.0, -3), (.07, .96, 4), (.20, .80, 12))):
        c = math.sin(math.radians(k)); h += finger([(x * .7, 0, .12), (x + c * .3, -.02, .52), (x + c * .7, -.12, .52 + .30 * l), (x + c * .9, -.30, .52 + .46 * l), (x + c * .9, -.42, .52 + .42 * l)], .048)
    h += finger([(.12, -.02, .08), (.34, -.08, .30), (.46, -.18, .50), (.44, -.30, .64)], .052); h += [cast(D.fused(.05, D.ball((-.05, .02, .02), (.12, .09, .10)), D.ball((.09, .02, .02), (.11, .09, .10))), (-.3, -.2, -.2), (.3, .2, .2), BONE, res=40), tube([(-.08, .02, -.75), (-.07, .02, -.05)], [.075, .06], BONE), tube([(.07, .03, -.75), (.08, .02, -.05)], [.06, .055], BONE)]
    group(h, at=(-.52, -.52, -.62), rot=(4, -12, -14), size=1.12)
item.pose(tilt=10, turn=-12)

@item("colossus_plate")
def _():
    chest = D.fused(.10, D.ball((0, .1, .15), (.92, .60, .95)), D.both(D.ball((.36, -.22, .38), (.52, .36, .42))), D.ball((0, .05, -.55), (.68, .48, .5)), D.rod((0, -.60, .70), (0, -.50, -.60), .05, .05))
    chest = D.cut(.04, chest, D.ball((0, 0, 1.25), (.42, .75, .42)), D.both(D.ball((1.12, .1, .38), (.36, .6, .5))), D.box((0, 0, -1.35), (2, 2, .5)))
    cast(chest, (-1.2, -.9, -1.0), (1.2, .9, 1.2), STEEL, res=130)
    tube([(.43 * math.sin(a), .02 - .50 * math.cos(a) if abs(a) < 1.6 else .2, 1.02 - .20 * math.cos(a)) for a in np.linspace(-1.5, 1.5, 24)], .06, GOLD, exact=True)
    for i in range(3):
        z = -.72 - .24 * i; r = .74 + .07 * i; plate_ = [(r * math.cos(a), .08 + .62 * r * math.sin(a), z) for a in np.linspace(-math.pi * 1.08, math.pi * .08, 40)]; sweep(plate_, rect(.06, .27), STEEL, up=(0, 0, 1), exact=True); tube([(x * 1.03, y - .02, z - .12) for x, y, _ in plate_], .028, GOLD, exact=True)
    for s in (-1, 1):
        for i in range(3): p = D.cut(.02, D.ball((s * (.98 + .10 * i), .05, .72 - .20 * i), (.50 - .05 * i, .54 - .04 * i, .40)), D.ball((s * (.90 + .10 * i), .05, .60 - .20 * i), (.49 - .05 * i, .53 - .04 * i, .40)), D.box((s * .9, 0, -.05 - .2 * i), (1.2, 1, .5))); cast(p, (min(0, s * 2), -.8, -.2), (max(0, s * 2), .8, 1.4), STEEL, res=90)
        for i, (x, z, l) in enumerate(((1.05, 1.05, .50), (1.38, .88, .42))): lathe([(.13, 0), (.10, .12), (.0, l)], GOLD, at=(s * x, -.02, z), rot=(8, s * (14 + 30 * i), 0), seg=24)
        tube([(s * .47, -.42, .92), (s * .66, -.42, .62), (s * .72, -.38, .25), (s * .80, -.18, -.02)], .04, GOLD)
        for i in range(3): r = (.50 - .05 * i, .54 - .04 * i, .40); tube([(s * (.98 + .10 * i) + s * r[0] * .98 * math.cos(a), .05 + r[1] * 1.0 * math.sin(a), .46 - .20 * i + .12) for a in np.linspace(-1.9, .6, 16)], .032, GOLD, exact=True)
    plate([(0, .34), (.20, .12), (.26, -.18), (0, -.36), (-.26, -.18), (-.20, .12)], .10, GOLD, bevel=.035, at=(0, -.68, .34), rot=(-4, 0, 0)); ball(.13, mat(rgb("c02a1a"), 0, .08, coat=.9, glow=rgb("ff3010"), power=.3), at=(0, -.75, .30), size=(1, .6, 1.2))
    for s in (-1, 1):
        for i in range(3): tube([(s * .12, -.66 + .02 * i, .02 - .17 * i), (s * .40, -.60 + .02 * i, .12 - .17 * i), (s * .68, -.38, .20 - .17 * i)], [.012, .022, .006], GOLD)
item.pose(bright=0.12, tilt=6, turn=18)

@item("bitter_kettle")
def _():
    lathe([(0, -.86), (.45, -.80), (.82, -.50), (.96, -.05), (.88, .38), (.76, .56), (.80, .66), (.93, .74), (.93, .82), (.80, .82), (.70, .70), (.68, .50), (.80, .2), (0, .1)], BLACK, curve=False, sub=2, sharp=0)
    brew = mat(rgb("86b81e"), 0, .15, dark=.4, vary=.9, scale=2.5, bump=.08, coat=.7, glow=rgb("a0e020"), power=.55, grime=.3); cyl(.76, .06, brew, at=(0, 0, .66)); g = random.Random(5)
    for i in range(15): a, r = g.uniform(0, 6.28), g.uniform(0, .62); ball(g.uniform(.05, .17), brew, at=(r * math.cos(a), r * math.sin(a), .70 + g.uniform(0, .04)), seg=20)
    for x, z, r in ((-.25, 1.08, .10), (.12, 1.30, .07), (.34, 1.04, .06), (-.05, 1.55, .045)): ball(r, brew, at=(x, -.1, z), seg=20)
    cast(D.fused(.06, *[D.line([(x * .8, -math.sqrt(max(0, .80 ** 2 - x * x * .64)), .80), (x, -math.sqrt(.94 ** 2 - x * x), .78), (x * .98, -math.sqrt(.97 ** 2 - x * x), .45), (x, -math.sqrt(1.0 - x * x), .45 - l)], [.09, .10, .06, .085]) for x, l in ((-.30, .55), (-.05, .15), (.22, .75), (.45, .1))]), (-.7, -1.3, -.6), (.8, -.3, 1.), brew, res=110)
    for s in (-1, 1): group([ring(.20, .05, IRON)], at=(s * 1.02, 0, .28), rot=(0, 0, 90)); box(.12, .2, .16, BLACK, bevel=.04, at=(s * .93, 0, .46))
    for a in (-2.2, -.9, 1.57): tube([(.55 * math.cos(a), .55 * math.sin(a), -.62), (.72 * math.cos(a), .72 * math.sin(a), -.95), (.68 * math.cos(a), .68 * math.sin(a), -1.22)], [.15, .10, .07], BLACK)
    ring(.955, .035, IRON, at=(0, 0, .05), rot=(90, 0, 0)); [rivet(.05, IRON, at=(.97 * math.cos(a), .97 * math.sin(a), .16), rot=(90, 0, math.degrees(a) + 90)) for a in np.linspace(0, 6.28, 15)[:-1]]
item.pose(tilt=24, turn=8)

@item("way_lantern")
def _():
    o = model("Lantern_01"); body = next(x for x in o if "glass" not in x.name); glass = next(x for x in o if "glass" in x.name)
    p = np.array([glass.matrix_world @ v.co for v in glass.data.vertices]); lo, hi = p.min(0), p.max(0); c = (lo + hi) / 2; h = hi[2] - lo[2]; wear([glass], mat(rgb("fff6e6"), 0, .02, vary=0, bump=0, glass=1, grime=0))
    body.data.transform(body.matrix_world); body.matrix_world = Matrix.Identity(4); top = max(v.co.z for v in body.data.vertices) - .70
    for v in body.data.vertices: v.co.z = top + (v.co.z - top) * .3 if v.co.z > top else v.co.z        # a low wire, or the lantern would be small
    lathe([(0, -.30), (.05, -.27), (.10, -.18), (.095, -.05), (.06, .1), (.025, .22), (0, .33)], light(rgb("ffb040"), 5), at=c, size=h, sharp=0); group(group(everything(), rot=(0, 0, 25)), rot=(0, 6, 0))
item.pose(tilt=10, bright=.10, room=.92)

@item("turncoat")
def _():
    # half lead, half silk
    lead = mat(rgb("59606a"), .75, .42, dark=.55, scale=3, bump=.10, fine=.1, wear=rgb("aab2bc"), wide=.05); silk = mat(rgb("a81c28"), 0, .30, dark=.5, vary=.6, scale=1.6, bump=.04, sheen=1., coat=.25, wear=rgb("e86a60"), wide=.05)
    for s, m in ((-1, lead), (1, silk)):
        v, f = [], []; n, k = 36, 30
        for i in range(k + 1):
            t = i / k; z = .95 - 2.35 * t; r = np.interp(t, [0, .06, .14, .42, .55, 1], [.30, .58, .70, .58, .64, 1.02]); d = np.interp(t, [0, .1, .42, 1], [.24, .36, .36, .56])
            for j in range(n + 1): a = math.radians(-88 + 176 * j / n); w = 1 + max(0, t - .42) * (.12 * math.sin(8 * a + 1) + .05 * math.sin(15 * a)); v.append((s * r * w * abs(math.cos(a)) ** .8 + s * (.02 + .16 * max(0, t - .5) * (a < 0)), d * w * math.sin(a), z))
        for i in range(k):
            for j in range(n): f.append((i * (n + 1) + j, i * (n + 1) + j + 1, (i + 1) * (n + 1) + j + 1, (i + 1) * (n + 1) + j))
        mesh(v, f, m, solid=.05, sharp=0)
        tube([(s * .52, 0, .78), (s * .82, -.02, .42), (s * .98, -.10, -.08), (s * .98, -.26, -.55)], [.23, .22, .19, .21], m, sharp=0); lathe([(.24, -.13), (.27, -.12), (.29, .13), (.25, .14)], GOLD if s > 0 else IRON, at=(s * .98, -.26, -.50), rot=(17, 0, 0))
        plate([(0, .10), (.20, .30), (.50, .16), (.36, -.12), (.42, -.28), (.05, -.80)], .06, m, bevel=.02, at=(s * .03, -.40, .62), rot=(-6, 0, s * 8), size=(s, 1, 1)); plate([(0, 0), (.36, .10), (.34, .34), (.06, .30)], .08, m, bevel=.03, at=(s * .08, -.24, .86), rot=(-14, 0, s * 20), size=(s, 1, 1))
        for i in range(5): q = -.12 - .25 * i; rivet(.055, GOLD if s > 0 else SILVER, at=(s * (.17 + .02 * i), -.40 - .035 * i, q))
        tube([(s * .035, -.38, -.05), (s * .05, -.42, -.6), (s * .13, -.58, -1.38)], .025, GOLD if s > 0 else SILVER); lathe([(.36, 0), (.33, .06), (.18, .13), (0, .16)], GOLD if s > 0 else IRON, at=(s * .58, 0, .80), rot=(0, s * 24, 0), size=(1, .8, 1))
    plate([(-.34, .8), (.34, .8), (.55, -1.2), (-.55, -1.2)], .02, mat(rgb("2a2024"), 0, .8, bump=0), bevel=.005, at=(0, .22, 0)); ball(.28, mat(rgb("0c0a0a"), 0, .9, bump=0, grime=0), at=(0, .02, .88), size=(1, .7, .4))
item.pose(tilt=8, turn=0)

@item("escalating_resilience")
def _(): model("kite_shield", turn=(("Z", 24), ("Y", 16)))
item.pose(tilt=10, room=.90, bright=.16, even=.3)

@item("moss_seal")
def _():
    m = mat(rgb("4c6e34"), 0, .5, dark=.5, vary=.8, scale=2.5, bump=.10, sub=.15, coat=.3, wear=rgb("9cc070"), wide=.05); seal(m, ribbon="8a7a3a", seed=5)
    big = mat(rgb("a8cc60"), 0, .4, dark=.6, scale=3, bump=.08, sub=.1, coat=.3, wear=rgb("e0f0a8"), wide=.03)
    leaf(1.15, .60, big, bend=.02, at=(-.08, -.26, -.50), rot=(0, 14, 0)); tube([(-.22, -.27, -.62), (-.02, -.29, -.2), (.17, -.30, .45)], [.035, .03, .008], m)
    for i in range(4):
        for s in (-1, 1): z = -.28 + .18 * i; x = -.04 + .065 * i; tube([(x, -.295, z), (x + s * .12, -.29, z + .10), (x + s * (.20 - .03 * i), -.27, z + .19)], [.016, .012, .003], m)
    g = random.Random(2); f = [D.ball((.93 * math.cos(a), -.22 + g.uniform(-.06, .05), .93 * math.sin(a)), (g.uniform(.10, .2), .12, g.uniform(.08, .15))) for a in (.4, .6, .85, 2.7, 3.0, 3.3, 3.5, 4.4, 4.6, 5.6)]; cast(D.fused(.05, *f), (-1.2, -.5, -1.2), (1.2, .1, 1.2), MOSS, res=120, rough=.05)
item.pose(turn=-16, tilt=10)

@item("warding_seal")
def _():
    m = mat(rgb("8fa2a8"), 1, .3, dark=.5, scale=3, bump=.10, wear=rgb("e8f4f8"), wide=.03); seal(m, trim=GOLD, wax=False, ribbon="2f5c54", seed=2)
    s = [(-.46, .44), (0, .56), (.46, .44), (.46, .02), (.28, -.36), (0, -.58), (-.28, -.36), (-.46, .02)]; plate(s, .16, STEEL, bevel=.04, at=(0, -.24, 0)); tube([(x * .96, -.325, z * .96) for x, z in s], .035, GOLD, closed=True, exact=True)
    c = mat(rgb("2ca08c"), 0, .10, dark=.5, coat=.8, glow=rgb("30d0b0"), power=.4, wear=rgb("b0fff0"), wide=.02)
    for i, (x, z) in enumerate(((0, .0), (0, .27), (0, -.27), (.235, .135), (-.235, .135), (.235, -.135), (-.235, -.135))): cyl(.135, .10, c, seg=6, smooth=False, rot=(90, 0, 0), at=(x, -.34, z + .02), bevel=.02, size=(1, 1, 1))
    for i in range(12): a = 2 * math.pi * i / 12; rivet(.055, GOLD, at=(.88 * math.cos(a), -.31, .88 * math.sin(a)))
item.pose(turn=-16, tilt=10)

# ---- tier 5, fused
@item("undying_oath")
def _():
    # a heart of iron that has been broken, mended, and burns again
    f = D.fused(.05, D.both(D.ball((.43, 0, .30), (.50, .40, .50))), D.both(D.line([(.40, 0, .22), (.24, 0, -.35), (0, 0, -1.05)], [.42, .36, .06])), D.line([(0, 0, -.05), (0, 0, -.5)], [.40, .34])); iron = mat(rgb("7a2420"), .5, .36, dark=.5, vary=.8, scale=2.5, bump=.14, wear=rgb("e09070"), wide=.05)
    cast(f, (-1.1, -.8, -1.3), (1.1, .8, 1.0), iron, res=110); tube([(.00, -.40, .36), (-.14, -.44, .14), (.12, -.45, -.08), (-.08, -.43, -.34), (.06, -.36, -.62)], .050, GOLD, exact=True)
    for z, r in ((.20, 24), (-.06, -20), (-.34, 22)): box(.52, .12, .10, GOLD, bevel=.03, at=(0, -.46, z), rot=(0, r, 0))
    for x, h, w in ((0, 1.25, .32), (-.38, .78, .22), (.39, .85, .23)): flame(h, w, at=(x, .10, .45 if x == 0 else .66), lean=.08 if x >= 0 else -.08)
    o = [cyl(.05, .8, IRON, at=(0, 0, 0)), *edged([(-.13, -1.5), (-.17, -.5), (.17, -.5), (.13, -1.5), (0, -1.95)], .09, .08, STEEL), box(.62, .14, .11, GOLD, bevel=.03, at=(0, 0, -.45)), ball(.11, GOLD, at=(0, 0, .42))]; group(o, rot=(0, 62, 0), at=(1.0, .40, .62), size=1.05)
item.pose(tilt=8, turn=-10, bright=.12)

@item("old_rampart")
def _():
    st = mat(rgb("8b8d86"), 0, .85, dark=.5, vary=.9, scale=3, bump=.35, fine=.3, wear=rgb("c9cbc0"), wide=.05); dk = mat(rgb("15140f"), 0, .9, bump=0, grime=0)
    cyl(.86, 2.1, st, at=(0, .2, -.25), r2=.78, bevel=.04); cyl(1.0, .34, st, at=(0, .2, .92), bevel=.05); cyl(1.02, .16, st, at=(0, .2, -1.28), bevel=.05)
    for i in range(9): a = 2 * math.pi * (i + .25) / 9; box(.34, .24, .40, st, bevel=.045, at=(.86 * math.cos(a), .2 + .86 * math.sin(a), 1.24), rot=(0, 0, math.degrees(a) + 90))
    for x, z in ((-.5, .45), (.5, .45)): box(.11, .2, .38, dk, bevel=.01, at=(x, -.47, z))
    s = [(-.66, .62), (-.30, .70), (0, .80), (.30, .70), (.66, .62), (.66, .0), (.50, -.45), (0, -.90), (-.50, -.45), (-.66, .0)]; face = mat(rgb("4c6a3c"), .1, .45, dark=.5, vary=.7, scale=3, bump=.1, wear=rgb("9ab87c"), wide=.05)
    g = [plate([(x * 1.14, z * 1.13) for x, z in s], .12, STEEL, bevel=.04), plate(s, .13, face, bevel=.04, at=(0, -.06, 0)), box(.15, .10, 1.45, STEEL, bevel=.03, at=(0, -.14, -.05)), box(1.20, .10, .15, STEEL, bevel=.03, at=(0, -.14, .18)), rivet(.16, BRASS, at=(0, -.19, .18))]
    group(g, at=(0, -.98, -.52), size=1.08)
item.pose(tilt=14, turn=-18, bright=.02)

@item("heartwood")
def _():
    bark = mat(rgb("7a4a26"), 0, .8, dark=.4, vary=.9, scale=3, bump=.45, fine=.4, wear=rgb("c08a50"), wide=.05, stretch=(3, 3, .7)); green = mat(rgb("5f9a34"), 0, .5, dark=.55, vary=.7, scale=3, bump=.1, sub=.1)
    f = D.fused(.05, D.both(D.ball((.43, 0, .30), (.50, .40, .50))), D.both(D.line([(.40, 0, .22), (.24, 0, -.35), (0, 0, -1.05)], [.42, .36, .15])), D.line([(0, 0, -.05), (0, 0, -.5)], [.40, .34]))
    cast(f, (-1.1, -.8, -1.3), (1.1, .8, 1.1), bark, res=120, rough=.022, seed=3)
    for i, p in enumerate(([(0, -.1, -.8), (-.25, -.25, -1.15), (-.75, -.2, -1.35), (-1.2, -.1, -1.62)], [(0, -.1, -.8), (.28, -.2, -1.1), (.70, -.2, -1.45), (1.18, -.1, -1.50)], [(0, 0, -.85), (-.05, -.15, -1.3), (-.30, -.2, -1.78)], [(0, 0, -.85), (.12, -.1, -1.35), (.38, -.1, -1.85)])): twig(p, .12, bark, i)
    hot = light(rgb("ffb040"), 4., rgb("e06010"))
    for r in (.13, .27, .41): tube([(r * 1.25 * math.cos(a) * (1 - .1 * math.sin(a)), -.45, -.10 + r * 1.05 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 28, endpoint=False)], .036, hot, closed=True, exact=True)
    for i, (x, r, l) in enumerate(((-.10, -24, .85), (.10, 26, .78), (-.52, -58, .62), (.55, 60, .62))): twig([(x * .6, 0, .40), (x, -.02, .95)], .045, bark, 9 + i); leaf(l, .44, green, at=(x, -.05, .85), rot=(0, r, 0))
item.pose(tilt=8, turn=-10, bright=.14)

@item("riftwalkers")
def _():
    f = D.fused(.13, D.rod((0, 0, 1.25), (0, 0, .1), .37, .34), D.ball((-.02, 0, -.25), (.40, .34, .42)), D.line([(.0, 0, -.12), (.40, 0, -.32), (.80, 0, -.44), (1.05, 0, -.48)], [.36, .33, .30, .24]), D.ball((.88, 0, -.45), (.42, .36, .25)))
    top = lambda p: np.maximum(np.maximum(f(p), p[..., 2] - 1.15), -.62 - p[..., 2]); hide = mat(rgb("4a4466"), 0, .5, dark=.5, vary=.8, scale=3, bump=.15, wear=rgb("9a90c8"), wide=.05); hot = light(rgb("a070ff"), 4.5, rgb("5a28d8"))
    sole = [(-.42, .0), (-.38, .26), (-.1, .32), (.3, .30), (.8, .38), (1.14, .30), (1.33, .0), (1.14, -.30), (.8, -.38), (.3, -.30), (-.1, -.32), (-.38, -.26)]
    o = [cast(D.cut(.02, top, D.rod((0, 0, 1.6), (0, 0, .35), .30, .27)), (-.6, -.55, -.8), (1.5, .55, 1.4), hide, res=110, rough=.010, seed=5), plate(sole, .13, STEEL, curve=True, bevel=.03, rot=(90, 0, 0), at=(0, 0, -.70)), box(.56, .6, .24, STEEL, bevel=.05, at=(-.13, 0, -.84))]
    o += [ring(.385, .08, STEEL, at=(0, 0, 1.10), rot=(90, 0, 0), flat=1.6), strap([(-.40, -.02, .22), (-.2, -.34, .20), (.2, -.37, .16), (.42, -.12, .14), (.44, .1, .14)], .04, .17, DARKLEATHER, up=(0, 0, 1)), group([buckle(.10, .11, .028, BRASS)], at=(.02, -.40, .18))]
    o.append(tube([(-.02, -.39, .98), (.10, -.39, .80), (-.06, -.385, .62), (.06, -.38, .44)], .030, hot, exact=True))
    for i, (l, r, z) in enumerate(((1.45, -62, .30), (1.15, -80, .02), (.85, -100, -.24))): o.append(group([crystal(.17, l, sides=5, seed=i, tip=.5, foot=.1, at=(0, 0, l / 2))], rot=(0, r, 0), at=(-.34, -.05, z)))
    group([x for y in o for x in (y if isinstance(y, list) else [y])], rot=(0, -8, 0))
item.pose(turn=14, tilt=14, bright=.16)
