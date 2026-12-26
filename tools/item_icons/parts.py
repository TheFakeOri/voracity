"""Things that more than one picture needs."""
from kit import *

EMBER, VIOLET, TEAL = rgb("ff8a32"), rgb("8c5cf0"), rgb("58c8d8")
CRYSTAL = mat(rgb("8a52e0"), 0, .1, dark=.35, vary=.8, scale=1.6, bump=.03, coat=.7, sub=.25, wear=rgb("e0c8ff"), wide=.03, glow=rgb("7a3cf0"), power=.35, grime=.5)

SKULL, BINOCULAR = (), ()                                    # how the downloaded ones are turned towards the camera
def cartridge(r=.16, h=1., tip=None, case=None, nose=.42, **k):
    """Stands along z, its middle at the origin."""
    c = h * (1 - nose); z = -h / 2; a = lathe([(0, z), (r * .96, z), (r * 1.04, z + .02 * h), (r * 1.04, z + .05 * h), (r * .86, z + .065 * h), (r * .86, z + .095 * h), (r, z + .12 * h), (r, z + c * .84), (r * .80, z + c * .97), (r * .80, z + c), (0, z + c)], case or BRASS, seg=48, bevel=.006)
    n = h * nose; p = [(r * .77 * math.sqrt(max(0, 1 - (t * .985) ** 2.1)), z + c - .02 + n * t) for t in np.linspace(0, 1, 22)] + [(0, z + c - .02 + n * 1.004)]
    return group([a, lathe(p, tip or COPPER, seg=48, sharp=60)], **k)
def flame(h=.6, w=.2, lean=.06, power=1., hot=None, cool=None, **k):
    def one(s, m, up=0):
        p = [(math.sin(math.pi * t ** .62) ** 1.15 * w * s * (1 - .25 * t), h * s * t + up) for t in np.linspace(0, 1, 26)]; p[0] = (0, up); p[-1] = (0, h * s + up)
        o = lathe(p, m, seg=40, sharp=0)
        o.pass_index = 0
        for v in o.data.vertices: q = v.co.z / h; v.co.x += lean * math.sin(q * 3.6) * q; v.co.y += lean * .5 * math.sin(q * 5) * q
        return o
    return group([one(1, light(cool or rgb("ff6a10"), 1.5 * power, rgb("e83408"), .85, thin=.30)), one(.72, light(hot or rgb("ffa020"), 1.9 * power, cool or rgb("ff7a10"), .6, thin=.15), .03 * h), one(.44, light(rgb("ffe28a"), 2.6 * power, rgb("ffb838"), .3), .04 * h)], **k)
def drip(r, m, long=2.2, **k): return lathe([(r * math.sin(math.pi * t) * (1 - t) ** .55 * 1.35 if 0 < t < 1 else 0, r * long * (t - .35)) for t in np.linspace(0, 1, 20)], m, seg=28, sharp=0, **k)
def sparks(n, box_, color, seed=1, size=.02, power=9., long=3.5, away=None):
    r = random.Random(seed); m = light(color, power)
    for _ in range(n):
        p = [r.uniform(a, b) for a, b in box_]; d = Vector(p) - Vector(away) if away else Vector((r.uniform(-1, 1), 0, r.uniform(-1, 1))); q = d.normalized().to_track_quat("Z", "Y").to_euler()
        o = ball(size * r.uniform(.5, 1.2), m, seg=10, at=p, rot=[math.degrees(a) for a in q], size=(1, 1, r.uniform(1, long))); o["free"] = True
def bolt(a, b, color, seed=1, r=.022, wild=.16, power=12., arms=2):
    g = random.Random(seed); a, b = Vector(a), Vector(b); n = 9; pts = [a.lerp(b, i / n) + (Vector((g.uniform(-1, 1), g.uniform(-.5, .5), g.uniform(-1, 1))) * wild if 0 < i < n else Vector()) for i in range(n + 1)]
    m = light(color, power); out = [tube(pts, [r, r * 1.2, r * .5], m, exact=True, sharp=0)]
    for _ in range(arms): i = g.randrange(2, n - 1); out += bolt(pts[i], pts[i] + Vector((g.uniform(-1, 1), g.uniform(-.4, .4), g.uniform(-1, 1))) * wild * 3, color, g.randrange(999), r * .6, wild * .5, power, 0)
    return out
def crystal(r, h, m=None, sides=6, seed=1, tip=.34, foot=.16, **k):
    g = random.Random(seed); v, f = [], []; off = [g.uniform(-.16, .16) for _ in range(sides)]; rad = [r * g.uniform(.82, 1.12) for _ in range(sides)]; px, py = g.uniform(-.3, .3) * r, g.uniform(-.3, .3) * r
    for z, s, w in ((-h / 2 + h * foot, .92, 1), (h / 2 - h * tip, 1, 1)): v += [(rad[i] * s * math.cos(2 * math.pi * i / sides + .3), rad[i] * s * math.sin(2 * math.pi * i / sides + .3), z + off[i] * r * 1.3 * w) for i in range(sides)]
    v += [(-px * .5, -py * .5, -h / 2), (px, py, h / 2)]
    for i in range(sides): j = (i + 1) % sides; f += [(i, j, sides + j), (i, sides + j, sides + i), (i, 2 * sides, j), (sides + i, sides + j, 2 * sides + 1)]
    return mesh(v, f, m or CRYSTAL, smooth=False, bevel=r * .035, seg=2, **k)
def gear(R, m, teeth=16, deep=.16, thick=.18, hole=.3, spokes=0, bevel=.018, **k):
    o = []
    for i in range(teeth):
        for t, r in ((-.27, R * (1 - deep)), (-.17, R), (.17, R), (.27, R * (1 - deep))): a = 2 * math.pi * (i + t) / teeth; o.append((r * math.cos(a), r * math.sin(a)))
    c = lambda r, n=40: [(r * math.cos(a), r * math.sin(a)) for a in np.linspace(0, 2 * math.pi, n, endpoint=False)]; holes = [c(R * hole * (.45 if spokes else 1))]
    for s in range(spokes):
        a0, a1 = 2 * math.pi * (s + .13) / spokes, 2 * math.pi * (s + .87) / spokes; lo, hi = R * hole, R * (1 - deep) * .82
        holes.append([(hi * math.cos(a), hi * math.sin(a)) for a in np.linspace(a0, a1, 12)] + [(lo * math.cos(a), lo * math.sin(a)) for a in np.linspace(a1 - .12, a0 + .12, 8)])
    return plate(o, thick, m, holes=holes, bevel=bevel, **k)
def link(w=.2, h=.34, r=.055, m=None, gap=None, **k):
    pts = [(math.copysign(w - r, math.cos(a)) * abs(math.cos(a)) ** .7, 0, h * math.copysign(abs(math.sin(a)) ** .8, math.sin(a))) for a in np.linspace(0, 2 * math.pi, 28, endpoint=False)]
    if gap: pts = pts[gap[0]:gap[1]]
    return sweep(pts, [(x * r, y * r) for x, y in CIRCLE], m or IRON, closed=not gap, exact=not gap, up=(0, 1, 0), n=3, **k)
def rivet(r, m, **k): return lathe([(0, 0), (r, 0), (r, r * .2), (r * .8, r * .55), (r * .42, r * .8), (0, r * .88)], m, seg=28, rot=k.pop("rot", (90, 0, 0)), **k)
def candle(r, h, seed=1, m=None, drips=9, **k):
    """Stands on the origin; its wick starts at h."""
    g = random.Random(seed); m = m or WAXY; o = [lathe([(0, 0), (r * 1.02, 0), (r, h * .5), (r * .97, h * .94), (r * .98, h), (r * .86, h + .01), (r * .6, h - r * .22), (0, h - r * .30)], m, seg=48, fold=lambda a, t: 1 + .03 * math.sin(3 * a + 5 * t), sharp=60)]
    for i in range(drips):
        a = 2 * math.pi * (i + g.uniform(-.3, .3)) / drips; l = h * g.uniform(.15, .75); d = r * g.uniform(.13, .22); q = r * 1.0
        o.append(tube([(q * .9 * math.cos(a), q * .9 * math.sin(a), h), (q * 1.03 * math.cos(a), q * 1.03 * math.sin(a), h - .06 * h), (q * 1.02 * math.cos(a), q * 1.02 * math.sin(a), h - l * .6), (q * 1.03 * math.cos(a), q * 1.03 * math.sin(a), h - l)], [d * .5, d * .8, d * .75, d * 1.25, d * .4], m, sharp=0))
        o.append(ball(d * 1.2, m, seg=16, at=(q * 1.03 * math.cos(a), q * 1.03 * math.sin(a), h - l), size=(1, 1, 1.35)))
    o.append(tube([(0, 0, h - r * .3), (.01, 0, h), (.03, 0, h + r * .35)], r * .06, BLACK)); return group(o, **k)
def skull(m=None, jaw=True, **k):
    """About 1.3 wide and 1.9 high, looks towards the camera."""
    d = D.fused(.12, D.ball((0, .14, .42), (.66, .78, .62)), D.ball((0, -.18, .28), (.54, .46, .44)), D.both(D.rod((.40, -.42, -.10), (.60, .06, -.04), .11, .07)), D.both(D.ball((.33, -.44, -.12), (.20, .17, .16))), D.box((0, -.34, -.34), (.27, .24, .20), .14), D.both(D.rod((.10, -.58, .24), (.44, -.50, .27), .075, .06)))
    if jaw: d = D.fused(.05, d, D.fused(.1, D.both(D.line([(.52, .02, -.10), (.48, -.05, -.52), (.30, -.36, -.76), (0, -.50, -.80)], [.10, .13, .13, .13]))))
    d = D.cut(.05, d, D.both(D.ball((.255, -.62, .06), (.185, .30, .165))), D.both(D.fused(.03, D.ball((.045, -.68, -.17), (.05, .22, .085)))), D.both(D.ball((.66, -.20, -.30), (.12, .20, .10))))
    o = [cast(d, (-.85, -.9, -1.0), (.85, 1.0, 1.12), m or BONE, res=120, rough=.012)]
    for row, z, n in ((0, -.55, 6), (1, -.665, 6)):
        if row and not jaw: break
        for i in range(n):
            x = (i - (n - 1) / 2) * .083; o.append(box(.074, .10, .15 - .02 * row, m or BONE, bevel=.028, at=(x, -.565 + 1.1 * x * x - .0 * row, z), rot=(0, 0, -x * 70)))
    o.append(ball(.52, mat(rgb("0c0605"), 0, .9, bump=0, grime=0), seg=24, at=(0, -.02, .1), size=(.9, .9, .8)))
    return group(o, **k)
def twig(pts, r, m, seed=1, **k):
    g = random.Random(seed); n = 9; return tube(pts, [r * g.uniform(.75, 1.2) * (1 - .4 * i / n) for i in range(n + 1)], m, **k)
def leaf(l, w, m, bend=.25, **k):
    v, f = [], []; n = 14
    for i in range(n + 1):
        t = i / n; h = w * math.sin(math.pi * t ** .8) ** .9 * .5; z = l * t; y = -bend * l * math.sin(t * 2.2) * t
        for s in (-1, -.5, 0, .5, 1): v.append((h * s, y - abs(s) * h * .35 + (.012 if s == 0 else 0) + .02 * w * math.sin(i * 2.2) * abs(s), z))
    for i in range(n):
        for j in range(4): f.append((i * 5 + j, i * 5 + j + 1, i * 5 + j + 6, i * 5 + j + 5))
    return mesh(v, f, m, solid=.012, sub=1, **k)
def buckle(w, h, r, m, **k):
    return group([sweep([(-w, 0, -h), (-w, 0, h), (w, 0, h), (w, 0, -h)], [(x * r, y * r) for x, y in CIRCLE], m, closed=True, n=5, up=(0, 1, 0)), tube([(-w, -.0, 0), (-w * .1, -r * 1.3, 0), (w * 1.05, -r * 1.0, 0)], [r * .75, r * .75, r * .5], m)], **k)
def whoosh(pts, w, color, power=.9, ends=(.002, .6, 1), **k):
    """A thin pale streak; it doesn't count when the picture is fitted."""
    o = tube(pts, [e * w if e > .01 else e for e in ends], light(color, power, soft=.8), exact=True, sharp=0, **k); o["free"] = True; return o
def arc(r, a, b, x=0, z=0, y=.3, n=18): return [(x + r * math.cos(t), y, z + r * math.sin(t)) for t in np.linspace(a, b, n)]
