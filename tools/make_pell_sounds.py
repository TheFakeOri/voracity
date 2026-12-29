#!/usr/bin/env python3
"""Makes the sounds of Ambrose Pell and his band: python3 tools/make_pell_sounds.py assets/sounds [name ...]
Organ pipes, bones, a drowned choir and drums. All of it is calculated, except his voice, which is made from one that is in assets/sounds already.
The songs themselves are not recorded. They are files in assets/songs, and the game puts them together from the band_* sounds made here. A new song needs no
new sound. Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json. `--cues` prints the lines for it."""
import subprocess
import sys
import numpy as np
from scipy.signal import fftconvolve
import make_menu_sounds as calc
from make_menu_sounds import RATE, n, db, low, high, noise, times, halls, drum, metal, put, sweep, room

rng = calc.rng
KINDS = {'march': 'drowned_march', 'water': 'low_water', 'bones': 'loose_bones', 'great': 'unresolved'}        # and the abilities they belong to
KEYS_AT = range(57, 88, 3)                 # the pitches that the keys of a song are recorded at, 60 = middle C. The game bends them to what lies between
TONES = {t: i for i, t in enumerate(('c', 'cs', 'd', 'ds', 'e', 'f', 'fs', 'g', 'gs', 'a', 'as', 'b'))}
recipes, LOOPS, WIDE = {}, {'pell_leak'}, set()


def recipe(f): recipes[f.__name__] = f; return f
def level(x, to=1.0): return x / (np.abs(x).max() + 1e-9) * to
def hz(tone): return 440 * 2 ** ((tone - 69 if isinstance(tone, int) else TONES[tone[:-1]] + 12 * int(tone[-1]) - 57) / 12)


# ---- pipes
STOPS = {   # (times the tone, how loud, how fast the higher partials fall, how many of them, how much reed)
    'reed': [(1, 1.0, .85, 14, 1), (1, .55, 1.5, 8, 0), (2, .38, 1.4, 7, 0), (.5, .22, 1.8, 5, 0)],
    'flute': [(1, 1.0, 2.9, 5, 0), (2, .26, 3.0, 3, 0), (3, .07, 3.0, 2, 0), (.5, .20, 2.6, 3, 0)],
    'great': [(1, 1.0, 1.0, 14, .6), (.5, .62, 1.3, 10, 0), (2, .50, 1.25, 8, 0), (3, .22, 1.4, 5, 0), (4, .24, 1.4, 5, 0), (.25, .34, 1.6, 6, 0)],
}


def pipe(f, seconds, stops='reed', loop=False, trem=0.0):
    """One key held down. In a loop everything comes round again after `seconds`."""
    t, x = times(seconds), np.zeros(n(seconds))
    whole = (lambda v: round(v * seconds) / seconds) if loop else (lambda v: v)
    for i, (r, g, fall, count, reed) in enumerate(STOPS[stops]):
        for side in (-1, 1):                                   # two pipes for each stop, never quite in tune
            base, turn = f * r * (1 + side * (.0011 + .0006 * i)), rng.uniform(0, 6.28)
            for h in range(1, count + 1):
                if base * h > 9000: break
                loud = h ** -fall * (1 + 1.4 * reed * np.exp(-((base * h - 1250) / 700) ** 2))
                x += g * .5 * loud * np.sin(2 * np.pi * whole(base * h) * t + turn * h)
    if trem: x *= 1 + trem * np.sin(2 * np.pi * whole(5.6) * t)
    return x


def breath(f, seconds):
    """The wind that finds the edge of the pipe."""
    t = times(seconds)
    x = high(low(noise(seconds), min(9000, f * 6)), f * 1.4)
    return level(x * (np.exp(-t * 60) + .10 * np.exp(-t * 5)))


def shaped(x, attack, hold, release):
    t = np.arange(len(x)) / RATE
    return x * np.minimum(1, t / attack) * np.where(t < hold, 1, np.exp(-np.maximum(0, t - hold) * 6.9 / release))


def bar(f, seconds=.6, fall=9.0, hollow=.5):
    """A bone or a bar of wood that is struck, over a hollow."""
    t, x = times(seconds), 0
    for i, (r, g) in enumerate(((1, 1), (2.76, .42), (5.4, .22), (8.9, .10))): x = x + g * np.sin(2 * np.pi * f * r * t) * np.exp(-t * fall * (1 + 1.7 * i))
    knock = high(low(noise(seconds), 5200), 900) * np.exp(-t * 320)
    return level(x * np.minimum(1, t / .0008)) + hollow * level(knock)


def voices(f, seconds, loop=False, vowel=((430, 1.0), (820, .55), (2500, .12)), size=6):
    """Men far below, holding a tone."""
    t, x = times(seconds), np.zeros(n(seconds))
    whole = (lambda v: round(v * seconds) / seconds) if loop else (lambda v: v)
    for v in range(size):
        base, turn = f * (1 + (v - (size - 1) / 2) * .0035), rng.uniform(0, 6.28)
        wave = .010 * np.sin(2 * np.pi * whole(4.6 + .25 * v) * t + turn) * 5
        for h in range(1, 24):
            if base * h > 3600: break
            loud = sum(g * np.exp(-((base * h - c) / (110 + c * .10)) ** 2) for c, g in vowel) + .02
            x += loud / size * np.sin(2 * np.pi * whole(base * h) * t + h * (turn + wave))
    return x


# ---- what the keys sound like
def march_note(tone):
    f = hz(tone); s = .85
    return put([(shaped(pipe(f, s, 'reed'), .007, .26, .30), 0, 0), (breath(f, .2), -19, 0), (drum(130, 60, 12, .5, .3), -13, 0)])
def water_note(tone):
    f = hz(tone); s = 1.6; t = times(.5)
    drop = np.sin(2 * np.pi * np.cumsum(f * 2 * (1 + .35 * np.exp(-t * 60))) / RATE) * np.exp(-t * 14)
    return put([(shaped(pipe(f, s, 'flute', trem=.10), .012, .45, .90), 0, 0), (breath(f, .3), -22, 0), (drop, -13, 0)])
def bones_note(tone):
    f = hz(tone)
    return put([(bar(f, .7, 8.0), 0, 0), (shaped(pipe(f * 2, .35, 'flute'), .004, .05, .16), -9, 0), (bar(f * .5, .3, 20, .9), -10, .004)])
def great_note(tone):
    f = hz(tone); s = 1.3
    return put([(shaped(pipe(f, s, 'great'), .008, .34, .62), 0, 0), (breath(f, .25), -21, 0), (drum(110, 44, 7, .3, .5), -10, 0)])
for short, make in (('march', march_note), ('water', water_note), ('bones', bones_note), ('great', great_note)):
    for tone in KEYS_AT:
        recipes[f'pell_{short}_{tone}'] = lambda make=make, tone=tone, wet=.20 if short != 'great' else .30: [halls(make(tone), 1.3 if wet < .3 else 2.2, wet)]


# ---- the band. The game itself puts the music together from these, see assets/songs/bands.json: dry, one at a time, and in a loop what can be held
def loop(name):
    def keep(f): LOOPS.add(name); recipes[name] = f
    return keep
BAND = {'great': (range(29, 90, 4), lambda f: pipe(f, 1.5, 'great', True)), 'reed': (range(53, 86, 4), lambda f: pipe(f, 1.5, 'reed', True, .02)),
        'flute': (range(49, 90, 4), lambda f: pipe(f, 2.0, 'flute', True, .08)), 'choir': (range(45, 78, 4), lambda f: voices(f, 2.0, True))}
for stop, (tones, make) in BAND.items():
    for tone in tones: loop(f'band_{stop}_{tone}')(lambda make=make, tone=tone: [make(hz(tone))])
def one(name, make): recipes[f'band_{name}'] = lambda: [make()]
def snare(seconds=.16, tight=34.0):
    t = times(seconds); return level(high(low(noise(seconds), 7000), 700) * np.exp(-t * tight) + .8 * np.sin(2 * np.pi * 186 * t) * np.exp(-t * 40))
def tramp(seconds=.30):
    """Many wet boots, not quite together."""
    x = np.zeros(n(seconds + .1))
    for _ in range(9):
        t = times(.18); s = low(noise(.18), rng.uniform(500, 1500)) * np.exp(-t * rng.uniform(22, 40)); a = n(max(0, rng.normal(.02, .012))); x[a:a + len(s)] += s
    return level(x)
one('drum', lambda: drum(120, 50, 5, .4, .9))
one('boom', lambda: put([(drum(130, 38, 3.0, .7, 1.5), 0, 0), (level(low(noise(.5), 700) * np.exp(-times(.5) * 11)), -8, 0), (drum(210, 80, 16, .9, .25), -7, 0)]))
one('snare', snare)
one('tramp', tramp)
one('tick', lambda: bar(1480, .09, 60, 1.2))
one('wood', lambda: bar(1150, .12, 48, 1.4))
one('bone', lambda: bar(hz(72), .6, 9, .6))
one('shells', lambda: level(high(noise(.12), 4200) * np.exp(-times(.12) * 38) * (.6 + .4 * np.sin(2 * np.pi * 31 * times(.12)))))
one('bell', lambda: level(metal(hz(62), 2.6, 1.6, .7)))
one('anvil', lambda: put([(level(metal(620, .7, 8, .9)), -2, 0), (level(metal(391, .5, 10, .8)), -4, 0), (level(high(noise(.05), 3000) * np.exp(-times(.05) * 120)), -6, 0)]))
one('wash', lambda: level(low(high(noise(1.0), 1500), 6000) * np.sin(np.pi * times(1.0)) ** 2))
one('swell', lambda: level(high(low(noise(1.6), 6500), 400) * (times(1.6) / 1.6) ** 3 * np.minimum(1, (1.6 - times(1.6)) / .03)))
one('gong', lambda: level(metal(73.4, 3.6, 1.1, .85)))


# ---- blows, mistakes and everything else
def stab(tones_, seconds, kind='reed', hold=.12, fall=.25): return sum(shaped(pipe(hz(t), seconds, kind), .005, hold, fall) for t in tones_)
def wheeze(seconds, lo, hi):
    t = times(seconds); return level(low(high(noise(seconds), lo), hi) * (1 + .5 * np.sin(2 * np.pi * 23 * t)) * np.minimum(1, t / .01) * np.exp(-t * 9 / seconds * .6))
@recipe
def pell_blow_off(): return [put([(wheeze(.22, 300, 1500 + 100 * i), 0, 0), (shaped(pipe(hz('d3') * (1.03 + .02 * i), .2, 'reed'), .01, .04, .08), -9, .01), (bar(300, .1, 60, 1), -12, 0)]) for i in range(3)]
@recipe
def pell_blow_near(): return [halls(put([(stab(('d3', 'a3'), .5, 'reed', .08, .20) * (1 + .0 * i), 0, 0), (wheeze(.2, 400, 3000), -14, 0), (drum(140 + 6 * i, 60, 11, .5, .35), -5, 0)]), .9, .14) for i in range(3)]
@recipe
def pell_blow_sharp(): return [halls(put([(stab(c, .9, 'great', .14, .36), 0, 0), (stab(('d4', 'a4'), .5, 'reed', .06, .18), -5, 0), (drum(170, 44, 5, .7, .9), -1, 0), (level(metal(587, .9, 6, .8)), -20, 0), (wheeze(.35, 500, 5000), -15, 0)]), 1.6, .22) for c in (('d2', 'd3', 'f3', 'a3'), ('d2', 'a2', 'd3', 'f3'), ('d2', 'd3', 'a3', 'd4'))]
@recipe
def pell_sour(): return [put([(shaped(sum(pipe(f * (1 - .03 * times(.4)[-1]), .4, 'reed') for f in (190 + 13 * i, 203 + 13 * i, 287 + 9 * i)), .004, .10, .18), 0, 0), (bar(210, .15, 40, 1.5), -5, 0), (wheeze(.3, 300, 2200), -10, .02)]) for i in range(3)]
@recipe
def pell_silent_key(): return [put([(bar(420 + 40 * i, .10, 55, 1.6), 0, 0), (wheeze(.18, 250, 900), -12, 0)]) for i in range(3)]
@recipe
def pell_stop(): return [halls(put([(bar(230 + 20 * i, .22, 26, 1.8), -2, 0), (bar(340, .15, 40, 1.4), -7, .07), (level(low(high(noise(.5), 200), 1700) * (times(.5) / .5) ** 1.5 * np.minimum(1, (.5 - times(.5)) / .08)), -8, .05), (level(swell_(.45, hz('d3'))), -8, .06)]), 1.0, .15) for i in range(2)]
def swell_(seconds, f): t = times(seconds); return pipe(f, seconds, 'flute') * (t / seconds) ** 2 * np.minimum(1, (seconds - t) / .05)
@recipe
def pell_lance(): return [put([(level(low(high(noise(.3), 500), 3800) * np.exp(-((times(.3) - .05) / .06) ** 2)), 0, 0), (sweep(520 + 40 * i, 190, 14, .25), -9, 0)]) for i in range(3)]
@recipe
def pell_toll(): return [halls(put([(level(metal(196 + 6 * i, 1.6, 3.2, .8)), -3, 0), (drum(120, 46, 7, .5, .6), 0, 0), (level(low(noise(.5), 1200) * np.exp(-times(.5) * 12)), -6, .01)]), 1.2, .2) for i in range(2)]
@recipe
def pell_ring(): return [halls(put([(level(np.sin(2 * np.pi * np.cumsum(420 + 60 * i + 300 * times(.30)) / RATE) * np.exp(-times(.30) * 16)), -6, 0), (level(low(high(noise(.7), 300), 1800) * np.sin(np.pi * times(.7) / .7) ** 1.5), 0, 0)]), 1.4, .25) for i in range(3)]
@recipe
def pell_tide(): t = times(1.9); return [halls(put([(level(low(high(noise(1.9), 70), 2400) * np.minimum(1, t / .10) * np.exp(-t * 2.4)), 0, 0), (drum(90, 36, 3.4, .3, 1.4), -3, 0), (stab(('d3', 'a3', 'd4', 'f4'), 1.7, 'flute', .5, .8), -5, 0)]), 2.6, .32)]
@recipe
def pell_bone_lands(): return [put([(bar(rng.uniform(380, 520), .22, 24, 1.4), 0, 0), (bar(rng.uniform(600, 900), .16, 34, 1.2), -6, .045), (bar(rng.uniform(700, 1100), .12, 42, 1.0), -10, .10), (drum(120, 60, 16, .5, .25), -5, 0)]) for i in range(4)]
@recipe
def pell_bones_fall():
    out = []
    for i in range(2):
        parts = [(drum(150, 48, 6, .7, .7), 0, 0)]
        for k in range(16): parts.append((bar(rng.uniform(280, 1300), .25, rng.uniform(18, 40), 1.3), rng.uniform(-12, -3), .40 * rng.random() ** 1.6))
        out.append(halls(put(parts), .9, .15))
    return out
@recipe
def pell_step_off(): return [put([(level(low(high(noise(.34), 260), 2200) * np.exp(-((times(.34) - .11) / .07) ** 2)), 0, 0), (bar(180 + 15 * i, .12, 40, .8), -13, .02), (shaped(pipe(hz('a4'), .2, 'flute'), .02, .05, .08), -21, .03)]) for i in range(3)]
@recipe
def pell_burst(): return [halls(put([(drum(170, 58, 9, .9, .5), 0, 0), (stab(('d4', 'f4', 'a4'), .5, 'great', .05, .22), -4, 0), (wheeze(.3, 400, 4200), -8, 0)]), 1.0, .18) for i in range(2)]
@recipe
def pell_clang(): return [put([(level(metal(330 + 40 * i, .5, 9, .8)), -5, 0), (drum(180, 70, 14, 1.0, .3), 0, 0), (stab(('d3',), .22, 'reed', .02, .08), -12, 0)]) for i in range(3)]
@recipe
def pell_wall(): return [put([(level(metal(260 + 50 * i, .4, 12, .7)), -7, 0), (level(low(noise(.25), 1500) * np.exp(-times(.25) * 26)), 0, 0)]) for i in range(3)]
@recipe
def pell_rises():                          # the floor opens, and pipe after pipe comes up through it
    t = times(1.6); T = [(level(low(noise(1.6), 260) * np.minimum(1, t / .2) * np.minimum(1, (1.6 - t) / .5)), 0, 0), (drum(90, 34, 2.6, .8, 1.6), -1, 0)]
    for k in range(18): T.append((level(low(high(noise(.2), 200), 2600) * np.exp(-times(.2) * rng.uniform(18, 40))), rng.uniform(-14, -6), rng.uniform(.0, 1.1)))
    for k, tone in enumerate(('d2', 'a2', 'd3', 'f3', 'a3', 'd4')): s = 1.7 - .14 * k; T.append((shaped(pipe(hz(tone), s, 'great'), .15, s - .5, .45) * np.minimum(1, times(s) / (s * .6)), -7, .14 * k))
    return [halls(put(T), 2.8, .30)]
@recipe
def pell_sinks(): t = times(1.4); return [halls(put([(level(low(noise(1.4), 320) * np.minimum(1, t / .1) * np.exp(-t * 1.6)), 0, 0), (level(sum(pipe(f, 1.4, 'great') for f in (73.4, 110)) * np.exp(-t * 2.4)), -8, 0)]), 2.0, .25)]
@recipe
def pell_finale_march(): return [halls(put([(stab(('d2', 'd3', 'a3', 'd4', 'f4'), 1.6, 'great', .42, .70), 0, 0), (drum(150, 42, 3.4, .7, 1.3), -1, 0), (level(metal(293, 1.6, 3, .8)), -15, 0), (voices(hz('d3'), 1.2) * np.exp(-times(1.2) * 2.4), -8, 0)]), 2.2, .28)]
@recipe
def pell_unresolved():                      # the chord he was looking for: everything opens, and it ends in major
    c = ('d1', 'd2', 'a2', 'd3', 'fs3', 'a3', 'd4', 'fs4', 'a4')
    return [halls(put([(sum(shaped(pipe(hz(t), 4.2, 'great'), .010, 1.6, 2.2) * (1.4 if t in ('d1', 'd2') else 1) for t in c), 0, 0), (drum(140, 33, 1.6, .8, 2.6), -1, 0), (level(sum(voices(hz(t), 3.6) for t in ('d3', 'fs3', 'a3', 'd4')) * np.minimum(1, times(3.6) / .08) * np.exp(-times(3.6) * .9)), -5, 0), (level(metal(146.8, 3.6, 1.2, .9)), -11, 0), (level(low(noise(1.8), 900) * np.exp(-times(1.8) * 4)), -6, 0)]), 3.6, .34)]
@recipe
def pell_collapse():                        # the bellows are empty: every pipe sinks and lets go
    t = times(2.2); sink = np.cumsum(1 - .42 * np.minimum(1, t / 1.6) ** 1.5) / RATE
    x = sum(g * np.sin(2 * np.pi * hz(tone) * h * sink * (1 + .004 * k)) / h for k, (tone, g) in enumerate((('d3', 1), ('gs3', .8), ('a3', .8), ('ds4', .6))) for h in range(1, 9))
    return [halls(put([(level(x) * np.exp(-t * 1.5) * np.minimum(1, t / .01), 0, 0), (wheeze(1.9, 200, 2600), -3, .05), (drum(110, 40, 4, .6, .9), -2, 0), (bar(210, .2, 30, 1.6), -8, .02)]), 1.8, .24)]
@recipe
def pell_encore(): return [halls(put([(sum(shaped(pipe(hz(t), 1.8, 'great'), .02, .7, .8) for t in ('d2', 'a2', 'd3', 'a3', 'd4', 'fs4')), 0, 0), (level(metal(587, 1.8, 3, .8)), -10, 0), (drum(150, 42, 3.4, .8, 1.3), -1, 0), (level(high(low(noise(1.2), 7000), 600) * np.exp(-times(1.2) * 3)), -14, 0)]), 2.4, .28)]
@recipe
def pell_leak(): return [level(low(high(noise(2.0), 700), 3600) * (1 + .25 * np.sin(2 * np.pi * 7 * times(2.0))))]
@recipe
def pell_flawless(): return [halls(put([(sum(shaped(pipe(hz(t), 1.0, 'flute'), .01, .2, .6) for t in c), 0, 0), (level(metal(1174, 1.1, 4, .7)), -16, .02)]), 2.0, .34) for c in (('d5', 'fs5', 'a5'),)]
for k, c in enumerate((('d4', 'a4'), ('d4', 'f4', 'a4'), ('d4', 'f4', 'a4', 'd5'))): recipes[f'pell_stage_{k + 1}'] = lambda c=c: [halls(put([(sum(pipe(hz(t), .7, 'great') for t in c) * (times(.7) / .7) ** 1.6 * np.minimum(1, (.7 - times(.7)) / .10), 0, 0), (level(metal(587, .9, 5, .7)), -15, .55)]), 1.4, .25)]


def shipped(folder, name):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f'{folder}/{name}.ogg', '-f', 'f32le', '-ac', '1', '-ar', str(RATE), '-'], check=True, capture_output=True).stdout
    return np.frombuffer(raw, '<f4').astype(float)
def older(x, down):
    """An old, thin voice: lower, with more breath in it."""
    k = np.arange(0, len(x) - 1, down); y = np.interp(k, np.arange(len(x)), x); env = low(np.abs(y), 30)
    return level(level(high(y, 120)) + .22 * level(high(low(noise(len(y) / RATE)[:len(y)], 5200), 900) * env[:len(y)]))
@recipe
def pell_hurt(): return [older(shipped(sys.argv[1], f'orsin_hurt_{i}'), .90 + .015 * i) for i in (1, 2, 3, 4)]
@recipe
def pell_death(): return [put([(older(shipped(sys.argv[1], 'orsin_death_1'), .88), 0, 0), (level(sum(pipe(f, 1.8, 'reed') for f in (146.8, 155, 220)) * np.exp(-times(1.8) * 2.2)), -10, .5), (wheeze(1.6, 150, 900), -9, .5)])]


WIDE |= {'pell_collapse', 'pell_encore', 'pell_unresolved', 'pell_rises', 'pell_finale_march', 'pell_tide', 'pell_flawless'}


def save(path, name, x):
    """As loud as the other sounds of the game before sounds.json: -16 dB over the loudest tenth of a second. Loops keep their length to the sample."""
    x = high(x, 28)if name not in LOOPS else x
    if name not in LOOPS:
        heard = np.abs(x if x.ndim == 1 else x.max(1)) > np.abs(x).max() * db(-52); x = x[:np.nonzero(heard)[0][-1] + n(.02)]
    if x.ndim > 1 and not name in WIDE: x = x.mean(1)
    if name not in LOOPS: k = min(n(.03), len(x)); x[-k:] = (x[-k:].T * np.linspace(1, 0, k)).T
    m = x if x.ndim == 1 else x.mean(1); win = n(.1); loud = np.sqrt(np.convolve(m * m, np.ones(win) / win).max()); x = np.tanh(x * min(db(-13) / loud, 3 / np.abs(x).max()) * .9); x *= min(1, db(-1.5) / np.abs(x).max())
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1' if x.ndim == 1 else '2', '-i', '-', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', '-c:a', 'libvorbis', '-q:a', '3' if name.startswith('band_') else '4', path], input=(x * 32767).astype('<i2').tobytes(), check=True)


def cues():
    """The lines for sounds.json that follow from the lists above."""
    lines = []
    for short in KINDS:
        for t in KEYS_AT: lines.append(f'    "pell_{short}_{t}": {{"files": ["pell_{short}_{t}.ogg"], "volume": {dict(march=-9, water=-7, bones=-6, great=-9)[short]}, "vary": 0, "voices": 3, "reach": 16}},')
    for name in recipes:
        if name.startswith('band_'): lines.append(f'    "{name}": {{"files": ["{name}.ogg"], "vary": 0{", " + chr(34) + "loop" + chr(34) + ": true, " + chr(34) + "volume" + chr(34) + ": -13" if name in LOOPS else ""}, "reach": 14}},')
    lines.append('  "cues"')
    for short, song in KINDS.items():
        for t in KEYS_AT:
            lines.append(f'    "note.{song}_{t}": ["pell_{short}_{t}"],')
            lines.append(f'    "sharp.{song}_{t}": ["pell_{short}_{t}", {{"play": "pell_{short}_{t}", "pitch": 2, "volume": -9}}],')
        stop = dict(march='reed', water='flute', bones='flute', great='great')[short]
        for t in BAND[stop][0]: lines.append(f'    "sustain.{song}_{t}": ["band_{stop}_{t}"],')
    for name in recipes:
        if name.startswith('band_'): lines.append(f'    "band.{name[5:]}": ["{name}"],')
    print('\n'.join(lines))


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    if sys.argv[1] == '--cues': cues(); raise SystemExit
    for name in sys.argv[2:] or list(recipes):
        calc.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): save(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', name, x)
        print(name, len(made), round(len(made[0]) / RATE, 3))
