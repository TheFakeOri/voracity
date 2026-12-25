#!/usr/bin/env python3
"""Makes the sounds of the menus and of the match: python3 tools/make_menu_sounds.py assets/sounds
Everything here is calculated, no recording is involved. Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import subprocess
import sys
import numpy as np
from scipy.signal import butter, sosfilt, fftconvolve

RATE = 48000
rng = np.random.default_rng(7)


def n(seconds): return int(round(seconds * RATE))
def db(x): return 10 ** (x / 20)
def low(x, hz, order=2): return sosfilt(butter(order, hz, 'low', fs=RATE, output='sos'), x, axis=0)
def high(x, hz, order=2): return sosfilt(butter(order, hz, 'high', fs=RATE, output='sos'), x, axis=0)
def noise(seconds, wide=1): return rng.standard_normal((n(seconds), wide)) if wide > 1 else rng.standard_normal(n(seconds))
def times(seconds): return np.arange(n(seconds)) / RATE


def room(seconds, dark=2600):
    """The echo of a large stone hall, for both ears."""
    t = times(seconds)[:, None]
    x = noise(seconds, 2) * np.exp(-t * 6.9 / seconds) * np.minimum(1, t / .02)
    x = low(x, dark) * .6 + low(x, 700) * .8
    return x / np.sqrt((x ** 2).sum(0))


def halls(x, seconds=2.6, wet=.35, dark=2600):
    x = x if x.ndim > 1 else np.stack([x, x], 1)
    tail = np.stack([fftconvolve(x[:, i], room_[:, i]) for i, room_ in ((0, room(seconds, dark)), (1, room(seconds, dark)))], 1)
    out = tail * wet
    out[:len(x)] += x
    return out


def sweep(f0, f1, fall, seconds):
    """A skin that is struck: the pitch drops fast, then it rings out."""
    t = times(seconds)
    f = f1 + (f0 - f1) * np.exp(-t * 26)
    return np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.exp(-t * fall) * np.minimum(1, t / .002)


def drum(f0=150, f1=46, fall=3.4, slap=.35, seconds=1.8):
    t = times(seconds)
    x = np.tanh(1.7 * sweep(f0, f1, fall, seconds)) + .35 * sweep(f0 * 1.52, f1 * 1.59, fall * 2.2, seconds)
    x += slap * low(noise(seconds), 1500) * np.exp(-t * 42)
    return x + .10 * high(low(noise(seconds), 4200), 900) * np.exp(-t * 85)


def metal(base, seconds=2.4, fall=2.2, bright=1.0):
    t, x = times(seconds), 0
    for i, r in enumerate((1, 1.483, 1.932, 2.546, 2.630, 3.367, 4.151, 5.02)):
        f = base * r * (1 + rng.uniform(-.004, .004))
        x = x + np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28)) * np.exp(-t * fall * (1 + .55 * i)) * bright ** i / (1 + .5 * i)
    return x * np.minimum(1, t / .003)


def put(parts):
    """Lays sounds over each other: (sound, level in dB, start in seconds)."""
    parts = [(x if x.ndim > 1 else np.stack([x, x], 1), g, at) for x, g, at in parts]
    out = np.zeros((max(n(at) + len(x) for x, _, at in parts), 2))
    for x, g, at in parts: out[n(at):n(at) + len(x)] += x / np.abs(x).max() * db(g)
    return out


def growl(seconds, base=52):
    """Something large breathes in the dark."""
    t = times(seconds)
    f = base * (1 + .10 * np.sin(2 * np.pi * .31 * t) + .05 * low(noise(seconds), 9) / .02)
    x = np.sign(np.sin(2 * np.pi * np.cumsum(f) / RATE)) * .5 + noise(seconds) * .25
    x *= .55 + .45 * np.sin(2 * np.pi * np.cumsum(17 + 5 * np.sin(2 * np.pi * .5 * t)) / RATE)
    x = low(x, 420, 4) + .30 * high(low(x, 1100), 500)
    return x * np.sin(np.pi * np.minimum(1, t / seconds)) ** 1.4


def swell(seconds, hz):
    t = times(seconds)
    x = sum(np.sin(2 * np.pi * hz * r * t + rng.uniform(0, 6.28)) / (1 + i) for i, r in enumerate((1, 1.003, 1.5, 2.006, 2.99)))
    return (x + .5 * low(noise(seconds), 600)) * (t / seconds) ** 2.6 * np.minimum(1, (seconds - t) / .03)


def chord(notes, seconds, voices=5, soft=1.75):
    """Low strings, far away, held."""
    t, out = times(seconds), np.zeros((n(seconds), 2))
    for f, g in notes:
        for v in range(voices):
            tune = f * (1 + (v - (voices - 1) / 2) * .0016)
            pan = .5 + .42 * np.sin(v * 2.4 + f)
            move = .75 + .25 * np.sin(2 * np.pi * (v + 1) / seconds * t + rng.uniform(0, 6.28))
            phase, x = rng.uniform(0, 6.28), 0
            for h in range(1, 13):
                if f * h > 2400: break
                x = x + np.sin(2 * np.pi * tune * h * t + phase * h) / h ** soft
            out += (x * move * g)[:, None] * np.array([np.cos(pan * np.pi / 2), np.sin(pan * np.pi / 2)])
    return out


def drone():
    """Behind the menus: four dark chords, breath and a drum that is far away. A loop of 56 seconds."""
    D1, A1, B1, F2, G1 = 36.71, 55.0, 58.27, 87.31, 49.0
    chords = [[(D1 * 2, 1), (A1 * 2, .7), (D1 * 4, .5), (F2 * 2, .34)], [(B1, 1), (F2, .7), (D1 * 4, .5), (F2 * 2, .32)],
              [(G1, 1.05), (D1 * 2, .8), (B1 * 2, .45), (D1 * 4, .42)], [(A1, 1.05), (82.41, .7), (A1 * 2, .5), (D1 * 4, .36)]]
    each, over = 14.0, 5.0
    whole = n(each * 4)
    out = np.zeros((whole, 2))
    def lay(x, at, gain):
        k = (np.arange(len(x)) + n(at)) % whole                    # what goes over the end comes in at the beginning
        np.add.at(out, k, x * gain)
    for i, c in enumerate(chords):
        x = chord(c, each + over)
        t = times(each + over)
        ramp = np.sin(np.clip(np.minimum(t, each + over - t) / over, 0, 1) * np.pi / 2)
        lay(x * ramp[:, None], i * each, .16)
        hit = np.stack([drum(95, 38, 1.9, .10, 3.0)] * 2, 1)
        lay(low(hit, 180), i * each + .1, .30), lay(low(hit, 180), i * each + .85, .16)
        if i % 2: lay(np.stack([metal(293.7, 7, .7, .62), metal(294.4, 7, .7, .62)], 1), i * each + 7.2, .012)
    t = np.arange(whole) / RATE
    air = low(high(noise(each * 4 + 1, 2), 240), 900)
    x = air[:whole].copy(); f = np.linspace(0, 1, n(1))[:, None]
    x[:n(1)] = x[:n(1)] * np.sqrt(f) + air[whole:whole + n(1)] * np.sqrt(1 - f)
    out += x * (.030 + .020 * np.sin(2 * np.pi * 5 * t / t[-1]))[:, None]
    hall = room(4.5, 1800)                                         # the echo goes round as well
    wet = np.stack([np.fft.irfft(np.fft.rfft(out[:, i]) * np.fft.rfft(hall[:, i], whole), whole) for i in (0, 1)], 1)
    return out * .55 + wet * .6


def back(): return put([(low(high(noise(.05), 300), 2600) * np.exp(-times(.05) * 120), 0, 0), (sweep(420, 170, 40, .12), -5, .004)])
def end(x, last): k = np.ones(len(x)); m = n(last); k[-m:] = np.cos(np.linspace(0, np.pi / 2, m)) ** 2; return x * k[:, None]


SOUNDS = {
    'menu_drone': (drone, -20),
    'menu_back': (back, -9),
    'menu_lock': (lambda: end(halls(put([(drum(170, 52, 4.2, .5), 0, 0), (metal(311, 1.8, 3.2, .7), -15, .01), (metal(98, 2.2, 2.0, .7), -9, 0)]), 2.0, .30), 1.2), -3),
    'drum_far': (lambda: end(halls(drum(130, 43, 2.8, .25), 2.6, .5, 1500), 1.4), -4),
    'drum_big': (lambda: end(halls(put([(drum(165, 40, 2.0, .45, 2.6), 0, 0), (metal(73, 3.0, 1.3, .6), -12, 0), (swell(.9, 73.4), -10, 0)][:2]), 3.4, .45), 1.8), -2),
    'count': (lambda: end(halls(drum(210, 74, 9, .5, .7), 1.3, .30), .8), -6),
    'rise': (lambda: end(halls(put([(swell(1.6, 73.4), 0, 0), (swell(1.6, 110), -7, 0)]), 2.2, .4), 1.2), -8),
    'hunger': (lambda: end(halls(put([(growl(3.4), 0, 0), (growl(3.0, 39), -3, .2), (drum(120, 33, 1.5, .2, 3.0), 1, .5), (swell(1.2, 65.4), -9, 0)]), 3.2, .35, 1700), 1.6), -2),
}


def write(folder, name):
    make, peak = SOUNDS[name]
    x = make()
    x = x / np.abs(x).max()
    if name == 'menu_drone': x = np.tanh(x * 1.2) / np.tanh(1.2); x *= db(-4) / np.abs(x).max()
    else: x *= db(-1.5 if peak > -4 else peak)
    raw = (x * 32767).astype('<i2').tobytes()
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '2', '-i', '-', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', '-c:a', 'libvorbis', '-q:a', '4', f'{folder}/{name}.ogg'], input=raw, check=True)
    m = x.mean(1)
    print(f'{name}: {len(x) / RATE:.2f} s, peak {20 * np.log10(np.abs(x).max()):.1f}, level {20 * np.log10(np.sqrt((m * m).mean())):.1f} dB')


if __name__ == '__main__':
    for sound in sys.argv[2:] or SOUNDS: write(sys.argv[1], sound)
