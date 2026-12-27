#!/usr/bin/env python3
"""Makes the sounds of Fulmar: python3 tools/make_fulmar_sounds.py assets/sounds [name ...]
A tired radial engine, four nose guns, rockets, the wind of a rolling ship, and a workshop somewhere outside the page. All of it is calculated.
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
def band(seconds, lo, hi): return level(low(high(noise(seconds), lo), hi))


def moving(x, lo, hi, steps=8):
    """The same noise through a filter that slides: lo and hi are (from, to)."""
    q = np.linspace(0, 1, len(x)) * (steps - 1); out = np.zeros_like(x)
    for k in range(steps):
        w = np.maximum(0, 1 - np.abs(q - k)); a = k / (steps - 1); out += w * low(high(x, lo[0] * (lo[1] / lo[0]) ** a), hi[0] * (hi[1] / hi[0]) ** a)
    return level(out)


def engine(seconds, rate, load=.6, cough=0.):
    """Seven cylinders, each with a voice of its own. rate: firings per second, a number or (from, to); cough: how many of them don't light."""
    a, b = rate if isinstance(rate, tuple) else (rate, rate); out = np.zeros(n(seconds + .2)); at, i = 0.0, 0; voice = rng.uniform(.78, 1.22, 7); loud = rng.uniform(.7, 1, 7)
    while at < seconds:
        r = a + (b - a) * at / seconds; k = i % 7
        if rng.random() >= cough:
            d = .055; t = times(d); f = 92 * voice[k]; p = (np.sin(2 * np.pi * f * t * (1 + .7 * np.exp(-t * 60))) * np.exp(-t * 52) + .42 * low(high(noise(d), 260), 1700 + 1500 * load) * np.exp(-t * 95)) * loud[k] * rng.uniform(.85, 1.1)
            j = n(at); p = p[:len(out) - j]; out[j:j + len(p)] += p
        at += 1 / r * rng.uniform(.985, 1.015); i += 1
    x = out[:n(seconds)]; return level(np.tanh(1.5 * level(x)) + .16 * level(high(low(x, 5200), 1500)))


def blast(seconds, deep=48, body=1., crack=1.):
    """A crack, a push of air, and a long dirty tail of fire and stones."""
    t = times(seconds); fire = moving(noise(seconds), (180, 45), (7000, 420)) * np.exp(-t * 3.2 / body) * np.minimum(1, t / .003); rumble = level(low(noise(seconds), 130)) * np.exp(-t * 2.4 / body) * np.minimum(1, t / .02)
    lumps = 1 + .8 * low(noise(seconds), 18) / (np.abs(low(noise(seconds), 18)).max() + 1e-9)
    return np.tanh(1.8 * put([(level(np.sin(2 * np.pi * np.cumsum(deep * (1 + 2.6 * np.exp(-t * 26))) / RATE) * np.exp(-t * 5.2 / body)), 0, 0), (level(fire) * lumps, -2, 0), (rumble, -4, .01), (high(noise(.03), 1800) * np.exp(-times(.03) * 190), -5 + 4 * (crack - 1), 0)]).mean(1))


def burn(seconds, lo=140, hi=2600): x = moving(noise(seconds), (lo * 2.2, lo), (hi * 1.6, hi * .5)); return level(x * (.75 + .25 * level(low(noise(seconds), 55)).clip(-2, 2)))
def ratchet(count, gap, tone=1500): return put([(metal(tone * rng.uniform(.9, 1.1), .06, 70, .9) + .8 * wood(tone * .4, .06, 110, 1.6)[:n(.06)], -2 + 2 * i / count, i * gap * (1 - .25 * i / count)) for i in range(count)]).mean(1)


@loop
def ship_engine(): d = 2.3; x = engine(d, 41, .45); return [woven.around(level(x + .22 * level(low(high(noise(d), 200), 900)) + .20 * level(np.sin(2 * np.pi * 20.5 * times(d)) * low(high(noise(d), 300), 1400))))]
@recipe
def nose_gun():
    out = []
    for i in range(6):
        t = times(.34); shot = np.tanh(3 * level(np.sin(2 * np.pi * np.cumsum(128 * (1 + 2.2 * np.exp(-t * 70))) / RATE) * np.exp(-t * 38))) + .9 * level(low(high(noise(.34), 700), 6800) * np.exp(-t * 62)) + .35 * level(low(noise(.34), 900) * np.exp(-t * 17))
        out.append(put([(shot, 0, 0), (shot[:n(.2)] * np.linspace(1, .2, n(.2)), -4, .016 + .003 * i), (metal(1850 + 90 * i, .10, 44, .8), -17, .03)]))
    return out
@recipe
def rocket_away(): return [put([(metal(210 + 20 * i, .22, 22, .9), -5, 0), (wood(150, .14, 40, 1.8), -3, 0), (swell(burn(.95, 150, 3600), .10, .8), 0, .05), (drum(86, 36, 6, .5, .5), -3, .05)]) for i in range(3)]
@loop
def rocket_flies(): d = 1.9; return [woven.around(level(burn(d, 170, 2300) + .5 * band(d, 70, 260) + .16 * level(np.sin(2 * np.pi * 148 * times(d)) * (1 + .3 * np.sin(2 * np.pi * 23 * times(d))))))]
@recipe
def rocket_bursts(): return [halls(put([(blast(1.1, 58 - 4 * i, .8), 0, 0), (chips(.6, 14, 2000), -17, .12)]), .9, .10) for i in range(3)]
@recipe
def rocket_boom():
    return [halls(put([(blast(2.3, 40 - 3 * i, 1.7, 1.4), 0, 0), (blast(1.3, 64, .9), -5, .07), (drum(44, 19, 3, .3, 1.2), -1, .02), (chips(1.3, 34, 1900), -16, .25), (swell(band(1.8, 60, 500), .05, .9), -7, .10)]), 1.8, .20) for i in range(2)]
@recipe
def cluster_burst(): return [halls(put([(blast(1.4, 52, 1.0, 1.4), 0, 0)] + [(swish(.16, 1400, 6500, .3), -9 - rng.uniform(0, 4), .03 + .022 * k) for k in range(8)] + [(metal(2400 * rng.uniform(.8, 1.3), .24, 18, .8), -19, .04 + .03 * k) for k in range(5)]), 1.1, .14) for i in range(2)]
@recipe
def swarm_away(): return [put([(swell(burn(.55, 260, 5200), .06, .8), -2 - abs(k - 2), .045 * k) for k in range(5)] + [(wood(260 + 40 * k, .08, 60, 1.6), -5, .045 * k) for k in range(5)]) for i in range(2)]
@recipe
def small_burst(): return [put([(blast(.62, 86 - 6 * i, .45), 0, 0)]) for i in range(4)]
@recipe
def splinter_hits(): return [put([(metal(1300 + 260 * i, .16, 30, .9), -7, 0), (level(low(noise(.12), 900) * np.exp(-times(.12) * 45)), 0, 0)]) for i in range(3)]
@recipe
def lance_gathers():
    d = .50; t = times(d); f = 180 * (1 + 3.6 * (t / d) ** 2); x = np.sin(2 * np.pi * np.cumsum(f) / RATE) + .5 * np.sin(4 * np.pi * np.cumsum(f) / RATE + 1) + .3 * np.sin(6.04 * np.pi * np.cumsum(f) / RATE)
    return [put([(level(x) * (t / d) ** 1.6, -2, 0), (swell(moving(noise(d), (300, 2400), (900, 9000)), .85, .06), -7, 0), (ratchet(3, .07, 900), -12, 0)])]
@recipe
def lance_burns():
    out = []
    for i in range(2):
        t = times(1.2); hum = sum(np.sin(2 * np.pi * h * (98 + 5 * i) * t * (1 - .10 * t)) / h for h in (1, 2, 3, 5, 8)) * np.exp(-t * 4)
        out.append(halls(put([(level(np.tanh(2 * hum)), -1, 0), (moving(noise(1.2), (1200, 200), (12000, 900)) * np.exp(-t * 6), -2, 0), (drum(100, 34, 5, .8, .6), 0, 0), (metal(660, 1.1, 5, .6), -14, 0)]), 1.2, .16))
    return out
@recipe
def burner_lit(): return [put([(drum(120, 40, 7, .6, .4), -1, 0), (swell(burn(.62, 180, 5200), .05, .75), 0, .0), (swell(engine(.6, (52, 86), 1.), .08, .6), -4, 0)]) for i in range(3)]
@recipe
def roll_begins(): return [halls(put([(swell(moving(noise(.9), (160, 700), (900, 5200)), .55, .35), 0, 0), (swell(engine(.9, (44, 88), 1.), .2, .4), -4, 0), (swish(.4, 300, 3600, .5), -5, .25)]), .9, .10)]
@loop
def roll_blows():                           # the gust comes round with every turn
    d = 2.05; t = times(d); turn = .5 + .5 * np.sin(2 * np.pi * 5 * t / (d - .25)); wind = level(low(high(noise(d), 130), 1300)) * (.45 + .75 * turn ** 2) + .55 * level(low(high(noise(d), 1200), 5600)) * turn ** 3
    howl = np.sin(2 * np.pi * np.cumsum(330 * (1 + .22 * turn)) / RATE) * turn ** 2; return [woven.around(level(level(wind) + .20 * level(howl) + .42 * engine(d, 66, .9)))]
@recipe
def wind_presses(): return [put([(swell(band(.34, 220, 3000), .10, .75), -2, 0), (level(low(noise(.22), 330) * np.exp(-times(.22) * 20)), 0, .03), (chips(.2, 6, 2100), -14, .05)]) for i in range(3)]
@recipe
def off_the_page():                         # the engine goes away, and the paper closes behind it
    d = 1.5; t = times(d) / d; paper = level(high(low(noise(d), 9000), 1500) * (np.abs(level(low(noise(d), 34))) ** 2.2)); far = engine(d, (62, 30), .8)
    return [halls(put([(low(far, 2200) * (1 - t) ** 1.7, 0, 0), (swell(moving(noise(d), (900, 110), (6500, 420)), .10, .8), -4, 0), (swell(paper, .12, .5), -6, .10), (metal(392, 1.6, 2.6, .4), -13, .22), (metal(294, 1.8, 2.2, .4), -15, .40)]), 2.0, .28)]
@recipe
def hangar_opens(): return [halls(put([(metal(147, 1.4, 3.4, .5), -5, 0), (wood(90, .3, 18, 1.4), -2, 0), (ratchet(6, .07, 1100), -10, .18), (metal(440, 1.6, 2.8, .35), -14, .10)]), 1.6, .25)]
@recipe
def part_fitted(): return [halls(put([(ratchet(9, .045, 1500), -4, 0), (metal(520, .5, 9, .9), -4, .42), (wood(170, .18, 34, 1.8), 0, .42), (metal(784, 1.2, 4, .4), -13, .46), (metal(1175, 1.2, 4, .4), -15, .54)]), 1.1, .16)]
@recipe
def guns_seize():                           # a clank, the engine chokes, and steam gets out for as long as it takes
    d = 2.6; t = times(d) / d
    return [put([(metal(196, .5, 9, .9), -3, 0), (wood(120, .2, 30, 1.6), -2, 0), (engine(.8, (44, 14), .9, .35) * np.linspace(1, .3, n(.8)), -4, .05), (swell(moving(noise(d), (2600, 1500), (9500, 5200)), .05, .8) * (1 - t) ** .7, -8, .06), (metal(330, .3, 14, .7), -12, .9), (metal(294, .3, 14, .7), -14, 1.5), (metal(262, .3, 14, .7), -16, 2.2)])]
@recipe
def guns_cooled(): return [put([(ratchet(3, .06, 1300), -4, 0), (metal(620, .5, 9, .8), -6, .17), (wood(210, .14, 36, 1.6), -2, .17)])]
@recipe
def coming_in():                            # from far above, straight down
    d = .95; t = times(d) / d; return [put([(engine(d, (48, 78), .9) * t ** 1.8, 0, 0), (moving(noise(d), (200, 420), (700, 4200)) * t ** 2, -4, 0), (level(np.sin(2 * np.pi * np.cumsum(620 - 230 * t) / RATE)) * t ** 2 * (1 - t) ** .3, -15, 0)])]
@recipe
def back_again(): return [halls(put([(drum(88, 34, 5, .5, .7), 0, 0), (swell(moving(noise(.8), (500, 120), (6000, 600)), .04, .85), -2, 0), (swell(engine(.9, (80, 42), .9), .03, .7), -3, .02), (metal(330, .7, 7, .6), -13, .02)]), 1.0, .14)]
@recipe
def fulmar_hurt(): return [put([(metal(180 + 26 * i, .34, 15, .9), -3, 0), (level(low(noise(.2), 420) * np.exp(-times(.2) * 26)), 0, 0), (swell(engine(.34, 34, .9, .35), .05, .5), -7, .05), (chips(.22, 5, 2900), -15, .03)]) for i in range(4)]
@recipe
def fulmar_death():                         # it splutters, falls, and the cowling rolls away
    return [halls(put([(blast(.9, 70, .6), -3, 0), (engine(.75, (46, 15), .9, .30) * np.linspace(1, .5, n(.75)), -2, .08), (moving(noise(.66), (300, 700), (1200, 3400)) * np.linspace(0, 1, n(.66)) ** 2, -8, 0), (blast(1.6, 44, 1.2, 1.3), 0, .62), (metal(130, 1.0, 5, .9), -4, .62), (metal(236, .7, 8, .9), -8, .90), (metal(310, .5, 10, .9), -12, 1.18), (chips(1.1, 26, 2200), -13, .70), (engine(.5, (12, 6), .6, .2), -10, 1.25)]), 1.6, .18)]


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = carved.rng = woven.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): (woven.save_loop if name in loops else carved.save)(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made), 'loop' if name in loops else '')
