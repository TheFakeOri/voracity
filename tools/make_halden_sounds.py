#!/usr/bin/env python3
"""Makes the sounds of Halden Roe and his guns: python3 tools/make_halden_sounds.py assets/sounds [name ...]
The guns are recordings from assets/sounds, layered and tuned until each of the four has a voice of its own. What he carries, the ground under
him and the marks when he hits are calculated. Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import subprocess
import sys
import numpy as np
import make_menu_sounds as calc
import make_maud_sounds as carved
import make_ismene_sounds as strung
from make_menu_sounds import RATE, n, low, high, noise, times, halls, drum, metal, put, sweep
from make_maud_sounds import level, wood, chips, grit, swish, shipped
from make_ismene_sounds import around, tear, backwards

rng = calc.rng
recipes = {}
loops = set()                               # these go round without a seam


def recipe(f): recipes[f.__name__] = f; return f
def loop(f): loops.add(f.__name__); return recipe(f)


def take(name): return shipped(sys.argv[1], name)


def tuned(x, by):
    """Played faster or slower, like a tape."""
    return np.interp(np.arange(0, len(x) - 1, by), np.arange(len(x)), x)


def crack(seconds=.12, tone=9000, fall=70.0):
    """The bullet is faster than its own noise."""
    t = times(seconds); return level(high(low(noise(seconds), tone), 1600) * np.exp(-t * fall) * np.minimum(1, t / .0004))


def clack(base=1500, seconds=.10, fall=70.0):
    """Two pieces of steel that meet: short, hard, and off key."""
    t = times(seconds); x = sum(np.sin(2 * np.pi * base * r * t + rng.uniform(0, 6.28)) * np.exp(-t * fall * (1 + .4 * i)) / (1 + .5 * i) for i, r in enumerate((1, 1.37, 2.09, 2.74, 3.61)))
    return level(x + 1.4 * high(low(noise(seconds), 8000), 900) * np.exp(-t * fall * 2.6))


def air(seconds, lo, hi, fall): return level(high(low(noise(seconds), hi), lo) * np.exp(-times(seconds) * fall) * np.minimum(1, times(seconds) / .004))


@recipe
def levy_shot():                            # dry and low: steel that was filed by hand
    return [put([(tuned(take(f'longspan_shot_{i + 1}'), .90), -1, 0), (crack(.11, 7000, 60), -8, 0), (sweep(170, 58, 20, .22), -4, 0), (clack(1150 + 60 * i, .09, 60), -17, .045)]).mean(1) for i in range(5)]
@recipe
def cutpurse_shot():                        # small and quick, more bolt than bang
    return [put([(tuned(take(f'stitcher_shot_{i + 1}'), 1.13), -2, 0), (crack(.07, 9500, 95), -7, 0), (clack(1900 + 90 * i, .07, 85), -11, .022), (sweep(230, 95, 34, .12), -9, 0)]).mean(1) for i in range(5)]
@recipe
def doorman_shot():                         # a door that is kicked in
    return [put([(tuned(take(f'shotgun_{i + 1}'), .86), 0, 0), (sweep(120, 38, 9, .6), -1, 0), (air(.5, 200, 2400, 9), -10, .02)]).mean(1) for i in range(3)]
@recipe
def last_word_shot():                       # one, and then the whole valley answers
    return [halls(put([(tuned(take(f'awp_fire_{i + 1}'), .88), 0, 0), (crack(.18, 11000, 34), -3, 0), (sweep(150, 34, 6, .9), -3, 0)]).mean(1), 1.9, .22, 1900) for i in range(3)]
@recipe
def pump_racked(): return [put([(grit(.10, 3200, 60), -12, 0), (clack(820 + 40 * i, .12, 42), -3, .07), (grit(.09, 3600, 60), -12, .16), (clack(1040 + 50 * i, .12, 46), 0, .24), (wood(240, .10, 50, .8), -9, .245)]) for i in range(2)]
@recipe
def bolt_worked(): return [put([(clack(1500 + 60 * i, .07, 70), -5, 0), (grit(.12, 4200, 70), -13, .06), (clack(1050, .10, 50), -3, .17), (grit(.10, 4600, 70), -13, .33), (clack(1240 + 50 * i, .11, 48), 0, .43), (clack(1720, .06, 80), -6, .50)]) for i in range(2)]
@recipe
def scope_up(): return [put([(tear(.09, 1400, 60), -9, 0), (clack(2300 + 160 * i, .05, 95), -9, .07)]) for i in range(2)]
@recipe
def stake_driven(): return [put([(metal(196 + 12 * i, .7, 8, .8), -7, 0), (drum(130, 46, 13, .7, .4), 0, 0), (grit(.22, 2300, 40), -7, .01), (chips(.25, 9, 2600), -13, .03), (clack(900, .1, 45), -8, 0)]) for i in range(2)]
@recipe
def stake_listens():                        # it opens, and asks the ground a question
    ping = lambda hz: level(np.sin(2 * np.pi * hz * times(1.1)) * np.exp(-times(1.1) * 5.2) * np.minimum(1, times(1.1) / .003) + .3 * np.sin(2 * np.pi * hz * 2.01 * times(1.1)) * np.exp(-times(1.1) * 11))
    return [halls(put([(clack(1900, .06, 80), -10, 0), (clack(2150, .06, 80), -11, .08), (ping(622), -4, .22), (ping(622), -13, .60), (sweep(90, 62, 6, .5), -9, .22)]), 1.5, .30, 1800)]
@loop
def stake_hums():                           # a head that turns, and a pulse every other second
    d = 4.8; t = times(d); x = .20 * level(low(high(noise(d), 160), 620)) + .16 * np.sin(2 * np.pi * 118 * t) * (.7 + .3 * np.sin(2 * np.pi * .42 * t))
    for at in (.5, 2.5):
        k = n(at); s = np.sin(2 * np.pi * 622 * times(1.2)) * np.exp(-times(1.2) * 6) * np.minimum(1, times(1.2) / .004); x[k:k + len(s)] += .55 * s
    return [around(x)]
@recipe
def stake_dies(): return [put([(metal(880, .5, 13, .85), -6, 0), (chips(.35, 14, 4200), -4, .01), (tear(.30, 5200, 60), -9, .03), (level(np.sin(2 * np.pi * np.cumsum(622 * np.exp(-times(.6) * 3.4)) / RATE) * np.exp(-times(.6) * 5)), -8, .02)])]
@recipe
def needle_in(): return [put([(clack(2600 + 200 * i, .05, 110), -4, 0), (drum(190, 90, 26, .5, .15), -5, .012), (air(.34, 2600, 9000, 9), -7, .03), (clack(1700, .05, 90), -11, .34)]) for i in range(2)]
@recipe
def heart_races():                          # two beats, then faster
    beat = lambda g: put([(drum(86, 40, 15, .2, .3), g, 0), (drum(74, 38, 17, .15, .3), g - 4, .13)])
    return [put([(beat(0), 0, 0), (beat(0), -1, .52), (beat(0), -2, .94), (beat(0), -4, 1.30)])]
@recipe
def heart_slows():
    beat = lambda: put([(drum(66, 32, 10, .1, .5), 0, 0), (drum(56, 30, 11, .1, .5), -4, .2)])
    return [put([(beat(), 0, 0), (beat(), -2, .95), (level(low(noise(1.5), 380) * np.hanning(n(1.5))), -14, 0)])]
@recipe
def cores_in(): return [put([(grit(.08, 3800, 70), -12, 0), (clack(760 + 40 * i, .13, 36), 0, .05), (metal(415, .8, 6, .85), -9, .05), (air(.55, 3200, 10000, 6), -13, .10), (level(np.sin(2 * np.pi * np.cumsum(180 + 900 * times(.45)) / RATE) * np.hanning(n(.45))), -17, .08)]) for i in range(2)]
@recipe
def ground_slid(): return [put([(grit(.46, 1900, 34), 0, 0), (tear(.36, 1700, 90), -8, .02), (drum(110, 50, 18, .5, .25), -5, 0), (chips(.4, 10, 2200), -15, .08)]) for i in range(3)]
@recipe
def flare_struck(): return [put([(clack(1400, .06, 80), -7, 0), (tear(.10, 4800, 260), -5, .05), (air(1.1, 700, 7500, 3.2), 0, .12), (drum(150, 60, 14, .9, .35), -6, .12), (swish(.35, 300, 3800, .5), -10, .10)])]
@loop
def flare_burns():                          # magnesium: it spits
    d = 3.0; t = times(d); x = level(high(low(noise(d), 7800), 900)) * (.55 + .45 * np.clip(low(np.abs(noise(d)), 14) * 6, 0, 1)) + .35 * level(low(noise(d), 260))
    for _ in range(26):
        k = n(rng.uniform(0, d - .06)); s = crack(.04, 9000, 120) * rng.uniform(.2, .8); x[k:k + len(s)] += s
    return [around(level(x))]
@recipe
def way_found():                            # all four guns are full again, and a door shuts behind him
    return [halls(put([(clack(1500, .08, 60), -9, 0), (clack(980, .11, 48), -6, .13), (clack(1680, .08, 60), -8, .24), (clack(860, .13, 38), -3, .38), (drum(96, 38, 5, .5, 1.1), 0, .40), (metal(131, 1.8, 2.6, .6), -11, .40), (swish(.7, 200, 3600, .6), -7, .0)]), 1.7, .26)]
@recipe
def mark_body(): return [put([(clack(2100 + 110 * i, .035, 150), 0, 0), (wood(620, .04, 120, 1), -7, 0)]) for i in range(3)]
@recipe
def mark_head(): return [put([(clack(2500, .05, 110), 0, 0), (metal(1568 * r, .5, 12, .75), -5, .004), (wood(420, .06, 80, 1.5), -5, 0)]) for r in (1, 1.06)]
@recipe
def halden_hurt(): return [level(tuned(take(f'strafe_hurt_{i}'), .86 + .02 * k) + 0) for k, i in enumerate((3, 1, 4, 2))]
@recipe
def halden_death(): return [level(tuned(take(f'strafe_death_{i}'), .85)) for i in (2, 1)]
@recipe
def step_halden(): return [put([(tuned(take(f'step_strafe_{i + 1}'), .88), 0, 0), (level(high(low(noise(.10), 3400), 700) * np.hanning(n(.10))), -19, .03), (clack(1900 + 150 * i, .03, 160), -27, .05 + .006 * i)]).mean(1) for i in range(6)]


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = carved.rng = strung.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): (strung.save_loop if name in loops else carved.save)(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made), 'loop' if name in loops else '')
