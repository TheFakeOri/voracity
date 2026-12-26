#!/usr/bin/env python3
"""Makes the sounds of Ismene and her tools: python3 tools/make_ismene_sounds.py assets/sounds [name ...]
Gut strings that are plucked, bowed and overtightened, needles on stone, and cloth that tears. All of it is calculated, except her voice,
which is made from two voices that are in assets/sounds already. Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import subprocess
import sys
import numpy as np
import make_menu_sounds as calc
import make_maud_sounds as carved
from make_menu_sounds import RATE, n, low, high, noise, times, halls, drum, metal, put
from make_maud_sounds import level, wood, chips, swish, shipped, woman

rng = calc.rng
recipes = {}
loops = set()                               # these go round without a seam


def recipe(f): recipes[f.__name__] = f; return f
def loop(f): loops.add(f.__name__); return recipe(f)


def string(hz, seconds=.8, bright=.5, fall=.996, bend=0.0):
    """A string that is plucked: a short noise that runs round and round and loses its edge on the way."""
    size = max(8, int(RATE / hz)); ring = low(rng.standard_normal(size * 3), 1500 + 9000 * bright)[size:2 * size]
    out = np.zeros(n(seconds)); prev = 0.0
    laps = len(out) // size + 1; line = []
    for _ in range(laps):
        line.append(ring); shifted = np.concatenate(([prev], ring[:-1])); prev = ring[-1]; ring = fall * (.5 * ring + .5 * shifted)
    out = np.concatenate(line)[:len(out)]
    if bend:                                # pulled tighter while it rings, or let go
        t = times(seconds); at = np.cumsum(1 + bend * np.exp(-t * 9)) - 1; out = np.interp(np.minimum(at, len(out) - 1), np.arange(len(out)), out)
    return level(out * np.minimum(1, times(seconds) / .0006))


def bowed(hz, seconds, rough=.3, beat=5.0):
    """The same string under a bow that never quite holds it."""
    t = times(seconds); slip = low(noise(seconds), 30); slip = slip / (np.abs(slip).max() + 1e-9)
    phase = np.cumsum(hz * (1 + .004 * slip)) / RATE
    x = sum(np.sin(2 * np.pi * k * phase + rng.uniform(0, 6.28)) / k ** 1.15 * (1 + .3 * np.sin(2 * np.pi * (beat + .7 * k) * t)) for k in range(1, 14))
    return level(level(x) + rough * level(high(low(noise(seconds), 5200), 1200)) * (.6 + .4 * slip))


def around(x, seam=.25):
    """Ends where it began."""
    k = n(seam); f = np.linspace(0, 1, k); y = x[k:].copy(); y[-k:] = y[-k:] * np.sqrt(1 - f) + x[:k] * np.sqrt(f)
    return y


def tear(seconds, tone=3200, rate=70):
    """Cloth that gives way thread by thread."""
    x = np.zeros(n(seconds + .05)); at = 0.0
    while at < seconds:
        d = rng.uniform(.004, .012); s = high(low(noise(d), tone * rng.uniform(.8, 1.8)), 700) * np.hanning(n(d)); a = n(at); x[a:a + len(s)] += s * rng.uniform(.3, 1); at += rng.exponential(1 / rate)
    return level(x)


def backwards(x, seconds): return x[:n(seconds)][::-1]


@recipe
def thread_swing(): return [put([(swish(.30, 500 + 60 * i, 6200, .38), -4, 0), (string(294 * r, .42, .7, .988, .10), -9, .06), (string(440 * r, .30, .8, .985, .10), -14, .075)]) for i, r in enumerate((1, 1.06, .94, 1.12))]
@recipe
def thread_hit(): return [put([(tear(.07, 3600, 260), -3, 0), (string(147 + 14 * i, .35, .9, .985, -.05), -3, 0), (level(low(noise(.2), 700) * np.exp(-times(.2) * 32)), -1, 0)]) for i in range(4)]
@recipe
def drawn(): return [put([(tear(.5, 1500, 34), -11, 0), (string(110, .5, .5, .99, .6), -4, 0)])]
@loop
def held_taut():                            # pulled as far as it goes, and it does not like it
    x = bowed(146.8, 2.6, .22, 7); y = bowed(220.6, 2.6, .15, 9); return [around(level(x + .55 * y + .25 * bowed(441, 2.6, .1, 13)))]
@recipe
def full_taut(): return [put([(string(587, .7, 1, .995), -3, 0), (string(880, .7, 1, .995), -5, .035), (metal(1174, .7, 7, .8), -16, .0)])]
@recipe
def taut_release(): return [put([(string(73 + 5 * i, 1.0, 1, .994, -.35), 0, 0), (swish(.42, 160, 5200, .30), -2, 0), (string(147 + 9 * i, .6, 1, .992, -.3), -5, .01), (tear(.16, 3400, 190), -9, .10), (drum(150, 60, 13, .3, .4), -5, .10)]) for i in range(3)]
@recipe
def blade_away(): return [put([(swish(.36, 220, 4400, .30), -2, 0), (string(196 + 12 * i, .5, .8, .99, .25), -6, .03)]) for i in range(2)]
@loop
def blade_turns():                          # a hoop of strings going round in the air
    d = 1.3; t = times(d); beat = (.5 + .5 * np.sin(2 * np.pi * 10 * t / 1.05)) ** 2.4
    return [around(level(level(low(high(noise(d), 380), 3000)) * beat + .30 * bowed(294, d, .1, 10) * (.4 + .6 * beat)))]
@recipe
def blade_stands(): return [put([(wood(230 + 24 * i, .22, 30, 1.6), 0, 0), (string(220 + 14 * i, .8, .8, .993, .04), -5, .004), (chips(.14, 6, 3400), -14, .01)]) for i in range(2)]
@recipe
def blade_back(): return [put([(wood(340 + 30 * i, .14, 46, 1.0), -4, 0), (string(330 + 20 * i, .55, .9, .991), -3, .004), (string(494 + 28 * i, .5, .9, .991), -7, .02)]) for i in range(2)]
@recipe
def sent_back():                            # the shot meets the strings: three of them answer at once
    return [halls(put([(string(392 * r, .8, 1, .994, -.12), -2, 0), (string(588 * r, .7, 1, .994, -.12), -4, .012), (string(988 * r, .5, 1, .993), -7, .02), (wood(520 * r, .10, 60, 2), -5, 0), (tear(.05, 5200, 300), -10, 0)]), .8, .14) for r in (1, 1.122, .891, 1.26)]
@recipe
def hole_opens(): return [halls(put([(tear(.55, 2300, 120), -2, 0), (backwards(drum(90, 34, 5, .1, .7), .6), -2, 0), (drum(110, 30, 4.5, .4, 1.1), 0, .52), (string(55, 1.2, .3, .996), -10, .52)]), 1.4, .25)]
@loop
def hole_draws():                           # air that goes in and does not come out
    d = 3.0; t = times(d); x = level(low(noise(d), 190, 3)) + .5 * level(low(high(noise(d), 300), 900)) * (.55 + .45 * np.sin(2 * np.pi * 1.6 * t)); y = np.sin(2 * np.pi * np.cumsum(41 + 3 * np.sin(2 * np.pi * .8 * t)) / RATE)
    return [around(level(x + .6 * y))]
@recipe
def hole_shuts(): return [halls(put([(backwards(swish(.5, 200, 5200, .5), .22), -4, 0), (drum(210, 34, 4, .9, 1.3), 1, .16), (tear(.12, 4200, 260), -5, .15), (string(65, 1.1, .6, .995, -.2), -7, .16)]), 1.2, .22)]
@recipe
def shot_swallowed(): return [put([(backwards(string(260 + 40 * i, .4, .6, .985), .16), -3, 0), (level(np.sin(2 * np.pi * np.cumsum(420 * np.exp(-times(.22) * 9)) / RATE) * np.hanning(n(.22))), -3, .05)]) for i in range(2)]
@recipe
def beam_wakes(): return [put([(level(bowed(330, .4, .3) * (times(.4) / .4) ** 2.5 * np.minimum(1, (.4 - times(.4)) / .02)), -4, 0), (string(330, .5, 1, .99, .3), -6, .28)])]
@loop
def beam_burns():                           # a hundred threads that hiss as they are drawn off
    d = 2.2; t = times(d); hiss = level(high(low(noise(d), 7600), 1900)) * (.7 + .3 * np.sin(2 * np.pi * 23 * t)); return [around(level(level(bowed(165, d, .1, 17)) + .7 * level(bowed(332, d, .1, 21)) + .55 * hiss))]
@recipe
def thimble_shot(): return [put([(drum(230, 62, 11, 1.4, .6), 0, 0), (metal(410 + 24 * i, .9, 6, .85), -7, 0), (level(low(noise(.35), 2600) * np.exp(-times(.35) * 15)), -3, 0), (wood(300, .12, 40, 1), -12, .22)]) for i in range(2)]
@recipe
def snag_down(): return [put([(tear(.16, 2600, 90), -7, 0), (metal(1900 + 160 * i, .25, 26, .7), -14, .05), (wood(260 + 20 * i, .14, 40, .8), -4, .06)]) for i in range(2)]
@recipe
def snag_bites(): return [put([(metal(1480 + 130 * i, .5, 13, .8), -7, 0), (string(98, .6, 1, .99, .7), -1, .01), (tear(.22, 3600, 170), -4, .01), (wood(170, .22, 26, 2), -2, 0)]) for i in range(2)]
@recipe
def star_hangs(): return [put([(swish(.4, 400, 5200, .6), -8, 0)] + [(string(440 * r, .8, .9, .994), -5 - i, .10 + .055 * i) for i, r in enumerate((1, 1.125, 1.333, 1.5, 1.778))])]
@recipe
def star_rays(): return [halls(put([(string(784 * r, .5, 1, .991, -.25), -2, 0), (string(1175 * r, .4, 1, .99, -.25), -4, .008), (level(high(low(noise(.28), 9000), 2600) * np.exp(-times(.28) * 17)), -6, 0), (drum(260, 90, 18, .3, .25), -7, 0)]), .7, .12) for r in (1, 1.122, 1.26)]
@recipe
def line_shot(): return [put([(swish(.20, 900, 7600, .25), -3, 0), (string(523 + 40 * i, .5, .9, .99, .5), -3, .07), (tear(.10, 4200, 120), -11, .06)]) for i in range(3)]
@recipe
def line_pull(): return [put([(swish(.46, 180, 3600, .45), -2, 0), (string(131 + 9 * i, .5, .6, .99, .8), -7, 0)]) for i in range(2)]
def buzz(seconds, hz, bend=0.0, rough=.35):
    """Wings of cloth and bone, far too fast to see: a buzz that is never quite steady."""
    t = times(seconds); slow = low(noise(seconds), 14); slow = slow / (np.abs(slow).max() + 1e-9); phase = np.cumsum(hz * (1 + .05 * slow + bend * t / seconds)) / RATE
    x = sum(np.sin(2 * np.pi * k * phase + rng.uniform(0, 6.28)) / k ** .8 for k in range(1, 18)); flap = .55 + .45 * np.sin(2 * np.pi * phase * .5)
    return level(level(high(x, 220)) * flap + rough * level(high(low(noise(seconds), 6000), 1500)) * flap)
def swell(x, rise, fall): t = np.linspace(0, 1, len(x)); return x * np.minimum(1, t / rise) * np.minimum(1, (1 - t) / fall)
@recipe
def wasps_loose():                          # the threads tear and five pairs of wings wake up, one after the other. Stereo
    parts = [(swell(buzz(1.1, 118 * r, .5), .35, .5), -7, .06 + .11 * i) for i, r in enumerate((1, 1.12, .94, 1.2, 1.06))] + [(tear(.30, 3400, 150), -5 - i, .11 * i) for i in range(5)]
    return [halls(put(parts + [(string(98, 1.2, .8, .996, .5), -3, 0), (string(147, 1.0, .8, .996, .5), -5, .1), (drum(130, 40, 5, .5, .9), -1, .02)]), 1.2, .18)]
@recipe
def wasp_wings(): return [swell(buzz(.42, 128 + 11 * i, .06 * (i - 1)), .3, .45) for i in range(4)]
@recipe
def wasp_dart(): return [put([(swell(buzz(.30, 150 + 14 * i, .9), .5, .3), -3, 0), (swish(.20, 1400, 8800, .4), -4, .20), (metal(2600 + 180 * i, .22, 24, .5), -15, .22)]) for i in range(3)]
@recipe
def wasp_sting(): return [put([(string(620 + 60 * i, .25, 1, .98, -.3), -3, 0), (level(high(low(noise(.12), 8500), 1800) * np.exp(-times(.12) * 45)), -2, 0), (wood(330 + 30 * i, .08, 70, 1.6), -4, 0)]) for i in range(3)]
@recipe
def wasp_falls(): return [put([(swell(buzz(.55, 140 + 10 * i, -.6, .5), .05, .7), -2, 0), (tear(.24, 2800, 110), -5, .05), (metal(2100 + 170 * i, .4, 14, .6), -12, .42), (wood(700 + 60 * i, .07, 90, 1.6), -5, .42), (wood(520, .06, 100, 1.6), -9, .52)]) for i in range(2)]
@recipe
def blade_glances(): return [put([(metal(1240 + 150 * i, .7, 9, .75), -3, 0), (string(392 + 40 * i, .5, 1, .991, .4), -4, .005), (level(high(noise(.05), 3000) * np.exp(-times(.05) * 90)), -5, 0)]) for i in range(2)]
@recipe
def needle_step(): return [put([(wood(1250 + 130 * i, .05, 130, 1.7), -2, 0), (wood(1000 + 110 * i, .05, 130, 1.5), -5, .028 + .004 * i), (metal(3300 + 200 * i, .08, 70, .5), -20, 0)]) for i in range(5)]
@recipe
def ismene_hurt(): return [woman(shipped(sys.argv[1], f'orsin_hurt_{i}'), 1.29 + .025 * i, 1.05) for i in (4, 3, 2, 1)]
@recipe
def ismene_death(): return [put([(woman(shipped(sys.argv[1], f'orsin_death_{i}'), 1.28, 1.32), 0, 0), (string(110, 1.4, .8, .996, -.4), -8, .5), (string(82, 1.6, .8, .996, -.4), -9, .8)]).mean(1) for i in (2, 1)]


def save_loop(path, x):
    """No fade and no cut: only as loud as the others."""
    win = n(.1); loud = np.sqrt(np.convolve(x * x, np.ones(win) / win).max()); x = np.tanh(x * calc.db(-15) / loud); x *= min(1, calc.db(-1.5) / np.abs(x).max())
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', '-c:a', 'libvorbis', '-q:a', '4', path], input=(x * 32767).astype('<i2').tobytes(), check=True)


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = carved.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): (save_loop if name in loops else carved.save)(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made), 'loop' if name in loops else '')
