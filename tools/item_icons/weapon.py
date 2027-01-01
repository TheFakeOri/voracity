"""Pictures of the group "weapon"."""
from parts import *
from book import item

@item("whetstone")
def _():
    stone = mat(rgb("7d8790"), 0, .8, dark=.6, vary=.9, scale=5, bump=.2, fine=.3, wear=rgb("b9c3cc"), wide=.05)
    group([box(2.3, .72, .34, stone, bevel=.05, at=(0, 0, .17)), box(2.6, .92, .2, WOOD, bevel=.05, at=(0, 0, -.1)), box(.12, .92, .16, WOOD, bevel=.03, at=(-1.24, 0, .05)), box(.12, .92, .16, WOOD, bevel=.03, at=(1.24, 0, .05))], rot=(0, 12, -24), at=(0, 0, -.55))
    knife = [blade([(0, -.17, .17), (.7, -.18, .19), (1.3, -.15, .17), (1.75, -.07, .13), (2.0, .05, .07)], .09, STEEL, flat=.3), box(.52, .16, .09, BRASS, bevel=.03, at=(0, 0, -.02)), lathe([(0, -.82), (.12, -.8), (.105, -.6), (.12, -.4), (.10, -.2), (.11, -.05), (0, -.04)], DARKLEATHER, curve=True), ball(.14, BRASS, at=(0, 0, -.86), size=(1, .9, .8))]
    group(knife, rot=(14, -58, 0), at=(1.05, -.42, .12), size=1.12)

@item("quick_strap")
def _():
    # a rolled belt with its buckle in front
    turns = 2 * math.pi * 3.3; pts = [((.22 + .030 * a) * math.cos(a), 0, (.22 + .030 * a) * math.sin(a)) for a in np.linspace(0, turns, 110)]
    strap(pts, .10, .80, LEATHER, exact=True, up=(0, 1, 0))
    r = .22 + .030 * turns; a = turns; x, z = r * math.cos(a), r * math.sin(a); end = [(x, 0, z), (x + .13, 0, z + .32), (x + .42, 0, z + .52), (x + .95, 0, z + .50), (x + 1.45, 0, z + .3)]
    drop([]); low = [(-.05, 0, -r - .07), (.5, 0, -r - .08), (1.0, 0, -r - .1), (1.55, 0, -r - .06)]
    strap(low, .10, .80, LEATHER, up=(0, 1, 0))
    for y in (-.34, .34): tube([((.22 + .030 * a + .055) * math.cos(a), y, (.22 + .030 * a + .055) * math.sin(a)) for a in np.linspace(turns - 6.4, turns, 60)], .014, ROPE, exact=True)
    group([buckle(.36, .54, .085, BRASS)], rot=(90, 0, 0), at=(1.75, 0, -r - .06)); box(.16, .62, .2, LEATHER, bevel=.04, at=(1.42, 0, -r - .06))
    for q in (.55, .8, 1.05): rivet(.055, BRASS, at=(q, 0, -r - .04), rot=(0, 0, 0))
item.pose(turn=34, tilt=26)

@item("spare_pouch")
def _():
    f = lambda p: D.fused(.16, D.box((0, 0, -.1), (.82, .36, .72), .22), D.ball((0, -.10, -.42), (.78, .46, .46)))(p)
    cast(f, (-1.1, -.8, -1.1), (1.1, .7, .9), LEATHER, res=90)
    flap = [(-.86, .62), (.86, .62), (.88, .1), (.62, -.22), (.18, -.40), (-.18, -.40), (-.62, -.22), (-.88, .1)]
    plate(flap, .09, DARKLEATHER, bevel=.035, at=(0, -.47, .02), rot=(-5, 0, 0)); box(1.72, .86, .1, DARKLEATHER, bevel=.045, at=(0, -.06, .66))
    inner = [(x * .9, z * .88 + .02) for x, z in flap]; tube([(x, -.535 - z * .08, z + .02) for x, z in inner[1:]] , .016, ROPE, exact=True)
    strap([(0, -.52, .6), (0, -.56, .1), (0, -.6, -.55)], .05, .26, LEATHER, up=(0, -1, 0), rot=(0, 0, 0)); group([buckle(.17, .17, .042, BRASS)], at=(0, -.66, -.18), rot=(0, 90, 0))
    for i, x in enumerate((-.52, -.18, .17, .52)): group(cartridge(.15, 1.05), at=(x, .12 - .08 * (i % 2), .86 + .07 * (i % 2)), rot=(-8, (x * 14), 0))
item.pose(bright=0.12, turn=-20, tilt=18)

@item("barbed_edge")
def _():
    back = [(-.20, -1.0), (-.30, -.3), (-.32, .5), (-.22, 1.2), (.10, 1.95)]; hooks = [(.30, 1.25)]
    for z in (.98, .42, -.14, -.66): hooks += [(.34, z + .10), (.80, z - .26), (.36, z - .20)]
    edged(back + hooks + [(.26, -1.0)], .16, .10, STEEL)
    box(.86, .26, .16, BLACK, bevel=.05, at=(0, 0, -1.06)); [ball(.13, BLACK, at=(x, 0, -1.06)) for x in (-.46, .46)]
    lathe([(0, -1.95), (.15, -1.93), (.17, -1.75), (.14, -1.5), (.16, -1.25), (.14, -1.1), (0, -1.1)], DARKLEATHER, curve=True)
    for z in np.linspace(-1.86, -1.18, 7): ring(.155, .035, LEATHER, at=(0, 0, z), rot=(96, 0, 0))
    ball(.2, BLACK, at=(0, 0, -2.02), size=(1, 1, .85))
    group(everything(), rot=(0, 40, 0))
item.pose(bright=0.12)

@item("seventh_toll")
def _():
    p = [(0, 1.02), (.18, 1.02), (.34, .95), (.45, .78), (.50, .5), (.55, .1), (.66, -.25), (.86, -.55), (.98, -.72), (.99, -.80), (.92, -.84), (.80, -.76), (.62, -.5), (.4, .3), (0, .7)]
    b = [lathe(p[:9], BRASS, curve=True, sharp=60), lathe(p[8:], BRASS, sharp=60)]
    b += [ring(r, .028, BRASS, at=(0, 0, z), rot=(90, 0, 0)) for r, z in ((.515, .52), (.53, .43), (.875, -.52), (.94, -.62))]
    b += [box(.055, .06, .34, BLACK, bevel=.015, at=(x, -.60, .02), rot=(-9, r, 0)) for x, r in ((-.24, -16), (-.13, 16), (.03, 0), (.15, 0))]
    b += [ring(.17, .055, BRASS, at=(0, 0, 1.17)), tube([(0, 0, .6), (.12, 0, -.3), (.22, 0, -.82)], .05, IRON), ball(.19, IRON, at=(.25, 0, -.98))]
    group(b, rot=(0, -20, 0))

@item("drum_magazine")
def _():
    o = [cyl(1.0, .62, IRON, rot=(90, 0, 0), bevel=.06, seg=96), cyl(.80, .70, BLACK, rot=(90, 0, 0), bevel=.03, seg=96), cyl(.30, .84, IRON, rot=(90, 0, 0), bevel=.04), cyl(.13, .94, BRASS, rot=(90, 0, 0), bevel=.03)]
    for i in range(9):
        a = 2 * math.pi * i / 9; o.append(box(.075, .10, .40, IRON, bevel=.03, at=(.55 * math.cos(a), -.37, .55 * math.sin(a)), rot=(0, 90 - math.degrees(a) + 24, 0)))
    for i in range(6): a = 2 * math.pi * (i + .5) / 6; o.append(rivet(.05, BRASS, at=(.9 * math.cos(a), -.31, .9 * math.sin(a))))
    o += [box(.62, .52, .72, IRON, bevel=.05, at=(0, 0, 1.12)), box(.72, .60, .12, BLACK, bevel=.03, at=(0, 0, 1.02)), box(.12, .1, .5, BLACK, bevel=.03, at=(.34, 0, 1.2))]
    for x, z in ((-.02, 1.60), (.02, 1.82)): o += cartridge(.135, 1.0, at=(x, .0, z), rot=(0, 90, 0))
    group(o, rot=(0, -10, 0))
item.pose(bright=0.12, turn=30, tilt=14)

@item("monster_rounds")
def _():
    # rounds with a beast's fang for a bullet
    fang = mat(rgb("e2d3ac"), 0, .4, dark=.6, vary=.8, scale=2, bump=.10, fine=.03, sub=.1, stretch=(4, 4, .6), fade=(rgb("8a6a40"), .45, -.1)); gum = mat(rgb("6c1f1c"), 0, .35, dark=.45, vary=.9, scale=4, bump=.25, coat=.4)
    def beast(bend, **k):
        o = [lathe([(0, -1.35), (.50, -1.35), (.54, -1.31), (.54, -1.24), (.45, -1.21), (.45, -1.15), (.52, -1.10), (.52, -.28), (.47, -.16), (0, -.16)], BRASS)]
        o.append(sweep([(0, 0, -.25), (0, 0, .15), (bend * .10, 0, .65), (bend * .36, 0, 1.12), (bend * .78, 0, 1.48)], CIRCLE, fang, radii=[.42, .43, .36, .22, .012])); o.append(ring(.43, .085, gum, at=(0, 0, -.14), rot=(90, 0, 0), flat=1.5))
        for i in range(9): a = 6.283 * i / 9; o.append(ball(.10, gum, seg=14, at=(.40 * math.cos(a), .40 * math.sin(a), -.03 + .05 * (i % 3)), size=(1, 1, 1.5)))
        return group(o, **k)
    beast(1, rot=(0, 2, 0), at=(0, -.35, 0)); beast(-1, rot=(0, -15, 0), at=(-1.02, .35, -.10), size=.84); beast(1, rot=(0, 19, 0), at=(1.04, .4, -.12), size=.84)
item.pose(tilt=6)

@item("butchers_hone")
def _():
    o = [(-.75, -.72), (-.70, 1.02), (-.55, 1.14), (.60, 1.18), (.66, 1.08), (.62, -.72)]; hole = [(-.42 + .11 * math.cos(a), .84 + .11 * math.sin(a)) for a in np.linspace(0, 6.28, 24)[:-1]]
    c = [plate(o, .12, STEEL, holes=[hole], bevel=.02), mesh([(.55, -.062, -.72), (.55, -.062, 1.1), (.92, 0, 1.12), (.90, 0, -.74), (.55, .062, -.72), (.55, .062, 1.1)], [(0, 1, 2, 3), (4, 5, 2, 3), (0, 3, 4), (1, 5, 2)], mat(rgb("dfe6ee"), 1, .16, bump=.03, wear=rgb("ffffff")), smooth=False)]
    c += [box(.34, .16, .34, IRON, bevel=.04, at=(-.42, 0, -.84)), group([lathe([(0, 0), (.17, .02), (.15, -.25), (.17, -.6), (.15, -.95), (.21, -1.12), (.14, -1.24), (0, -1.26)], DARKWOOD, curve=True, size=(1, .72, 1))], at=(-.42, 0, -.98))]
    c += [rivet(.05, BRASS, at=(-.42, -.105, z)) for z in (-1.25, -1.6, -1.95)]
    rod = [lathe([(0, -1.35), (.075, -1.3), (.085, 1.0), (0, 1.0)], IRON), cyl(.17, .1, BRASS, at=(0, 0, 1.02)), lathe([(0, 1.05), (.13, 1.08), (.12, 1.4), (.15, 1.75), (0, 1.85)], DARKWOOD, curve=True)]
    group(c, rot=(0, 34, 0)); group(rod, rot=(0, -46, 0), at=(-.1, .42, -.1), size=1.12)
item.pose(bright=0.12)

@item("hair_trigger")
def _():
    # the lock of a pistol, cocked
    w = DARKWOOD; grip = [(-.35, .34), (.62, .34), (.60, .02), (.30, -.12), (-.05, -.30), (-.32, -.75), (-.46, -1.35), (-.98, -1.38), (-1.04, -1.15), (-.86, -.55), (-.72, .10)]
    plate(grip, .44, w, curve=True, bevel=.12, res=6)
    box(1.95, .36, .34, w, bevel=.1, at=(.95, 0, .16)); lathe([(.0, -.9), (.19, -.9), (.21, -.7), (.17, .3), (.16, 1.1), (.21, 1.2), (.21, 1.32), (.12, 1.32), (.11, .9), (0, .9)], STEEL, at=(.95, 0, .46), rot=(0, 90, 0))
    lock = [(-.62, .36), (.75, .36), (.86, .22), (.70, .08), (.1, .02), (-.35, .08)]; plate(lock, .08, BRASS, curve=True, bevel=.03, at=(0, -.25, 0)); [rivet(.05, IRON, at=(x, -.28, z)) for x, z in ((-.42, .25), (.62, .24), (.12, .12))]
    plate([(-.18, .2), (.08, .2), (.02, .5), (-.14, .72), (-.12, .92), (.12, 1.02), (.10, 1.14), (-.2, 1.10), (-.46, 1.18), (-.34, .98), (-.32, .7), (-.24, .45)], .16, IRON, curve=True, bevel=.04, at=(-.1, -.27, 0)); box(.18, .14, .12, STONE, bevel=.02, at=(.06, -.27, 1.07), rot=(0, 20, 0))
    plate([(.45, .36), (.68, .36), (.72, .62), (.60, .82), (.50, .80), (.56, .6)], .16, IRON, bevel=.03, at=(0, -.27, 0))
    sweep([(-.10, 0, -.18), (.0, 0, -.52), (.38, 0, -.62), (.70, 0, -.42), (.74, 0, .02)], rect(.055, .26), BRASS, up=(0, 1, 0)); plate([(.28, .02), (.42, .02), (.40, -.18), (.48, -.40), (.40, -.43), (.29, -.25)], .1, STEEL, curve=True, bevel=.03)
    ring(.13, .04, BRASS, at=(-.74, 0, -1.52))
item.pose(turn=-10, tilt=8)

@item("throwing_hatchet")
def _():
    o = model("wooden_axe_02", size=2); z = [(m @ v.co).z for x in o for m in [x.matrix_world] for v in x.data.vertices]; top = max(z) - .27 * 2
    for x in o:                                                    # a shorter handle, it is thrown
        x.data.transform(x.matrix_world); x.matrix_world = Matrix.Identity(4)
        for v in x.data.vertices: v.co.z = top + (v.co.z - top) * .5 if v.co.z < top else v.co.z
    group(group(o, rot=(0, 0, 105)), rot=(0, 36, 0))
item.pose(tilt=5, bright=.06)

@item("thunder_nail")
def _():
    n = [lathe([(0, 1.55), (.42, 1.55), (.47, 1.48), (.45, 1.30), (.24, 1.22), (.21, 1.0)], IRON, seg=8, smooth=False, bevel=.03), sweep([(0, 0, 1.1), (0, 0, 0), (0, 0, -1.7)], rect(.38, .38, .3), IRON, radii=[1, .92, .02], twist=0, smooth=False)]
    n += [ring(.24, .05, COPPER, at=(0, 0, z), rot=(94, 5, 0)) for z in (.86, .76, .66, .56)]
    group(n, rot=(6, 32, 12)); c = rgb("9cc8f0"); tip = (-.95, -.1, -1.35)
    for a, s, r in (((1.05, -.35, .7), 3, .055), ((-.75, -.3, .35), 8, .045)): bolt(a, tip, c, s, r, .16, 9, 0)
item.pose(bright=0.12)

@item("war_drum")
def _():
    hide = mat(rgb("dcbf90"), 0, .6, dark=.6, vary=.9, scale=2.5, bump=.06, fine=.1, sub=.1, grime=.6, grimy=rgb("5a3014")); red = mat(rgb("8e2a1c"), 0, .5, dark=.5, vary=.8, scale=3, bump=.12, fine=.1, wear=rgb("c08a54"), wide=.03)
    lathe([(.82, -.72), (.98, -.3), (1.0, 0), (.98, .3), (.90, .62)], red, curve=True); lathe([(0, .70), (.80, .69), (.92, .64), (.95, .55), (.95, .40)], hide, sharp=50, seg=128); lathe([(0, -.8), (.84, -.79), (.90, -.70), (.9, -.55)], hide)
    ring(.965, .055, DARKWOOD, at=(0, 0, .40), rot=(90, 0, 0)); ring(.925, .055, DARKWOOD, at=(0, 0, -.55), rot=(90, 0, 0))
    n = 12
    for i in range(n):
        for s in (0, 1): a, b = 2 * math.pi * i / n, 2 * math.pi * (i + (.5 if s else -.5)) / n; tube([(1.0 * math.cos(a), 1.0 * math.sin(a), .38), (1.04 * math.cos((a + b) / 2), 1.04 * math.sin((a + b) / 2), -.05), (.97 * math.cos(b), .97 * math.sin(b), -.52)], .025, ROPE)
    ring(.42, .04, red, at=(0, 0, .70), rot=(90, 0, 0), flat=.4)
    for s in (-1, 1): group([lathe([(0, -1.2), (.05, -1.18), (.055, .6), (0, .62)], WOOD), lathe([(0, .5), (.16, .55), (.21, .75), (.16, .96), (0, 1.0)], LEATHER, curve=True), *[ring(.17, .022, ROPE, at=(0, 0, z), rot=(90, 0, 0)) for z in (.6, .66)]], rot=(24 * s + 0, 74 * s, 14 * s), at=(-.28 * s, -.25 + .25 * s, 1.0))
item.pose(tilt=30)

@item("endless_belt")
def _():
    # cartridges in an endless loop
    n = 26; P = np.array([(1.62 * math.sin(a), 1.9 * math.sin(a) * math.cos(a), .10 * math.cos(a)) for a in np.linspace(0, 2 * math.pi, 1200, endpoint=False)]); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.r_[P, P[:1]], axis=0), axis=1))]
    at = lambda s: np.array([np.interp(s % d[-1], d, np.r_[P[:, i], P[:1, i]]) for i in range(3)])
    for i in range(n):
        s = d[-1] * (i + .5) / n; p, q = at(s), at(s + .02); t = Vector(q - p).normalized(); z = Vector((0, 0, 1)); z = (z - t * z.dot(t)).normalized(); r = Matrix((t, z.cross(t), z)).transposed().to_quaternion()
        for o in cartridge(.15, 1.1): o.matrix_world = Matrix.LocRotScale(Vector(p), r, None) @ o.matrix_world
        for h in (-.30, -.02): o = box(d[-1] / n * 1.0, .33, .10, BLACK, bevel=.025); o.matrix_world = Matrix.LocRotScale(Vector(p) + z * h, r, None)
item.pose(tilt=52, turn=0, bright=0.12)

@item("gallows_edge")
def _():
    for x in (-.86, .86): box(.24, .30, 3.0, DARKWOOD, bevel=.04, at=(x, 0, .1)); box(.42, .9, .2, DARKWOOD, bevel=.04, at=(x, 0, -1.45)); box(.28, .34, .14, IRON, bevel=.03, at=(x, 0, -1.02)); box(.28, .34, .14, IRON, bevel=.03, at=(x, 0, 1.3))
    box(2.3, .36, .28, DARKWOOD, bevel=.05, at=(0, 0, 1.66)); b = [(-.74, 1.05), (.74, 1.05), (.74, .25), (-.74, -.45)]
    plate([(-.74, 1.05), (.74, 1.05), (.74, .42), (-.74, -.25)], .10, STEEL, bevel=.015); mesh([(-.74, -.05, -.24), (.74, -.05, .43), (.74, 0, .16), (-.74, 0, -.52), (-.74, .05, -.24), (.74, .05, .43)], [(0, 1, 2, 3), (4, 5, 2, 3), (0, 3, 4), (1, 5, 2)], mat(rgb("e8edf4"), 1, .14, bump=.02), smooth=False)
    box(1.6, .2, .2, IRON, bevel=.04, at=(0, 0, 1.08)); rope([(0, -.05, 1.15), (0, -.05, 1.6)], .06, ROPE, 4); [rivet(.05, IRON, at=(x, -.1, 1.08)) for x in (-.55, -.2, .2, .55)]
    box(1.5, .24, .34, DARKWOOD, bevel=.05, at=(0, .05, -1.28))
item.pose(turn=-20, tilt=10)

@item("iron_storm")
def _():
    # four curved blades that whirl about a hub
    for i in range(4):
        o = [(.28 * math.cos(a), .28 * math.sin(a)) for a in np.linspace(-.6, .9, 6)]; outer = [((.30 + .30 * t * 3.4) * math.cos(.9 + 1.25 * t), (.30 + .30 * t * 3.4) * math.sin(.9 + 1.25 * t)) for t in np.linspace(0, 1, 14)][1:]; inner = [((.30 + .30 * t * 3.4) * math.cos(-.6 + 2.75 * t ** 1.5), (.30 + .30 * t * 3.4) * math.sin(-.6 + 2.75 * t ** 1.5)) for t in np.linspace(1, 0, 14)][1:-1]
        group(edged(o + outer + inner, .11, .07, STEEL), rot=(0, 90 * i, 0))
    cyl(.36, .26, BLACK, rot=(90, 0, 0), bevel=.04); cyl(.22, .34, BRASS, rot=(90, 0, 0), bevel=.03); [rivet(.045, IRON, at=(.29 * math.cos(a), -.13, .29 * math.sin(a))) for a in np.linspace(0, 5.236, 6)]
item.pose(bright=0.12, tilt=22, turn=-22)

@item("winners_ledger")
def _():
    red = mat(rgb("7c1f1a"), 0, .45, dark=.5, vary=.8, scale=3, bump=.08, fine=.15, wear=rgb("c06a40"), wide=.035, coat=.25); page = mat(rgb("e6d6b0"), 0, .8, dark=.8, scale=2, bump=.05, stretch=(1, 1, 30), wave=(3, 0, .4), grime=.6, grimy=rgb("6a4a24"))
    b = [box(1.62, .10, 2.16, red, bevel=.035, at=(0, -.25, 0)), box(1.62, .10, 2.16, red, bevel=.035, at=(0, .25, 0)), box(1.50, .42, 2.02, page, bevel=.02, at=(.02, 0, 0)), sweep([(-.80, 0, -1.08), (-.80, 0, 1.08)], [(.30 * math.cos(a) , .14 * math.sin(a)) for a in np.linspace(0, 6.28, 24)[:-1]], red, up=(-1, 0, 0))]
    b += [ring(.302, .03, GOLD, at=(-.80, 0, z), rot=(90, 0, 0), size=(.52, 1, 1)) for z in (-.8, -.3, .3, .8)]
    for x, z, r in ((.72, .99, 0), (.72, -.99, 90), (-.62, -.99, 180), (-.62, .99, 270)): b.append(plate([(.09, .09), (-.30, .09), (.09, -.30)], .05, GOLD, bevel=.018, at=(x, -.31, z), rot=(0, r, 0)))
    for s in (-1, 1):
        pts = [(.05 + s * .50 * math.sin(a), -.32, .02 - .52 * math.cos(a)) for a in np.linspace(.12, 2.55, 9)]; b.append(tube(pts, [.022, .016], GOLD))
        for i, a in enumerate(np.linspace(.35, 2.5, 7)):
            for q in (-1, 1): b.append(leaf(.27, .13, GOLD, bend=.1, at=(.05 + s * .50 * math.sin(a), -.33, .02 - .52 * math.cos(a)), rot=(0, math.degrees(math.atan2(s * math.cos(a), math.sin(a))) + 34 * q, 0)))
    for i in range(4): b.append(box(.055, .05, .42, GOLD, bevel=.015, at=(-.13 + .12 * i, -.32, .04), rot=(0, 4 - 3 * i, 0)))
    b.append(strap([(.3, .0, -1.0), (.32, -.05, -1.25), (.26, -.12, -1.5)], .015, .16, mat(rgb("c9962e"), 0, .5, sheen=.5), up=(0, -1, 0)))
    group(b, rot=(0, 10, 0))
item.pose(turn=-24, tilt=16, bright=0.12)

@item("late_shadow")
def _():
    # one stroke of a blade, and the shadows that come after it
    def dagger(m, guard, grip, **k): return group([blade([(0, -.20, .20), (.5, -.17, .17), (1.2, -.20, .20), (1.75, -.12, .12), (2.2, -.005, .005)], .14, m, flat=.35), sweep([(-.48, 0, .16), (-.25, 0, .0), (0, 0, -.03), (.25, 0, .0), (.48, 0, .16)], rect(.14, .16), guard, up=(0, 1, 0)), lathe([(0, -.95), (.11, -.92), (.10, -.6), (.125, -.35), (.10, -.05), (0, -.04)], grip, curve=True), ball(.15, guard, at=(0, 0, -1.02))], **k)
    dagger(STEEL, BRASS, DARKLEATHER, at=(.42, -.5, -.42), rot=(0, 24, 0))
    for i, (x, r, a) in enumerate(((-.10, -8, .72), (-.55, -40, .42))): s = mat(rgb("3c4684"), .5, .3, bump=.05, vary=.6, grime=.3, glow=rgb("5060b0"), power=.10, alpha=a, wear=rgb("a8b8ff"), wide=.05); dagger(s, s, s, at=(x, .1 + .5 * i, -.46 - .14 * i), rot=(0, r, 0))
item.pose(bright=0.12, tilt=6)

@item("duality")
def _():
    # two sabres, one for each kind of damage
    for s, y, tint in ((1, -.10, None), (-1, .10, (.62, .34, 1.))):
        o = model("wooden_handle_saber", size=2.4, turn=(("Z", 90),)); group(o, size=(2.0, 1.6, 1))
        if tint: grade(o, tint, 1., 1.25)
        group(o, rot=(0, 38 * s, 0), size=(1, 1, 1), at=(0, y, 0))
item.pose(tilt=4, bright=.10)

@item("giant_killer")
def _():
    # a horned giant, and the spear that ended him
    wear(model("skull", turn=SKULL, size=2.1), mat(rgb("d2c298"), 0, .55, dark=.6, vary=.8, scale=2.6, bump=.12, fine=.08, grime=1., grimy=rgb("2e1a0c")))
    for s in (-1, 1): tube([(s * .52, .05, .62), (s * 1.00, .0, .78), (s * 1.30, -.12, 1.16), (s * 1.18, -.25, 1.62)], [.22, .19, .12, .015], mat(rgb("5a4030"), 0, .5, dark=.4, bump=.3, stretch=(1, 1, 6)))
    sp = [tube([(0, 0, .1), (0, 0, 2.5)], .085, WOOD), *edged([(-.22, 0), (0, -.9), (.22, 0), (.07, .2), (-.07, .2)], .14, .08, STEEL), *[ring(.11, .04, ROPE, at=(0, 0, z), rot=(92, 0, 0)) for z in (.18, .27, .36)]]
    group(sp, rot=(40, 36, 0), at=(.24, -.82, .16))
item.pose(tilt=8, turn=-14)

@item("marksman")
def _():
    white, red = mat(rgb("e4d8bc"), 0, .7, dark=.75, scale=3, bump=.06, fine=.1, wear=rgb("8a5c34"), wide=.02), mat(rgb("a8281e"), 0, .6, dark=.65, scale=3, bump=.06, fine=.1, wear=rgb("8a5c34"), wide=.02)
    t = [cyl(1.12, .22, WOOD, rot=(90, 0, 0), bevel=.04, seg=96), ring(1.10, .075, IRON, flat=1.7)] + [cyl(r, .06 + .02 * i, m, rot=(90, 0, 0), at=(0, -.11, 0), bevel=.012, seg=96) for i, (r, m) in enumerate(((1.02, white), (.80, red), (.58, white), (.36, red), (.15, mat(rgb("e0a83c"), .6, .4, wear=rgb("ffe0a0")))))]
    dark = mat(rgb("150d0a"), 0, .9, bump=0, grime=0)
    for x, z in ((-.30, .22), (.24, .34), (.36, -.12)):
        t.append(cyl(.062, .03, dark, rot=(90, 0, 0), at=(x, -.19, z), bevel=0)); t.append(ring(.07, .02, IRON, at=(x, -.195, z)))
        for k in range(5): a = k * 1.257 + x * 9; t.append(tube([(x + .07 * math.cos(a), -.196, z + .07 * math.sin(a)), (x + .13 * math.cos(a + .1), -.19, z + .13 * math.sin(a + .1)), (x + .20 * math.cos(a - .1), -.186, z + .20 * math.sin(a - .1))], [.013, .008, .001], dark))
    group(t, rot=(0, 14, 0)); group(cartridge(.17, 1.15, COPPER, nose=.62), rot=(-58, 0, 38), at=(-.30, -.55, -.36))
item.pose(turn=22, tilt=10)

@item("edge_of_ruin")
def _(): group(model("ornate_medieval_dagger", lambda n: "scabbard" not in n, size=2), size=(1.35, 1.35, 1)); group(group(everything(), rot=(0, 0, -35)), rot=(0, 135, 0))
item.pose(tilt=5, bright=.16, room=.92)

@item("magical_arsenal")
def _():
    for x, r, h, y in ((-.52, -16, -.12, .1), (.0, 0, .10, -.18), (.52, 16, -.12, .1)):
        c = cartridge(.23, 1.5, BLACK, nose=.0001); g = crystal(.20, 1.0, seed=int(x * 10) + 9, tip=.55, foot=.2, at=(0, 0, 1.0)); claws = [tube([(.21 * math.cos(a), .21 * math.sin(a), .62), (.25 * math.cos(a), .25 * math.sin(a), .84), (.17 * math.cos(a), .17 * math.sin(a), 1.04)], [.035, .03, .008], BRASS) for a in (.5, 2.07, 3.64, 5.21)]
        group([c, g, claws, ring(.20, .03, BRASS, at=(0, 0, .72), rot=(90, 0, 0)), ring(.235, .025, BLACK, at=(0, 0, .2), rot=(90, 0, 0))], rot=(0, r, 0), at=(x * 1.05, y, h))
item.pose(tilt=14)

# ---- tier 5, fused
@item("stormcaller")
def _():
    # the nail has become a hammer that the lightning comes to
    o = [box(1.9, .78, .80, IRON, bevel=.10, at=(0, 0, .95)), box(.34, .92, .94, STEEL, bevel=.06, at=(-.86, 0, .95)), box(.34, .92, .94, STEEL, bevel=.06, at=(.86, 0, .95)), box(.46, .90, .92, BRASS, bevel=.05, at=(0, 0, .95))]
    o += [cyl(.13, 2.5, DARKWOOD, at=(0, 0, -.62), bevel=.03), cyl(.18, .22, BRASS, at=(0, 0, -1.84), bevel=.05), ball(.17, BRASS, at=(0, 0, -2.0))]
    o += [ring(.145, .035, LEATHER, at=(0, 0, z), rot=(94, 0, 0)) for z in np.linspace(-1.6, -.7, 9)] + [rivet(.07, STEEL, at=(x, -.46, z)) for x in (-.13, .13) for z in (.72, 1.18)]
    group(o, rot=(0, 28, 0)); c = rgb("7ab8ff")
    bolt((-1.55, -.35, 1.55), (-.95, -.45, -1.35), c, 3, r=.050, wild=.24, power=8., arms=0); bolt((1.75, -.3, .45), (.95, -.45, -1.6), c, 8, r=.045, wild=.22, power=8., arms=0)
item.pose(tilt=12, turn=-20, bright=.10)

@item("last_bell")
def _():
    # a black bell, and the axe that rings it
    p = [(0, 1.02), (.18, 1.02), (.34, .95), (.45, .78), (.50, .5), (.55, .1), (.66, -.25), (.86, -.55), (.98, -.72), (.99, -.80), (.92, -.84), (.80, -.76), (.62, -.5), (.4, .3), (0, .7)]; dark = mat(rgb("3a3c46"), 1, .38, dark=.5, vary=.8, scale=3, bump=.12, wear=rgb("b0b4c0"), wide=.05)
    b = [lathe(p[:9], dark, curve=True, sharp=60), lathe(p[8:], dark, sharp=60), ring(.17, .06, dark, at=(0, 0, 1.17))] + [ring(r, .035, GOLD, at=(0, 0, z), rot=(90, 0, 0)) for r, z in ((.515, .52), (.53, .40), (.875, -.52), (.95, -.64))]
    b += [tube([(0, 0, .6), (-.05, 0, -.3), (-.08, 0, -.86)], .05, IRON), ball(.21, GOLD, at=(-.1, 0, -1.02))]; group(b, rot=(0, 14, 0), at=(-.28, .35, .05), size=1.12)
    a = [cyl(.085, 3.3, DARKWOOD, bevel=.03), ball(.12, IRON, at=(0, 0, -1.68))] + edged([(.02, .62), (.02, 1.30), (.34, 1.38), (.72, 1.66), (.98, 1.25), (1.02, .88), (.86, .46), (.62, .18), (.32, .54)], .14, .16, STEEL) + [box(.30, .26, .74, IRON, bevel=.04, at=(0, 0, .96))]
    group(a, rot=(0, 40, 0), at=(.15, -.85, -.35))
item.pose(tilt=10, turn=-14, bright=.14)

@item("second_self")
def _():
    # one hilt, a blade of steel, and its shadow
    shade = mat(rgb("4b3f8c"), .2, .35, dark=.5, vary=.6, scale=3, bump=.05, wear=rgb("9a8cf0"), wide=.05); h = [(-.20, .42), (-.24, 1.1), (-.16, 1.75), (0, 2.25), (.16, 1.75), (.24, 1.1), (.20, .42)]
    o = list(edged(h, .13, .13, STEEL)) + group(edged(h, .13, .13, shade), rot=(0, 180, 0)) + [cyl(.11, .84, DARKLEATHER, bevel=.02)]
    o += [ring(.118, .03, LEATHER, at=(0, 0, z), rot=(96, 0, 0)) for z in np.linspace(-.26, .26, 6)] + [ring(.52, .065, GOLD)] + [ball(.11, GOLD, at=(x, 0, 0)) for x in (-.52, .52)] + [box(.56, .2, .13, GOLD, bevel=.04, at=(0, 0, z)) for z in (-.44, .44)]
    group(o, rot=(0, 38, 0))
item.pose(bright=.14)

@item("long_verdict")
def _():
    # a pair of scales, with a round for its pillar
    cartridge(.24, 2.7, at=(0, 0, .05), nose=.34); cyl(.62, .16, WOOD, at=(0, 0, -1.36), bevel=.05); cyl(.44, .14, BRASS, at=(0, 0, -1.24), bevel=.04)
    b = [box(2.7, .13, .13, BRASS, bevel=.04), ball(.16, GOLD, at=(0, -.05, 0)), *[ball(.10, GOLD, at=(x, 0, 0)) for x in (-1.35, 1.35)]]; group(b, rot=(0, 9, 0), at=(0, -.30, .62))
    for s, z in ((-1, .80), (1, .40)):
        x = s * 1.33; [tube([(x, -.3, z), (x + d, -.3 + e, z - 1.0)], .018, IRON, exact=True) for d, e in ((-.48, 0), (.48, 0), (0, -.44))]
        lathe([(0, -.26), (.30, -.20), (.52, 0), (.48, 0), (.26, -.15), (0, -.20)], BRASS, at=(x, -.3, z - 1.0), curve=False)
    for i, x in enumerate((-.20, .0, .20)): cartridge(.085, .62, at=(1.33 + x, -.34 - .04 * i, -.42), rot=(0, (i - 1) * 9, 0))
    ball(.17, mat(rgb("8c1512"), 0, .3, bump=0), at=(-1.33, -.34, -.16))
item.pose(tilt=10, turn=-10, bright=.16)
