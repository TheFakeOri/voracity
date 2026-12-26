#!/usr/bin/env python3
"""Makes the sounds of Tack's rift and his glider: python3 tools/make_rift_sounds.py assets/sounds [name ...]
All of it is calculated, no recording is involved. Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import subprocess
import sys
import numpy as np
import make_maud_sounds as kit
from make_maud_sounds import RATE, n, db, low, high, noise, times, halls, drum, metal, put, level, shine, swish, grit, chips

recipes = {}


def recipe(f): recipes[f.__name__] = f; return f


def flutter(seconds, beat, tone=1500, start=.0):
    """Canvas in the wind: it fills and slackens, never twice the same."""
    t = times(seconds); rng = kit.rng
    pace = low(noise(seconds), 3); pace = beat * (1 + .35 * pace / (np.abs(pace).max() + 1e-9))
    flap = np.abs(np.sin(np.pi * np.cumsum(pace) / RATE + rng.uniform(0, 3))) ** 5
    return level(low(high(noise(seconds), 130), tone) * (.12 + flap) * np.minimum(1, (t + start + 1e-3) / .03))


def pulled(seconds, lo, hi):
    """Air that is drawn into a hole: rises, and is cut off."""
    t = times(seconds) / seconds
    tone = np.sin(2 * np.pi * np.cumsum(lo + (hi - lo) * t ** 2.4) / RATE)
    return level((.45 * tone + level(low(high(noise(seconds), 160), 3800))) * t ** 2.2 * np.minimum(1, (1 - t) / .03))


@recipe
def rift_opens():                           # the ground is torn like cloth, and there is something behind it. .75 s until he is gone
    return [halls(put([(grit(.42, 2600, 60), -3, 0), (chips(.4, 26, 2100), -9, .02), (drum(130, 40, 5, .7, 1.2), -3, .02), (shine(233 + 14 * i, 1.6, 2.4), -8, .06), (shine(349 + 21 * i, 1.4, 2.8), -13, .16), (pulled(.72, 90, 420), -5, .03)]), 1.6, .26) for i in range(2)]
@recipe
def rift_takes(): return [halls(put([(drum(210, 44, 6, .5, 1.5), 0, 0), (swish(.34, 200, 5200, .2), -6, 0), (shine(466 + 30 * i, .8, 7), -13, 0)]), 1.2, .22) for i in range(2)]
@recipe
def rift_leaves():                          # out of it, high above, and the canopy snaps open
    return [halls(put([(shine(294 + 20 * i, .9, 5), -9, 0), (swish(.5, 140, 3000, .25), -4, 0), (drum(260, 95, 22, .22, 1.6), -1, .20), (flutter(.55, 15, 3000) * np.exp(-times(.55) * 5), -4, .20), (metal(840 + 50 * i, .35, 16, .5), -17, .23)]), 1.0, .14) for i in range(2)]
@recipe
def glider_flies():                         # a loop
    d, over = 4.6, .6
    t = times(d); gust = low(noise(d), 1.2); gust = .75 + .25 * gust / np.abs(gust).max()
    x = put([(level(low(high(noise(d), 190), 900) * gust), -4, 0), (level(high(low(noise(d), 4200), 1500) * gust ** 3), -17, 0), (flutter(d, 7.5, 1300, 1), -5, 0)])
    x = x.reshape(len(x), -1).mean(1)[:n(d)]
    k = n(over); a = np.linspace(0, 1, k)
    return [np.concatenate([x[-k:] * np.cos(a * np.pi / 2) + x[:k] * np.sin(a * np.pi / 2), x[k:-k]])]
@recipe
def glider_lands(): return [put([(drum(120, 52, 14, .4, 1.3), 0, 0), (grit(.25, 1700, 40), -9, .01), (flutter(.6, 12, 1700) * np.exp(-times(.6) * 5), -5, .03), (metal(610 + 60 * i, .3, 18, .5), -18, .05)]) for i in range(3)]


def save(path, x):
    """kit.save, but a loop keeps both its ends."""
    if not path.endswith('glider_flies.ogg'): return kit.save(path, x)
    x = x * db(-19) / np.sqrt((x * x).mean()); x = np.tanh(x)
    raw = (x * 32767).astype('<i2').tobytes()
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', '-c:a', 'libvorbis', '-q:a', '4', path], input=raw, check=True)


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        kit.calc.rng = kit.rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): save(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made))
