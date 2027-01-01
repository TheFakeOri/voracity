"""Pictures of the group "abilities"."""
from parts import *
from body import seal
from book import item

CLEAR = mat(rgb("eef6fa"), 0, .02, vary=0, bump=0, glass=1, grime=0, ior=1.12)

@item("chipped_focus")
def _():
    m = CRYSTAL; crystal(.44, 2.0, seed=4, tip=.30, foot=.22, at=(0, 0, .30), rot=(0, 6, 0)); crystal(.22, .95, seed=7, at=(.44, -.12, -.15), rot=(0, 26, 0)); crystal(.19, .85, seed=9, at=(-.42, -.10, -.20), rot=(0, -28, 0))
    for x, y, z, r, s in ((.78, -.1, .95, 30, .8), (.95, .1, .52, 80, .5), (.62, -.2, 1.32, 140, .45), (-.72, 0, .85, 200, .4)): mesh([(-.16, 0, -.12), (.14, -.08, -.10), (.02, .10, .0), (.0, -.02, .20), (.05, 0, -.22)], [(0, 1, 3), (1, 2, 3), (2, 0, 3), (0, 4, 1), (1, 4, 2), (2, 4, 0)], m, smooth=False, at=(x, y, z), rot=(r, r * 2, 0), size=s, bevel=.01)
    for a in np.linspace(0, 2 * math.pi, 6)[:-1] - math.pi / 2: tube([(.10 * math.cos(a), .10 * math.sin(a), -1.02), (.44 * math.cos(a), .44 * math.sin(a), -.92), (.60 * math.cos(a), .58 * math.sin(a), -.58), (.42 * math.cos(a), .46 * math.sin(a), -.20)], [.09, .085, .07, .02], BRASS)
    lathe([(0, -1.45), (.34, -1.45), (.38, -1.38), (.24, -1.28), (.13, -1.16), (.20, -1.02), (.24, -.94), (0, -.90)], BRASS)
item.pose(tilt=10)

@item("clockwork_charm")
def _():
    lathe([(0, .12), (1.0, .12), (1.06, .06), (1.10, -.02), (1.06, -.20), (.96, -.22), (.94, -.06), (0, -.05)], GOLD, rot=(-90, 0, 0), seg=128); y = 0; plate([(.93 * math.cos(a), .93 * math.sin(a)) for a in np.linspace(0, 6.283, 80)[:-1]], .02, mat(rgb("2a2230"), .8, .4, bump=.05), bevel=.004, at=(0, -.055, 0))
    wheels = [((-.32, .20), gear(.56, BRASS, 18, spokes=5, at=(-.32, y - .16, .20))), ((.48, .40), gear(.40, STEEL, 13, spokes=4, at=(.48, y - .13, .40), thick=.12)), ((.34, -.42), gear(.46, COPPER, 15, spokes=5, at=(.34, y - .20, -.42), thick=.14, rot=(0, 9, 0))), ((-.36, -.58), gear(.27, STEEL, 9, at=(-.36, y - .14, -.58), thick=.12))]
    for i in range(12): a = 2 * math.pi * i / 12; box(.03, .03, .10, BLACK, bevel=.005, at=(1.01 * math.cos(a), -.225, 1.01 * math.sin(a)), rot=(0, 90 - math.degrees(a), 0))
    lathe([(0, .98), (.10, 1.0), (.10, 1.12), (.16, 1.14), (.16, 1.26), (0, 1.28)], GOLD); ring(.20, .045, GOLD, at=(0, -.05, 1.42)); tube([(0, -.02, 1.6), (.16, .05, 1.76), (.5, .1, 1.72), (.86, .1, 1.40), (1.22, .05, 1.2)], .035, GOLD)
    for i, (x, z) in enumerate(((.12, 1.72), (.34, 1.77), (.56, 1.68), (.75, 1.52), (.94, 1.34), (1.14, 1.23))): link(.075, .115, .025, GOLD, at=(x, .05, z), rot=(0, 90 + i * 7, 90 * (i % 2)))
item.pose(tilt=10, turn=-20, bright=0.2)

@item("long_candle")
def _():
    lathe([(0, -.10), (.90, -.10), (1.0, .02), (1.04, .14), (.99, .16), (.92, .06), (.80, 0), (0, 0)], BRASS); lathe([(0, 0), (.36, 0), (.30, .10), (.27, .28), (.33, .34), (.33, .40), (.24, .40), (0, .3)], BRASS); ring(.25, .06, BRASS, at=(1.24, 0, .10), rot=(0, 0, 0), flat=1.2); plate([(-.1, -.05), (.2, -.03), (.2, .03), (-.1, .05)], .2, BRASS, at=(.98, 0, .30), bevel=.015)
    candle(.25, 1.95, 5, at=(0, 0, .25), drips=11); flame(.72, .17, at=(.03, 0, 2.18))
    cast(D.fused(.08, D.ball((0, 0, .40), (.36, .36, .07)), D.line([(.2, -.2, .40), (.30, -.28, .30), (.32, -.30, .08)], [.07, .06, .07]), D.line([(-.24, -.2, .40), (-.32, -.24, .28), (-.34, -.26, .15)], [.06, .05, .07]), D.ball((.36, -.34, .02), (.18, .14, .05))), (-.6, -.6, -.1), (.7, .6, .6), WAXY, res=70)
    l = bpy.data.lights.new("f", "POINT"); l.energy = 9; l.color = (1, .6, .25); o = bpy.data.objects.new("f", l); bpy.context.scene.collection.objects.link(o); o.location = (0, -.2, .75)
item.pose(tilt=16, turn=-14)

@item("spilled_ink")
def _():
    ink = mat(rgb("2434b0"), 0, .06, dark=.45, vary=.8, scale=1.2, bump=0, coat=1., grime=.3)
    b = [lathe([(0, -.70), (.62, -.70), (.70, -.62), (.70, .10), (.60, .26), (.30, .36), (.28, .56), (.36, .60), (.36, .72), (.24, .72), (.20, .40), (.52, .18), (.60, .04), (.60, -.56), (0, -.60)], mat(rgb("a8c4e8"), 0, .03, vary=0, bump=0, glass=1, grime=0, ior=1.2)), lathe([(0, -.58), (.585, -.55), (.585, .04), (.50, .17), (.21, .36), (.21, .66), (0, .66)], ink), ring(.72, .035, BRASS, at=(0, 0, -.35), rot=(90, 0, 0)), box(.62, .02, .40, mat(rgb("d8c898"), 0, .8, bump=.05, fine=.1), at=(0, -.715, -.16), bevel=.004)]
    group(b, rot=(0, 98, 8), at=(-.62, .30, -.12)); g = random.Random(6)
    f = [D.ball((.72, -.16, -.80), (.72, .46, .09)), D.line([(.05, .28, -.18), (.30, .22, -.30), (.40, .15, -.55), (.42, .1, -.80)], [.20, .17, .13, .20])]
    for a, l, r in ((-.15, 1.45, .17), (.35, 1.25, .13), (-.75, 1.05, .16), (-1.35, .85, .19), (-2.0, 1.05, .14), (-2.6, 1.15, .17), (.8, .75, .12), (-.45, 1.0, .10)): x, y = .72 + l * math.cos(a), -.16 + l * .80 * math.sin(a); f += [D.line([(.72, -.16, -.82), ((.72 + x) / 2, (y - .16) / 2, -.82), (x, y, -.82)], [.12, .075, .07]), D.ball((x, y, -.82), (r, r * .85, .085))]
    flat = lambda p: np.maximum(D.fused(.10, *f)(p), -.86 - p[..., 2]); cast(D.any(flat, *[D.ball((x, y, -.83), (r, r * .8, .06)) for x, y, r in ((2.42, -.42, .10), (1.95, -1.12, .09), (-.72, -1.08, .09), (.80, -1.32, .11), (2.2, .52, .07))]), (-1.1, -1.6, -1.), (2.6, 1.2, .3), ink, res=170)
    cork = mat(rgb("a87848"), 0, .8, dark=.5, scale=9, bump=.2, fine=.3); cyl(.19, .36, cork, r2=.24, at=(-.55, -.95, -.66), rot=(62, 0, 34), bevel=.03)
    quill = [sweep([(0, 0, -1.2), (.05, 0, 0), (.22, 0, 1.3)], CIRCLE, BONE, radii=[.018, .03, .008])]
    for s in (-1, 1): quill.append(plate([(0, -.35), (s * .16, -.22), (s * .24, .25), (s * .22 + .06, .75), (s * .10 + .15, 1.18), (.22, 1.34), (.10, .6), (.04, 0)], .02, mat(rgb("dfe2ee"), 0, .7, dark=.7, bump=.1, stretch=(1, 1, 9), sheen=.5), curve=True, bevel=.006, rot=(0, 0, s * 14)))
    group(quill, rot=(-34, 42, 0), at=(1.02, .05, .10), size=1.05)
item.pose(tilt=34, turn=8)

@item("grim_primer")
def _():
    skin = mat(rgb("3c2230"), 0, .42, dark=.45, vary=.9, scale=2.5, bump=.22, fine=.18, coat=.3, wear=rgb("8a5a68"), wide=.04); page = mat(rgb("d8c494"), 0, .8, dark=.7, bump=.05, stretch=(1, 1, 30), wave=(3, 0, .4), grime=.6, grimy=rgb("5a3a1c"))
    [box(1.74, .11, 2.2, skin, bevel=.04, at=(0, y, 0)) for y in (-.31, .31)]; box(1.60, .52, 2.05, page, bevel=.02, at=(.03, 0, 0)); sweep([(-.86, 0, -1.1), (-.86, 0, 1.1)], [(.36 * math.cos(a), .16 * math.sin(a)) for a in np.linspace(0, 6.28, 24)[:-1]], skin, up=(-1, 0, 0)); [ring(.36, .045, skin, at=(-.86, 0, z), rot=(90, 0, 0), size=(.52, 1, 1)) for z in (-.75, -.25, .25, .75)]
    for x, z, r in ((.78, 1.01, 0), (.78, -1.01, 90), (-.68, -1.01, 180), (-.68, 1.01, 270)): plate([(.09, .09), (-.36, .09), (-.18, -.02), (-.02, -.18), (.09, -.36)], .06, IRON, bevel=.02, at=(x, -.38, z), rot=(0, r, 0)); rivet(.04, SILVER, at=(x - .04 * (1 if x > 0 else -1), -.41, z - .04 * (1 if z > 0 else -1)))
    # a brass star pressed into the cover, and a clasp
    ring(.50, .045, BRASS, at=(.03, -.37, .08)); ring(.62, .025, BRASS, at=(.03, -.37, .08)); star = [(.03 + r * math.sin(a), .08 + r * math.cos(a)) for i in range(16) for a, r in [(math.pi * i / 8, (.46, .13, .28, .13)[i % 4])]]
    plate(star, .05, BRASS, bevel=.012, at=(0, -.38, 0)); ball(.11, mat(rgb("8c2a24"), 0, .1, dark=.4, coat=1), at=(.03, -.42, .08), size=(1, .6, 1))
    box(.42, .05, .20, IRON, bevel=.02, at=(.74, -.39, .08)); box(.06, .74, .20, IRON, bevel=.02, at=(.92, 0, .08)); rivet(.05, BRASS, at=(.62, -.42, .08))
    strap([(.4, -.05, -1.0), (.44, -.1, -1.25), (.36, -.16, -1.5)], .015, .16, mat(rgb("a01c20"), 0, .5, sheen=.5), up=(0, -1, 0))
item.pose(bright=0.12, turn=-20, tilt=14)

@item("tide_glass")
def _():
    lathe([(.60, -1.0), (.64, -.75), (.55, -.40), (.22, -.12), (.10, 0), (.22, .12), (.55, .40), (.64, .75), (.60, 1.0)], mat(rgb("f4fbfd"), 0, .02, vary=0, bump=0, glass=1, grime=0, ior=1.02, coat=1.), curve=True, sharp=0)
    sea = mat(rgb("1c7c96"), 0, .06, dark=.4, vary=.8, scale=1.6, bump=.06, coat=1., glow=rgb("30b0d0"), power=.22, grime=.2, fade=(rgb("4cc4d4"), -.2, .9))
    v = lambda x, y: .10 * np.sin(4 * x + 1) + .06 * np.sin(6 * y + 3 * x)
    cast(lambda p: np.maximum(D.fused(.12, D.ball((0, 0, -.72), (.54, .54, .48)), D.ball((0, 0, -.90), (.52, .52, .14)))(p), p[..., 2] + .52 - v(p[..., 0], p[..., 1])), (-.8, -.8, -1.1), (.8, .8, 0), sea, res=80); cast(lambda p: np.maximum(D.fused(.12, D.ball((0, 0, .66), (.51, .51, .54)), D.rod((0, 0, .3), (0, 0, .0), .20, .04))(p), p[..., 2] - .66 - v(p[..., 0], p[..., 1])), (-.8, -.8, -.1), (.8, .8, 1.1), sea, res=80)
    tube([(0, 0, .15), (.01, 0, -.2), (0, 0, -.6)], [.045, .03, .04], sea)
    for s in (-1, 1): lathe([(0, s * 1.02), (.80, s * 1.02), (.88, s * 1.07), (.88, s * 1.16), (.80, s * 1.21), (.62, s * 1.24), (0, s * 1.28)], BRASS); ring(.62, .05, BRASS, at=(0, 0, s * .99), rot=(90, 0, 0))
    for a in (.45, 1.57 + .45, 3.14 + .45, 4.71 + .45): x, y = .76 * math.cos(a), .76 * math.sin(a); lathe([(.05, -1.05), (.055, -.6), (.085, -.45), (.05, -.3), (.045, 0), (.05, .3), (.085, .45), (.055, .6), (.05, 1.05)], BRASS, curve=True, at=(x, y, 0), seg=24)
item.pose(tilt=10, turn=0)

@item("drowned_compass")
def _():
    old = mat(rgb("b88848"), 1, .34, dark=.45, scale=3, bump=.12, wear=rgb("f0cc88"), wide=.03, spots=(rgb("3e9c88"), .55, 2.4)); face = mat(rgb("d4e2d4"), 0, .5, dark=.55, vary=.9, scale=2, bump=.05, spots=(rgb("4c8c84"), .22, 2.5))
    c = [lathe([(0, .22), (.96, .20), (1.06, .10), (1.08, -.06), (1.02, -.18), (.92, -.20), (.88, -.10), (0, -.08)], old, rot=(-90, 0, 0), seg=128), cyl(.88, .02, face, rot=(90, 0, 0), at=(0, -.10, 0), bevel=.002, seg=96)]; ink = mat(rgb("17343c"), 0, .5, bump=0, grime=0)
    for i in range(32): a = 2 * math.pi * i / 32; l = .13 if i % 4 == 0 else .07; c.append(box(.022, .01, l, ink, bevel=0, at=((.83 - l / 2) * math.cos(a), -.115, (.83 - l / 2) * math.sin(a)), rot=(0, 90 - math.degrees(a), 0)))
    for i in range(8):
        big = i % 2 == 0; l, w = (.62, .11) if big else (.38, .08); r = i * 45
        for s in (-1, 1): c += [mesh([(0, -.13, l), (s * w, -.118, w * 1.1), (0, -.15, 0)], [(0, 1, 2)], ink if s > 0 else mat(rgb("6c9c94"), 0, .5, bump=0, grime=0), smooth=False, rot=(0, r, 0))]
    for s, m in ((1, mat(rgb("c8301e"), .4, .25, bump=.02, wear=rgb("ffb0a0"))), (-1, STEEL)): c.append(mesh([(0, -.22, s * .74), (.12, -.22, 0), (0, -.28, 0), (-.12, -.22, 0), (0, -.19, 0)], [(0, 1, 2), (0, 2, 3), (0, 3, 4), (0, 4, 1)], m, smooth=False, rot=(0, 38, 0)))
    c += [ball(.075, old, at=(0, -.27, 0)), lathe([(0, 1.02), (.12, 1.04), (.12, 1.16), (0, 1.2)], old), ring(.19, .045, old, at=(0, 0, 1.34))]
    water = mat(rgb("8ce0e0"), 0, .02, vary=0, bump=.04, glass=1, grime=0, ior=1.15); c.append(cast(lambda p: np.maximum(np.maximum(np.linalg.norm(p[..., [0, 2]], axis=-1) - .90, np.abs(p[..., 1] + .15) - .07), p[..., 2] * .94 + p[..., 0] * .34 + .28 - .05 * np.sin(9 * p[..., 0])), (-1, -.3, -1), (1, 0, .5), mat(rgb("2c9ca4"), 0, .05, vary=0, bump=0, coat=1, alpha=.55, grime=0, glow=rgb("30b0b8"), power=.12), res=130))
    g = random.Random(3)
    for a in (3.5, 3.72, 3.95, 3.62, 5.3, 5.5, .35): r = g.uniform(1.0, 1.08); c.append(lathe([(.10, 0), (.085, .06), (.05, .10), (.035, .10), (.045, .04), (0, .03)], BONE, seg=14, fold=lambda q, t: 1 + .10 * math.sin(7 * q), at=(r * math.cos(a), -.16 - g.uniform(0, .05), r * math.sin(a)), rot=(74, 0, g.uniform(-30, 30)), size=g.uniform(.8, 1.3)))
    weed = mat(rgb("3c6c3c"), 0, .4, dark=.5, sub=.1, coat=.4)
    for i, x in enumerate((.35, .55, .74)): c.append(strap([(x, -.12, -.72 + .25 * i), (x + .10, -.26, -.98 + .15 * i), (x + .02, -.22, -1.25 + .1 * i), (x + .14, -.18, -1.5 + .2 * i)], .02, .10, weed, up=(0, -1, 0)))
    group(c, rot=(0, -8, 0))
item.pose(tilt=14, turn=-22)

@item("frost_phial")
def _():
    o = model("chemistry_set", lambda n: n in ("chemistry_set_bottle_clear_b", "chemistry_set_bottle_clear_b_cork")); b = next(x for x in o if "cork" not in x.name)
    for x in o: k = x.modifiers.new("w", "WELD"); k.merge_threshold = 1e-6; k = x.modifiers.new("s", "SUBSURF"); k.levels = k.render_levels = 2
    p = np.array([b.matrix_world @ v.co for v in b.data.vertices]); lo, hi = p.min(0), p.max(0); c = (lo + hi) / 2; r = (hi[0] - lo[0]) / 2; h = hi[2] - lo[2]
    m = wear([b], mat(rgb("d8f0f8"), 0, .03, vary=0, bump=0, glass=1, grime=0))[0].data.materials[0]; t = m.node_tree; N = Nodes(t); out = next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL"); clear = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
    # iced over from the bottom
    at = N("ShaderNodeTexCoord", out="Object"); z = N.ramp(N("ShaderNodeSeparateXYZ", {0: at}, out=2), 0, .042, 1.15, -.35); ice = N.ramp(N.math("ADD", z, N.math("SUBTRACT", N("ShaderNodeTexNoise", {"Vector": at, "Scale": 90., "Detail": 8.}), .5)), .42, .70)
    t.links.new(N("ShaderNodeMixShader", {0: ice, 1: clear.outputs[0], 2: N("ShaderNodeBsdfPrincipled", {"Base Color": rgb("cfe4ee"), "Roughness": .5, "Subsurface Weight": .3})}), out.inputs[0])
    lathe([(0, .05), (.62, .05), (.84, .10), (.85, .20), (.85, .52), (0, .53)], mat(rgb("3f9dbd"), 0, .12, dark=.7, vary=.6, scale=4, bump=0, coat=.6, grime=0, glow=rgb("3f8daa"), power=.45), at=(c[0], c[1], lo[2]), size=(r, r, h)); group(everything(), rot=(0, 12, 0))
item.pose(tilt=10, room=.90, bright=.16, even=.3)

@item("moth_jar")
def _():
    lathe([(0, -1.0), (.68, -1.0), (.78, -.90), (.80, -.5), (.80, .45), (.72, .66), (.60, .76), (.60, .95), (.54, .95), (.54, .74), (.66, .60), (.74, .42), (.74, -.88), (0, -.93)], mat(rgb("f4fafc"), 0, .02, vary=0, bump=0, glass=1, grime=0, ior=1.10)); lathe([(0, 1.20), (.60, 1.20), (.68, 1.14), (.68, .88), (.62, .84), (0, .9)], BRONZE, bevel=.02)
    [cyl(.055, .04, BLACK, at=(x, y, 1.21), bevel=0) for x, y in ((0, 0), (.25, .1), (-.25, -.1), (.1, -.28), (-.1, .28))]; tube([(-.70, 0, .98), (-.86, 0, 1.3), (-.45, 0, 1.75), (.45, 0, 1.75), (.86, 0, 1.3), (.70, 0, .98)], .03, IRON); ring(.625, .03, ROPE, at=(0, 0, .80), rot=(90, 0, 0))
    twig([(-.35, .1, -.95), (-.1, 0, -.4), (.12, .1, .1), (.05, 0, .5)], .045, DARKWOOD, 2); twig([(-.08, 0, -.35), (.25, -.1, -.05), (.40, -.1, .10)], .03, DARKWOOD, 3); [leaf(.26, .14, mat(rgb("7c8c3c"), 0, .5, sub=.1), at=p, rot=r) for p, r in (((.40, -.1, .10), (0, 40, 0)), ((-.2, .05, -.6), (0, -50, 0)), ((.05, 0, .48), (0, 20, 0)))]
    moth(at=(-.24, -.28, .22), rot=(30, -24, 0), size=.42, glow=.35); moth(at=(.30, -.30, -.32), rot=(20, 36, 0), size=.36, glow=.35); moth(at=(1.02, -.55, .92), rot=(24, 30, 0), size=.50, glow=.12)
item.pose(tilt=10, bright=0.15)

def moth(glow=0., **k):
    """Seen from above, its head up; its wings are 2 wide."""
    w = lambda c, d: mat(rgb(c), 0, .75, dark=d, vary=.8, scale=5, bump=.15, fine=.2, sheen=.8, grime=.3, glow=rgb("ffd890") if glow else None, power=glow); pale, dun, dark, fur = w("e4d4a8", .7), w("b08a58", .6), w("4c3222", .6), w("c8a878", .6); o = []
    for s in (-1, 1):
        fore = [(.05, .32), (.45, .72), (.98, .92), (1.06, .74), (.92, .38), (.62, .08), (.10, .02)]; hind = [(.06, .10), (.55, .10), (.78, -.18), (.70, -.52), (.42, -.70), (.18, -.40)]
        m = lambda q: [(s * x, z) for x, z in q]; g = [plate(m(hind), .035, dun, curve=True, bevel=.012), plate(m(fore), .035, pale, curve=True, bevel=.012, at=(0, -.05, 0)), plate(m([(.60, .74), (.98, .93), (1.07, .74), (.93, .36), (.84, .50), (.90, .72)]), .02, dun, curve=True, bevel=.006, at=(0, -.075, 0))]
        g += [cyl(r, .02, q, rot=(90, 0, 0), at=(s * x, y, z), bevel=.004, seg=32) for r, q, x, y, z in ((.135, dun, .62, -.075, .50), (.10, dark, .62, -.085, .50), (.045, pale, .62, -.095, .50), (.12, dark, .47, -.028, -.28), (.06, pale, .47, -.040, -.28))]
        g += [tube([(s * .08, -.075, .28), (s * .5, -.08, .30 + .3 * i), (s * (.98 - .10 * i), -.075, .62 + .2 * i - .22)], .010, dun) for i in (0, 1)]; o += group(g, rot=(0, 0, s * -16))
        o.append(tube([(s * .04, -.10, .46), (s * .14, -.16, .72), (s * .30, -.16, .88)], [.022, .018, .006], dark)); o += [tube([(s * (.07 + .06 * i), -.14, .55 + .09 * i), (s * (.02 + .10 * i) + s * .10, -.15, .60 + .10 * i)], [.010, .003], dark) for i in range(4)]; o.append(ball(.04, dark, seg=12, at=(s * .075, -.13, .43)))
    o += [ball(.13, fur, at=(0, -.07, .22), size=(1, .9, 1.5)), ball(.09, fur, at=(0, -.09, .42)), lathe([(0, -.62), (.05, -.55), (.095, -.30), (.105, -.05), (.07, .1), (0, .12)], fur, curve=True, at=(0, -.06, 0)), *[ring(.095 - .012 * i, .014, dark, at=(0, -.06, -.08 - .12 * i), rot=(90, 0, 0)) for i in range(4)]]
    return group(o, **k)
@item("fx_moth")
def _(): moth(size=1)
item.pose(tilt=0)

@item("endless_wick")
def _():
    wear(model("skull", turn=SKULL, size=2.0, at=(0, 0, -.1)), BONE); candle(.30, .62, 8, at=(.02, .10, .80), drips=9); flame(.80, .22, at=(.04, .10, 1.50))
    w = lambda pts, r: D.line(pts, r)
    cast(D.fused(.09, D.ball((.02, .08, .88), (.54, .56, .11)), w([(-.25, -.36, .86), (-.36, -.62, .66), (-.40, -.76, .36)], [.11, .09, .10]), w([(.05, -.46, .86), (.04, -.74, .62), (.03, -.80, .46)], [.12, .09, .10]), w([(.35, -.34, .84), (.50, -.54, .55), (.56, -.56, .10)], [.12, .08, .10]), w([(.5, .1, .82), (.68, .05, .50), (.72, .02, .20)], [.11, .08, .1]), w([(-.42, .1, .82), (-.64, .0, .5), (-.70, -.02, .0)], [.11, .08, .1])), (-1, -1.1, -.2), (1.1, .9, 1.1), WAXY, res=110)
item.pose(tilt=8, turn=-24)

@item("widening_echo")
def _():
    # a tuning fork, and its tone that grows
    fork = mat(rgb("d8dce2"), 1, .22, dark=.75, scale=3, bump=0, grimy=rgb("14161c"))
    f = [sweep([(-.36, 0, 1.6), (-.36, 0, 1.0), (-.36, 0, .42), (-.25, 0, .13), (0, 0, .0), (.25, 0, .13), (.36, 0, .42), (.36, 0, 1.0), (.36, 0, 1.6)], rect(.20, .26, .3), fork, up=(0, 1, 0)), lathe([(0, -1.25), (.12, -1.20), (.13, -1.05), (.075, -.85), (.085, -.3), (.11, -.05), (0, 0)], fork, curve=True), ball(.14, fork, at=(0, 0, -1.25)), *[ring(.10, .03, GOLD, at=(0, 0, z), rot=(90, 0, 0)) for z in (-.28, -.36, -.96)]]; group(f, rot=(0, 18, 0), at=(-.10, -.1, -.25), size=1.15)
    for i, r in enumerate((.60, .92, 1.26)): c = light(rgb("f0dfae"), 5. - .8 * i, soft=.4); group([ring(r, .075 - .010 * i, c)], at=(.26, .45 + .12 * i, .78))
item.pose(bright=0.12, tilt=8, turn=-24)

@item("rift_stone")
def _():
    rock = mat(rgb("5c5a70"), 0, .8, dark=.45, vary=.9, scale=2.5, bump=.4, fine=.25, wear=rgb("a09cc0"), wide=.05); hot = light(rgb("9a6cff"), 4.5, rgb("5a28d8"))
    base = D.both(D.fused(.05, D.ball((0, 0, 0), (.95, .62, 1.25)))); cuts = [((1, .15, .35), .84), ((-1, .1, .4), .86), ((.7, -.6, .7), .86), ((-.6, -.7, .6), .84), ((.8, -.5, -.6), .84), ((-.7, -.6, -.7), .86), ((0, -1, 0), .56), ((.2, .1, 1), 1.10), ((-.2, 0, -1), 1.12)]
    stone = lambda p: np.max([base(p), *[(p @ (np.array(n) / np.linalg.norm(n))) - d for n, d in cuts]], axis=0); crack = lambda p: p[..., 0] - (.10 * np.sign(np.sin(p[..., 2] * 7.5)) * np.abs(np.sin(p[..., 2] * 7.5)) ** .5 + .16 * p[..., 2])
    for s in (-1, 1): cast(lambda p: np.maximum(stone(p), .10 - s * crack(p)), (-1.2, -.9, -1.4), (1.2, .9, 1.4), rock, res=130, at=(s * .05, 0, s * .04), rough=.012, seed=4)
    cast(lambda p: np.maximum(stone(p) + .10, np.abs(crack(p)) - .13), (-1.2, -.9, -1.4), (1.2, .9, 1.4), hot, res=100)
    for x, z, k in ((-.50, .35, 0), (.52, .30, 1), (-.42, -.42, 2), (.45, -.45, 3)):
        r = [[box(.05, .04, .42, hot, bevel=0), box(.05, .04, .24, hot, bevel=0, at=(.09, 0, .10), rot=(0, 45, 0)), box(.05, .04, .2, hot, bevel=0, at=(.07, 0, -.08), rot=(0, -45, 0))], [box(.05, .04, .3, hot, bevel=0, at=(-.08, 0, .06), rot=(0, 30, 0)), box(.05, .04, .3, hot, bevel=0, at=(.07, 0, .06), rot=(0, -30, 0)), box(.05, .04, .3, hot, bevel=0, at=(0, 0, -.12))], [ring(.12, .025, hot), box(.05, .04, .2, hot, bevel=0, at=(0, 0, -.2))], [box(.05, .04, .36, hot, bevel=0, rot=(0, 30, 0)), box(.05, .04, .36, hot, bevel=0, rot=(0, -30, 0))]][k]; group(r, at=(x, -.555, z), size=.85)
    for i, (x, z, s) in enumerate(((1.15, .85, .17), (-1.15, .55, .13), (1.10, -.75, .13), (-1.05, -.95, .18), (.55, 1.38, .11), (-.45, 1.40, .09))): crystal(s, s * 2, rock, sides=5, seed=i, tip=.4, foot=.4, at=(x, -.1, z), rot=(20 * i, 35 * i, 0))
item.pose(tilt=8, turn=14)

@item("trading_mirror")
def _():
    m = SILVER; e = lambda a, x, z: [(x * math.cos(t), z * math.sin(t)) for t in np.linspace(0, 6.283, a)[:-1]]; plate(e(80, .86, 1.04), .16, m, bevel=.05, at=(0, 0, .5)); tube([(x, -.09, z + .5) for x, z in e(80, .78, .96)], .075, m, closed=True, exact=True)
    glass = mat(rgb("6a4cc0"), .85, .04, dark=.30, vary=1., scale=1.3, bump=0, coat=1, glow=rgb("7a50e0"), power=.18, grime=0); plate(e(80, .73, .91), .04, glass, bevel=.01, at=(0, -.09, .5))
    # two that change places
    for s, c in ((1, rgb("f0b050")), (-1, rgb("70c8f0"))): l = light(c, 2.6); a = [(s * .36 * math.cos(t), -.125, .5 + s * .44 * math.sin(t)) for t in np.linspace(.35, 2.45, 16)]; tube(a, [.03, .06, .065], l, exact=True); x, _, z = a[-1]; plate([(-.17, 0), (.17, 0), (0, .27)], .02, l, bevel=.002, at=(x, -.13, z), rot=(0, (200 if s > 0 else 20), 0)); ball(.10, l, at=(s * .36, -.13, .5 + s * .05), size=(1, .5, 1), seg=20)
    for i in range(14): t = 2 * math.pi * i / 14; ball(.07, m, seg=16, at=(.90 * math.cos(t), -.04, .5 + 1.08 * math.sin(t)))
    lathe([(.0, -1.65), (.13, -1.60), (.17, -1.48), (.11, -1.32), (.14, -1.0), (.10, -.78), (.20, -.62), (.14, -.52), (0, -.5)], m, curve=True); [tube([(0, -.02, -.70), (s * .30, -.04, -.66), (s * .46, -.04, -.48), (s * .34, -.05, -.38), (s * .26, -.05, -.48)], [.07, .06, .05, .035, .03], m) for s in (-1, 1)]
    group([ball(.12, mat(rgb("7c3ce0"), 0, .05, coat=1, glow=rgb("8040ff"), power=.4), size=(1, .6, 1.2)), ring(.13, .03, GOLD, size=(1, 1, 1.2))], at=(0, -.10, 1.60)); ring(.13, .035, m, at=(0, 0, -1.76)); group(everything(), rot=(0, 24, 0))
item.pose(tilt=6, turn=-16, bright=0.18)

@item("black_sun")
def _():
    ball(.68, mat(rgb("050406"), 0, .22, dark=.8, bump=.05, coat=.5, grime=0), at=(0, 0, 0)); hot = light(rgb("ffa030"), 4.5, rgb("e04008"))
    ring(.70, .045, hot, at=(0, .05, 0))
    for i in range(16):
        big = i % 2 == 0; a = 360 * i / 16; l = .62 if big else .36; w = .17 if big else .11; o = [(-w, 0), (-w * .55, l * .45), (w * .10, l * .75), (w * .30 if big else 0, l), (w * .55, l * .55), (w, 0)] if big else [(-w, 0), (0, l), (w, 0)]
        group(edged(smooth_line(o, 4) if big else o, .14, .05, GOLD), at=(0, .02, .80)); group(list(everything())[-2:], rot=(0, a, 0))
    ring(.80, .075, GOLD, at=(0, .0, 0), flat=1.3)
item.pose(tilt=8, turn=-12)

@item("still_hour")
def _():
    o = model("vintage_pocket_watch", turn=(("Z", -14), ("Y", -12)))
    # the maker's name comes off the dial: the other half of the dial is painted over it
    for im in [i for i in bpy.data.images if "pocket" in i.name]:
        n = im.size[0]; a = np.array(im.pixels[:], np.float32).reshape(n, n, -1)[::-1].copy(); q = lambda v: int(v * n / 900); y0, y1, x0, x1, c = q(585), q(668), q(562), q(603), q(625); patch = a[y0:y1, 2 * c - x1:2 * c - x0][:, ::-1]
        w = nd.gaussian_filter(np.pad(np.ones((y1 - y0 - 16, x1 - x0 - 16), np.float32), 8), 4)[..., None]; a[y0:y1, x0:x1] = a[y0:y1, x0:x1] * (1 - w) + patch * w; im.pixels[:] = a[::-1].ravel(); im.update()
item.pose(tilt=10, room=.92)

@item("red_thread")
def _():
    red = mat(rgb("b81420"), 0, .55, dark=.5, vary=.5, scale=4, bump=.05, sheen=.8, grime=.9, grimy=rgb("2c0406")); w = WOOD
    for z in (-.78, .78): lathe([(0, z - .13), (.72, z - .13), (.78, z - .07), (.78, z + .07), (.72, z + .13), (0, z + .13)], w, bevel=.02)
    cyl(.25, 1.4, w); n = 30
    pts = []
    for lay, (r, d) in enumerate(((.50, 1), (.56, -1), (.60, 1))): pts += [((r + .06 * math.sin(math.pi * t)) * math.cos(2 * math.pi * 13 * t + lay), (r + .06 * math.sin(math.pi * t)) * math.sin(2 * math.pi * 13 * t + lay), d * (-.60 + 1.20 * t)) for t in np.linspace(0, 1, 13 * 26)]
    thread = light(rgb("c01a20"), 5.); lathe([(.0, -.64), (.52, -.64), (.60, 0), (.52, .64), (0, .64)], red, curve=False); tube(pts[-338:], .052, red, exact=True, n=1, sharp=0); tube(pts[:338], .05, red, exact=True, sharp=0)
    needle = [sweep([(0, 0, -1.55), (0, 0, -.9), (0, 0, .7), (0, 0, 1.02)], CIRCLE, SILVER, radii=[.004, .045, .055, .06]), ring(.085, .032, SILVER, at=(0, 0, 1.14), size=(.85, 1, 1.9)), ball(.055, SILVER, at=(0, 0, 1.32))]; group(needle, rot=(0, -40, 0), at=(-.05, -.95, .05), size=1.12)
    tube([(.62, -.18, -.45), (1.05, -.55, -.75), (.70, -.95, -1.15), (-.10, -1.0, -1.05), (-.75, -.98, -.55), (-1.35, -.95, -.2), (-1.55, -.92, .45), (-1.10, -1.02, 1.02), (-.92, -.92, 1.06), (-.70, -.80, 1.30), (-.35, -.80, 1.55)], .065, thread, sharp=0)
item.pose(tilt=14, turn=8, bright=0.15)

@item("boundless_eye")
def _():
    lid = [(1.02 * math.cos(t), .62 * math.sin(t) * (1 - .30 * abs(math.cos(t)) ** 2)) for t in np.linspace(0, 6.283, 64)[:-1]]
    tube([(x, -.02, z) for x, z in lid], .11, GOLD, closed=True, exact=True); tube([(x * 1.17, .06, z * 1.22) for x, z in lid], .05, GOLD, closed=True, exact=True); white = mat(rgb("eee4d0"), 0, .08, dark=.75, vary=.5, scale=3, bump=0, coat=1, grime=.8, grimy=rgb("8c4430"))
    ball(.62, white, at=(0, .16, 0), size=(1.5, .80, .94)); ball(.36, mat(rgb("8038e0"), 0, .08, dark=.25, vary=1., scale=8, bump=0, coat=1, glow=rgb("9050ff"), power=.8, grime=0), at=(0, -.24, 0), size=(1, .42, 1)); ring(.36, .035, GOLD, at=(0, -.27, 0)); ball(.17, mat(rgb("040206"), 0, .03, bump=0, coat=1, grime=0), at=(0, -.355, 0), size=(1, .32, 1)); ball(.05, light((1, 1, 1), 5), at=(-.12, -.42, .13), size=(1, .5, 1), seg=16)
    for i in range(18):
        a = 2 * math.pi * i / 18; x, z = 1.28 * math.cos(a), .84 * math.sin(a); big = i % 3 == 0 or i in (4, 5, 13, 14); l = .62 if i % 2 == 0 else .38; d = math.degrees(math.atan2(math.sin(a) * 1.25, math.cos(a))); group(edged([(-.10, 0), (0, l), (.10, 0)], .10, .04, GOLD), rot=(0, 90 - d, 0), at=(x, .08, z))
    ball(.10, mat(rgb("a050ff"), 0, .05, coat=1, glow=rgb("9040ff"), power=.5), at=(0, -.12, .74), size=(1, .7, 1)); drip(.13, mat(rgb("a050ff"), 0, .05, coat=1, glow=rgb("9040ff"), power=.5), at=(0, -.10, -.86))
item.pose(tilt=8, turn=-14)

@item("nest_egg")
def _():
    g = random.Random(7); b = [mat(rgb(c), 0, .75, dark=.45, scale=4, bump=.2, stretch=(1, 1, 1), wear=rgb("c8a070"), wide=.02) for c in ("7a5430", "5c3c20", "946a3c")]
    for i in range(170):
        a = g.uniform(0, 6.283); t = g.random(); r = .78 + .46 * t + g.uniform(-.06, .06); z = -.62 + .62 * t + g.uniform(-.08, .1); l = g.uniform(.5, 1.0); w = g.uniform(-.14, .14)
        twig([(r * math.cos(a + q * l / r) * (1 + w * q), r * math.sin(a + q * l / r) * (1 + w * q), z + w * q * 2.2 + .05 * math.sin(3 * q)) for q in (-.6, -.2, .2, .6)], g.uniform(.020, .042), b[i % 3], i, n=4, sharp=0)
    lathe([(0, -.72), (.6, -.68), (.98, -.32), (1.02, -.16), (.80, -.30), (0, -.5)], b[1]); shape = lambda s: [(s * .62 * math.sin(math.pi * t) * (1 + .16 * math.cos(math.pi * t)), -s * .82 * math.cos(math.pi * t)) for t in np.linspace(0, 1, 40)]
    lathe([(0 if i in (0, 39) else r, z) for i, (r, z) in enumerate(shape(1.12))], mat(rgb("f8b830"), 1, .16, dark=.72, scale=2, bump=.03, wear=rgb("fff0b8")), at=(0, 0, .42), rot=(0, 9, 0), sharp=0); [leaf(.40, .2, mat(rgb("7c9438"), 0, .5, sub=.1, coat=.2), at=p, rot=r) for p, r in (((1.05, -.35, -.1), (10, 62, 0)), ((-1.05, -.35, -.15), (10, -70, 0)), ((-.75, -.80, -.2), (40, -40, 0)))]
item.pose(tilt=20, bright=0.15)

@item("crooked_coin")
def _():
    m = GOLD; c = [cyl(1.0, .15, m, rot=(90, 0, 0), bevel=.03, seg=128), ring(.93, .055, m, at=(0, -.075, 0)), *[ball(.032, m, seg=12, at=(.81 * math.cos(a), -.08, .81 * math.sin(a))) for a in np.linspace(0, 6.283, 37)[:-1]]]
    c += skull(m, jaw=True, size=(.56, .34, .56), at=(0, -.06, -.10)); c += [plate([(-.34, 0), (-.40, .30), (-.20, .16), (0, .36), (.20, .16), (.40, .30), (.34, 0)],   .16, m, bevel=.04, at=(0, -.20, .44), size=1.15)]
    for o in c:
        # bent across, and a bite out of the round
        if o.data.users > 1: o.data = o.data.copy()
        o.data.transform(o.matrix_world); o.matrix_world = Matrix.Identity(4); b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.subdivide_edges(b, edges=[e for e in b.edges if e.calc_length() > .12], cuts=6, use_grid_fill=True)
        for v in b.verts: x, y, z = v.co; q = x * .78 + z * .62; k = max(0, q - .18); v.co.y = y - .62 * k * k * 1.2; e = max(0, -q - .38); v.co.y += .75 * e * e
        b.to_mesh(o.data); b.free()
    group(c, rot=(0, 14, 0))
item.pose(tilt=12, turn=-28, bright=0.18)

@item("escalating_exposure")
def _():
    # a lens that lays bare whatever is held under it
    o = model("magnifying_glass_01", size=3, turn=(("Y", 0),)); group(o, size=(1, 1.2, 1)); g = [mat(rgb("6a4aa0"), .2, .06, dark=.4, vary=.8, scale=1.6, bump=0, coat=1, grime=0)]
    for x in o:
        for i, m in enumerate(x.data.materials):
            if "lense" in m.name: x.data.materials[i] = g[0].made()
    group(everything(), rot=(0, 38, 0))
item.pose(tilt=8, turn=-14, bright=.10)

@item("seeing_double")
def _():
    model("vintage_binocular", size=2.2, turn=BINOCULAR)
item.pose(tilt=14, turn=-20, bright=.12)

@item("car_battery")
def _():
    case = mat(rgb("23262e"), 0, .45, dark=.6, scale=4, bump=.08, fine=.15, wear=rgb("6c7484"), wide=.03, coat=.2); lid = mat(rgb("3a404c"), 0, .4, dark=.6, scale=4, bump=.06, fine=.1, wear=rgb("8c96a8"), wide=.03, coat=.3)
    box(2.1, 1.2, 1.25, case, bevel=.06, at=(0, 0, -.15)); box(2.2, 1.3, .30, lid, bevel=.06, at=(0, 0, .58)); [box(.10, .05, .95, case, bevel=.02, at=(x, -.61, -.22)) for x in np.linspace(-.92, .92, 9)]
    box(1.45, .03, .62, mat(rgb("d8a818"), 0, .5, dark=.7, scale=3, bump=.05, fine=.1, wear=rgb("4a3a10"), wide=.03), at=(0, -.655, -.12), bevel=.01); plate([(.10, .28), (-.20, -.04), (-.02, -.04), (-.10, -.28), (.20, .06), (.02, .06)], .03, BLACK, bevel=.005, at=(0, -.68, -.12)); [box(.20, .03, .055, BLACK, bevel=0, at=(x, -.68, -.12)) for x in (-.50, .50)]; box(.055, .03, .20, BLACK, bevel=0, at=(.50, -.68, -.12))
    for i in range(6): cyl(.105, .08, case, at=(-.55 + .22 * i, .28, .76), bevel=.02); box(.12, .03, .02, lid, bevel=0, at=(-.55 + .22 * i, .28, .81))
    for x, c in ((-.76, "1c2230"), (.76, "c01c18")):
        r = mat(rgb(c), 0, .4, dark=.6, bump=.05, coat=.5, wear=rgb("f08070") if x > 0 else rgb("7080a0"), wide=.03); cyl(.17, .30, LEAD, r2=.14, at=(x, -.25, .86), bevel=.03); cyl(.24, .07, r, at=(x, -.25, .76), bevel=.02); s = 1 if x > 0 else -1
        jaw = [(0, 0), (.13, .02), (.18, .30), (.14, .62), (.30, 1.15), (.16, 1.18), (.0, .66)]; group([plate([(q * k, z) for q, z in jaw], .16, COPPER, bevel=.03) for k in (-1, 1)] + [plate([(q * k, z) for q, z in ((.10, .62), (.22, .60), (.36, 1.18), (.20, 1.24))], .22, r, bevel=.05) for k in (-1, 1)] + [cyl(.10, .24, STEEL, rot=(90, 0, 0), at=(0, 0, .50), bevel=.02)], at=(x, -.25, .92), rot=(0, s * 18, 0), size=.80); tube([(x + s * .30, -.25, 1.75), (x + s * .52, -.2, 1.95), (x + s * .78, -.1, 1.60), (x + s * .66, 0, .75), (x + s * .80, .1, -.05)], .075, r)
    bolt((-.60, -.35, 1.18), (.60, -.35, 1.18), rgb("9cd0ff"), 4, .022, .13, 6, 2)
item.pose(tilt=18, turn=-22)

def sealed(id, more, **k):
    item(id)(more); item.pose(tilt=10, turn=-8, bright=.10, **k)
def _ember():
    m = mat(rgb("b83a18"), 0, .30, dark=.45, vary=.8, scale=2, bump=.05, sub=.2, coat=.6, wear=rgb("ff9858"), wide=.05); seal(m, ribbon="6c1c14", seed=8); hot = mat(rgb("ff9a30"), 0, .25, dark=.6, bump=.03, coat=.5, glow=rgb("ff7a18"), power=.45, fade=(rgb("ffc850"), .1, -.5), grime=.3)
    plate([(0, -.58), (.30, -.48), (.44, -.18), (.36, .12), (.24, .0), (.20, .32), (.0, .62), (.02, .28), (-.18, .10), (-.22, .30), (-.42, -.02), (-.42, -.28), (-.26, -.50)], .14, hot, curve=True, bevel=.045, at=(0, -.26, 0)); plate([(0, -.48), (.17, -.38), (.20, -.18), (.08, .10), (-.04, -.08), (-.18, -.18), (-.16, -.38)], .06, light(rgb("ffcc50"), 1.4), curve=True, bevel=.02, at=(0, -.34, 0))
sealed("ember_seal", _ember)
def _hollow():
    m = mat(rgb("363a58"), .6, .32, dark=.45, vary=.8, scale=3, bump=.10, wear=rgb("a0a8e0"), wide=.04); ring(.80, .24, m, flat=.9); [ring(r, .03, SILVER, at=(0, y, 0)) for r, y in ((.60, -.12), (1.0, -.12))]
    ink = light(rgb("8890ff"), 2.4); [group([box(.03, .03, .16, ink, bevel=0), box(.03, .03, .10, ink, bevel=0, at=(.03, 0, .03), rot=(0, 50 * (1 if i % 2 else -1), 0))], at=(0, -.215, .80)) and group(everything()[-2:], rot=(0, 30 * i, 0)) for i in range(12)]
    ball(.56, mat(rgb("04040a"), 0, .5, bump=0, grime=0), at=(0, .1, 0), size=(1, .25, 1)); [tube([(r * math.cos(t + p), -.02 - .02 * i, r * math.sin(t + p)) for t, r in zip(np.linspace(0, 3.6, 26), np.linspace(.54, .05, 26))], [.002, .022, .004], light(rgb("6870e8"), 1.6), exact=True, sharp=0) for i, p in enumerate((0, 2.09, 4.19))]
    r = mat(rgb("30346a"), 0, .45, sheen=.8); [plate([(-.22, 0), (.22, 0), (.25, -1.05), (0, -.87), (-.25, -1.05)], .03, r, bevel=.01, at=(s * .30, .2 + .05 * s, -.78), rot=(0, s * -20, 0)) for s in (-1, 1)]
sealed("hollow_seal", _hollow)
def _vast():
    seal(mat(rgb("3e2c86"), .7, .3, dark=.5, scale=3, bump=.08, wear=rgb("a898f0"), wide=.03), trim=GOLD, wax=False, ribbon="b88a30", seed=1); ball(.17, mat(rgb("ffc040"), 0, .1, coat=1, glow=rgb("ffb030"), power=.9), at=(0, -.25, 0), size=(1, .6, 1)); [ring(r, .022, GOLD, at=(0, -.215, 0)) for r in (.28, .50)]
    for i in range(8): b = i % 2 == 0; group(edged([(-.10, .30), (-.06, .56 if b else .46), (-.15, .54 if b else .44), (0, .96 if b else .66), (.15, .54 if b else .44), (.06, .56 if b else .46), (.10, .30)], .12, .025, GOLD), at=(0, -.27, 0)); group(everything()[-2:], rot=(0, 45 * i, 0))
    for i in range(8): group(edged([(-.13, 1.02), (0, 1.36), (.13, 1.02)], .10, .04, GOLD), at=(0, -.05, 0)); group(everything()[-2:], rot=(0, 45 * i + 22.5, 0))
sealed("vast_seal", _vast)
def _winter():
    ice = mat(rgb("7cc0ec"), 0, .10, dark=.5, vary=.8, scale=2, bump=.06, sub=.35, coat=.8, wear=rgb("f0faff"), wide=.05, glow=rgb("60b0f0"), power=.10, grime=.5, grimy=rgb("1c5088")); seal(ice, ribbon="3c5c94", seed=12); w = mat(rgb("f0f8ff"), 0, .15, dark=.85, bump=.02, sub=.2, coat=.6, glow=rgb("c0e4ff"), power=.35)
    for i in range(6): o = [box(.075, .10, .62, w, bevel=.025, at=(0, -.26, .33))] + [box(.06, .09, l, w, bevel=.02, at=(s * l * .34, -.26, z + l * .30), rot=(0, s * 52, 0)) for z, l in ((.22, .20), (.40, .24)) for s in (-1, 1)]; group(o, rot=(0, 60 * i, 0))
    ball(.10, w, at=(0, -.28, 0), size=(1, .6, 1)); g = random.Random(4); [crystal(g.uniform(.05, .10), g.uniform(.25, .5), ice, seed=i, tip=.5, at=(.98 * math.cos(a), -.10, .98 * math.sin(a)), rot=(g.uniform(-20, 20), 90 - math.degrees(a), 0)) for i, a in enumerate((.3, .5, .72, 2.5, 2.75, 3.0, 4.2, 4.45, 5.0))]
sealed("winter_seal", _winter)
def _crown():
    seal(mat(rgb("5c2088"), 0, .26, dark=.45, vary=.8, scale=2, bump=.05, sub=.15, coat=.7, wear=rgb("c088f0"), wide=.05), trim=GOLD, ribbon="c89828", seed=21); m = GOLD
    plate([(-.46, -.30), (.46, -.30), (.56, .30), (.27, .04), (0, .46), (-.27, .04), (-.56, .30)], .16, m, bevel=.045, at=(0, -.28, 0)); box(1.0, .20, .15, m, bevel=.04, at=(0, -.30, -.36)); [ball(.075, m, at=(x, -.30, z), seg=24) for x, z in ((-.57, .35), (0, .52), (.57, .35))]
    [ball(.065, mat(rgb(c), 0, .05, coat=1, glow=rgb(c), power=.4), at=(x, -.40, -.36), size=(1.2, .6, .9), seg=24) for x, c in ((-.32, "30b0e0"), (0, "e02030"), (.32, "30b0e0"))]; ball(.085, mat(rgb("e02030"), 0, .05, coat=1, glow=rgb("e02030"), power=.4), at=(0, -.37, .06), size=(1, .6, 1.3), seg=24)
sealed("crown_seal", _crown)

@item("slowing_hex")
def _():
    # an anchor chained to a six-sided tablet
    t = mat(rgb("5a4a86"), .2, .45, dark=.45, vary=.8, scale=2, bump=.16, wear=rgb("a898d0"), wide=.05); six = lambda r: [(r * math.sin(math.pi / 3 * i), r * math.cos(math.pi / 3 * i)) for i in range(6)]
    plate(six(1.42), .30, IRON, bevel=.05, at=(0, .30, 0)); plate(six(1.20), .20, t, bevel=.04, at=(0, .10, 0)); [rivet(.09, STEEL, at=(x * .93, .10, z * .93)) for x, z in six(1.42)]
    cyl(.15, 1.75, STEEL, at=(0, -.22, .02), bevel=.03); box(1.05, .21, .21, STEEL, bevel=.05, at=(0, -.22, .56)); [ball(.13, STEEL, at=(x, -.22, .56), seg=24) for x in (-.54, .54)]; ring(.21, .065, STEEL, at=(0, -.22, 1.06))
    tube([(.80 * math.cos(a), -.22, .06 + .92 * math.sin(a)) for a in np.linspace(math.pi * 1.06, math.pi * 1.94, 22)], [.08, .19, .08], STEEL)
    for s in (-1, 1): plate([(s * .80, .34), (s * 1.10, -.28), (s * .78, -.14), (s * .44, -.24)], .16, STEEL, bevel=.04, at=(0, -.22, .02))
    path = [(.10, -.30, 1.16), (.42, -.36, 1.34), (.86, -.30, 1.14), (1.16, -.22, .72), (1.30, -.18, .22), (1.42, -.16, -.34), (1.30, -.14, -.86)]; p = np.array(smooth_line(path, 6)); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    for i, q in enumerate(np.arange(.08, d[-1] - .05, .215)):
        a, b = (np.array([np.interp(v, d, p[:, k]) for k in range(3)]) for v in (q, q + .05)); link(.20, .33, .052, BRASS, at=tuple(a), rot=(0, 90 - math.degrees(math.atan2(b[2] - a[2], b[0] - a[0])), 90 * (i % 2)))
item.pose(tilt=8, turn=-14, bright=.10)

# ---- tier 5, fused
@item("winter_eclipse")
def _():
    ice = mat(rgb("a8dcf0"), 0, .12, dark=.45, vary=.7, scale=2, bump=.05, coat=.6, sub=.2, wear=rgb("f0ffff"), wide=.05, grime=.3)
    ball(.66, mat(rgb("050408"), 0, .22, dark=.8, bump=.05, coat=.5, grime=0)); ring(.70, .05, light(rgb("9fe4ff"), 4.5, rgb("2f8fd0")), at=(0, .05, 0)); ring(.82, .09, SILVER, flat=1.3)
    for i in range(12):
        big = i % 3 == 0; l = (1.05 if big else .62) * (1 + .12 * math.sin(i * 2.3)); group([crystal(.19 if big else .13, l, ice, sides=6, seed=i, tip=.5, foot=.1, at=(0, 0, .80 + l / 2))], rot=(0, 30 * i + 8, 0))
item.pose(tilt=8, turn=-12, bright=.10)

@item("broken_hour")
def _():
    glass = mat(rgb("d8f0f8"), 0, .03, vary=0, bump=0, glass=1, grime=0, ior=1.18); sand = mat(rgb("e0a83c"), 0, .8, dark=.6, vary=.5, scale=12, bump=.3, fine=.4)
    o = [cyl(.95, .18, DARKWOOD, at=(0, 0, z), bevel=.05) for z in (-1.35, 1.35)] + [cyl(.80, .10, BRASS, at=(0, 0, z), bevel=.03) for z in (-1.22, 1.22)]
    for a in (35, 145, 215, 325): x, y = .80 * math.cos(math.radians(a)), .80 * math.sin(math.radians(a)); o += [cyl(.065, 2.5, BRASS, at=(x, y, 0), bevel=.02), ball(.11, BRASS, at=(x, y, 0))]
    o += [lathe([(.66, 1.16), (.68, .80), (.52, .40), (.14, .08), (.10, 0), (.14, -.08), (.50, -.38)], glass, curve=True), lathe([(0, .10), (.12, .12), (.46, .42), (.60, .70), (0, .84)], sand), cyl(.035, .5, sand, at=(0, 0, -.1))]
    g = random.Random(5)
    for i in range(7):                             # the lower half has burst
        a = 2 * math.pi * i / 7 + .2; o.append(mesh([(-.13, 0, -.16), (.15, .02, -.12), (.04, .01, .24)], [(0, 1, 2)], mat(rgb("bfe4f0"), 0, .1, bump=0, grime=0, coat=.6), solid=.03, at=(1.02 * math.cos(a) * g.uniform(.8, 1.25), -.45 + .5 * math.sin(a), -.72 + g.uniform(-.25, .30)), rot=(g.uniform(-40, 40), g.uniform(0, 360), 0)))
    o += [lathe([(0, -1.18), (.95, -1.18), (.55, -.92), (.22, -.66), (0, -.56)], sand, fold=lambda a, t: 1 + .08 * math.sin(3 * a)), lathe([(0, 0), (.42, 0), (.2, .14), (0, .18)], sand, at=(.72, -.70, -1.25))]
    group([x for y in o for x in (y if isinstance(y, list) else [y])], rot=(0, 16, 0))
item.pose(tilt=12, turn=-14, bright=.16)

@item("loaded_coin")
def _():
    # two dice that always show the same, and the coin they are played for
    bone = mat(rgb("e8dcc0"), 0, .35, dark=.6, vary=.6, scale=2, bump=.05, coat=.3, wear=rgb("fff6e0"), wide=.04); pip = mat(rgb("7c1216"), 0, .4, bump=0, grime=0); three = ((-.28, .28), (0, 0), (.28, -.28)); six = [(x, z) for x in (-.27, .27) for z in (-.30, 0, .30)]
    def die(**k):
        o = [box(1.1, 1.1, 1.1, bone, bevel=.15)] + [ball(.095, pip, seg=16, at=(x, -.53, z), size=(1, .35, 1)) for x, z in six] + [ball(.095, pip, seg=16, at=(x, z, .53), size=(1, 1, .35)) for x, z in six] + [ball(.095, pip, seg=16, at=(.53, x, z), size=(.35, 1, 1)) for x, z in three]
        return group(o, **k)
    c = [cyl(1.15, .17, GOLD, rot=(90, 0, 0), bevel=.03, seg=128), ring(1.05, .06, GOLD, at=(0, -.085, 0)), *[ball(.035, GOLD, seg=12, at=(.92 * math.cos(a), -.09, .92 * math.sin(a))) for a in np.linspace(0, 6.283, 33)[:-1]], *crown_mark()]
    group(c, rot=(0, -10, 0), at=(.35, .9, .55)); die(rot=(0, 0, 28), at=(-.62, -.35, -.62)); die(rot=(0, 38, -18), at=(.78, -.55, -.70), size=.86)
def crown_mark(): return [plate([(-.5, -.30), (-.62, .30), (-.28, .02), (0, .44), (.28, .02), (.62, .30), (.5, -.30)], .10, GOLD, bevel=.03, at=(0, -.10, 0)), box(1.0, .10, .12, GOLD, bevel=.03, at=(0, -.12, -.40))]
item.pose(tilt=20, turn=-16, bright=.12)

@item("long_curse")
def _():
    # a doll of sackcloth, tied together and stuck full of pins
    sack = mat(rgb("94703e"), 0, .85, dark=.5, vary=.8, scale=3, bump=.14, fine=.35, grime=.9, grimy=rgb("3a2410")); red = mat(rgb("9a1c1c"), 0, .25, dark=.5, bump=.02, coat=.6); violet = mat(rgb("5a2a86"), 0, .8, dark=.5, bump=.1, fine=.3)
    sag = lambda a, t: 1 + .05 * math.sin(3 * a + 5 * t) + .03 * math.sin(7 * a)
    body = [lathe([(0, .30), (.16, .30), (.40, .44), (.50, .68), (.48, .95), (.34, 1.18), (.12, 1.28), (0, 1.29)], sack, curve=True, fold=sag), lathe([(0, -.95), (.26, -.95), (.46, -.82), (.48, -.50), (.36, -.05), (.24, .22), (.15, .30), (0, .30)], sack, curve=True, fold=sag)]
    for s in (-1, 1):
        body += [tube([(s * .20, 0, .10), (s * .55, -.02, .02), (s * .88, -.05, -.16)], [.13, .15, .17], sack), ball(.19, sack, at=(s * .92, -.05, -.19)), tube([(s * .22, 0, -.80), (s * .32, -.03, -1.15), (s * .36, -.08, -1.42)], [.16, .17, .18], sack), ball(.20, sack, at=(s * .37, -.10, -1.46))]
        body += [ring(.155, .035, ROPE, at=(s * .70, -.035, -.06), rot=(0, 62 * s, 0)), ring(.17, .035, ROPE, at=(s * .33, -.05, -1.20), rot=(0, -12 * s, 0))]
    body += [ring(.20, .055, violet, at=(0, 0, .29)), ring(.185, .05, violet, at=(0, 0, .22)), tube([(.05, -.20, .26), (.16, -.42, .05), (.10, -.52, -.22)], [.04, .03], violet), tube([(.0, -.20, .26), (-.10, -.44, .08), (-.16, -.50, -.10)], [.04, .03], violet)]
    for i in range(6): z = -.78 + i * .145; y = -.50 + .035 * i; body.append(tube([(-.10, y, z + .03), (0, y - .03, z), (.10, y, z - .03)], [.018, .018], BLACK))      # the seam
    body += [tube([(-.02, -.49, .55), (.0, -.52, .80), (.03, -.44, 1.08)], [.016, .016], BLACK)] + [tube([(-.09, -.50 + abs(z - .8) * .2, z), (.09, -.51 + abs(z - .8) * .2, z + .03)], [.016, .016], BLACK) for z in (.58, .72, .86, 1.0)]
    group(body, rot=(0, -9, 0))
    for tip, far, head in (((.10, -.44, -.28), (.95, -1.15, .50), red), ((-.16, -.42, -.46), (-1.02, -1.05, .30), red), ((.22, -.34, .92), (.92, -.85, 1.38), violet)):
        tube([tip, far], [.018, .030], STEEL); ball(.125, head, at=far)
item.pose(tilt=12, turn=-14, bright=.10)
