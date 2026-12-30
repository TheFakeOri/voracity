#!/usr/bin/env python3
"""Makes the sounds of all that can happen to any fighter, of the map, and of the smaller things in the menus: python3 tools/make_moment_sounds.py assets/sounds [name ...]
All of it is calculated. Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json; when they are heard: src/app/moments.cpp"""
import sys
import numpy as np
import make_fulmar_sounds as flown
import make_ismene_sounds as woven
import make_maud_sounds as carved
import make_menu_sounds as calc
from make_fulmar_sounds import band, blast, moving, swell
from make_maud_sounds import chips, level, swish, wood
from make_menu_sounds import drum, halls, high, low, metal, n, noise, times

rng = calc.rng
RATE = calc.RATE
recipes = {}
loops = set()


def recipe(f): recipes[f.__name__] = f; return f
def loop(f): loops.add(f.__name__); return recipe(f)
def put(layers):
    """Every layer dies away before it ends, or each end would be a click."""
    done = []
    for x, gain, at in layers: x = x.copy(); k = min(len(x) // 3, n(.05)); x[-k:] = (x[-k:].T * np.cos(np.linspace(0, np.pi / 2, k)) ** 2).T; done.append((x, gain, at))
    return calc.put(done)
def slide(seconds, a, b, bend=1.): return a * (b / a) ** (np.linspace(0, 1, n(seconds)) ** bend)
def tone(seconds, f, fall=6., soft=2.): k = n(seconds); p = 2 * np.pi * np.cumsum(np.broadcast_to(f, (k,))) / RATE; return level(sum(np.sin(p * h + h) / h ** soft for h in (1, 2, 3, 4)) * np.exp(-times(seconds) * fall) * np.minimum(1, times(seconds) / .004))
def glass(f, seconds=.7, fall=7.): return level(sum(np.sin(2 * np.pi * f * r * times(seconds) + r) * np.exp(-times(seconds) * fall * (1 + .5 * i)) / (1 + i) for i, r in enumerate((1, 2.76, 5.4, 8.9))) * np.minimum(1, times(seconds) / .001))
def drip(f): t = times(.12); return level(np.sin(2 * np.pi * np.cumsum(f * (1 + 1.1 * t / .12)) / RATE) * np.exp(-t * 34) * np.minimum(1, t / .002))
def leaves(seconds, count, lo=1800, hi=8500):
    x = np.zeros(n(seconds + .1))
    for _ in range(count): d = rng.uniform(.02, .07); s = low(high(noise(d), lo * rng.uniform(.7, 1.3)), hi) * np.sin(np.linspace(0, np.pi, n(d))) ** 2 * rng.uniform(.2, 1); a = n(rng.uniform(0, seconds)); x[a:a + len(s)] += s
    return level(x[:n(seconds)])


# ---- what can happen to anybody
@recipe
def stunned():                              # the blow, and a head that rings and turns
    d = 1.0; t = times(d)
    return [put([(drum(150, 55, 11, .6, .25), -2, 0), (level(sum(np.sin(2 * np.pi * f * t + 5 * np.sin(2 * np.pi * 5.5 * t)) for f in (1180 + 60 * i, 1530 + 60 * i))) * np.exp(-t * 3.4), -13, .02), (moving(noise(.5), (2600, 500), (5200, 1100)) * np.exp(-times(.5) * 7), -9, .01)]) for i in range(2)]
@recipe
def rooted(): return [put([(metal(410 + 30 * i, .35, 15, 1.), -6, 0), (wood(170, .18, 30, 1.8), 0, .01), (metal(620, .18, 26, .9), -9, .07), (level(low(noise(.16), 380) * np.exp(-times(.16) * 28)), -3, 0)]) for i in range(2)]
@recipe
def slowed(): return [put([(tone(.7, slide(.7, 250 - 20 * i, 92, .6), 4.5, 1.4), -4, 0), (swell(moving(noise(.6), (1100, 130), (3200, 420)), .08, .8), -6, 0)]) for i in range(2)]
@recipe
def hasted(): return [put([(swell(moving(noise(.42), (420, 2300), (1500, 8500)), .55, .35), -2, 0), (tone(.36, slide(.36, 330 + 25 * i, 700, .8), 6), -13, .05)]) for i in range(2)]
@recipe
def boosted(): return [put([(drum(78, 92, 5, .3, .2), -4, 0), (tone(.6, slide(.6, 110, 220, .7), 3.5, 1.1), -5, 0), (tone(.6, slide(.6, 165, 330, .7), 3.5, 1.2), -9, .04), (swell(band(.5, 900, 5200), .4, .5), -13, 0)])]
@recipe
def weakened(): return [put([(chips(.3, 9, 3000), -5, 0), (tone(.55, slide(.55, 392, 262), 5, 1.4), -7, 0), (tone(.55, slide(.55, 415, 277), 5, 1.4), -9, .01)])]
@recipe
def mended(): return [halls(put([(tone(.7, 523 * k, 5, 2.6), -4, 0), (tone(.7, 784 * k, 5, 2.6), -6, .07), (tone(.8, 1047 * k, 5, 2.6), -9, .14), (swell(band(.6, 2500, 8000), .3, .6), -19, 0)]), .8, .12) for k in (1, 1.06)]
@recipe
def shielded(): return [put([(glass(620, .7, 6), -4, .03), (glass(933, .6, 8), -9, .05), (swell(moving(noise(.30), (500, 1900), (1800, 6500)), .6, .3), -5, 0), (drum(120, 62, 9, .4, .2), -6, .03)])]
@recipe
def shield_struck(): return [put([(glass(1080 + 140 * i, .3, 17), -3, 0), (wood(420 + 40 * i, .06, 80, 1.5), -4, 0), (metal(1700 + 90 * i, .14, 34, .7), -13, 0)]) for i in range(4)]
@recipe
def interrupted(): return [put([(level(np.tanh(2 * np.sin(2 * np.pi * np.cumsum(slide(.20, 720 - 60 * i, 170)) / RATE))) * np.exp(-times(.20) * 15), -7, 0), (wood(520, .07, 70, 1.8), -2, 0), (swish(.18, 1400, 6000, .1), -7, 0)]) for i in range(2)]
@recipe
def heavy_steps_end(): return [put([(level(low(high(noise(.24), 380), 3800) * np.exp(-times(.24) * 15) * (1 + .5 * level(low(noise(.24), 70)))), -2, 0), (level(low(noise(.10), 260) * np.exp(-times(.10) * 42)), -3, .015), (chips(.16, 5, 2200), -14, .03)]) for i in range(4)]
@recipe
def set_down():                             # back in the fight: the air closes behind somebody, and two feet arrive
    return [halls(put([(swell(moving(noise(.45), (2400, 260), (8000, 1300)), .5, .4), -4, 0), (drum(120, 46, 8, .5, .2), 0, .26), (chips(.25, 8, 2000), -13, .28), (metal(294, 1.0, 4, .5), -17, .26)]), .9, .15) for i in range(2)]
@recipe
def empty_click(): return [put([(metal(2100 + 120 * i, .05, 95, .8), -5, 0), (wood(980 + 60 * i, .04, 120, 1.7), 0, 0), (wood(640, .04, 120, 1.4), -7, .045)]) for i in range(3)]
@loop
def heart_low():                            # one's own heart, when little is left
    d = 1.84 + .25; x = np.zeros(n(d))         # the seam takes a quarter of a second away
    for k in range(2):
        for at, g, f in ((.30, 1, 64), (.56, .62, 56)): b = drum(f, 34, 11, .3, .05); b = b[:n(.42)] * np.linspace(1, 0, len(b[:n(.42)])); j = n(at + .92 * k); x[j:j + len(b)] += b[:len(x) - j] * g
    return [woven.around(level(x) + .02 * level(low(noise(d), 300)))]
@recipe
def near_the_end(): return [halls(put([(drum(74, 32, 7, .5, .15), 0, 0), (tone(.8, slide(.8, 311, 294), 4, 1.5), -13, .02), (swell(moving(noise(.5), (700, 2400), (2000, 6000)), .85, .12), -13, 0)]), 1.0, .16)]
@recipe
def ready_again(): return [put([(tone(.24, 988, 17, 2.4), -4, 0), (tone(.30, 1319, 14, 2.4), -4, .055), (wood(1500, .03, 140, 1.4), -13, 0)])]
@recipe
def ready_great(): return [halls(put([(swell(moving(noise(.32), (500, 2600), (1800, 9000)), .9, .1), -11, 0), (metal(392, 1.6, 3.2, .6), -5, .30), (tone(1.1, 587, 4, 1.8), -7, .30), (tone(1.1, 880, 4.4, 2), -10, .33), (drum(110, 48, 7, .4, .3), -5, .30)]), 1.3, .20)]
@recipe
def ready_thing(): return [put([(glass(1568, .3, 15), -4, 0), (metal(2093, .3, 14, .5), -13, .04)])]
@recipe
def mate_down(): return [halls(put([(drum(105, 41, 5, .5, .3), -1, 0), (metal(174.6, 1.6, 2.6, .6), -5, .02), (tone(.9, slide(.9, 349, 294, .5), 3.4, 1.4), -11, .10)]), 1.4, .22)]
@recipe
def foe_down(): return [halls(put([(drum(140, 58, 8, .5, .3), -2, 0), (metal(440, .9, 5, .7), -8, .02), (metal(660, .8, 6, .6), -12, .09)]), .9, .15)]
@recipe
def alone(): return [halls(put([(metal(146.8, 2.6, 1.5, .6), -3, 0), (swell(tone(1.5, 220, .2, 1.4), .5, .5), -13, .1), (swell(tone(1.5, 233, .2, 1.4), .5, .5), -15, .1), (drum(80, 34, 5, .4, .3), -3, 0), (drum(80, 34, 5, .4, .3), -6, .42)]), 2.0, .26)]
@recipe
def clock_winds(): return [put([(put([(metal(2500 + 90 * (k % 3), .05, 80, .8), -4 + .5 * k, .045 * k * (1 - .02 * k)) for k in range(9)]), 0, 0), (wood(1500, .05, 90, 1.6), -2, .37), (tone(.34, slide(.34, 180, 420), 1.5, 1.6) * np.linspace(0, 1, n(.34)), -13, 0)]) for i in range(2)]
@recipe
def runs_out(): return [put([(swell(moving(noise(.5), (1500, 300), (5000, 900)), .1, .8), -6, 0), (glass(740 + 60 * i, .4, 11), -14, 0)]) for i in range(2)]

# ---- the middle, and the shop
@loop
def circle_held():                          # somebody stands in the circle and is about to have it
    d = 2.0; t = times(d); x = sum(level(np.sin(2 * np.pi * f * t + 2 * np.sin(2 * np.pi * t))) * g for f, g in ((146, 1), (220, .6), (293, .45), (440, .22)))
    return [woven.around(level(x * (.6 + .4 * np.sin(2 * np.pi * 4 * t) ** 2) + .25 * band(d, 1500, 5000) * np.sin(2 * np.pi * 2 * t) ** 2))]
@loop
def circle_waits(): d = 3.0; t = times(d); return [woven.around(level(sum(np.sin(2 * np.pi * f * t) * (.5 + .5 * np.sin(2 * np.pi * k / 3 * t + k)) for k, f in enumerate((147, 220, 294, 441), 1)) + .3 * band(d, 2200, 6000)))]
@recipe
def shutters_down(): return [halls(put([(ratchet_down(), -5, 0), (wood(190, .20, 26, 1.8), 0, .34), (metal(260, .5, 9, .9), -8, .35), (drum(120, 50, 9, .5, .2), -3, .34)]), .7, .12)]
def ratchet_down(): return put([(wood(900 - 40 * k, .05, 95, 1.7), -7 + .5 * k, .034 * k) for k in range(10)]).mean(1)

# ---- the map
@loop
def water_laps():
    d = 7.0; t = times(d); x = np.zeros(n(d))
    for k in range(11):
        w = rng.uniform(.7, 1.5); s = swell(moving(noise(w), (260, 180), (1500, 600)), .35, .6) * rng.uniform(.35, 1); j = np.arange(len(s)) + n(rng.uniform(0, d)); np.add.at(x, j % len(x), s)
    for k in range(16): s = drip(rng.uniform(380, 950)) * rng.uniform(.05, .22); j = np.arange(len(s)) + n(rng.uniform(0, d)); np.add.at(x, j % len(x), s)
    return [woven.around(level(x) + .05 * band(d, 200, 900))]
@recipe
def reeds_brushed(): return [put([(leaves(.42, 26, 1500 + 200 * i), -1, 0), (swish(.35, 700, 4200, .35), -9, 0), (wood(1100, .03, 130, 1.4), -16, rng.uniform(.05, .25))]) for i in range(4)]
@recipe
def step_planks(): return [put([(wood(150 + 14 * i, .16, 30, 1.2), 0, 0), (wood(265 + 20 * i, .10, 48, 1.4), -7, .006), (level(low(noise(.07), 420) * np.exp(-times(.07) * 60)), -5, 0)]) for i in range(5)]
@recipe
def step_hollow(): return [put([(drum(118 + 8 * i, 70, 16, .4, .06), 0, 0), (level(low(high(noise(.12), 200), 1500) * np.exp(-times(.12) * 34)), -7, .004)]) for i in range(4)]      # a slab over water
@recipe
def owl():
    out = []
    for i in range(2):
        hoot = lambda d, f: swell(level(np.sin(2 * np.pi * np.cumsum(slide(d, f * 1.04, f * .95) * (1 + .006 * np.sin(2 * np.pi * 9 * times(d)))) / RATE) + .10 * band(d, 250, 900)), .25, .5)
        out.append(halls(put([(hoot(.34, 372 - 16 * i), -2, 0), (hoot(.12, 366 - 16 * i), -7, .55), (hoot(.60, 360 - 16 * i), 0, .74)]), 2.2, .55, 1300))
    return out
@recipe
def frogs():
    out = []
    for i in range(3):
        f = (310, 420, 255)[i]; croak = lambda d: level(np.sin(2 * np.pi * f * times(d)) * (np.sin(2 * np.pi * (26 + 5 * i) * times(d)) > .1)) * np.sin(np.linspace(0, np.pi, n(d))) ** .6
        out.append(halls(put([(low(croak(.30), 2600), 0, 0), (low(croak(.26), 2600), -2, .48)] + ([(low(croak(.34), 2400), -6, 1.0)] if i else [])), 1.3, .40, 1500))
    return out
@recipe
def crow():
    out = []
    for i in range(2):
        def caw(d, f): t = times(d) / d; p = np.cumsum(f * (1 + .22 * np.sin(np.pi * t))) / RATE; return level(low(high(np.tanh(3 * sum(np.sin(2 * np.pi * h * p + h * h) / h ** .5 for h in range(1, 9))) * (1 + .7 * low(noise(d), 160)[:n(d)] * 6), 700), 3400)) * np.sin(np.pi * t ** .7) ** .8
        out.append(halls(put([(caw(.30, 460 + 30 * i), 0, 0), (caw(.27, 450 + 30 * i), -2, .46)] + ([(caw(.32, 435), -4, .95)] if i else [])), 2.4, .60, 1500))
    return out
@recipe
def boat_creaks():
    out = []
    for i in range(3):
        d = .9; t = times(d) / d; ticks = np.zeros(n(d)); at = 0.
        while at < d - .03: s = wood(rng.uniform(300, 380) * (1 + .5 * at), .025, 160, 1.) * rng.uniform(.5, 1); j = n(at); ticks[j:j + len(s)] += s[:len(ticks) - j]; at += .011 + .03 * abs(np.sin(3 * at + i))
        out.append(halls(level(low(ticks, 1700)) * np.sin(np.pi * t) ** 1.2, 1.4, .35, 1300))
    return out
@recipe
def far_bell(): return [halls(put([(metal(f, 5.0, .9, .4), 0, 0), (metal(f * 1.5, 4.0, 1.3, .3), -11, .01)]), 4.0, .9, 900) for f in (196, 220)]
@recipe
def water_drops(): return [halls(put([(drip(700 + 120 * i), 0, 0), (drip(980 + 90 * i), -5, .22 + .07 * i)]), 1.8, .5, 2600) for i in range(3)]
@recipe
def splash(): return [halls(put([(swell(moving(noise(.35), (500, 300), (4500, 1300)), .06, .8), 0, 0), (drip(340 + 40 * i), -3, .03), (drip(620), -8, .16), (drip(840), -11, .24)]), 1.3, .35, 1800) for i in range(2)]
@recipe
def stones_trickle(): return [halls(put([(wood(rng.uniform(700, 1700), .05, 90, 1.7), -rng.uniform(0, 9) - 6 * k / 12, .09 * k * rng.uniform(.7, 1.3)) for k in range(12)]), 1.7, .45, 2000) for _ in range(2)]
@recipe
def leaves_stir(): return [halls(swell(leaves(1.9, 130, 1100, 5200) + .6 * swell(band(1.9, 300, 1500), .5, .5), .45, .5), 1.0, .2) for _ in range(2)]

# ---- the menus
@recipe
def menu_slide(): return [put([(wood(1250 + 80 * i, .03, 150, 1.3), 0, 0), (metal(2600, .04, 90, .6), -14, 0)]) for i in range(2)]
@recipe
def menu_on(): return [put([(wood(760, .05, 90, 1.5), -3, 0), (wood(1140, .06, 80, 1.5), 0, .055), (metal(1760, .16, 24, .5), -13, .055)])]
@recipe
def menu_off(): return [put([(wood(1080, .05, 90, 1.5), -3, 0), (wood(700, .07, 70, 1.5), 0, .055)])]
@recipe
def menu_page(): return [put([(swell(level(high(low(noise(.22), 7500), 1500) * np.abs(level(low(noise(.22), 55))) ** 1.5), .3, .5), 0, 0), (wood(620, .05, 90, 1.4), -7, .13)]) for _ in range(2)]
@recipe
def menu_deny(): return [put([(wood(196, .13, 36, 1.2), 0, 0), (wood(185, .15, 34, 1.2), -1, .10), (level(low(noise(.05), 500) * np.exp(-times(.05) * 80)), -6, 0)])]
@recipe
def menu_type(): return [put([(wood(860 + 90 * i, .035, 130, 1.8), 0, 0), (metal(1900 + 70 * i, .05, 80, .7), -12, .004), (wood(330, .04, 110, 1.2), -7, .008)]) for i in range(4)]
@recipe
def menu_lift(): return [put([(swish(.13, 1500, 7000, .5), -6, 0), (wood(900, .04, 110, 1.4), 0, 0)])]
@recipe
def menu_place(): return [put([(wood(430, .08, 60, 1.6), 0, 0), (level(low(noise(.06), 600) * np.exp(-times(.06) * 70)), -5, 0)])]
@recipe
def menu_dice():
    return [put([(wood(rng.uniform(900, 1700), .045, 100, 1.8), -rng.uniform(0, 5) - .5 * k, .052 * k ** 1.12) for k in range(8)]) for _ in range(2)]
@recipe
def menu_opens(): return [halls(put([(swell(moving(noise(.24), (300, 1100), (1100, 4200)), .6, .35), -5, 0), (wood(240, .12, 40, 1.4), -1, .10), (drum(120, 66, 12, .4, .1), -7, .10)]), .6, .12)]
@recipe
def menu_closes(): return [put([(swell(moving(noise(.20), (1100, 300), (4200, 1000)), .2, .7), -4, 0), (wood(330, .09, 55, 1.4), -2, .02)])]
@recipe
def menu_versus():                          # two of them come in from both sides, and steel meets in the middle
    return [halls(put([(swell(moving(noise(.55), (260, 1500), (1200, 7000)), .85, .15), -5, 0), (metal(523, 1.1, 5, .9), -5, .52), (metal(740, .9, 6, .8), -8, .53), (drum(150, 42, 5, .6, .5), 0, .52)]), 1.6, .24)]
@recipe
def menu_level():                           # a new level with a fighter
    return [halls(put([(tone(.5, 392, 6, 1.8), -4, 0), (tone(.5, 523, 6, 1.8), -4, .12), (tone(.6, 659, 5, 1.8), -4, .24), (tone(1.3, 784, 3, 1.8), -2, .36), (tone(1.3, 1047, 3, 2), -7, .36), (metal(392, 1.6, 2.6, .5), -9, .36), (drum(130, 52, 7, .4, .3), -5, .36)]), 1.6, .24)]
@recipe
def menu_challenge(): return [halls(put([(wood(520, .09, 50, 1.8), -2, 0), (metal(988, .8, 6, .6), -6, .02), (tone(.6, 740, 6, 2), -6, .10), (tone(.8, 988, 5, 2), -5, .21)]), 1.0, .18)]
@recipe
def menu_counts(): return [put([(tone(.07, 1400, 50, 2.4), 0, 0), (wood(1900, .02, 180, 1.), -9, 0)])]
@recipe
def menu_joined(): return [halls(put([(wood(330, .12, 40, 1.4), -2, 0), (tone(.35, 440, 9, 2), -5, .08), (tone(.5, 659, 7, 2), -4, .19)]), .8, .14)]
@recipe
def menu_left(): return [halls(put([(tone(.35, 587, 9, 2), -4, 0), (tone(.5, 392, 7, 2), -4, .13), (wood(230, .14, 34, 1.4), -2, .24)]), .8, .14)]
@recipe
def menu_turn(): return [halls(put([(metal(784, .8, 6, .5), -4, 0), (metal(1175, .9, 5.5, .5), -5, .13), (drum(120, 60, 9, .4, .2), -6, 0)]), .9, .16)]
@recipe
def menu_struck(): return [halls(put([(drum(150, 48, 8, .6, .5), 0, .03), (wood(170, .22, 24, 1.8), -2, .03), (swish(.10, 700, 4000, .4), -8, 0), (metal(233, .8, 7, .9), -9, .035)]), .9, .16)]
@recipe
def look_back():                            # the last blow once more: time is wound back
    d = .75
    return [halls(put([(swell(moving(noise(d), (700, 3000), (2500, 9000)), .92, .06) * (.6 + .4 * np.sin(2 * np.pi * np.cumsum(slide(d, 14, 40)) / RATE)), -3, 0), (tone(d, slide(d, 120, 520, 1.6), .3, 1.4) * np.linspace(0, 1, n(d)), -10, 0), (drum(100, 40, 6, .4, .3), -2, d)]), 1.0, .16)]


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = carved.rng = woven.rng = flown.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): (woven.save_loop if name in loops else carved.save)(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made), 'loop' if name in loops else '')
