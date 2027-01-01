"""Makes the sounds and the music of Sexton Vane: the clapper, its chain, and six bells rung in changes.
The sounds are cut from recordings (assets/CREDITS.md), the music is calculated. Needs Python with numpy, scipy and soundfile, like tools/make_sounds.py:
  python tools/make_vane_sounds.py RECORDINGS assets/sounds [name ...]
How loud each one is: assets/sounds/sounds.json"""
import os, sys
from concurrent.futures import ProcessPoolExecutor
import numpy as np
import sound_kit as kit
from sound_kit import *

CHAIN, FOLEY, DRAG = 'SSE_Library_CHAINS/CHAINMvmt_Hitting', 'Red_Library_Foley_Props_4/R26-19', 'Red_Library_Metal/R16-33'
ANVIL, IRON, BARREL = 'SSE_Library_METAL/METLImpt_Blacksmith', 'SSE_Library_METAL/METLImpt_Metal hits', 'SSE_Library_METAL/METLImpt_Metal barrel'
ROCK = 'SSE_Library_ROCKS/ROCK'
LONG_BELL = 'Red_Library_Bells_Horns_Whistles/R04-45'
SWISH, TARP, CLOTH = 'Red_Library_Weapons_Swords/R26-31', 'Red_Library_Foley_Props_3/R24-18', 'Red_Library_Foley_Props_5/R27-32'
V2 = 'Red_Library_Voices_Men_2/'
recipes, LOOPS, STRIKES = {}, set(), {}
def recipe(f): recipes[f.__name__] = f; return f
def looped(f): LOOPS.add(f.__name__); return recipe(f)
def struck(by):
    def put(f): STRIKES[f.__name__] = by; return recipe(f)
    return put


# ---- iron --------------------------------------------------------------------------------------------------------------------------
def heavy(i, by=.62, length=.5): return bell(lp(pitch(cut(BARREL, (.15, 1.42, 2.69, 4.14, 5.45, 6.83)[i % 6], length * by, end=length * by * .6), by), 1900), 72, 7, 1.4)        # the weight
def iron(i, by=.5, length=1.1): return air(hp(pitch(cut(ANVIL, (21.16, 22.56, 18.58, 20.38, 1.59, 19.78)[i % 6], length * by, start=.0005, end=length * by * .75), by), 110), -14)      # a hundredweight of it rings low
def links(i, by=.9, length=.45): return air(hp(pitch(cut(CHAIN, (4.55, 9.16, 32.10, 35.36, 36.88, 44.53)[i % 6], length * by, end=length * by * .6), by), 350), -13)
def rattle(i, length=.5, by=.85): return hp(pitch(cut(FOLEY, (1.17, 3.76, 5.92, 10.39, 13.07)[i % 5], length * by, lead=.01, start=.006, end=length * by * .5), by), 400)
def stone(i, by=.9, length=.6): return sizzle(pitch(cut(ROCK, (.21, 2.64, 4.54, 6.66)[i % 4], length * by, end=length * by * .6), by), -12)
def sweep(at, length=.9, when=.18, by=.62): return lp(pitch(peak_at(SWISH, at, length * by, when * by), by), 5200)
def knell(at=.26, length=3.2, by=.8): return air(hp(fade(pitch(quiet(source(LONG_BELL)[n(at - .01):n(at - .01 + length * by)], 9), by), .002, length * .6), 55), -16)


@struck(2)
def clapper_strikes():                       # all of its weight: the blow, the iron, and something like a bell in it
    return [yard(mix((level(bite(heavy(i), 6)), 0), (level(iron(i, .46 + .02 * i)), -5, .002), (level(shape(stone(i, .8, .3), .02, .3)), -9), (level(shape(knell((.26, 4.88, 9.49, 14.11)[i], 1.3, 1.1), .05, 1.5)), -10, .004), (level(links(i, .8)), -13, .03)), -19) for i in range(4)]
@struck(1)
def clapper_hits(): return [yard(mix((level(bite(heavy(i + 2, .74, .4), 5)), 0), (level(shape(iron(i + 1, .6, .7), .02, .6)), -8, .002), (level(links(i + 2, 1, .3)), -12, .02)), -22) for i in range(4)]
@recipe
def clapper_grazes(): return [yard(mix((level(lp(shape(heavy(i + 1, .9, .25), .02, .2), 1100)), -2), (level(shape(iron(i + 3, .8, .3), .01, .22)), -9), (level(links(i + 1, 1.05, .25)), -6, .01)), -25) for i in range(3)]
@struck(1)
def clapper_on_stone(): return [yard(mix((level(stone(i)), -1), (level(bite(iron(i, .55), 5)), 0), (level(heavy(i + 3, .7, .4)), -4), (level(rattle(i, .5)), -12, .08)), -16) for i in range(4)]
@struck(1)
def clapper_on_wood(): return [yard(mix((level(bite(heavy(i, .95, .4), 7)), 0), (level(shape(iron(i + 2, .5, .5), .01, .35)), -11), (level(rattle(i + 2, .45)), -13, .07)), -21) for i in range(3)]
@struck(1)
def clapper_on_iron(): return [yard(mix((level(bite(iron(i + 1, .62, 1.3), 5)), 0), (level(air(hp(pitch(cut(IRON, (.57, 5.13, 12.81)[i], .6, end=.4), .72), 150), -14)), -5), (level(rattle(i, .5)), -13, .08)), -17) for i in range(3)]
@recipe
def clapper_thrown():                        # the chain runs out through his claw
    out = []
    for i in range(2):
        run = pitch(part(DRAG, (16.65, 4.44)[i], .5, .01, .2), 1.25); out.append(yard(mix((level(sweep((9.94, 15.68)[i], .9, .12, .7)), 0), (level(air(hp(run, 500), -14)), -5, .02), (level(links(i, 1.1, .35)), -6)), -21))
    return out
@recipe
def clapper_called(): return [yard(mix((level(links(i + 3, .85, .4)), 0), (level(air(hp(pitch(part(DRAG, (1.05, 3.66)[i], .8, .02, .4), 1.1), 300), -14)), -4, .05)), -21) for i in range(2)]
@recipe
def clapper_caught(): return [yard(mix((level(bite(shape(iron(i + 2, .7, .4), .02, .3), 4)), -3), (level(links(i, .9, .4)), 0), (level(heavy(i, 1., .22)), -5), (level(rattle(i, .4)), -8, .06)), -22) for i in range(3)]
@looped
def clapper_swings():                        # air around something heavy; louder and higher the faster it goes
    d = 4.0; x = lp(hp(part(TARP, 12.85, .7, .2, .3), 50), 900); r = np.random.default_rng(3); out = np.zeros(n(d + 1))
    for at in np.arange(0, d + .3, .16): p = pitch(x, r.uniform(.8, 1.05)); k = n(at); m = min(len(p), len(out) - k); out[k:k + m] += p[:m] * r.uniform(.6, 1)
    return [loop(mix((level(out), 0), (level(bp(r.standard_normal(len(out)), 90, 420)), -9)), 1.0)]
@looped
def chain_runs(): return [loop(level(hp(pitch(part(DRAG, 7.3, 2.9, .01, .01), .8), 250)), .5)]
@struck(2)
def anchor_sinks():
    return [yard(mix((level(stone(i, .7, .9)), 0), (level(bite(heavy(i, .5, .7), 5)), 0), (level(iron(i + 1, .42, 1.4)), -6, .003), (level(rattle(i, .6)), -10, .12), (level(links(i + 4, .75, .4)), -7, .20)), -16) for i in range(2)]
@recipe
def anchor_cast(): return [yard(mix((level(sweep((5.91, 11.9)[i], .7, .10, .75)), 0), (level(links(i + 1, 1., .3)), -6, .02)), -23) for i in range(2)]
@struck(0)
def anchor_slips():                          # the chain snaps free, and he with it
    return [yard(mix((level(bite(links(i + 2, .7, .5), 4)), 0), (level(stone(i + 2, 1.1, .4)), -6), (level(sweep((7.87, 13.81)[i], 1.0, .2, .6)), -3, .02), (level(rattle(i + 3, .5)), -9, .10)), -20) for i in range(2)]
@struck(1)
def weights_change():                        # both ends of one chain, pulled at once
    return [yard(mix((level(bite(links(i, .62, .6), 5)), 0), (level(heavy(i + 1, .6, .4)), -3, .01), (level(sweep((17.77, 9.94)[i], .8, .12, .8)), -5), (level(sweep((11.9, 5.91)[i], .8, .12, .58)), -6, .07), (level(shape(knell(9.49, 1.2, 1.35), .02, 1.0)), -15, .02)), -18) for i in range(2)]
@recipe
def clapper_rides(): return [yard(mix((level(links(i + 1, .7, .45)), -2), (level(sweep((13.81, 7.87)[i], 1.0, .16, .6)), 0, .01), (level(hp(part(CLOTH, (2.0, 6.0)[i], .6, .05, .35), 120)), -7, .05)), -22) for i in range(2)]
@struck(1)
def knell_begins(): return [yard(mix((level(knell(9.49, 4.2, .66)), 0), (level(shape(knell(.26, 3.4, 1.0), .1, 3)), -9, .003), (level(heavy(0, .5, .6)), -6), (level(rattle(1, .8, .8)), -15, .25)), -12, 1.6, .5, True)]
@struck(1)
def knell_tolls(): return [yard(mix((level(knell(t, 2.8, .8)), 0), (level(heavy(i, .55, .5)), -3), (level(iron(i, .5, .9)), -8)), -13, 1.4, .5, True) for i, t in enumerate((.26, 4.88, 14.11))]
@recipe
def knell_breaks():                          # a bell with a crack in it
    x = knell(4.88, 1.0, .74); t = np.arange(len(x)) / RATE
    return [yard(mix((level(drive(shape(x * (1 + .8 * np.sign(np.sin(2 * np.pi * 47 * t))), .03, .5), 3)), 0), (level(shape(iron(2, .6, .4), .01, .25)), -5), (level(rattle(4, .7)), -7, .08)), -18)]
@recipe
def knell_fades(): return [yard(fade(level(knell(14.11, 3.0, .62)), .25, 1.6), -12, 1.4, .5, True)]


# ---- himself: a big man whose head is inside a bell ----------------------------------------------------------------------------------
def inside(x):
    """Short echoes from bronze a hand's breadth from the mouth, and what the bell itself adds."""
    x = np.pad(x, (0, n(.35))); y = x.copy()
    for d, g in ((.0031, .55), (.0047, -.45), (.0073, .36), (.0112, .27)): k = n(d); z = y.copy(); z[k:] += g * y[:-k]; y = z
    for f, g in ((196, 5), (311, 6), (588, 7), (1180, 4)): y = bell(y, f, g, .12)
    t = np.arange(n(.4)) / RATE; ring = sum(np.sin(2 * np.pi * f * t) * np.exp(-t * b) for f, b in ((196, 9), (311, 11), (588, 15)))
    wet = fftconvolve(x, ring)[:len(x)]
    return mix((level(lp(y, 4200)), 0), (level(wet), -9))
def voice(name, at, length, by, when=.06): return air(hp(quiet(pitch(peak_at(name, at, length, when, .4, start=when * .8, end=length * .5), by)), 70), -18)
@recipe
def vane_hurt(): return [yard(inside(voice(name, t, d, by)), -24) for name, t, d, by in ((V2 + 'R26-08', 74.56, .36, .72), (V2 + 'R26-08', 57.40, .30, .70), (V2 + 'R26-08', 13.05, .32, .74), (V2 + 'R26-08', 108.84, .42, .76))]
@recipe
def vane_death(): return [yard(mix((inside(voice(V2 + 'R26-08', t, d, .66, .12)), 0), (level(knell(14.11, 2.4, .7)), -8, at), (level(heavy(1, .6, .5)), -3, at), (level(rattle(2, .7)), -11, at + .12)), -18, 1.1) for t, d, at in ((111.45, 1.1, 1.05), (45.27, .8, .95))]
@recipe
def step_vane():
    out = []
    for i, t in enumerate((.20, 1.5, 2.9, 4.2, 5.6, 7.0)):
        foot = bell(lp(pitch(cut('Red_Library_Footsteps_2/R10-53', t, .26, end=.14), .8), 2600), 95, 5); sand = sizzle(hp(cut('Red_Library_Footsteps_3/R11-13', .5 + .9 * i, .2), 500), -11)
        out.append(yard(fade(mix((level(foot), 0), (level(sand), -10, .006), (level(shape(rattle(i, .25), .04, .2)), -15 - 2 * (i % 2), .03)), .001, .08), -26))
    return out
@recipe
def vane_returns(): return [yard(mix((level(rattle(1, 1.0, .8)), -7), (level(heavy(0, .6, .5)), -2, .35), (level(knell(.26, 2.2, .9)), -5, .36), (level(links(3, .8)), -7, .40)), -16, 1.1)]


# ---- music: a ring of six bells in D minor. They ring Plain Bob Minor, as sextons do: every row is the six bells in another order, and never the same twice. -------
RNG = np.random.default_rng(1657)
BLOW = .205; ROW = 6 * BLOW; ROWS = 48; WHOLE = ROWS * ROW
BELLS = (74, 72, 69, 67, 65, 62)
def hertz(m): return 440 * 2 ** ((m - 69) / 12)
def times(s): return np.arange(int(s * RATE)) / RATE
def noise(s): return RNG.standard_normal(int(s * RATE))
def changes(rows):
    row, out = list(range(6)), []
    for i in range(rows):
        out.append(row[:]); k = i % 12
        if k == 11: row = [row[0], row[1], row[3], row[2], row[5], row[4]]        # the bob's lead end
        elif k % 2 == 0: row = [row[1], row[0], row[3], row[2], row[5], row[4]]
        else: row = [row[0], row[2], row[1], row[4], row[3], row[5]]
    return out
def bronze(s, hz, bright=1.):
    t = times(s); return sum(np.sin(2 * np.pi * hz * r * t + i) * g * np.exp(-t * b) for i, (r, g, b) in enumerate(((.5, .55, .9), (1, .8, 1.6), (1.19, .6, 1.9), (1.5, .25, 3), (2, 1., 2.6), (2.51, .35 * bright, 5), (3.01, .35 * bright, 6), (4.17, .25 * bright, 9), (5.43, .14 * bright, 14)))) * np.minimum(1, t / .0015) * np.minimum(1, (s - t) / .2)
def bowed(s, hz, soft=.09, players=4):
    t = times(s); out = np.zeros(len(t)); body = lambda f: .35 + np.exp(-((f - 300) / 200) ** 2) + .7 * np.exp(-((f - 900) / 420) ** 2)
    for _ in range(players):
        ph = 2 * np.pi * np.cumsum(hz * (1 + RNG.normal(0, .0028)) * (1 + .0045 * np.minimum(1, t / .35) * np.sin(2 * np.pi * RNG.uniform(4.6, 5.7) * t + RNG.uniform(0, 6)))) / RATE + RNG.uniform(0, 6)
        for h in range(1, min(22, int(5200 / hz)) + 1): out += np.sin(h * ph) / h ** 1.1 * body(h * hz)
    return level(out + 0.) * np.minimum(1, t / soft) ** .8 * np.minimum(1, (s - t) / .10).clip(0)
def plucked(s, hz):
    k = int(round(RATE / hz)); x = lp(noise(.3), 1900)[-k:]; x = level(np.tile(x - x.mean(), 40))[:k]; out = np.empty((int(s * RATE) // k + 1, k)); lose = .5 ** (1 / (hz * .55))
    for row in out: row[:] = x; x = lose * (.5 * x + .5 * np.roll(x, 1))
    y = out.reshape(-1)[:int(s * RATE)]; return level(y) * np.minimum(1, (s - times(s)[:len(y)]) / .05)
def drum(s, hz): t = times(s); return level(sum(np.sin(2 * np.pi * hz * (r * t + .25 * np.exp(-t * 30) / 30)) * g * np.exp(-t * (5 + 3 * i)) for i, (r, g) in enumerate(((1, 1), (1.5, .5), (1.99, .3)))) + .25 * np.exp(-t * 70) * lp(noise(s), 1500))
def choir(s, hz, voices=6):
    t = times(s); out = np.zeros(len(t))
    for _ in range(voices):
        ph = 2 * np.pi * np.cumsum(hz * (1 + RNG.normal(0, .003)) * (1 + .005 * np.sin(2 * np.pi * RNG.uniform(4.4, 5.6) * t + RNG.uniform(0, 6)))) / RATE + RNG.uniform(0, 6)
        for h in range(1, min(24, int(3600 / hz)) + 1): out += np.sin(h * ph) / h ** .8 * sum(np.exp(-((h * hz - F) / (90 + F * .10)) ** 2) * g for F, g in ((430, 1), (760, .55), (2400, .12)))
    return level(out) * np.minimum(1, t / .35) * np.minimum(1, (s - t) / .3).clip(0)
def tick(hz): t = times(.09); return level(np.sin(2 * np.pi * hz * t) * np.exp(-t * 75) + .5 * np.exp(-t * 260) * hp(noise(.09), 1500))      # a clock somewhere in the tower
CHORDS = 'Dm Dm Bb Bb Gm Gm Dm Am  Dm Dm F C Gm Bb Am Am  Bb Bb C C Dm Dm Am Am'.split()          # one for every two rows
TONES = dict(Dm=(38, 50, 53, 57), Bb=(34, 46, 53, 58), Gm=(31, 43, 50, 58), Am=(33, 45, 52, 60), F=(29, 41, 53, 57), C=(36, 48, 52, 55))
class Score:
    def __init__(s): s.sides = np.zeros((2, int(WHOLE * RATE)))
    def play(s, x, at, gain=0., side=0., late=.006):
        a = int((at + max(0, RNG.normal(0, late))) * RATE); where = (a + np.arange(len(x))) % s.sides.shape[1]          # what is left at the end goes on at the beginning
        for e, w in enumerate((np.cos((side + 1) * np.pi / 4), np.sin((side + 1) * np.pi / 4))): np.add.at(s.sides[e], where, x * db(gain) * w)
    def out(s, wet=.45, long_=3.2):
        got = []
        for e in range(2): t = times(long_); tail = bp(noise(long_), 120, 2800) * np.exp(-t * 6 / long_); k = s.sides.shape[1]; w = np.fft.irfft(np.fft.rfft(s.sides[e]) * np.fft.rfft(tail, k), k); got.append(s.sides[e] + wet * w / (np.abs(w).max() + 1e-9) * np.abs(s.sides[e]).max())
        return [np.stack(got, 1)]
def ring(m, gain, up=0, only=lambda r: True, bright=1., wide=.5):
    notes = [level(bronze(2.6, hertz(b + up), bright)) for b in BELLS]
    for r, row in enumerate(changes(ROWS)):
        if only(r): [m.play(notes[b], (r * 6 + i) * BLOW, gain - 2 * (i % 3 > 0), wide * (b - 2.5) / 2.5, .004) for i, b in enumerate(row)]
@looped
def theme_vane_calm():                       # the tower at night: a clock, one great bell, and the others far away
    m = Score(); great = level(bronze(7, hertz(38), .5)); a, b = tick(1150), tick(860)
    for r in range(0, ROWS, 4): m.play(great, r * ROW, -3)
    for r in range(ROWS): m.play(a, r * ROW, -16, -.5, .001); m.play(b, (r + .5) * ROW, -17, .5, .001)
    for i, c in enumerate(CHORDS): [m.play(bowed(2 * ROW + .4, hertz(t), .9, 3), i * 2 * ROW, -15 - 2 * k, -.4 + .4 * k) for k, t in enumerate(TONES[c][1:])]
    ring(m, -13, 0, lambda r: r // 6 % 2 == 1, .35)
    return m.out(.7, 4.2)
@looped
def theme_vane_pulse():                      # somebody is swinging it: left, right
    m = Score(); low_ = drum(1.0, 62)
    for i, c in enumerate(CHORDS):
        for r in (0, 1):
            at = (i * 2 + r) * ROW; m.play(plucked(1.3, hertz(TONES[c][0] + 12)), at, 0, -.25); m.play(plucked(.9, hertz(TONES[c][1 + r] )), at + 3 * BLOW, -4, .25)
            m.play(plucked(.5, hertz(TONES[c][2])), at + 2 * BLOW, -10, .1); m.play(plucked(.5, hertz(TONES[c][3])), at + 5 * BLOW, -10, -.1); m.play(low_, at, -7)
    return m.out(.3, 2.0)
@looped
def theme_vane_drive():
    m = Score(); big, small = drum(1.3, 55), drum(.7, 98)
    for i, c in enumerate(CHORDS):
        t = TONES[c]
        for k in range(12): m.play(bowed(.20, hertz(t[(1, 2, 3, 2, 3, 2)[k % 6]]), .012, 4), (i * 12 + k) * BLOW, -4 - 3 * (k % 3 > 0), .35)
        m.play(bowed(2 * ROW, hertz(t[0] + 12), .04, 4), i * 2 * ROW, -4, -.4)
        for r in (0, 1): at = (i * 2 + r) * ROW; m.play(big, at, -2); m.play(small, at + 3 * BLOW, -7, .2); m.play(small, at + 5 * BLOW, -12, .2)
    ring(m, -11, 0, lambda r: r >= 24, .8)
    return m.out(.3, 2.0)
@looped
def theme_vane_last():                       # the whole ring, and everybody below hears it
    m = Score(); big, great = drum(1.8, 46), level(bronze(5, hertz(38), .8))
    ring(m, -2, 0, bright=1.); ring(m, -10, 12, bright=.5, wide=.8)
    for i, c in enumerate(CHORDS):
        for k, t in enumerate(TONES[c][1:]): m.play(choir(2 * ROW + .3, hertz(t)), i * 2 * ROW, -7 - k, -.5 + .5 * k)
        m.play(choir(2 * ROW + .3, hertz(TONES[c][0] + 12)), i * 2 * ROW, -6)
        for r in (0, 1): at = (i * 2 + r) * ROW; m.play(big, at, -2); m.play(big, at + 3 * BLOW, -9)
        if i % 2 == 0: m.play(great, i * 2 * ROW, -2)
    return m.out(.4, 2.8)
@recipe
def triumph_vane():                          # rounds, from the highest to the lowest, and then all of them
    parts = [(level(bronze(3.2, hertz(b))), -3, i * .24) for i, b in enumerate(BELLS)] + [(level(bronze(3.4, hertz(b))), -2, 1.55 + i * .24) for i, b in enumerate((69, 74, 65, 72, 67))]
    parts += [(level(bronze(5, hertz(b))), -4, 3.0 + .012 * i) for i, b in enumerate((38, 50, 57, 62, 66, 74))] + [(choir(4.2, hertz(b)), -9, 3.0) for b in (50, 57, 62, 66)] + [(drum(1.8, 46), -1, 3.0), (drum(1.2, 62), -7, 1.5), (drum(1.2, 62), -5, 2.76)]
    return [yard(fade(mix(*parts), .001, 2.0), -9, 2.2, .5, True)]


def run(name):
    kit.RAW = os.environ['VOR_RECORDINGS']; kit._rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
    made = recipes[name]()
    for i, x in enumerate(made):
        on = name in LOOPS
        if not on: x = trim(x)
        if name in STRIKES: x = strike(x, STRIKES[name])
        x = finish(x, -18 if name.startswith('theme') else -24 if on else -16, looped=on)
        save(f'{sys.argv[2]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[2]}/{name}.ogg', x)
    return name, len(made)


if __name__ == '__main__':
    if len(sys.argv) < 3: raise SystemExit(__doc__)
    os.environ['VOR_RECORDINGS'] = sys.argv[1]; bad = 0
    with ProcessPoolExecutor() as pool:
        for name, job in [(name, pool.submit(run, name)) for name in sys.argv[3:] or list(recipes)]:
            try: print(*job.result(), flush=True)
            except BaseException as e: bad += 1; print('FAILED', name, repr(e)[:300])
    sys.exit(bad > 0)
