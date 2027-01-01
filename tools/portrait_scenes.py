"""What tools/portraits.py shows: the scene of each fighter. SHOTS are taken in Blender, PAINTINGS put the layers together."""

RED, EMBER, GOLD, WARM = (1, .12, .05), (1, .38, .08), (1, .72, .32), (1, .86, .70)
MOON, ICE, VIOLET, GREEN = (.55, .72, 1), (.70, .88, 1), (.55, .22, 1), (.35, 1, .28)
SHOTS, PAINTINGS = {}, {}


def shot(f): SHOTS[f.__name__.removesuffix('_shot')] = f; return f
def painting(f): PAINTINGS[f.__name__.removesuffix('_painting')] = f; return f


# Orrek: the sword drawn across a red moon, burnt leaves in the wind.
@shot
def orrek_shot(Shot):
    s = Shot('hero', 'last', .6, ('head', 0, -.02, .10), see=.86, yaw=-12, pitch=-6, lens=62, where=(.5, .42), glow=2.5, sky=(.9, .65, .6))
    s.light(-35, 30, WARM, 34, .5)
    s.light(0, -5, WARM, 20, .8)
    s.light(150, 25, (1, .25, .14), 80, .5)
    s.light(-140, 20, EMBER, 80, .5)
    return s

@painting
def orrek_painting(p):
    p.sky((0, (.012, .006, .010)), (.6, (.055, .014, .014)), (1, (.012, .004, .004)))
    p.glow(.54, .36, .5, (.16, .022, .012))
    p.disc(.54, .37, .36, (.80, .15, .075), (.22, .02, .014))
    p.smoke((.045, .010, .012), .9, 2, p.step(.30, .62, p.y), stretch=(3, 1))
    p.ridge(.66, .16, (.010, .004, .006))
    p.smoke((.13, .028, .020), .5, 3, p.step(.50, .9, p.y), stretch=(3, 1))
    p.put()
    p.sparks(60, (2.0, .5, .12), (.0012, .004), streak=(.012, -.010))
    p.sparks(9, (.7, .14, .05), (.006, .013), soft=.004)
    return p.finish()


# Holgrun: at the bottom of his quarry, the light falling down the shaft.
@shot
def holgrun_shot(Shot):
    s = Shot('rival', 'attack', .45, ('head', 0, -.05, .10), see=.84, yaw=-4, pitch=-8, lens=55, where=(.66, .47), sky=(1, .8, .6))
    s.light(-30, 40, WARM, 60, .5)
    s.light(150, 35, GOLD, 75, .6)
    s.light(-150, 10, (.5, .65, 1), 70, .6)
    s.light(25, -45, EMBER, 22, .8)
    for i, (x, y, z, k, a) in enumerate(((-1.5, .9, 2.6, .8, 40), (1.6, 1.3, 3.2, .9, 130), (1.35, .1, 2.2, .6, 250), (-1.3, .0, 2.2, .7, 200))):
        s.put('holgrun/boulder', x, y, z, k, (30 * i, 0, a), 'rocks', clip='idle')
    s.light(10, 75, WARM, 420, 1, 3, layer='rocks', to=(0, .6, 2.6))
    s.light(0, -60, EMBER, 160, 1, 3, layer='rocks', to=(0, .6, 2.6))
    return s

@painting
def holgrun_painting(p):
    p.sky((0, (.20, .145, .085)), (.5, (.065, .045, .030)), (1, (.030, .014, .008)))
    p.ridge(.30, .7, (.050, .035, .024), seed_scale=2)
    p.glow(.42, -.05, .55, (.55, .40, .24))
    p.beam(.40, -.15, 82, 20, (.42, .31, .18), 1.0)
    p.put('rocks', haze=(.12, .085, .05), haze_by=.35)
    p.smoke((.17, .115, .068), .6, 2.5, p.step(.3, .9, p.y), stretch=(2, 1))
    p.glow(.5, 1.05, .5, (.45, .13, .025), squash=1.6)
    p.put()
    p.sparks(140, (1.0, .72, .42), (.0008, .003), bright=(.1, .7))
    p.sparks(14, (1.8, .6, .12), (.001, .003), where=(0, 1, .5, 1), streak=(.004, -.014))
    return p.finish()


# Strafe: over the sights, the flash still hanging in the smoke behind him.
@shot
def strafe_shot(Shot):
    s = Shot('strafe', 'idle', 0, ('head', 0, -.03, .10), see=.78, yaw=2, pitch=-4, lens=60, where=(.5, .44), sky=(.8, .9, 1))
    s.light(-40, 30, WARM, 34, .5)
    s.light(150, 30, (.75, .92, 1), 85, .5)
    s.light(-145, 15, (1, .75, .42), 60, .5)
    return s

@painting
def strafe_painting(p):
    p.sky((0, (.030, .062, .072)), (.55, (.26, .17, .085)), (1, (.06, .04, .025)))
    p.town(.40, .20, (.075, .084, .080))
    p.smoke((.13, .16, .15), .5, 2.5, stretch=(2, 1))
    p.glow(.74, .26, .30, (.95, .98, .92))
    p.rays(.74, .26, (.55, .60, .56), 60, .6, 3)
    p.town(.55, .24, (.030, .034, .033), count=9)
    p.smoke((.25, .175, .10), .7, 3, p.step(.4, .9, p.y), stretch=(2, 1))
    for y, v in ((.18, 1), (.47, .7), (.62, .9)):
        p.sparks(3, (2.6, 1.5, .5), (.0022, .0032), where=(-.1, .9, y - .04, y + .04), streak=(.16, -.035), bright=(v, v))
    p.put()
    p.smoke((.30, .28, .23), .35, 3, p.step(.62, 1, p.y), stretch=(2, 1))
    p.sparks(50, (1.6, 1.2, .7), (.0008, .0025), bright=(.2, .8))
    return p.finish()


# Grudge: in front of the wall where he keeps count.
@shot
def grudge_shot(Shot):
    s = Shot('grudge', 'rage_idle', .2, ('head', 0, -.03, .08), see=.82, yaw=6, pitch=-6, lens=58, where=(.47, .42), glow=.16, sky=(1, .75, .7))
    s.light(-30, 22, WARM, 44, .4)
    s.light(145, 20, (1, .22, .12), 80, .5)
    s.light(-145, 25, (1, .55, .35), 70, .5)
    return s

@painting
def grudge_painting(p):
    np, cv = __import__('numpy'), p.cv
    p.sky((0, (.050, .020, .018)), (1, (.020, .008, .008)))
    wall = p.noise(6, 6)
    p.im *= (.5 + wall)[..., None]
    p.glow(.5, .36, .50, (.20, .045, .030))
    m = np.zeros((p.n, p.n), np.float32)
    def scratch(x0, y0, x1, y1, w):
        q = [(int((x0 + (x1 - x0) * t + p.rng.normal(0, .0025)) * p.n), int((y0 + (y1 - y0) * t) * p.n)) for t in np.linspace(0, 1, 9)]
        for a, b in zip(q, q[1:]): cv.line(m, a, b, 1, max(1, int(w * p.n)), cv.LINE_AA)
    for row in range(5):
        x = -.02 + .05 * (row % 2)
        while x < 1:
            y, h = .03 + row * .175 + p.rng.normal(0, .006), .115
            for k in range(4): scratch(x + k * .030 + p.rng.normal(0, .003), y + p.rng.normal(0, .006), x + k * .030 + p.rng.normal(0, .006), y + h + p.rng.normal(0, .008), p.rng.uniform(.005, .009))
            scratch(x - .018, y + h * .75, x + .112, y + h * .22, .008)
            x += .185
    m *= p.step(.15, .45, p.noise(14, 4))
    p.cover(m * .9, (.42, .070, .042))
    p.add(p.blur(m, .012), (.05, .006, .003))
    p.smoke((.030, .008, .008), .8, 2.5, p.step(.35, .95, p.y))
    p.put()
    p.sparks(50, (2.4, .7, .15), (.001, .0035), streak=(.004, -.012))
    return p.finish()


# Tack: behind boards nailed up a moment ago, the sun through the gaps.
@shot
def tack_shot(Shot):
    s = Shot('tack/tack', 'Harvest_Swing', .18, ('head', 0, -.03, .10), see=.80, yaw=2, pitch=-3, lens=60, where=(.48, .42), sky=(1, .85, .65))
    s.held('tack/wpn_tool_splitter', 'socket_weapon_R')
    s.light(-25, 20, WARM, 55, .5)
    s.light(145, 25, GOLD, 170, .5)
    s.light(-145, 15, (1, .55, .25), 100, .5)
    s.put('tack/build_timber_wall', -1.75, -1.35, 1.9, 1.05, (0, 7, 12), 'boards', clip='Build', at=1)
    s.put('tack/build_timber_wall_window', 1.45, -1.40, 1.9, 1.05, (0, -5, -14), 'boards', clip='Build', at=1)
    s.light(-20, 40, WARM, 110, 1, 2.5, layer='boards', to=(0, 0, 1.8))
    s.light(175, 25, GOLD, 500, .8, 2.5, layer='boards', to=(0, 0, 1.8))
    return s

@painting
def tack_painting(p):
    p.sky((0, (.13, .13, .125)), (.45, (.52, .33, .15)), (.8, (.22, .10, .04)), (1, (.08, .035, .015)))
    p.glow(.55, .34, .26, (1.5, .95, .42))
    p.ridge(.50, .08, (.13, .075, .04))
    p.put('boards')
    p.rays(.55, .34, (.26, .15, .06), 50, .7, 2.2)
    p.smoke((.42, .25, .12), .5, 2.5, p.step(.4, .95, p.y), stretch=(2, 1))
    p.put()
    p.sparks(26, (1.7, 1.4, 1.0), (.0016, .0030), streak=(.022, -.016), bright=(.4, 1))
    p.sparks(90, (1.3, .85, .4), (.0008, .0028), bright=(.1, .7))
    return p.finish()


# Hask: the last man awake in the forest, and what looks over his shoulder.
@shot
def hask_shot(Shot):
    s = Shot('hask/hask', 'idle_aim', 0, ('head', 0, -.03, .10), see=.80, yaw=14, pitch=-3, lens=62, where=(.38, .52), sky=(.45, .7, .85), hide=('ClawArm', 'ClawArmFur'))
    s.held('hask/pistol', 'socket_pistol')
    s.held('hask/searchlight', 'socket_flashlight')
    s.light(-30, 12, WARM, 44, .4)
    s.light(150, 30, MOON, 90, .6)
    s.light(-150, 20, (.5, .9, .9), 60, .5)
    s.put('hask/hush', .46, -1.38, 1.5, 1.08, (0, 0, 14), 'wolf', clip='claw_left', at=.4)
    s.light(150, 50, MOON, 330, 1, 2.2, layer='wolf', to=(.3, .3, 1.1))
    s.light(-60, 20, (.5, .8, .9), 60, 1, 2.2, layer='wolf', to=(.3, .3, 1.1))
    return s

@painting
def hask_painting(p):
    np = __import__('numpy')
    p.sky((0, (.010, .022, .030)), (.6, (.028, .060, .068)), (1, (.004, .010, .012)))
    p.glow(.62, .22, .5, (.075, .15, .16))
    for depth, c in ((.035, (.030, .062, .070)), (.055, (.012, .027, .032))):        # trunks
        m = np.zeros((p.n, p.n), np.float32)
        for x in p.rng.uniform(-.05, 1.05, 9):
            lean, w = p.rng.normal(0, .05), p.rng.uniform(.4, 1) * depth
            m = np.maximum(m, 1 - p.step(w * .46, w * .54, np.abs(p.x - x - lean * (p.y - .5) + (p.noise(6, 3) - .5) * .02)))
        p.cover(m, c)
        p.smoke((.06, .125, .135), .45, 2, stretch=(2.5, 1))
    p.put('wolf', haze=(.03, .075, .085), haze_by=.2)
    p.smoke((.05, .105, .115), .6, 3, p.step(.45, .9, p.y), stretch=(3, 1))
    p.put()
    p.sparks(70, (.7, .95, 1), (.0008, .0025), bright=(.1, .5))
    return p.finish(exposure=1.15)


# Orsin: the hand he was dealt, and the deck that keeps everybody.
@shot
def orsin_shot(Shot):
    s = Shot('orsin/orsin', 'victory', .6, ('head', 0, -.03, .10), see=.84, yaw=4, pitch=-3, lens=62, where=(.5, .42), sky=(1, .85, .7))
    for model, x, y, z, a in (('ashmoth', .061, .006, -.014, 26), ('ember_writ', .031, .003, -.004, 13), ('bellwarden', 0, 0, 0, 0), ('mirror_grave', -.031, -.003, -.004, -13), ('briar_stag', -.061, -.006, -.014, -26)):
        s.held(f'orsin/{model}_card', 'socket_fan_l', (x, y, z), (0, a, 0), clip='hover')
    s.held('orsin/ninefold_blades_card', 'socket_card_r', clip='hover')
    s.light(-40, 30, WARM, 36, .4)
    s.light(145, 25, GOLD, 170, .5)
    s.light(-145, 20, (.35, .85, .6), 80, .5)
    import math
    cards = ['vhal', 'solenne', 'ossuary_regent', 'jaw_of_debts', 'long_winter', 'candle_shepherd', 'hanging_verdict', 'widow_lantern', 'borrowed_hour', 'inkhound', 'magpies_due', 'cathedral_stag']
    for i, c in enumerate(cards):
        a = 2 * math.pi * i / len(cards) + .2
        s.put(f'orsin/{c}_card', .02 + .53 * math.sin(a), .10 + .53 * math.cos(a), .75 + .1 * (i % 2), 1.25, (90, math.degrees(a) + 90, 0), 'cards', facing=True, clip='hover')
    s.light(-30, 40, WARM, 110, 1, 2, layer='cards', to=(0, .1, .8))
    s.light(120, 40, GOLD, 60, .5, 2, layer='cards', to=(0, .1, .8))
    return s

@painting
def orsin_painting(p):
    np = __import__('numpy')
    p.sky((0, (.010, .032, .024)), (.5, (.020, .060, .042)), (1, (.006, .014, .010)))
    p.im *= (.7 + .6 * p.noise(5, 6))[..., None]
    p.glow(.5, .34, .42, (.26, .145, .045))
    p.rays(.5, .34, (.20, .12, .04), 36, .75, 2.2, .1)
    d = np.hypot(p.x - .5, p.y - .34)
    for r, w in ((.275, .0016), (.290, .0032), (.452, .0016)): p.add(np.exp(-((d - r) / w) ** 2), (1.1, .74, .28))
    p.put('cards', bright=.8)
    p.smoke((.020, .045, .034), .6, 2.5, p.step(.45, .95, p.y))
    p.put()
    p.sparks(60, (1.8, 1.2, .45), (.0008, .003), bright=(.2, .9))
    return p.finish()


# Maud: the siege as she sees it, from behind her own pieces.
@shot
def maud_shot(Shot):
    s = Shot('maud/maud', 'idle', 0, ('head', 0, -.03, .10), see=.78, yaw=14, pitch=-4, lens=60, where=(.5, .40), sky=(.75, 1, .9))
    s.light(-25, 15, WARM, 40, .5)
    s.light(145, 30, (.62, 1, .82), 120, .5)
    s.light(-145, 20, (.85, .95, 1), 110, .5)
    s.put('maud/regnant', .95, -2.0, 3.6, .95, (0, 0, 5), 'pieces', clip='idle')
    s.put('maud/tower', -1.05, -1.15, 2.3, 1, (0, 0, 20), 'pieces', clip='idle')
    s.put('maud/marshal', -1.75, -1.2, 3.8, 1, (0, 0, 40), 'pieces', clip='idle')
    s.light(-25, 45, (.8, 1, .92), 260, 1, 3, layer='pieces', to=(0, .2, 2.6))
    s.light(170, 30, (.7, 1, .9), 520, 1, 3, layer='pieces', to=(0, .2, 2.6))
    return s

@painting
def maud_painting(p):
    np = __import__('numpy')
    p.sky((0, (.085, .135, .130)), (.52, (.30, .40, .36)), (.54, (.06, .10, .085)), (1, (.02, .035, .03)))
    p.glow(.40, .40, .40, (.28, .32, .26))
    z = .25 / np.maximum(p.y - .52, 1e-3)                           # a board to the horizon
    odd = (np.floor((p.x - .42) * z * 5) + np.floor(z * 5)) % 2
    p.add(odd * p.step(.53, .70, p.y), (.10, .17, .14))
    p.ridge(.50, .10, (.17, .24, .225), detail=4)
    p.put('pieces', haze=(.16, .235, .21), haze_by=.35)
    p.smoke((.24, .32, .29), .55, 2.5, p.step(.35, .9, p.y), stretch=(2.5, 1))
    p.put()
    p.sparks(130, (1, 1.1, 1.05), (.0010, .0035), streak=(-.004, .006), bright=(.2, .9))
    return p.finish()


# Ismene: in the middle of her web, with the thread she cut.
@shot
def ismene_shot(Shot):
    import math, random
    s = Shot('ismene/ismene', 'victory', .6, ('head', 0, -.03, .08), see=.84, yaw=6, pitch=-4, lens=60, where=(.48, .42), glow=.6, sky=(.8, .7, 1))
    s.held('ismene/selvage', 'blade', glow=1)
    s.light(-40, 30, (1, .92, .95), 36, .4)
    s.light(145, 25, (.72, .5, 1), 150, .5)
    s.light(-145, 20, (.95, .75, .85), 100, .5)
    r = random.Random(4)
    spokes = [(2 * math.pi * i / 17 + r.uniform(-.09, .09)) for i in range(17)]
    at = lambda a, d: (.12 + d * math.sin(a), .16 + d * math.cos(a), .9)
    for a in spokes: s.wire([at(a, .04), at(a, 1.6)], .0016, (.72, .55, 1), .9, 'web')
    for k in range(1, 13):
        ring = [k * .085 + r.uniform(-.012, .012) for _ in spokes]
        line = []
        for i, a in enumerate(spokes):
            b, d, e = spokes[(i + 1) % 17] + (2 * math.pi if i == 16 else 0), ring[i], ring[(i + 1) % 17]
            line += [at(a + (b - a) * t, (d + (e - d) * t) * (1 - .10 * math.sin(math.pi * t))) for t in (0, .25, .5, .75)]
        s.wire(line + line[:1], .0011, (.72, .55, 1), .7, 'web')
    return s

@painting
def ismene_painting(p):
    p.sky((0, (.022, .016, .040)), (.6, (.055, .038, .080)), (1, (.012, .008, .020)))
    p.disc(.56, .27, .25, (.60, .52, .66), (.30, .22, .38), spots=.30)
    p.glow(.56, .27, .55, (.11, .075, .16))
    p.smoke((.050, .034, .075), .8, 2.2, stretch=(2.4, 1))
    p.put('web')
    p.smoke((.075, .048, .105), .6, 2.5, p.step(.45, .95, p.y), stretch=(2, 1))
    p.put()
    p.sparks(50, (1.1, .8, 1.6), (.0008, .0028), bright=(.2, .8))
    return p.finish()


# Halden: the last one out, his flare in the smoke.
@shot
def halden_shot(Shot):
    s = Shot('halden/halden', 'Flare', .3, ('head', 0, -.03, .08), see=.86, yaw=6, pitch=-4, lens=60, where=(.44, .42), sky=(1, .85, .7))
    s.held('halden/flare', 'item')
    s.light(-20, 8, WARM, 46, .5)
    s.light(150, 20, (1, .42, .14), 90, .5)
    s.light(-145, 15, (1, .50, .18), 90, .5)
    s.light(75, 5, (.42, 1, .36), 34, .2, .7)
    s.put('env/gate', .15, -2.9, 4.2, 1.0, (0, 0, 6), 'house')
    s.put('knellwater/rafters_1_8p0_6p0', .3, -2.9, 3.0, .85, (0, 12, 70), 'house')
    s.light(180, -5, (1, .34, .08), 600, 1.5, 2.5, layer='house', to=(.2, .2, 4.4))
    s.light(-50, -20, (1, .5, .2), 90, 1.5, 3, layer='house', to=(.2, .2, 4))
    return s

@painting
def halden_painting(p):
    p.sky((0, (.10, .030, .013)), (.45, (.30, .075, .020)), (1, (.10, .03, .01)))
    p.glow(.50, .50, .34, (.62, .17, .03))
    p.smoke((.9, .30, .05), .6, 3.5, stretch=(1, 2.4), light=True, low=.5, high=.9)
    p.smoke((.10, .035, .015), .8, 3, stretch=(1, 1.6), low=.45)
    p.put('house', bright=.8, haze=(.16, .055, .018), haze_by=.3)
    p.smoke((.035, .022, .017), .95, 2.2, p.step(.55, .05, p.y), stretch=(1.6, 1), low=.3)
    p.glow(.78, .40, .16, (.55, 1.5, .42))
    p.smoke((.13, .16, .07), .5, 2.5, p.step(.45, .95, p.y), stretch=(2, 1))
    p.put()
    p.sparks(110, (2.6, 1.0, .22), (.0009, .0035), streak=(.004, -.010))
    return p.finish()


# Vorago: what came up from under the abbey, still full of lamps.
@shot
def vorago_shot(Shot):
    s = Shot('vorago/vorago', 'maw', .13, ('head', 0, -.30, .30), see=3.15, yaw=40, pitch=-7, lens=48, where=(.68, .44), glow=.75, sky=(1, .8, .55))
    s.light(-35, 30, WARM, 260, .8, 2.8)
    s.light(20, 25, WARM, 420, 1.2, 3.6)
    s.light(150, 30, GOLD, 330, .7, 2.2)
    s.light(-145, 20, (1, .5, .2), 170, .7, 2.2)
    s.bulb(0, -.15, .1, (1, .55, .18), 18, .15)
    s.put('knellwater/bell_3', 1.5, 1.6, 4.2, .42, (15, 20, 0), 'ruins')
    s.put('env/gate', -.4, -2.2, 6.5, 1.2, (0, 0, 38), 'ruins')
    s.light(165, 30, GOLD, 900, 1, 3, layer='ruins', to=(0, .5, 5))
    s.light(-30, 40, WARM, 260, 1, 3, layer='ruins', to=(0, .5, 4))
    return s

@painting
def vorago_painting(p):
    p.sky((0, (.11, .070, .034)), (.5, (.33, .20, .085)), (1, (.07, .036, .014)))
    p.glow(.55, .30, .45, (.55, .36, .14))
    p.put('ruins', haze=(.27, .165, .07), haze_by=.55)
    p.smoke((.36, .22, .095), .75, 2, stretch=(4, 1), warp=.35)
    p.smoke((.13, .075, .03), .5, 2.5, stretch=(5, 1), warp=.35)
    p.put()
    p.smoke((.40, .25, .11), .75, 2.5, p.step(.60, 1, p.y), stretch=(4, 1))
    p.sparks(260, (1.4, .9, .4), (.0007, .0022), streak=(.020, -.004), bright=(.1, .6))
    p.sparks(12, (2.4, 1.3, .4), (.003, .007), soft=.002)
    return p.finish()


# Pell: the drowned church, one chord from the end.
@shot
def pell_shot(Shot):
    s = Shot('pell/pell', 'idle', 0, ('head', 0, -.03, .08), see=.90, yaw=3, pitch=-3, lens=58, where=(.5, .42), sky=(.75, .9, 1))
    s.light(-35, 30, WARM, 40, .4)
    s.light(150, 35, (.6, .85, 1), 170, .5)
    s.light(-145, 25, (.55, .9, .95), 120, .5)
    s.put('knellwater/window_wall_130_6p6_8p2_0p9_1p9_1p3_4p0_0p1_0p93_0p55', -.1, -3.6, 5.5, .85, (0, 0, 0), 'church')
    s.light(-20, 30, (.5, .75, .85), 260, 1, 3, layer='church', to=(0, 0, 5))
    s.light(180, 20, (.7, .95, 1), 700, 1, 3, layer='church', to=(0, .4, 5.4))
    return s

@painting
def pell_painting(p):
    p.sky((0, (.26, .40, .43)), (.6, (.34, .47, .47)), (1, (.03, .055, .06)))
    p.put('church', blur=.009, haze=(.085, .14, .15), haze_by=.6)
    p.beam(.60, .0, 112, 16, (.34, .46, .47), 1.1)
    p.beam(.45, -.02, 78, 11, (.24, .34, .35), 1.0)
    p.smoke((.075, .125, .135), .7, 2.5, p.step(.35, .9, p.y), stretch=(2.5, 1))
    p.sparks(12, (1.8, 1.0, .38), (.007, .014), where=(0, 1, .45, .8), soft=.006, bright=(.3, .8))
    p.put()
    p.sparks(110, (.6, .8, .85), (.0008, .0014), streak=(-.003, .030), bright=(.15, .5))
    return p.finish()


# Phase: a door in the air that leads to where the light comes from.
@shot
def phase_shot(Shot):
    s = Shot('phase/phase', 'Rifle_Idle', 0, ('head', 0, -.02, .12), see=.98, yaw=4, pitch=-4, lens=60, where=(.48, .42), glow=.6, sky=(.8, .8, 1))
    s.held('phase/fallout', 'weapon', glow=1)
    s.light(-35, 30, (1, .95, .92), 34, .5)
    s.light(150, 15, (.74, .58, 1), 100, .5)
    s.light(-145, 10, (.6, .95, .55), 60, .5)
    return s

@painting
def phase_painting(p):
    np = __import__('numpy')
    p.sky((0, (.020, .018, .030)), (.6, (.045, .042, .055)), (1, (.016, .018, .018)))
    p.ridge(.55, .08, (.018, .017, .024), detail=3, seed_scale=8)
    x, y, r = .53, .40, .385
    dx, dy = p.x - x, p.y - y
    a = np.arctan2(dy, dx)
    d = np.hypot(dx, dy) / r + (p.noise(5, 5) - .5) * .035
    arm = .5 + .5 * np.sin(2 * a + 6.5 * np.log(d + .10) + 4 * (p.noise(3, 5, warp=.1) - .5))
    inside = 1 - p.step(.93, 1.0, d)
    p.cover(inside, (.018, .008, .040))
    p.add(inside * arm ** 2.5 * (.25 + .8 * d), (.40, .19, .72))
    p.add(inside * np.exp(-d * 3.2), (.30, .22, .50))
    for _ in range(70):                                                      # what falls towards the middle
        b, q = p.rng.uniform(0, 6.283), p.rng.uniform(.25, .92) * r
        p.cv.line(p.im, (int((x + q * np.cos(b)) * p.n), int((y + q * np.sin(b)) * p.n)), (int((x + q * .90 * np.cos(b + .07)) * p.n), int((y + q * .90 * np.sin(b + .07)) * p.n)), (1.0, .75, 1.5), max(1, p.n // 700), p.cv.LINE_AA)
    p.add(np.exp(-((d - 1) / .018) ** 2), (1.2, .70, 1.9)); p.add(np.exp(-np.abs(d - 1) / .10), (.10, .045, .22))
    p.smoke((.070, .105, .055), .7, 2.5, p.step(.55, 1, p.y), stretch=(2, 1))
    p.put()
    p.sparks(40, (1.0, .8, 1.4), (.001, .003), bright=(.3, .9))
    return p.finish(saturation=.98)


# Fulmar: above a world that is only a drawing, with the mail still aboard.
@shot
def fulmar_shot(Shot):
    s = Shot('fulmar/fulmar', 'idle', 0, (None, 0, 0, 1.05), see=1.9, yaw=32, pitch=9, lens=55, where=(.5, .42), roll=-14, sky=(.95, .95, 1), sky_strength=.4)
    s.light(-45, 45, WARM, 110, .6, 2.5)
    s.light(145, 20, GOLD, 170, .7, 2.5)
    s.light(-150, 15, (.7, .85, 1), 160, .7, 2.5)
    return s

@painting
def fulmar_painting(p):
    np = __import__('numpy')
    h = .50
    p.sky((0, (.10, .17, .22)), (.30, (.36, .36, .30)), (h, (.95, .60, .28)), (1, (.95, .60, .28)))
    p.glow(.68, h - .06, .22, (1.3, .85, .38))
    for y in (.13, .24, .34):                                                 # flat clouds, as if cut out of paper
        c = p.step(.52, .54, p.noise(3, 4, (3.4, .6)) * 1.0 - np.abs(p.y - y) * 3.2 + .10)
        p.cover(c * .55, (.95, .74, .52))
    z = .16 / np.maximum(p.y - h, 2e-3)                                       # the land is a map, down to the horizon
    big = np.clip(np.stack([(p.x - .5) * z * .55 + .5, z * .42], -1) % 1, 0, 1).astype(np.float32) * (p.n - 1)
    land = p.cv.remap(p.noise(4, 4, warp=.1), big[..., 0], big[..., 1], p.cv.INTER_LINEAR)
    ground = p.step(h - .001, h + .001, p.y)
    p.cover(ground, (.46, .335, .19))
    lines = np.abs((land * 13) % 1 - .5) / np.maximum(np.hypot(*np.gradient(land * 13)), 1e-4)
    p.cover(ground * (1 - p.step(.7, 1.9, lines * 1024 / p.n)) * p.step(h + .02, h + .12, p.y) * .75, (.13, .075, .045))
    p.cover(ground * p.step(.36, .33, land) * .5, (.20, .27, .27))
    p.cover(ground * p.step(h + .16, h, p.y), (.85, .54, .26))
    p.put()
    for _ in range(9):                                                        # letters
        x, y, k, a = p.rng.uniform(.02, .98), p.rng.uniform(.05, .85), p.rng.uniform(.012, .026), p.rng.uniform(0, 3.14)
        if p.shape[int(y * p.n), int(x * p.n)] > .1: continue
        c, s_ = np.cos(a), np.sin(a)
        q = np.array([(x + k * (u * c - v * s_ * .6), y + k * (u * s_ + v * c * .6)) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
        q = (q * p.n).astype(np.int32)
        im = np.ascontiguousarray(p.im); p.cv.fillConvexPoly(im, q, (.90, .82, .66), p.cv.LINE_AA)
        p.cv.polylines(im, [np.array([q[0], q.mean(0).astype(np.int32), q[1]])], False, (.35, .25, .16), max(1, p.n // 600), p.cv.LINE_AA); p.im = im
    return p.finish(foot=.45)


# Vesna Cull: one of a hundred, over the grave they came from. What is left of her looks up from its back.
@shot
def vesna_shot(Shot):
    s = Shot('vesna/vesna', 'idle', .25, (None, 0, .10, 1.19), see=1.16, yaw=24, pitch=33, lens=58, where=(.56, .50), roll=8, glow=.55, sky=(.55, .72, .85), sky_strength=.35)
    s.light(-40, 45, WARM, 75, .5, 2)
    s.light(140, 30, (.45, .70, 1), 150, .6, 2.2)
    s.light(-150, 10, (.55, 1, .30), 90, .6, 2.2)
    s.put('vesna/vesna', -.92, -.38, 1.9, 1, (0, 40, -14), 'swarm', glow=.7, clip='run', at=.13)
    s.put('vesna/vesna', 1.30, -.62, 2.2, 1, (0, -35, 18), 'swarm', glow=.7, clip='run', at=.31)
    s.put('vesna/vesna', -.10, .10, 4.2, 1, (0, 10, 5), 'swarm', glow=.7, clip='run', at=.52)
    s.light(150, 35, MOON, 420, 1, 3, layer='swarm', to=(0, .5, 2.2))
    s.light(-40, 20, WARM, 90, 1, 3, layer='swarm', to=(0, .5, 2.2))
    return s

@painting
def vesna_painting(p):
    np = __import__('numpy')
    p.sky((0, (.020, .045, .060)), (.45, (.085, .150, .140)), (.75, (.13, .14, .070)), (1, (.030, .034, .016)))
    p.disc(.77, .20, .115, (.95, 1.0, .84), spots=.4)
    p.glow(.77, .20, .42, (.20, .30, .25))
    p.smoke((.10, .15, .15), .7, 2.5, stretch=(2.4, 1))
    p.ridge(.56, .07, (.030, .046, .044))
    for x, top, w, lean in ((.10, .50, .045, .05), (.24, .56, .034, -.08), (.70, .53, .042, .03), (.90, .47, .050, -.05), (.52, .59, .026, .10)):      # stones and crosses, nobody has straightened them for years
        u, v = (p.x - x) - lean * (p.y - top), p.y - top
        stone = np.maximum(p.step(w + .003, w - .003, np.abs(u)) * p.step(0, .004, v), p.step(w + .003, w - .003, np.hypot(u, v)))
        if w > .044: stone = np.maximum(p.step(.013, .010, np.abs(u)) * p.step(-.17, -.166, v), p.step(.062, .058, np.abs(u)) * p.step(.013, .010, np.abs(v + .115)) * 1.) if x > .5 else stone
        p.cover(stone, (.018, .027, .025))
        p.add(stone * p.step(.0, w, u) * .5 * p.noise(12, 4), (.05, .08, .07))
    p.smoke((.16, .22, .17), .75, 2.2, p.step(.45, .80, p.y), stretch=(3, 1))
    p.put('swarm', blur=.0035, haze=(.07, .11, .10), haze_by=.35)
    p.sparks(16, (.9, 1.6, .25), (.002, .004), where=(0, 1, .05, .6), bright=(.4, 1.2))
    p.smoke((.10, .15, .08), .6, 2.5, p.step(.55, 1, p.y), stretch=(2, 1))
    p.put()
    p.sparks(70, (1.0, 1.5, .4), (.0008, .0028), bright=(.1, .7))
    p.sparks(9, (2.2, .5, .15), (.0012, .0026), where=(0, 1, .1, .7), bright=(.4, 1.1))
    p.smoke((.12, .17, .12), .45, 3, p.step(.70, 1, p.y), stretch=(2, 1))
    return p.finish(saturation=1.05)


# Paradox: between two hours. On his old side the bell tower stands in the flood, on his young side its clock still runs.
@shot
def paradox_shot(Shot):
    s = Shot('paradox/paradox', 'idle', .5, ('head', 0, -.02, .09), see=.92, yaw=-10, pitch=2, lens=66, where=(.50, .43), glow=1.6, sky=(.55, .68, 1), sky_strength=.30)
    s.light(-42, 32, WARM, 42, .5)
    s.light(48, 18, MOON, 26, .7)
    s.light(150, 28, (.60, .78, 1), 100, .5)
    s.light(-145, 22, GOLD, 105, .5)
    s.light(0, -30, WARM, 8, .9)
    return s

@painting
def paradox_painting(p):
    np = __import__('numpy')
    p.sky((0, (.030, .045, .090)), (.55, (.070, .085, .125)), (1, (.016, .018, .030)))
    left = p.step(.62, .38, p.x)
    p.add(left * .9, (.120, .070, .022))
    p.glow(.18, .34, .46, (.42, .25, .09))
    p.glow(.84, .30, .40, (.10, .19, .36))
    p.smoke((.09, .10, .13), .7, 2.4, stretch=(2.6, 1))
    # the dial of the tower, as large as the sky, whole on the left and drowned in fog on the right
    u, v = p.x - .5, p.y - .40
    r, a = np.hypot(u, v), np.arctan2(u, -v)
    near = lambda q, w: np.clip(1 - np.abs(q) / w, 0, 1)
    ring = near(r - .455, .006) + .7 * near(r - .372, .004)
    hour = np.abs((a / np.pi * 6 + .5) % 1 - .5) * np.pi / 6 * r
    minute = np.abs((a / np.pi * 30 + .5) % 1 - .5) * np.pi / 30 * r
    ring = np.maximum(ring, np.clip((.0085 - hour) / .003, 0, 1) * p.step(.380, .384, r) * p.step(.450, .446, r))
    ring = np.maximum(ring, np.clip((.0028 - minute) / .002, 0, 1) * p.step(.425, .428, r) * p.step(.450, .446, r))
    p.add(ring * (.30 + .70 * left), (.95, .62, .24))
    p.add(ring * (1 - left) * .55, (.30, .48, .85))
    p.smoke((.12, .13, .17), .55, 2.8, p.step(.45, .95, p.y), stretch=(3, 1))
    p.put()
    p.sparks(46, (1.9, 1.15, .40), (.0010, .0032), where=(0, .5, .1, .95), bright=(.2, .9))
    p.sparks(40, (.7, 1.1, 1.9), (.0010, .0030), where=(.5, 1, .1, .95), bright=(.2, .8))
    p.smoke((.07, .075, .10), .45, 3, p.step(.72, 1, p.y), stretch=(2.4, 1))
    return p.finish(saturation=1.04)


# Aldane: before the lake of Carcosa, where the stars are black and two suns go down behind the towers.
@shot
def aldane_shot(Shot):
    s = Shot('aldane/aldane', 'idle', .5, ('head', 0, -.10, .03), see=1.06, yaw=-20, pitch=-13, lens=50, where=(.50, .47), glow=.6, sky=(.80, .66, .42), sky_strength=.14)      # he bends down to whoever looks
    s.light(-38, 20, WARM, 42, .5)
    s.light(30, -28, (.86, .84, .80), 16, .7)
    s.light(150, 30, (1, .78, .36), 115, .5)
    s.light(-145, 22, (1, .70, .28), 95, .5)
    return s

@painting
def aldane_painting(p):
    np = __import__('numpy')
    p.sky((0, (.014, .018, .020)), (.42, (.060, .056, .036)), (.72, (.235, .150, .048)), (1, (.020, .016, .012)))
    p.smoke((.060, .052, .032), .8, 2.6, stretch=(3, 1))
    for x, y, r in ((.17, .27, .085), (.86, .39, .058)): p.glow(x, y, r * 3.4, (.44, .31, .12)); p.disc(x, y, r, (.95, .82, .50), spots=.35)
    x = p.x
    rng = np.random.default_rng(16)
    for u in np.concatenate([np.linspace(-.02, .36, 13), np.linspace(.64, 1.02, 13)]):      # what stands on the far shore: thin, crowded, and none of it straight
        u, top, w, lean = u + rng.uniform(-.01, .01), .74 - rng.uniform(.05, .34) * (1.25 - 1.4 * abs(abs(u - .5) - .36)), rng.uniform(.006, .014), rng.uniform(-.07, .07)
        c, down = (x - u) - lean * (p.y - .8), p.y - top; far = rng.uniform(0, 1)
        half = np.where(down < .075, down * w * 1.05 / .075, np.where(down < .088, w * 1.35, w * (.85 + .5 * np.clip(down - .09, 0, 1))))
        if rng.random() < .3: half = np.where(down < .05 + .02 * np.sin(c * 700), 0, half)                                                                # this one has lost its roof
        p.cover(p.step(half + .0015, half - .0015, np.abs(c)) * (down > 0), tuple(np.array((.024, .018, .012)) * (1 - far) + np.array((.075, .052, .022)) * far))
    p.smoke((.20, .135, .050), .8, 2.4, p.step(.54, .80, p.y), stretch=(4, 1))
    # the black star, right behind the crown
    u, v = x - .50, p.y - .27; r, a = np.hypot(u, v), np.arctan2(u, -v) + .10; k = np.abs(((a / np.pi * 4) % 1) - .5) * 2                # 1 at a point
    big = np.abs(((a / np.pi * 2) % 1) - .5) * 2; reach = .045 + .17 * k ** 5 + .19 * big ** 16
    p.glow(.50, .27, .40, (.20, .135, .045)); p.cover(p.step(1.03, .97, r / reach), (.006, .005, .008))
    p.put()
    p.sparks(26, (.012, .010, .012), (.0020, .0050), where=(0, 1, .05, .8), bright=(.5, 1))
    p.sparks(36, (1.1, .78, .32), (.0008, .0024), bright=(.1, .6))
    p.smoke((.12, .085, .038), .5, 3, p.step(.74, 1, p.y), stretch=(2.6, 1))
    return p.finish(saturation=.98)


# Vane: up in his tower among the other bells, at the hour when nobody should be ringing.
@shot
def vane_shot(Shot):
    s = Shot('vane/vane', 'idle', .2, ('head', 0, -.06, .05), see=.95, yaw=17, pitch=-9, lens=54, where=(.50, .45), glow=1.2, sky=(.62, .72, .74), sky_strength=.16)      # from a little below, where the split in the bell is
    s.light(38, 26, (1, .84, .62), 62, .5)
    s.light(10, -32, (.80, .74, .62), 15, .8)
    s.light(-145, 24, (.52, .74, .78), 120, .5)
    s.light(150, 20, (1, .62, .28), 85, .5)
    return s

@painting
def vane_painting(p):
    np = __import__('numpy')
    p.sky((0, (.010, .014, .016)), (.45, (.040, .058, .062)), (.78, (.110, .105, .080)), (1, (.018, .016, .013)))
    p.smoke((.050, .066, .068), .8, 2.4, stretch=(2.4, 1))
    p.glow(.20, .46, .42, (.20, .155, .085)); p.glow(.84, .30, .34, (.070, .100, .105))
    x, y = p.x, p.y
    def post(at, w, lean, c): d = np.abs(x - at - lean * (y - .5)); p.cover(p.step(w + .002, w - .002, d), c)
    def beam(at, w, lean, c): d = np.abs(y - at - lean * (x - .5)); p.cover(p.step(w + .002, w - .002, d), c)
    for a, b, l in ((.095, .012, .05), (.30, .006, -.02), (.72, .006, .03), (.925, .012, -.05)): post(a, b, l, (.030, .032, .029))          # the bell frame, far back in the haze
    def bell(cx, top, h, c, swing=0.):       # the curve of every bell: shoulders, waist, and the lip
        v = (y - top) / h; u = (x - cx - swing * (y - top)) / h; w = np.where(v < .10, .30 * np.sqrt(np.clip(v / .10, 0, 1)), .30 + .07 * v + .17 * np.clip((v - .42) / .58, 0, 1) ** 2.4)
        body = p.step(w + .012, w - .012, np.abs(u)) * (v > 0) * p.step(1.006, .994, v); shine = np.exp(-((u + .55 * w) / .07) ** 2) * .9 + np.exp(-((u - .8 * w) / .05) ** 2) * .35
        p.cover(body, c); p.cover(body * np.clip(shine, 0, 1) * .55, tuple(np.array(c) * 3.2)); p.cover(body * np.exp(-((v - .90) / .018) ** 2) * .6, tuple(np.array(c) * .35)); p.cover(p.step(.05, .035, np.hypot(u, v + .03)), c)
    beam(.095, .020, -.03, (.024, .022, .018)); beam(.30, .010, .04, (.027, .028, .025))
    bell(.155, .125, .30, (.030, .045, .039), .10); bell(.865, .105, .36, (.026, .038, .035), -.06); bell(.635, .10, .13, (.022, .029, .027)); bell(.36, .105, .11, (.022, .029, .027))
    p.smoke((.110, .100, .070), .6, 2.6, p.step(.46, .86, y), stretch=(3, 1))
    p.beam(.08, -.12, 62, 15, (.20, .155, .085), .8)
    p.put()
    p.sparks(90, (.62, .52, .34), (.0008, .0026), bright=(.1, .7))
    p.smoke((.055, .052, .042), .5, 3, p.step(.76, 1, y), stretch=(2.6, 1))
    return p.finish(saturation=.95)
