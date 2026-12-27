#!/usr/bin/env python3
"""Makes the sounds of Vorago: python3 tools/make_vorago_sounds.py assets/sounds [name ...]
A long body of scales on stone, bells that ring somewhere inside it, and a throat like a flooded cellar. All of it is calculated.
Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import sys
import numpy as np
import make_menu_sounds as calc
import make_maud_sounds as carved
import make_ismene_sounds as woven
from make_menu_sounds import n, low, high, noise, times, halls, drum, metal, put
from make_maud_sounds import level, wood, chips, swish

rng = calc.rng
RATE = calc.RATE
recipes = {}
loops = set()


def recipe(f): recipes[f.__name__] = f; return f
def loop(f): loops.add(f.__name__); return recipe(f)


def swell(x, rise, fall): t = np.linspace(0, 1, len(x)); return x * np.minimum(1, t / rise) ** 1.5 * np.minimum(1, (1 - t) / fall) ** 1.5


def drowned(hz, seconds, fall=3.0):
    """A bell under water: the upper notes are gone, and it wavers."""
    t = times(seconds); waver = 1 + .004 * np.sin(2 * np.pi * 4.3 * t + rng.uniform(0, 6))
    x = sum(a * np.sin(2 * np.pi * hz * k * np.cumsum(waver) / RATE + rng.uniform(0, 6)) * np.exp(-t * fall * d) for k, a, d in ((.5, .7, .6), (1, 1, 1), (1.19, .55, 1.4), (1.5, .35, 1.9), (2.0, .5, 2.4), (2.66, .16, 4)))
    return level(low(x, 2600) * np.minimum(1, t / .004))


def throat(seconds, hz, open_, rough=.6, wet=.4):
    """Air through a very large throat: a slow uneven pulse in two rooms. hz and open_ may change on the way: (from, to)."""
    t = times(seconds); q = t / seconds; jitter = low(noise(seconds), 24); jitter = jitter / (np.abs(jitter).max() + 1e-9)
    f = (hz[0] + (hz[1] - hz[0]) * q) * (1 + .16 * rough * jitter); phase = np.cumsum(f) / RATE
    saw = 2 * (phase % 1) - 1; saw = saw * (.65 + .35 * np.sin(np.pi * phase)) + rough * high(low(noise(seconds), 3800), 160) * (.4 + .6 * (phase % 1) ** 2)
    out = np.zeros_like(saw)                       # the rooms open while it goes on: a few fixed ones, faded one into the next
    for k in range(5):
        at = open_[0] + (open_[1] - open_[0]) * k / 4; w = np.maximum(0, 1 - np.abs(q * 4 - k)); out += w * (low(high(saw, at * .7), at * 1.35) + .5 * low(high(saw, at * 2.1), at * 3.1))
    return level(np.tanh(1.6 * level(out)) + wet * .3 * level(low(high(noise(seconds), 900), 5200)) * (.5 + .5 * jitter))


def scales(seconds, rate=60, tone=1700):
    """One plate after the other drags over stone."""
    x = np.zeros(n(seconds + .08)); at = 0.0
    while at < seconds:
        d = rng.uniform(.012, .030); f = tone * rng.uniform(.7, 1.5); s = low(high(noise(d), f * .6), f * 2) * np.exp(-times(d) * 90) + .25 * np.sin(2 * np.pi * f * .55 * times(d)) * np.exp(-times(d) * 160); a = n(at); x[a:a + len(s)] += s * rng.uniform(.3, 1); at += rng.exponential(1 / rate)
    return level(x)


def gulp(hz, seconds=.16): t = times(seconds); return level(np.sin(2 * np.pi * np.cumsum(hz * (1 + 1.3 * t / seconds)) / RATE) * np.sin(np.pi * np.minimum(1, t / seconds)) ** 1.5)


@recipe
def orb_eaten(): return [put([(gulp(170 + 12 * i, .11), -5, 0), (drowned(660 * r, .55, 9), -5, .035), (metal(1980 * r, .28, 16, .5), -21, .035)]) for i, r in enumerate((1, 1.125, 1.25, 1.5, 1.68))]
@recipe
def orb_feast(): return [halls(put([(gulp(92, .30), 0, 0), (gulp(70, .34), -2, .13), (drowned(220, 1.7, 2.4), -2, .12), (drowned(330, 1.5, 2.8), -5, .19), (drowned(440, 1.3, 3), -8, .27), (drum(70, 30, 6, .4, .6), -3, .12)]), 1.4, .16)]
@recipe
def windfall_out(): return [halls(put([(throat(.34, (95, 60), (300, 700), .8, .7), -4, 0), (swish(.30, 200, 2600, .55), -6, .05), (drowned(294, 1.5, 2.6), -3, .13), (drowned(441, 1.2, 3), -7, .17), (drum(90, 34, 7, .35, .7), -4, .13)]), 1.2, .14)]
@recipe
def scale_hit(): return [put([(scales(.16, 190, 2100 + 150 * i), -2, 0), (level(low(noise(.22), 420) * np.exp(-times(.22) * 26)), 0, 0), (wood(180 + 18 * i, .16, 34, 1.4), -5, .004), (swish(.18, 900, 3600, .25), -11, 0)]) for i in range(4)]
@recipe
def scale_clank(): return [put([(metal(720 + 110 * i, .30, 17, .9), -7, 0), (wood(420 + 45 * i, .10, 60, 1.6), -3, 0), (chips(.12, 7, 3600), -13, .006)]) for i in range(3)]
@recipe
def slither(): return [put([(swell(scales(.42, 70, 1100 + 80 * i), .35, .5), -3, 0), (swell(level(low(high(noise(.44), 140), 800)), .4, .5), -7, 0)]) for i in range(5)]
@recipe
def undertow_pull():                        # it breathes in, and everything goes with it
    d = 1.0; t = times(d); wind = swell(level(low(high(noise(d), 180), 1500)), .75, .16) + .5 * swell(level(low(high(noise(d), 1200), 4200)), .85, .10)
    return [halls(put([(level(wind), -1, 0), (swell(throat(d, (38, 62), (180, 620), .9, .3), .3, .15), -1, 0), (drowned(110, 1.7, 1.5), -4, 0), (drowned(164, 1.4, 1.9), -8, .10), (wood(120, .22, 26, 1.5), -1, .82), (scales(.15, 160, 1500), -10, .82)]), 1.3, .16)]
@recipe
def glowrun_on(): return [put([(swish(.46, 160, 3400, .35), -4, 0), (drowned(147, .9, 4), -5, 0), (swell(throat(.42, (55, 78), (260, 640), .7, .6), .2, .6), -5, 0)])]
@loop
def glowrun_burns():                        # scales as fast as they go, over a glow that beats
    d = 2.4; t = times(d); beat = .7 + .3 * np.sin(2 * np.pi * 5 * t / (d - .25) * round(d - .25))
    return [woven.around(level(level(scales(d, 130, 1500)[:n(d)]) * beat + .8 * level(low(high(noise(d), 90), 520)) + .35 * level(np.sin(2 * np.pi * 73 * t) + .5 * np.sin(2 * np.pi * 110 * t)) * beat))]
@recipe
def hood_shuts(): return [halls(put([(metal(330 * r, .55, 9, .9), -4, .09), (metal(520 * r, .35, 14, .9), -7, .05), (wood(150 * r, .20, 30, 1.6), -1, .10), (level(low(noise(.2), 380) * np.exp(-times(.2) * 24)), 0, .10), (drowned(196 * r, .9, 4), -6, .10)] + [(metal(900 + 170 * k, .10, 40, .8), -10, .022 * k) for k in range(5)]), .8, .10) for r in (1, 1.08)]
@recipe
def storm_breaks():                         # a long breath in, and then all of it at once
    d = 2.6; wind = level(low(high(noise(d), 120), 1400)); hiss = level(low(high(noise(d), 1500), 6500))
    return [halls(put([(swell(wind, .28, .6), 0, 0), (swell(hiss, .35, .6), -8, .1), (swell(throat(1.7, (34, 58), (160, 520), 1.0, .5), .3, .5), -1, .05), (drum(54, 22, 4, .5, .9), 0, .42), (drowned(73, 2.6, 1.0), -6, .42), (drowned(110, 2.2, 1.3), -10, .5)]), 1.6, .18)]
@loop
def storm_blows():
    d = 4.6; t = times(d); gust = low(noise(d), 1.6); gust = .62 + .38 * gust / (np.abs(gust).max() + 1e-9); howl = np.zeros(n(d))
    for hz in (210, 317, 452): f = low(noise(d), 1.2); f = hz * (1 + .16 * f / (np.abs(f).max() + 1e-9)); howl += np.sin(2 * np.pi * np.cumsum(f) / RATE) * (.4 + .6 * gust) * 210 / hz
    grains = high(low(noise(d), 8000), 2600) * (np.abs(low(noise(d), 40)) * 6 + .3)
    return [woven.around(level(level(low(high(noise(d), 90), 900)) * gust + .34 * level(low(high(noise(d), 900), 3600)) * gust ** 2 + .16 * level(howl) + .16 * level(grains)), .5)]
@recipe
def storm_grinds(): return [put([(swell(level(low(high(noise(.32), 900), 5200)), .12, .7), -2, 0), (scales(.22, 160, 1500 + 160 * i), -5, .01), (level(low(noise(.2), 340) * np.exp(-times(.2) * 22)), -2, 0)]) for i in range(3)]
@recipe
def vorago_hurt(): return [put([(swell(throat(.42 + .05 * i, (150 - 9 * i, 84), (900, 380), .9, .8), .06, .7), 0, 0), (drowned(196 - 12 * i, .7, 5), -12, .02)]) for i in range(4)]
@recipe
def vorago_death():                         # the bells come loose in it
    return [halls(put([(swell(throat(2.0, (120 - 10 * i, 26), (1000, 190), 1.0, .8), .05, .8), 0, 0), (drowned(110, 2.6, 1.2), -5, .55), (drowned(147, 2.2, 1.5), -7, .85), (drowned(98, 2.4, 1.2), -6, 1.2), (drum(60, 24, 4, .5, .8), -1, 1.05), (scales(.9, 90, 1000), -9, 1.05)]), 1.6, .2) for i in range(2)]
@recipe
def vorago_roar(): return [halls(put([(swell(throat(1.9, (46, 92), (240, 900), 1.0, .6), .25, .35), 0, 0), (drowned(82, 2.4, 1.1), -5, .3), (drowned(123, 2.0, 1.4), -9, .45)]), 1.6, .2)]


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = carved.rng = woven.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): (woven.save_loop if name in loops else carved.save)(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made), 'loop' if name in loops else '')
