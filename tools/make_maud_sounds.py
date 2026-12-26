#!/usr/bin/env python3
"""Makes the sounds of Maud and her pieces: python3 tools/make_maud_sounds.py assets/sounds [name ...]
Heavy carved wood on stone, and what shines inside it. All of it is calculated, except her voice, which is made from two voices that
are in assets/sounds already. Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import subprocess
import sys
import numpy as np
import make_menu_sounds as calc
from make_menu_sounds import RATE, n, db, low, high, noise, times, halls, drum, metal, put, sweep

rng = calc.rng
recipes = {}


def recipe(f): recipes[f.__name__] = f; return f


def level(x, to=1.0): return x / (np.abs(x).max() + 1e-9) * to


def wood(base, seconds=.5, fall=16.0, hard=1.0):
    """A block of hard wood that is struck: a few short, uneven partials and the click of the blow."""
    t, x = times(seconds), 0
    for i, r in enumerate((1, 1.71, 2.43, 3.18, 4.42, 5.67)):
        x = x + np.sin(2 * np.pi * base * r * (1 + rng.uniform(-.03, .03)) * t + rng.uniform(0, 6.28)) * np.exp(-t * fall * (1 + .7 * i)) / (1 + .8 * i)
    click = high(low(noise(seconds), 6500), 1400) * np.exp(-t * 260) * hard
    return level(x * np.minimum(1, t / .0008) + .5 * click)


def grit(seconds, tone=1800, rough=26.0):
    """Stone under something heavy that is pushed: noise that catches and lets go."""
    t = times(seconds)
    catch = low(np.abs(noise(seconds)), rough); catch = (catch / catch.max()) ** 2
    body = low(high(noise(seconds), 90), tone)
    return level(body * (.25 + catch) * np.minimum(1, t / .04) * np.minimum(1, (seconds - t) / .09))


def chips(seconds, count, tone=2600):
    """Splinters that come down after the blow."""
    x = np.zeros(n(seconds + .2))
    for _ in range(count):
        at = seconds * rng.random() ** 1.7
        s = wood(rng.uniform(.6, 1.7) * tone * .4, .09, 60, 1.4) * rng.uniform(.15, .8) * (1 - .7 * at / seconds)
        a = n(at); x[a:a + len(s)] += s[:len(x) - a]
    return level(x)


def swish(seconds, lo, hi, peak=.4):
    t = times(seconds) / seconds
    return level(low(high(noise(seconds), lo), hi) * np.exp(-((t - peak) / .20) ** 2))


def shine(base, seconds=1.0, fall=5.0):
    """What is alight inside the pieces: glass far away, a little out of tune, that swells before it fades."""
    t = times(seconds)
    x = sum(np.sin(2 * np.pi * base * r * t + rng.uniform(0, 6.28)) / (1 + i) for i, r in enumerate((1, 1.006, 1.498, 2.004, 2.99)))
    return level(x * np.exp(-t * fall) * np.minimum(1, t / .05))


@recipe
def pawn_fling(): return [put([(swish(.30, 300 + 40 * i, 5200, .42), -5, 0), (wood(620 + 55 * i, .16, 42, .8), -12, .05)]) for i in range(4)]
@recipe
def pawn_burst():
    return [put([(wood(210 + 24 * i, .35, 20, 1.6), 0, 0), (level(low(noise(.4), 900) * np.exp(-times(.4) * 18)), -4, 0), (chips(.28, 13), -7, .02), (shine(880 + 60 * i, .4, 11), -21, 0)]) for i in range(4)]
@recipe
def pawn_crowned():                         # the eighth one. Stereo
    return [halls(put([(drum(170, 62, 7, .5, .8), 0, 0), (wood(150 + 12 * i, .5, 13, 1.6), -2, 0), (chips(.55, 30), -8, .03), (metal(523 + 20 * i, 1.6, 4.2, .8), -15, .01), (shine(1046, 1.2, 4), -18, .02)]), 1.2, .22) for i in range(2)]
@recipe
def piece_down():                           # a carved figure as tall as a man is set on the stones
    return [put([(wood(96 + 9 * i, .6, 11, .9), 0, 0), (drum(120, 52, 11, .3, .5), -3, 0), (wood(180 + 14 * i, .3, 22, .4), -9, .055), (grit(.22, 1500), -15, .05)]) for i in range(3)]
@recipe
def piece_slide(): return [put([(grit(.62, 1300 + 250 * i, 20 + 6 * i), 0, 0), (level(low(noise(.62), 160) * np.hanning(n(.62))), -5, 0), (wood(130 + 12 * i, .3, 18, .5), -9, .0)]) for i in range(3)]
@recipe
def squares_open():                         # one after the other, each a step higher
    return [halls(put([(shine(b * r, .9, 5), -4 - 1.5 * i, .02 + .075 * i) for i, r in enumerate((1, 1.189, 1.498))] + [(wood(300 * r, .12, 40, .6), -13, .02 + .075 * i) for i, r in enumerate((1, 1.2, 1.5))]), 1.4, .30) for b in (392, 440, 415)]
@recipe
def square_snaps(): return [put([(shine(1174 + 90 * i, .35, 13), -4, 0), (wood(420 + 50 * i, .22, 30, 1.8), -2, 0), (chips(.2, 9, 3400), -10, .01)]) for i in range(3)]
@recipe
def towers_roll():                          # two at once
    out = []
    for i in range(2):
        d, t = 1.0, times(1.0)
        rumble = level(low(noise(d), 140, 3) * (.55 + .45 * np.sin(2 * np.pi * (7.5 + i) * t)) * np.minimum(1, t / .05) * np.minimum(1, (d - t) / .4))
        out.append(put([(rumble, 0, 0), (grit(1.0, 900, 14), -7, 0)] + [(wood(88 + 7 * k, .25, 17, .7), -8 - k, .03 + .13 * k) for k in range(6)]))
    return out
@recipe
def tower_strikes(): return [put([(wood(118 + 10 * i, .5, 13, 1.5), 0, 0), (drum(150, 58, 9, .6, .6), -2, 0), (chips(.35, 14), -11, .02)]) for i in range(2)]
@recipe
def tempo(): return [put([(swish(.30, 260, 3600, .35), -4, 0), (wood(880 + 90 * i, .09, 60, 1.2), -9, .0), (wood(1170 + 90 * i, .09, 60, 1.2), -11, .11)]) for i in range(3)]
@recipe
def queen_called():                         # something very large leaves the ground somewhere. Stereo
    t = times(.7); fall = level(np.sin(2 * np.pi * np.cumsum(980 - 720 * (t / .7) ** 1.6) / RATE) * (t / .7) ** 2 * np.minimum(1, (.7 - t) / .02))
    return [halls(put([(shine(196, 1.2, 2.2), -4, 0), (metal(131, 2.0, 2.4, .6), -9, 0), (fall, -17, .05), (swish(.75, 120, 2400, .85), -6, 0)]), 2.2, .35)]
@recipe
def queen_lands():                          # and comes down, and the ground opens along eight lines. Stereo
    out = []
    for i in range(2):
        cracks = [(wood(140 + 22 * k, .3, 18, 1.8), -5 - 1.4 * k, .10 + .075 * k) for k in range(5)]
        out.append(halls(put([(drum(190, 38, 3.2, .7, 1.8), 1, 0), (wood(62, .9, 7, 1.6), -3, 0), (grit(.9, 700, 16), -8, .05), (chips(.9, 46, 1900), -10, .08), (metal(98 + 6 * i, 2.8, 1.8, .7), -13, .02), (shine(294, 1.6, 3), -13, .08)] + cracks), 2.4, .28))
    return out


def shipped(folder, name):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f'{folder}/{name}.ogg', '-ac', '1', '-ar', str(RATE), '-f', 'f32le', '-'], check=True, capture_output=True).stdout
    return np.frombuffer(raw, '<f4').astype(float)
def woman(x, by, longer=1.12):
    """The same breath from a smaller throat: played faster and stretched back again."""
    f = f'asetrate={int(RATE * by)},aresample={RATE},atempo={1 / by / longer:.4f}'
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'f32le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-af', f, '-f', 'f32le', '-'], input=x.astype('<f4').tobytes(), check=True, capture_output=True).stdout
    y = np.frombuffer(raw, '<f4').astype(float)
    return level(high(y, 170) + .25 * high(y, 2600))
@recipe
def maud_hurt(): return [woman(shipped(sys.argv[1], f'orsin_hurt_{i}'), 1.42 + .03 * i) for i in (1, 2, 3, 4)]
@recipe
def maud_death(): return [woman(shipped(sys.argv[1], f'orsin_death_{i}'), 1.40, 1.25) for i in (1, 2)]


def save(path, x):
    heard = np.abs(x if x.ndim == 1 else x.max(1)) > np.abs(x).max() * db(-56); x = x[:np.nonzero(heard)[0][-1] + n(.02)]
    x = x if x.ndim > 1 and path.split('/')[-1].split('_')[0] in ('queen', 'pawn') and np.abs(x[:, 0] - x[:, 1]).max() > 1e-6 else x.reshape(len(x), -1).mean(1)      # only what fills the room has two sides
    k = min(n(.03), len(x)); x[-k:] = (x[-k:].T * np.linspace(1, 0, k)).T
    # As loud as the other sounds of the game before sounds.json: -16 dB over the loudest tenth of a second.
    m = x if x.ndim == 1 else x.mean(1); win = max(1, n(.1)); loud = np.sqrt(np.convolve(m * m, np.ones(win) / win).max()); x = np.tanh(x * min(db(-13) / loud, 3 / np.abs(x).max()) * .9); x *= min(1, db(-1.5) / np.abs(x).max())
    raw = (x * 32767).astype('<i2').tobytes()
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1' if x.ndim == 1 else '2', '-i', '-', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', '-c:a', 'libvorbis', '-q:a', '4', path], input=raw, check=True)


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    for name in sys.argv[2:] or list(recipes):
        calc.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): save(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', x)
        print(name, len(made))
