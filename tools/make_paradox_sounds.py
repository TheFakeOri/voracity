#!/usr/bin/env python3
"""Makes the sounds of Paradox: python3 tools/make_paradox_sounds.py assets/sounds [name ...]
Clockwork, glass and bells, many of them backwards, as they come from another time. His voice is the game's own, older on one side than on the other.
Needs numpy, scipy, soundfile and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import sys
import numpy as np
import make_fulmar_sounds as flown
import make_ismene_sounds as woven
import make_maud_sounds as carved
import make_menu_sounds as calc
from make_fulmar_sounds import band, moving, swell
from make_ismene_sounds import tear
from make_maud_sounds import chips, level, shine, swish, wood
from make_menu_sounds import drum, halls, high, low, metal, n, noise, put, times
from make_pell_sounds import older, shipped

rng = calc.rng
RATE = calc.RATE
BEAT = 60 / 96                               # of the music of a fight, see make_fight_music.py
recipes = {}
loops = set()                                # these go round without a seam


def recipe(f): recipes[f.__name__] = f; return f
def loop(f): loops.add(f.__name__); return recipe(f)


def tick(p=1., d=.10): return put([(wood(1900 * p, d, 70, 1.7), 0, 0), (metal(3100 * p, d * 1.6, 28, .7), -9, 0)]).mean(1)
def tock(p=1., d=.12): return put([(wood(1240 * p, d, 56, 1.7), 0, 0), (metal(2300 * p, d * 1.6, 26, .6), -11, 0)]).mean(1)
def bell(hz, seconds=1.6, fall=2.6, bright=.55): return level(metal(hz, seconds, fall, bright))
def before(x, rise=.02):                     # as it would sound if time ran the other way
    x = (x if x.ndim == 1 else x.mean(1))[::-1].copy(); k = min(len(x), n(rise)); x[-k:] *= np.linspace(1, 0, k); return x
def glide(seconds, a, b, bend=1.): return level(np.sin(2 * np.pi * np.cumsum(a * (b / a) ** (np.linspace(0, 1, n(seconds)) ** bend)) / RATE))
def round_and_round(seconds, layers):        # whatever is left at the end goes on at the beginning
    out = np.zeros(n(seconds))
    for x, gain, at in layers:
        x = (x if x.ndim == 1 else x.mean(1)) * calc.db(gain); k = (n(at) + np.arange(len(x))) % len(out); np.add.at(out, k, x)
    return out
def ticks(gaps, p=1.):                       # a row of strokes, one after each gap
    at, out = 0, []
    for i, g in enumerate(gaps): out.append(((tick if i % 2 == 0 else tock)(p * rng.uniform(.98, 1.02)), -rng.uniform(0, 2), at)); at += g
    return put(out).mean(1)


@recipe
def second_fired():                          # the escapement lets go: a hard tick with a spring and a little powder behind it
    return [put([(tick(.92 + .04 * i), -2, 0), (level(low(noise(.16), 1500) * np.exp(-times(.16) * 40)), -1, .002), (drum(210, 70, 16, .7, .20), -3, .002), (swish(.14, 2400, 9000, .3), -9, .006), (bell(1320 + 60 * i, .35, 13, .6), -16, .01)]) for i in range(4)]
@recipe
def second_hits(): return [put([(level(low(noise(.10), 800) * np.exp(-times(.10) * 50)), 0, 0), (tock(1.1 + .05 * i), -4, .006), (shine(2200 + 170 * i, .3, 14), -12, .01)]) for i in range(4)]
@recipe
def second_wall(): return [put([(wood(420 + 40 * i, .08, 70, 1.6), -2, 0), (tick(1.3), -8, .004), (chips(.12, 5, 3000), -13, .01)]) for i in range(3)]
@recipe
def thrown_ahead():                          # twelve strokes in the time of one, and a hole where somebody stood
    q = .34; return [halls(put([(ticks([.030 - .0012 * i for i in range(12)], 1.1), -3, 0), (glide(q, 240, 2400, 1.8) * np.linspace(.1, 1, n(q)) ** 1.5, -10, 0), (before(bell(660, .5, 6)), -6, 0), (drum(130, 38, 7, .8, .7), 0, q), (swish(.2, 300, 5000, .2), -5, q), (bell(1320, 1.0, 5, .5), -13, q)]), 1.1, .18)]
@recipe
def back_in_time():                          # and there they are again
    return [halls(put([(before(swish(.22, 300, 6000, .2)), -5, 0), (drum(180, 58, 10, .8, .5), 0, .20), (bell(990, .8, 6, .5), -10, .20), (tick(.8), -4, .20)]), .9, .14)]
@recipe
def self_parted():                           # one bell that turns out to be two
    d = 1.1; a, b = bell(587, d, 3.4), level(np.interp(np.clip(np.arange(n(d)) * np.linspace(1, 1.045, n(d)), 0, n(d) - 1), np.arange(n(d)), bell(587, d, 3.4)))
    return [halls(put([(tear(.20, 2600, 150), -6, 0), (a, -5, .02), (b, -6, .035), (swish(.30, 500, 7000, .3), -5, 0), (glide(.28, 330, 660) * np.linspace(1, 0, n(.28)), -14, 0), (glide(.28, 330, 165) * np.linspace(1, 0, n(.28)), -14, 0)]), 1.2, .18)]
@recipe
def self_chosen():                           # and becomes one again, with a snap
    return [halls(put([(before(bell(587, .34, 7)), -6, 0), (before(bell(622, .34, 7)), -8, 0), (tick(.9), -1, .33), (wood(300, .12, 40, 1.8), -2, .33), (bell(880, .9, 5, .5), -10, .335)]), 1.0, .15)]
@recipe
def beat_skipped(): return [put([(tick(1.1 + .06 * i), -3, 0), (swish(.17, 700, 7500, .85), -2, .015), (swish(.12, 1600, 9000, .15), -6, .17), (tock(1.1 + .06 * i), -4, .175), (drum(120, 50, 13, .4, .2), -7, .17)]) for i in range(3)]
@recipe
def tomorrow_comes():                        # knocks from the wrong side of a door that isn't there, and it opens
    return [halls(put([(before(bell(440, .7, 4)), -7, 0), (wood(170, .16, 30, 1.8), -4, .06), (wood(180, .16, 30, 1.8), -2, .22), (swell(moving(noise(.8), (200, 900), (1200, 6500)), .5, .4), -8, .15), (bell(659, 1.4, 2.8), -8, .60), (bell(880, 1.4, 2.8), -9, .68), (drum(110, 44, 7, .5, .5), -4, .60)]), 1.6, .24)]
@recipe
def tomorrow_leaves(): return [halls(put([(bell(880, 1.0, 3.5), -8, 0), (bell(659, 1.2, 3.2), -7, .10), (swell(moving(noise(.6), (900, 200), (6000, 1000)), .15, .7), -7, .05), (wood(150, .2, 24, 1.8), -1, .42), (tick(.7), -6, .43)]), 1.4, .2)]
@recipe
def debt_called():                           # an old bell, and a clock that has all the time in the world
    return [halls(put([(bell(196, 2.2, 1.7, .5), -3, 0), (bell(233, 1.8, 2.2, .45), -11, .02), (tick(.7, .16), -6, .35), (tock(.7, .16), -6, .85), (tick(.7, .16), -7, 1.35)]), 1.6, .22)]
@recipe
def debt_grows():                            # a stroke in the wrong place: a tooth breaks, the spring slips
    return [put([(wood(230 + 20 * i, .14, 36, 1.9), 0, 0), (metal(311 + 14 * i, .5, 9, .9), -6, 0), (metal(330 + 14 * i, .5, 9, .9), -7, .004), (tear(.10, 1500, 60), -8, .02), (level(low(noise(.2), 500) * np.exp(-times(.2) * 28)), -3, 0)]) for i in range(3)]
@recipe
def debt_repaid(): return [halls(put([(ticks([.07, .06, .05, .045]), -7, 0), (metal(520, .3, 14, .8), -5, .24), (wood(210, .14, 36, 1.8), -2, .24), (bell(784, 1.5, 3, .5), -8, .26), (bell(1175, 1.5, 3.4, .5), -9, .34)]), 1.3, .2)]
@recipe
def curtain_drawn():                         # the rehearsal: cloth runs along a rail, the house goes quiet
    d = .62; t = times(d) / d; cloth = level(low(high(noise(d), 500), 4200) * (.55 + .45 * np.abs(level(low(noise(d), 34)))) * np.sin(np.pi * t ** .7))
    return [halls(put([(cloth, -4, 0), (ticks([.045] * 10, 1.5), -17, .04), (before(bell(392, .6, 5)), -9, 0), (wood(140, .2, 26, 1.7), -3, .56), (tick(.6, .2), -8, .80), (tock(.6, .2), -8, 1.15)]), 1.5, .2)]
@recipe
def curtain_rises(): return [halls(put([(swish(.34, 500, 5200, .5), -5, 0), (ticks([.035] * 6, 1.5), -16, 0), (wood(180, .16, 30, 1.8), -2, .26), (bell(523, 1.2, 3.2), -7, .28), (bell(784, 1.2, 3.2), -8, .28)]), 1.3, .2)]
@recipe
def minute_stops():                          # a clock runs, and then nothing does. What is left is the ringing of the glass
    d = 1.6; ring = sum(level(np.sin(2 * np.pi * f * times(d) * (1 + .0006 * np.sin(2 * np.pi * r * times(d))))) * g for f, r, g in ((1244, 3.1, 1), (1868, 4.3, .5), (2794, 2.2, .3))) * np.exp(-times(d) * 2.3)
    return [halls(put([(tick(1), -6, 0), (tock(1), -5, .07), (tick(1), -4, .13), (before(swish(.18, 200, 6000, .1)), -5, .02), (drum(96, 28, 3.6, .9, 1.3), 1, .18), (tear(.08, 4200, 260), -7, .18), (level(ring), -11, .19)]), 2.0, .24)]
@recipe
def minute_goes(): return [halls(put([(chips(.35, 16, 3600), -9, 0), (swell(moving(noise(.5), (120, 700), (900, 7000)), .15, .7), -4, 0), (drum(90, 44, 8, .4, .4), -4, .02), (tick(1), -7, .12), (tock(1), -8, .30), (tick(1), -9, .48)]), 1.0, .15)]
@recipe
def past_opens():                            # the hands are dragged back, the glass gives way, and something large and old is on the other side
    q = .40; back = ticks([.075, .06, .05, .042, .036, .03, .03, .03], .8)
    return [halls(put([(before(back), -7, 0), (before(bell(147, 1.0, 2.6, .5)), -4, 0), (glide(q, 880, 110, .8) * np.linspace(.2, 1, n(q)), -14, 0), (tear(.40, 2400, 110), -4, q - .06), (drum(84, 26, 3, .8, 1.6), 1, q), (bell(110, 2.6, 1.3, .5), -5, q), (bell(164.8, 2.4, 1.5, .5), -10, q), (swell(moving(noise(1.4), (300, 80), (4200, 500)), .05, .85), -7, q), (chips(.8, 18, 3800), -15, q)]), 2.4, .28)]
@recipe
def past_shuts(): return [halls(put([(before(bell(220, .5, 5)), -5, 0), (swell(moving(noise(.5), (80, 600), (600, 5000)), .75, .15), -6, 0), (wood(110, .3, 18, 1.8), 0, .48), (drum(120, 36, 6, .8, .7), -1, .48), (tick(.7), -7, .50)]), 1.3, .2)]
@recipe
def threshold():                             # through the window: the sound of the world goes under water, and comes up again
    d = .7; t = times(d) / d; return [halls(put([(swell(moving(noise(d), (900, 120, ), (6500, 700)), .10, .8), -2, 0), (level(low(noise(d), 180)) * np.sin(np.pi * t), -4, 0), (before(bell(330, .45, 6)), -9, 0), (bell(330 * 1.5, .9, 4.5, .4), -13, .30), (tick(.6, .2), -8, .30)]), 1.4, .24)]
@recipe
def told_again():                            # five seconds are played once more in one, and the hour strikes for what came of it
    gaps = [.085 * .90 ** i for i in range(22)]; q = sum(gaps)
    return [halls(put([(ticks(gaps, 1.05), -6, 0), (glide(q, 90, 720, 1.5) * np.linspace(0, 1, n(q)) ** 2, -13, 0), (swell(moving(noise(q), (150, 1500), (900, 9000)), .85, .1), -8, 0), (drum(78, 28, 3.2, .7, 1.5), 1, q), (bell(147, 2.4, 1.5, .55), -3, q), (bell(220, 2.0, 1.9, .5), -9, q), (bell(293.7, 1.8, 2.2, .5), -11, q)]), 2.2, .26)]
@recipe
def second_counted(): return [put([(tick(1.5 + .03 * i, .07), -3, 0), (bell(1568 + 6 * i, .5, 9, .4), -9, 0), (shine(3136, .25, 16), -17, .004)]) for i in range(2)]      # one more on the dial. The game plays each a little higher
@recipe
def shot_stuck():                            # a shot runs into glass, and the glass holds
    return [put([(before(bell(2093 * p, .10, 14, .5)), -9, 0), (tick(1.7 * p, .06), -4, .10), (bell(2637 * p, .7, 8, .35), -8, .10), (chips(.10, 5, 5200), -15, .10)]) for p in (1, 1.06, .94, 1.12)]
@recipe
def hour_strikes():                          # the two seconds fall on somebody all at once: the large bell, from inside
    return [halls(put([(before(swish(.16, 200, 5000, .1)), -5, 0), (drum(150, 30, 4, 1.0, 1.1), 2, .16), (bell(98, 3.0, 1.2, .7), 0, .16), (bell(146.8, 2.6, 1.5, .6), -5, .162), (bell(233, 2.0, 2.1, .6), -9, .165), (bell(587, 1.2, 4, .6), -12, .16), (tear(.12, 3600, 120), -5, .16), (level(low(noise(.5), 420) * np.exp(-times(.5) * 9)), -3, .16)]), 2.6, .26)]
@loop
def past_air():                              # what it sounds like in another time: a room without walls, a clock far below, and voices that run backwards
    d = 8.; t = times(d); hum = sum(np.sin(2 * np.pi * round(f * d) / d * t + p) * g * (.7 + .3 * np.sin(2 * np.pi * r / d * t + p)) for f, g, r, p in ((55, 1, 1, 0), (82.4, .6, 2, 1), (110.3, .45, 3, 2), (165, .22, 2, 4), (247, .10, 5, 3)))
    wind = level(low(high(noise(d + 1), 240), 1400)); k = n(1.); wind[:k] = wind[:k] * np.linspace(0, 1, k) + wind[-k:] * np.linspace(1, 0, k); wind = wind[:n(d)] * (.55 + .45 * np.sin(2 * np.pi * t * 2 / d))
    far = [(low(x.mean(1) if x.ndim > 1 else x, 1500), -13, at) for at, x in ((i * 1., halls(tick(.55, .2) if i % 2 == 0 else tock(.55, .2), 1.6, .5)) for i in range(8))]
    back = [(before(bell(f, 1.8, 2.4, .3), .3), -19, at) for f, at in ((330, .6), (294, 3.1), (392, 5.4))]
    return [round_and_round(d, [(level(hum), -6, 0), (wind, -17, 0)] + far + back)]
@loop
def minute_rings():                          # inside the bubble: the glass goes on ringing
    d = 4.; t = times(d); return [sum(np.sin(2 * np.pi * round(f * d) / d * t) * g * (.65 + .35 * np.sin(2 * np.pi * r / d * t + r)) for f, g, r in ((622, 1, 1), (933, .55, 2), (1244, .4, 3), (1865, .16, 5), (155.5, .8, 1)))]
# The works: they run in time with the music of a fight, and there is more of them the more seconds his enemies carry.
@loop
def works_run(): return [round_and_round(8 * BEAT, [((tick if i % 2 == 0 else tock)(1 + .02 * (i % 3), .09), -2 if i % 4 == 0 else -7, i * BEAT / 2) for i in range(16)])]
@loop
def works_race():
    small = [(tick(1.35 + .05 * (i % 4), .05), (-6 if i % 4 == 0 else -11 if i % 2 == 0 else -14), i * BEAT / 4) for i in range(32)]
    heart = [(drum(96, 46, 13, .5, .35), g, (bar * 4 + b) * BEAT) for bar in range(2) for b, g in ((0, 0), (.75, -6), (2, -1), (2.75, -7))]
    return [round_and_round(8 * BEAT, small + heart)]
@loop
def works_burst():                           # almost twelve
    toms = [(drum(150 + 24 * (i % 3), 70, 12, .8, .35), g, i * BEAT / 4) for i, g in enumerate([0, None, None, -5, None, None, -2, None, 0, None, -6, None, -2, None, -5, -3] * 2) if g is not None]
    strokes = [(wood(720, .10, 48, 1.8), -4, b * BEAT) for b in (1, 3, 5, 7)] + [(bell(294, .5, 6, .7), -10, b * BEAT) for b in (0, 4)]
    calls = [(before(bell(587, BEAT * 1.4, 3.4, .5)), -8, b * BEAT) for b in (2.6, 6.6)]
    return [round_and_round(8 * BEAT, toms + strokes + calls)]
@recipe
def paradox_hurt(): return [older(shipped(sys.argv[1], f'orsin_hurt_{i}'), 1.02 + .025 * k) for k, i in enumerate((2, 4, 1, 3))]
@recipe
def paradox_death():                         # the works run down
    gaps = [.10 * 1.22 ** i for i in range(9)]; return [halls(put([(older(shipped(sys.argv[1], 'orsin_death_2'), 1.0), 0, 0), (ticks(gaps, .85), -9, .25), (before(bell(196, .8, 3)), -11, .2), (bell(98, 2.4, 1.5, .5), -9, 1.0)]), 1.8, .2)]


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = carved.rng = woven.rng = flown.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): (woven.save_loop if name in loops else carved.save)(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made), 'loop' if name in loops else '')
