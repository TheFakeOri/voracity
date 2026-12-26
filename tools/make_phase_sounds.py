"""Makes the sounds of Phase. All of them are calculated, only the voice is Halden's, heard through the radio of a helmet.
It needs nothing but Blender, whose Python brings numpy and something that writes .ogg files:
  blender -b --python tools/make_phase_sounds.py -- assets/sounds [name ...]
How loud each one is: assets/sounds/sounds.json"""
import os
import sys
import aud
import numpy as np

RATE = 48000
OUT, *ONLY = sys.argv[sys.argv.index('--') + 1:]
rng = np.random.default_rng(23)
recipes, loops = {}, set()


def recipe(f): recipes[f.__name__] = f; return f
def loop(f): loops.add(f.__name__); return recipe(f)
def db(x): return 10 ** (x / 20)
def times(s): return np.arange(int(s * RATE)) / RATE
def noise(s): return rng.standard_normal(int(s * RATE))


def band(x, lo=0, hi=24000, soft=.35):
    """Keeps what lies between lo and hi. The edges are soft, `soft` in octaves."""
    f = np.fft.rfftfreq(len(x), 1 / RATE) + 1e-6
    keep = 1 / (1 + (lo / f) ** (2 / soft)) if lo else np.ones_like(f)
    return np.fft.irfft(np.fft.rfft(x) * np.sqrt(keep / (1 + (f / hi) ** (2 / soft))), len(x))


def moving(x, tones, width=.7, parts=24):
    """A band that wanders: tones = its middle at the start, ..., at the end."""
    out, n = np.zeros(len(x)), len(x)
    at = np.linspace(0, n, parts)
    for i in range(parts):
        middle = np.exp(np.interp(i / (parts - 1), np.linspace(0, 1, len(tones)), np.log(tones)))
        out += band(x, middle * 2 ** -width, middle * 2 ** width) * np.clip(1 - np.abs(np.arange(n) - at[i]) / (n / (parts - 1)), 0, 1)
    return out


def tone(s, *hz, wobble=0, rate=7.0):
    """A sine that glides over these pitches."""
    t = times(s); f = np.exp(np.interp(t / s, np.linspace(0, 1, len(hz)), np.log(hz))) * (1 + wobble * np.sin(2 * np.pi * rate * t))
    return np.sin(2 * np.pi * np.cumsum(f) / RATE)


def fall(x, by, rise=.003): t = np.arange(len(x)) / RATE; return x * np.exp(-t * by) * np.minimum(1, t / rise)
def swell(x, power=2.0): return x * np.linspace(0, 1, len(x)) ** power
def level(x): return x / (np.abs(x).max() + 1e-9)


def put(layers, s=None):
    """[(sound, decibels, seconds until it starts)]"""
    n = max(int(at * RATE) + len(x) for x, _, at in layers); out = np.zeros(max(n, int((s or 0) * RATE)))
    for x, gain, at in layers: a = int(at * RATE); out[a:a + len(x)] += level(x) * db(gain)
    return out


def hall(x, s=1.2, wet=.25, dark=2600):
    """The room answers, a little different in each ear."""
    out = []
    for _ in range(2):
        tail = band(noise(s), 120, dark) * np.exp(-times(s) * 5.5 / s); n = len(x) + len(tail)
        w = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(tail, n), n); out.append(np.pad(x, (0, len(tail))) + wet * w / (np.abs(w).max() + 1e-9) * np.abs(x).max())
    return np.stack(out, 1)


def ticks(s, rate, tone_=4200):
    """A counter that has found something."""
    out = np.zeros(int(s * RATE)); click = fall(band(noise(.012), tone_ * .6, tone_ * 1.9), 520, .0002)
    for at in np.cumsum(rng.exponential(1 / rate, int(s * rate * 2))):
        a = int(at * RATE)
        if a + len(click) < len(out): out[a:a + len(click)] += click * rng.uniform(.4, 1)
    return out


def steel(s, base, by, off=(1, 1.41, 2.13, 2.92, 4.07)): return fall(sum(np.sin(2 * np.pi * base * r * times(s) + i) / (1 + i * .6) * np.exp(-times(s) * by * i * .5) for i, r in enumerate(off)), by, .0006)
def shimmer(s, hz, by): t = times(s); return fall(sum(np.sin(2 * np.pi * hz * r * t + 3 * np.sin(2 * np.pi * (5 + i) * t)) / (1 + i) for i, r in enumerate((1, 1.5, 2.01, 3.02, 4.5))), by, .01)


def around(x, cross=.4):
    """Goes round without a seam."""
    c = int(cross * RATE); w = np.sin(np.linspace(0, np.pi / 2, c)) ** 2; y = x[:-c].copy(); y[:c] = y[:c] * w + x[-c:] * (1 - w); return y


def shipped(name):
    x = aud.Sound.file(os.path.join(OUT, name + '.ogg')).resample(RATE, True).data(); return np.asarray(x, float).mean(1) if x.ndim > 1 else np.asarray(x, float)


@recipe
def fallout_shot():                         # a fat, soft launcher that coughs something out
    return [hall(put([(fall(tone(.34, 230 + 12 * i, 62), 13), 0, 0), (fall(band(noise(.22), 160, 1500), 24), -4, 0), (steel(.16, 610 + 35 * i, 34), -13, .012), (fall(band(noise(.30), 3200, 9000), 15, .02), -17, .02), (fall(tone(.14, 900, 300), 30), -14, .0)]), .5, .12) for i in range(4)]
@recipe
def cloud_bursts():                         # glass, and then what was inside
    return [hall(put([(fall(band(noise(.10), 2600, 12000), 60, .0005), -5, 0), (steel(.22, 2300 + 210 * i, 28), -14, 0), (fall(tone(.26, 170, 60), 17), -3, 0), (fall(moving(noise(1.1), (900, 3600, 1500)), 4.2, .05), -5, .02), (ticks(.9, 55) * np.exp(-times(.9) * 2.5), -12, .1)]), .7, .15) for i in range(3)]
@loop
def cloud_lies():                           # it simmers, and the counter keeps counting
    s = 4.4; t = times(s); return [around(put([(band(noise(s), 500, 2300) * (1 + .35 * np.sin(2 * np.pi * .7 * t)), -9, 0), (band(noise(s), 60, 190), -9, 0), (ticks(s, 15), -2, 0)], s))]
@recipe
def rad_bite(): return [put([(ticks(.10, 160, 3600), 0, 0), (fall(band(noise(.09), 1500, 6000), 45), -6, 0)]) for _ in range(3)]
@recipe
def rad_hit(): return [put([(fall(band(noise(.12), 400, 3500), 42, .0005), 0, 0), (fall(tone(.16, 210 - 12 * i, 80), 26), -2, 0), (ticks(.16, 90), -8, .02)]) for i in range(3)]
@recipe
def displacer_thrown(): return [hall(put([(fall(moving(noise(.45), (500, 2600, 1100)), 8, .03), -4, 0), (fall(tone(.42, 320, 760 + 40 * i, wobble=.06, rate=22), 8, .01), -6, 0), (steel(.08, 1700, 60), -14, 0)]), .6, .18) for i in range(2)]
@loop
def displacer_flies(): s = 1.9; return [around(put([(tone(s, 420, 420, wobble=.10, rate=11 / 1.5) + .5 * tone(s, 631, 631, wobble=.08, rate=17 / 1.5), -5, 0), (band(noise(s), 900, 2600), -14, 0)], s))]
@recipe
def all_gathered():                         # everything rushes in, stops dead, and the air closes over it
    out = []
    for i in range(2):
        pull = swell(moving(noise(.26), (300, 1200, 5200)), 2.6)
        out.append(hall(put([(pull, -5, 0), (swell(tone(.26, 90, 540), 2), -7, 0), (fall(tone(.7, 150 - 9 * i, 34), 7, .001), 0, .26), (fall(band(noise(.14), 300, 5000), 34, .0005), -5, .26), (shimmer(.9, 523 + 20 * i, 5), -13, .27)]), 1.2, .28))
    return out
@recipe
def portal_opens():                         # cloth that tears where there is no cloth, then a chord that stays
    out = []
    for i in range(2):
        rip = band(noise(.42), 900, 8000) * (np.abs(np.sin(2 * np.pi * np.cumsum(np.linspace(28, 95, int(.42 * RATE))) / RATE)) ** 3)
        out.append(hall(put([(swell(rip, .8), -7, 0), (swell(tone(.42, 70, 260), 1.5), -5, 0), (fall(tone(.8, 130, 52), 6, .002), -1, .40), (shimmer(1.3, 392 * (1 + .122 * i), 3), -9, .38), (fall(moving(noise(.8), (4200, 1200)), 5, .01), -13, .40)]), 1.5, .30))
    return out
@loop
def portal_stands(): s = 5.6; t = times(s); return [around(put([(tone(s, 65, 65) + .6 * tone(s, 98.3, 98.3) + .3 * tone(s, 196.4, 196.4, wobble=.004, rate=1), -4, 0), (moving(noise(s), (700, 1500, 800, 1900, 700)) * (1 + .4 * np.sin(2 * np.pi * 1.1 * t)), -13, 0)], s), .6)]
@recipe
def portal_closes(): return [hall(put([(swell(tone(.30, 420, 90), .5), -5, 0), (swell(moving(noise(.30), (3800, 500)), .8), -6, 0), (fall(tone(.3, 120, 50), 14), -2, .29)]), .8, .22)]
@recipe
def portal_passed(): return [hall(put([(fall(moving(noise(.34), (700 + 90 * i, 3400, 900)), 9, .02), -3, 0), (fall(tone(.30, 240, 520 + 40 * i, 200), 10, .01), -6, 0), (shimmer(.5, 784 + 30 * i, 9), -15, .04)]), .8, .24) for i in range(3)]
@recipe
def switch_drawn():                         # it charges, and tells you when
    return [put([(steel(.07, 1900, 70), -9, 0), (swell(tone(.30, 300, 1500), 1.2), -10, .03), (swell(band(noise(.30), 2500, 9000), 2), -20, .03), (fall(tone(.18, 1568, 1568), 20) + fall(tone(.18, 2352, 2352), 24), -9, .32), (steel(.06, 2500, 80), -10, .32)])]
@recipe
def switch_shot(): return [hall(put([(fall(tone(.28, 2600 + 160 * i, 240), 13, .0006), -3, 0), (fall(band(noise(.09), 1800, 12000), 55, .0003), -4, 0), (fall(tone(.20, 190, 58), 20), -2, 0), (fall(tone(.35, 1300, 520, wobble=.05, rate=40), 11), -12, .01)]), .7, .18) for i in range(3)]
@recipe
def places_changed():                       # one goes up, one goes down, and they meet in the middle
    return [hall(put([(swell(tone(.17, 260, 1500), .7), -6, 0), (fall(tone(.32, 1500, 240), 9), -6, .15), (fall(band(noise(.12), 700, 7000), 34, .0005), -5, .15), (fall(tone(.4, 130 + 8 * i, 46), 12), -1, .15), (shimmer(.7, 659 + 25 * i, 7), -13, .15)]), 1.0, .26) for i in range(2)]
@recipe
def slipstep(): return [hall(put([(swell(moving(noise(.09), (900, 4200)), 2), -7, 0), (fall(moving(noise(.30), (4600 + 300 * i, 900)), 11, .004), -3, .08), (fall(tone(.28, 700 + 50 * i, 170, wobble=.08, rate=31), 12), -9, .08)]), .6, .18) for i in range(3)]
@recipe
def mass_gathers():                         # the counter goes up until it is one single tone
    s = .72; run = np.zeros(int(s * RATE)); click = fall(band(noise(.010), 2600, 8000), 520, .0002); at = 0.0
    while at < s - .02: a = int(at * RATE); run[a:a + len(click)] += click; at += .055 * (1 - at / s) ** 1.4 + .0045
    return [put([(run, -6, 0), (swell(tone(s, 48, 150), 1.3), -2, 0), (swell(tone(s, 220, 880, wobble=.03, rate=16), 2.2), -10, 0), (swell(moving(noise(s), (300, 2800)), 2.2), -9, 0)])]
@recipe
def mass_leaves(): return [hall(put([(fall(tone(.9, 120, 32), 5, .002), 0, 0), (fall(band(noise(.4), 90, 1300), 11, .002), -4, 0), (fall(moving(noise(.7), (2600, 500)), 6), -9, 0), (steel(.3, 260, 14), -13, 0)]), 1.4, .25)]
@loop
def mass_flies(): s = 3.6; t = times(s); return [around(put([(tone(s, 54, 54) * (1 + .5 * np.sin(2 * np.pi * 5 * t)) + .5 * tone(s, 108.5, 108.5, wobble=.01, rate=5), 0, 0), (band(noise(s), 300, 1700) * (1 + .6 * np.sin(2 * np.pi * 5 * t + 1)), -10, 0), (ticks(s, 42), -9, 0), (tone(s, 311, 311, wobble=.05, rate=2.5), -19, 0)], s))]
@recipe
def mass_bursts():
    out = []
    for i in range(2):
        out.append(hall(put([(swell(moving(noise(.10), (400, 5000)), 3), -10, 0), (fall(tone(1.6, 105 - 6 * i, 24), 3.2, .001), 0, .09), (fall(band(noise(.9), 60, 900), 5, .001), -2, .09), (fall(band(noise(.25), 900, 11000), 17, .0004), -5, .09), (fall(moving(noise(1.5), (5200, 700)), 3, .03), -9, .12), (ticks(1.6, 60) * np.exp(-times(1.6) * 1.8), -13, .25), (shimmer(1.5, 196, 2.6), -16, .12)]), 2.0, .32, 2000))
    return out


def radio(x, base):
    """A voice in a sealed helmet: only the middle gets through, with something else humming along."""
    x = band(level(x), 380, 3300, .25); t = np.arange(len(x)) / RATE; e = np.convolve(np.abs(x), np.ones(480) / 480, 'same')
    y = np.tanh(3.2 * x) * .6 + x * np.sin(2 * np.pi * base * t) * .8 + band(rng.standard_normal(len(x)), 1200, 4000) * e * .22
    return put([(y, 0, .012), (steel(.02, 2700, 260), -26, 0), (fall(band(noise(.05), 1500, 4500), 60), -20, len(x) / RATE + .01)])


def slower(x, by): return np.interp(np.arange(0, len(x) - 1, by), np.arange(len(x)), x)
@recipe
def phase_hurt(): return [radio(slower(shipped(f'halden_hurt_{i + 1}'), 1.06), 62 + 7 * i) for i in range(4)]
@recipe
def phase_death(): return [put([(radio(slower(shipped(f'halden_death_{i + 1}'), .98), 55), 0, 0), (fall(tone(.9, 880, 110), 3.5, .02), -17, .35), (ticks(.8, 20), -16, .3)]) for i in range(2)]


def loudness(x):
    """Close to what an ear makes of it: the loud moments count, and the depths count less."""
    m = x if x.ndim == 1 else x.mean(1); y = band(m, 130, 12000, .8); k = min(len(y), int(.12 * RATE)); p = np.convolve(y * y, np.ones(k) / k, 'valid'); return 10 * np.log10(np.sort(p)[-max(1, len(p) // 5):].mean() + 1e-12)


for name, f in recipes.items():
    if ONLY and name not in ONLY: continue
    made = f()
    for i, x in enumerate(made):
        x = x if x.ndim == 2 else x[:, None]; x = x * db(-16 - loudness(x)); peak = np.abs(x).max(); x = np.tanh(x / .84 * 1.05) * .84 if peak > .84 else x
        if name not in loops:
            loud = np.nonzero(np.abs(x).max(1) > db(-56))[0][-1]; x = x[:loud + 1]; k = min(len(x), int(.04 * RATE)); x[-k:] *= np.linspace(1, 0, k)[:, None]
        file = os.path.join(OUT, name + ('.ogg' if len(made) == 1 else f'_{i + 1}.ogg'))
        aud.Sound.buffer(np.ascontiguousarray(x.astype(np.float32)), RATE).write(file, RATE, x.shape[1], aud.FORMAT_S16, aud.CONTAINER_OGG, aud.CODEC_VORBIS, 128000 if x.shape[1] == 2 else 80000)
        print(f'{os.path.basename(file):24} {len(x) / RATE:5.2f} s  peak {np.abs(x).max():.2f}')
