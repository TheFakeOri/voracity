#!/usr/bin/env python3
"""Makes the sounds of the edge of the safe area: python3 tools/make_hunger_sounds.py assets/sounds [name ...]
A jaw as wide as the arena that closes: a throat far below, stone that breaks and teeth that grind. All of it is calculated.
Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import sys
import numpy as np
import make_menu_sounds as calc
import make_maud_sounds as carved
import make_ismene_sounds as woven
import make_vorago_sounds as deep
from make_menu_sounds import n, low, high, noise, times, halls, drum, put
from make_maud_sounds import level, wood, chips
from make_vorago_sounds import throat, swell, scales

rng = calc.rng
recipes = {}
loops = set()


def recipe(f): recipes[f.__name__] = f; return f
def loop(f): loops.add(f.__name__); return recipe(f)


def crack(d=.25, tone=1400): return level(low(high(noise(d), tone * .5), tone * 3) * np.exp(-times(d) * 34) + .8 * low(noise(d), 260) * np.exp(-times(d) * 18))


@recipe
def hunger_closes():                        # it opens its mouth, and the ground gives way
    return [halls(put([(swell(throat(2.6, (30, 52), (140, 560), 1.0, .5), .35, .4), 0, 0), (drum(46, 20, 3.2, .5, .9), -1, .75), (drum(52, 24, 4, .4, .8), -5, 1.35)] + [(crack(.25, 900 + 170 * k), -7 - .5 * k, .75 + .11 * k + .02 * (k % 3)) for k in range(8)]), 1.6, .2)]
@loop
def hunger_gnaws():
    d = 5.2; t = times(d); slow = low(noise(d), 1.4); slow = .65 + .35 * slow / (np.abs(slow).max() + 1e-9)
    deep_ = level(throat(d, (33, 33), (170, 260), .8, .3)); grind = scales(d - .1, 34, 620)[:n(d)]; grind = np.pad(grind, (0, max(0, n(d) - len(grind))))
    chew = np.zeros(n(d + .5))
    for k in range(7): at = n(.2 + k * .72 + rng.uniform(-.08, .08)); c = crack(.3, rng.uniform(420, 900)); chew[at:at + len(c)] += c * rng.uniform(.5, 1)
    fire = high(low(noise(d), 5200), 1500) * (np.abs(low(noise(d), 30)) * 7 + .15)
    return [woven.around(level(deep_ * slow + .42 * level(grind) + .55 * level(chew[:n(d)]) + .16 * level(fire)), .5)]
@recipe
def hunger_bites(): return [put([(crack(.22, 1100 + 150 * i), 0, 0), (wood(120 + 14 * i, .16, 34, 1.5), -3, .005), (swell(throat(.34, (70 - 5 * i, 44), (420, 200), .8, .6), .08, .7), -6, .02), (crack(.16, 2100 - 200 * i), -8, .07)]) for i in range(3)]


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = carved.rng = woven.rng = deep.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): (woven.save_loop if name in loops else carved.save)(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made), 'loop' if name in loops else '')
