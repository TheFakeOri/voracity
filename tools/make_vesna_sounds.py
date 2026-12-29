#!/usr/bin/env python3
"""Makes the sounds of Vesna Cull: python3 tools/make_vesna_sounds.py assets/sounds [name ...]
Wings, chitin, a coffin nail, something wet that hatches, and one second that is slowed down. All of it is calculated.
Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import sys
import numpy as np
import make_fulmar_sounds as flown
import make_ismene_sounds as woven
import make_maud_sounds as carved
import make_menu_sounds as calc
from make_fulmar_sounds import band, blast, burn, moving, swell
from make_maud_sounds import chips, level, swish, wood
from make_menu_sounds import drum, halls, high, low, metal, n, noise, put, times

rng = calc.rng
RATE = calc.RATE
recipes = {}
loops = set()


def recipe(f): recipes[f.__name__] = f; return f
def loop(f): loops.add(f.__name__); return recipe(f)


def wings(seconds, pitch, rough=.25, wander=.03):
    """A buzz: a saw whose pitch never stays, through the hollow of a body, with air in it. pitch: Hz, a number or one for every sample."""
    k = n(seconds); drift = low(noise(seconds), 5); drift = drift / (np.abs(drift).max() + 1e-9); fast = low(noise(seconds), 38); fast = fast / (np.abs(fast).max() + 1e-9)
    f = np.broadcast_to(pitch, (k,)) * (1 + wander * drift[:k] + .5 * wander * fast[:k]); ph = np.cumsum(f) / RATE; x = sum(np.sin(2 * np.pi * h * ph + h * h * .7) / h ** (.85 + .02 * h) * (1.5 if h in (3, 4, 9) else 1) for h in range(1, 26))
    beat = 1 + .35 * np.sin(np.pi * ph) * (1 + .4 * fast[:k]); air = level(low(high(noise(seconds), 900), 6500))[:k] * (.6 + .4 * np.sin(2 * np.pi * ph))
    return level(low(high(np.tanh(1.3 * level(x) * beat), 110), 7500) + rough * air)


def wet(seconds, count, lo=300, hi=1500):
    """Bubbles and slime: short tones that slide upwards."""
    out = np.zeros(n(seconds + .1))
    for _ in range(count):
        d = rng.uniform(.018, .07); t = times(d); f = rng.uniform(lo, hi); x = np.sin(2 * np.pi * np.cumsum(f * (1 + 1.4 * t / d)) / RATE) * np.exp(-t * 3.2 / d) * np.minimum(1, t / .002) * rng.uniform(.3, 1); j = n(rng.uniform(0, 1) ** 1.4 * (seconds - .08)); out[j:j + len(x)] += x
    return level(out[:n(seconds)] + .35 * level(low(high(noise(seconds), 350), 2600) * np.abs(level(low(noise(seconds), 26))) ** 2)[:n(seconds)])


def chitin(count, seconds, tone=2600): return put([(wood(tone * rng.uniform(.7, 1.4), .035, 120, 1.7), -rng.uniform(0, 9), rng.uniform(0, seconds)) for _ in range(count)]).mean(1)
def slide(seconds, a, b, bend=1.): return a * (b / a) ** (np.linspace(0, 1, n(seconds)) ** bend)


@loop
def fly_wings(): d = 2.6; return [woven.around(wings(d, 158) + .25 * wings(d, 162, .1))]
@recipe
def nail_stabs(): return [put([(swish(.13, 1800, 7500, .4), -6, 0), (wings(.14, slide(.14, 170, 300)) * np.exp(-times(.14) * 14), -9, 0), (metal(2300 + 180 * i, .14, 30, .8), -17, .06)]) for i in range(4)]
@recipe
def nail_hits(): return [put([(metal(1250 + 110 * i, .22, 24, .9), -8, .004), (level(low(noise(.10), 700) * np.exp(-times(.10) * 52)), 0, 0), (wet(.12, 4, 500, 1700), -9, .01), (wood(330, .05, 90, 1.6), -5, 0)]) for i in range(4)]
@recipe
def fly_swells():                           # a kettle about to burst: the buzz climbs, and something inside begins to boil
    d = .46; t = times(d) / d
    return [put([(wings(d, slide(d, 150, 520, 1.5), .4, .06) * (.25 + .75 * t), -1, 0), (wet(d, 16, 400, 2200) * t, -6, 0), (level(np.sin(2 * np.pi * np.cumsum(slide(d, 210, 1500, 1.8)) / RATE)) * t ** 2, -13, 0), (chitin(7, d - .05), -13, 0)]) for _ in range(2)]
@recipe
def fly_bursts():
    return [halls(put([(blast(1.25, 54 - 3 * i, .95, 1.3), 0, 0), (wet(.5, 26, 180, 900), -5, .02), (level(low(noise(.16), 520) * np.exp(-times(.16) * 26)), -2, 0), (chitin(20, .75, 3000), -14, .10), (chips(.7, 16, 2600), -17, .12), (wings(.5, slide(.5, 260, 90)) * np.linspace(1, 0, n(.5)) ** 2, -13, .02)]), 1.1, .13) for i in range(3)]
@recipe
def clock_stretched():                      # a clock slows down between two ticks, everything sinks, and after half a second it is all let go again
    tick = lambda p, d=.12: put([(wood(1900 * p, d, 60, 1.6), 0, 0), (metal(3100 * p, d * 1.6, 26, .7), -8, 0)]).mean(1)
    sink = .40; t = times(sink) / sink; down = level(np.sin(2 * np.pi * np.cumsum(slide(sink, 330, 42, .55)) / RATE) + .5 * np.sin(2 * np.pi * np.cumsum(slide(sink, 662, 83, .55)) / RATE)) * (1 - t) ** .6
    rush = .16; q = times(rush) / rush; up = moving(noise(rush), (220, 1600), (900, 9500)) * q ** 1.6; wing = wings(.5, slide(.5, 150, 34, .3), .15, .02) * np.linspace(1, .5, n(.5))
    return [halls(put([(tick(1), -3, 0), (down, -3, .02), (swell(moving(noise(.45), (1500, 70), (8000, 500)), .04, .45), -5, 0), (wing, -8, .02), (tick(.62, .2), -6, .17), (tick(.40, .3), -4, .38), (up, -3, .47), (tick(1.0), -9, .51), (tick(1.15), -7, .55), (tick(1.3), -5, .59)]), .85, .16)]
@recipe
def cloud_opens():                          # what everybody else hears
    d = 1.0; t = times(d) / d; many = sum(wings(d, slide(d, 150 * k, 230 * k), .5, .09) for k in (1, 1.13, 1.31))
    return [halls(put([(swell(moving(noise(d), (900, 160), (5200, 1200)), .06, .8), -3, 0), (level(many) * np.minimum(1, t / .1) * (1 - t) ** .5, -7, 0), (drum(80, 30, 5, .5, .5), -7, 0)]), 1.2, .18)]
@recipe
def in_step(): return [put([(swish(.16, 900, 6500, .85), -3, 0), (wood(1900, .10, 60, 1.6), -5, .13), (metal(3100, .3, 14, .6), -14, .13), (drum(120, 48, 9, .4, .25), -5, .13)])]
@recipe
def fly_hatches(): return [halls(put([(wet(.55, 22, 260, 1300), -2, 0), (wood(420 + 40 * i, .06, 70, 1.8), -5, .02), (chitin(9, .3), -10, .05), (wings(.55, slide(.55, 70, 175, .6), .5, .08) * np.linspace(0, 1, n(.55)) ** 1.5 * np.minimum(1, np.linspace(6, 0, n(.55))), -4, .12)]), .7, .10) for i in range(3)]
@recipe
def other_eyes(): return [put([(wings(.20, slide(.20, 240 + 30 * i, 440 + 40 * i)) * np.exp(-times(.20) * 13), -4, 0), (swish(.12, 2200, 8500, .3), -10, 0), (wood(900 + 70 * i, .06, 80, 1.5), -8, .035)]) for i in range(3)]
@recipe
def place_given(): return [halls(put([(wood(620, .10, 50, 1.7), -2, 0), (metal(1480, .5, 10, .5), -12, .005), (wings(.18, slide(.18, 190, 330)) * np.exp(-times(.18) * 15), -11, .03)]), .7, .12)]
@recipe
def come_back(): return [put([(wings(.42, slide(.42, 380, 170)) * swell(np.ones(n(.42)), .15, .6), -5, 0), (wood(620, .10, 50, 1.7), -6, 0), (wood(460, .12, 44, 1.7), -5, .09)])]
@recipe
def map_unrolled(): return [put([(swell(level(high(low(noise(.4), 7000), 1300) * np.abs(level(low(noise(.4), 40))) ** 2), .2, .5), -6, 0), (chitin(6, .25), -9, .04), (wings(.35, slide(.35, 170, 210)) * np.linspace(1, 0, n(.35)), -13, 0)])]
@recipe
def all_awake():                            # a hundred eyes: every wing at once, and under it a bell from the churchyard
    d = 1.5; t = times(d) / d; many = sum(wings(d, slide(d, 95 * k, 300 * k, .7), .5, .10) for k in (1, 1.09, 1.22, 1.37, 1.52))
    return [halls(put([(level(many) * np.minimum(1, t / .35) * (1 - t) ** .5, -1, 0), (metal(131, 2.4, 1.7, .5), -7, .22), (metal(196.5, 2.0, 2.2, .4), -13, .22), (drum(70, 27, 4, .3, .9), -3, .22), (chitin(18, .9), -13, .1), (level(np.sin(2 * np.pi * np.cumsum(slide(d, 900, 240)) / RATE) * (1 + np.sin(2 * np.pi * 31 * times(d)))) * (1 - t) ** 2 * np.minimum(1, t / .1), -17, .1)]), 2.0, .24)]
@recipe
def eye_opens(): return [put([(wet(.10, 3, 700, 2400), -4, 0), (wood(520 + 60 * i, .05, 85, 1.7), -9, .01), (level(np.sin(2 * np.pi * np.cumsum(slide(.16, 300, 420)) / RATE)) * np.exp(-times(.16) * 26), -11, .01)]) for i in range(4)]
@recipe
def never_saw_it():                         # breath is drawn in, a bow is torn over the strings, and wings are suddenly there
    out = []
    for i in range(3):
        d = .42; t = times(d) / d; gasp = moving(noise(.16), (500, 1500), (1800, 6500)) * np.linspace(0, 1, n(.16)) ** 1.6
        bow = sum(level(np.tanh(2.2 * np.sin(2 * np.pi * np.cumsum(slide(d, f * 1.03, f)) / RATE + 5 * low(noise(d), 60)[:n(d)]))) for f in (622 + 20 * i, 659 + 20 * i, 932 + 20 * i))
        out.append(halls(put([(gasp, -7, 0), (level(low(bow, 5200)) * np.minimum(1, t / .015) * (1 - t) ** 1.8, -5, .10), (wings(.32, slide(.32, 470, 210), .5, .10) * np.exp(-times(.32) * 7), -5, .10), (drum(110, 44, 9, .4, .3), -3, .10)]), 1.0, .16))
    return out
@recipe
def all_look_at_you():                      # every eye is open: two beats of a heart, and what whispers over it
    d = 1.3; t = times(d) / d; hiss = sum(moving(noise(d), (f, f * .8), (f * 1.3, f * 1.05)) for f in (900, 2100, 3600)); many = sum(wings(d, slide(d, 120 * k, 175 * k), .5, .10) for k in (1, 1.06, 1.19, 1.31))
    return [halls(put([(drum(74, 30, 7, .5, .12), 0, 0), (drum(66, 27, 6, .5, .10), -2, .27), (swell(level(hiss), .25, .7), -12, .05), (level(many) * np.minimum(1, t / .3) * (1 - t), -9, 0), (metal(98, 1.8, 2.4, .5), -15, .02)]), 1.6, .20)]
@recipe
def fly_hurt(): return [put([(wings(.24, slide(.24, 300 + 25 * i, 150), .4, .14) * np.exp(-times(.24) * 9), -2, 0), (wood(380 + 30 * i, .05, 85, 1.7), -4, 0), (chitin(3, .08), -9, 0)]) for i in range(4)]
@recipe
def fly_falls():                            # it can't hold itself up any more, falls on its back and turns on the floor
    out = []
    for i in range(2):
        d = 1.15; t = times(d) / d; stutter = (np.sin(2 * np.pi * np.cumsum(slide(d, 15, 6)) / RATE) > -.2) * 1.; spin = wings(d, slide(d, 230 + 20 * i, 95), .5, .12) * low(stutter, 90)[:n(d)] * (1 - t) ** .8
        out.append(put([(wings(.34, slide(.34, 260, 120), .4, .1) * np.linspace(1, .5, n(.34)), -3, 0), (wood(210, .10, 46, 1.8), -2, .36), (drum(130, 60, 12, .5, .2), -6, .36), (spin, -5, .38), (chitin(8, 1.0), -11, .4)]))
    return out
@loop
def dread_hums():                           # what somebody hears who is watched by too many eyes: their own heart, and wings that must be somewhere inside the walls
    d = 3.45; t = times(d); drone = level(wings(d, 52, .35, .02)) + .6 * level(wings(d, 78, .3, .03)); whisper = level(sum(moving(noise(d), (f, f), (f * 1.3, f * 1.3)) for f in (800, 1900))) * (.5 + .5 * np.sin(2 * np.pi * t / d * 2)) ** 2
    beats = put([(drum(62, 30, 8, .4, .06), 0, .30 + .8 * k) for k in range(4)] + [(drum(54, 27, 7, .4, .06), -4, .55 + .8 * k) for k in range(4)]).mean(1)[:n(d)]
    return [woven.around(level(low(drone, 900)) * .55 + .16 * whisper + 1.5 * np.pad(beats, (0, n(d) - len(beats))))]
@recipe
def eyes_close():                           # a hundred lids, one after the other, and the wings go down again
    d = 1.1; t = times(d) / d
    return [halls(put([(wood(470 * rng.uniform(.75, 1.3), .05, 90, 1.7), -7 - 5 * k / 14, .7 * (k / 14) ** 1.5) for k in range(14)] + [(wings(d, slide(d, 260, 90, .8), .5, .10) * (1 - t) ** 1.4, -6, 0), (metal(131, 1.8, 2.2, .5), -12, .55), (drum(62, 28, 6, .3, .3), -6, .60)]), 1.6, .22)]
@recipe
def one_sees_you(): return [halls(put([(wet(.09, 3, 800, 2500), -7, 0), (level(np.sin(2 * np.pi * np.cumsum(slide(.22, 520 + 40 * i, 780 + 40 * i)) / RATE)) * np.exp(-times(.22) * 15), -9, .02), (metal(1960 + 90 * i, .5, 9, .5), -14, .05), (wings(.25, slide(.25, 210, 360)) * np.exp(-times(.25) * 12), -9, .02)]), .8, .14) for i in range(2)]
@recipe
def vesna_death():                          # the last of them: a breath that isn't a fly's
    d = 1.9; t = times(d) / d; breath = sum(moving(noise(d), (f * .9, f * .7), (f * 1.15, f * .9)) * g for f, g in ((520, 1), (1150, .6), (2500, .3)))
    return [halls(put([(swell(level(breath), .18, .7), -3, .10), (fly_falls_part(), -5, 0), (metal(98, 2.6, 1.5, .5), -8, .30), (level(np.sin(2 * np.pi * np.cumsum(slide(d, 392, 294) * (1 + .012 * np.sin(2 * np.pi * 5.2 * times(d)))) / RATE)) * np.minimum(1, t / .2) * (1 - t) ** 1.5, -15, .15), (blast(1.0, 46, .8), -8, .36)]), 2.4, .30)]


def fly_falls_part(): return wings(.9, slide(.9, 240, 60), .5, .14) * np.linspace(1, 0, n(.9)) ** .8


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = carved.rng = woven.rng = flown.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): (woven.save_loop if name in loops else carved.save)(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made), 'loop' if name in loops else '')
