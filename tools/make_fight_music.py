#!/usr/bin/env python3
"""Composes and calculates the music of a fight: python3 tools/make_fight_music.py assets/sounds
Four layers of exactly the same length, which the game lays over each other as a fight grows (src/app/sounds.cpp): fight_calm is always there,
fight_pulse comes when opponents meet, fight_drive when they hurt each other, fight_last in a round that may decide the match.
No recording is involved. Needs numpy, scipy and ffmpeg. How loud each one is: assets/sounds/sounds.json"""
import subprocess
import sys
import numpy as np
from make_menu_sounds import RATE, chord, drum, db, high, low, metal, n, noise, room, times

BPM, BARS = 96, 16
BEAT = 60 / BPM
WHOLE = n(BARS * 4 * BEAT)                                  # 40 seconds, and then from the beginning
rng = np.random.default_rng(11)


def hz(note): return 440 * 2 ** ((note - 69) / 12)


# Two bars each: D minor, B flat, G minor, A, D minor, F, B flat, A with its sharp third, which wants to go home. (bass, the notes above it)
CHORDS = [(38, (62, 65, 69)), (34, (58, 62, 65)), (31, (58, 62, 67)), (33, (57, 64, 69)),
          (38, (62, 65, 69)), (41, (60, 65, 69)), (34, (58, 65, 70)), (33, (57, 61, 64))]


class Tape:
    """Two channels that go round: what lasts beyond the end is heard at the beginning."""
    def __init__(self): self.x = np.zeros((WHOLE, 2))

    def lay(self, x, beat, gain=0., pan=.5):
        if x.ndim == 1: x = x[:, None] * np.array([np.cos(pan * np.pi / 2), np.sin(pan * np.pi / 2)]) * 1.414
        k = (np.arange(len(x)) + n(beat * BEAT)) % WHOLE
        np.add.at(self.x, k, x * db(gain))

    def hall(self, seconds, dark, wet, dry=1.):
        r = room(seconds, dark)
        tail = np.stack([np.fft.irfft(np.fft.rfft(self.x[:, i]) * np.fft.rfft(r[:, i], WHOLE), WHOLE) for i in (0, 1)], 1)
        self.x = self.x * dry + tail * wet
        return self


def saw(f, t, bright, vibrato=0.):
    """A bowed string or a horn: overtones that grow weaker by `bright` each."""
    phase = 2 * np.pi * f * t + vibrato * np.sin(2 * np.pi * 5.3 * t) * np.minimum(1, t / .4)
    return sum(np.sin(h * phase + h * h * .7) * bright ** (h - 1) / h ** .6 for h in range(1, 15) if f * h < 7000)


def bow(note, length, bright=.62, attack=.012, release=.09):
    """One short stroke of a section of low strings."""
    t = times(length + release)
    x = sum(saw(hz(note) * (1 + d), t, bright) for d in (-.0021, .0004, .0024))
    x += .25 * high(low(noise(len(t) / RATE + 1e-9)[:len(t)], 3200), 900) * np.exp(-t * 60)
    return x * np.minimum(1, t / attack) * np.exp(-t * 2.4 / length) * np.clip((length + release - t) / release, 0, 1) / 4


def horn(note, length, attack=.10, release=.35, bright=.60, vibrato=.10):
    t = times(length + release)
    open_ = np.minimum(1, t / attack) * np.clip((length + release - t) / release, 0, 1)
    dull, clear = saw(hz(note), t, bright * .62, vibrato) + saw(hz(note) * 1.0026, t, bright * .62, vibrato), saw(hz(note) * .9985, t, bright, vibrato)
    return (dull + clear * open_ ** 2) * open_ * (.82 + .18 * np.minimum(1, t / length)) / 4


def voices(note, length, attack=.5, release=.9):
    """A choir far away, on a dark vowel."""
    t = times(length + release)
    x = 0
    for d in (-.004, -.0015, .001, .0035):
        x = x + saw(hz(note) * (1 + d), t, .80, .16 + 30 * abs(d))
    x = low(x, 900, 2) + .5 * high(low(x, 1250), 500)
    return x * np.minimum(1, t / attack) ** 1.5 * np.clip((length + release - t) / release, 0, 1) ** 1.3 / 6


def skin(strong=1.):
    x = drum(150 + 30 * strong, 50 + rng.uniform(-1.5, 1.5), 4.6, .30 * strong, 1.3)
    return x * strong


def stick(strong=1.):
    """The rim of a drum, or a small frame drum."""
    t = times(.22)
    x = high(low(noise(.22), 5200), 700) * np.exp(-t * 46) * .5 + np.sin(2 * np.pi * (215 + 120 * np.exp(-t * 90)) * t) * np.exp(-t * 30)
    return x * strong


def brush(strong=1.):
    t = times(.12)
    return high(noise(.12), 5200) * np.exp(-t * 62) * strong * np.minimum(1, t / .002)


def rise(beats):
    """Metal that is stroked, louder and louder."""
    t = times(beats * BEAT)
    return high(low(noise(beats * BEAT), 9000), 2300) * (t / t[-1]) ** 3.2 * np.minimum(1, (t[-1] - t) / .05 + 1e-9)


def calm():
    tape = Tape()
    each, over = 8 * BEAT, 3.0
    for i, (bass, above) in enumerate(CHORDS):
        x = chord([(hz(bass), 1), (hz(bass + 12), .55)] + [(hz(a - 12), .34) for a in above], each + over, 4, 1.9)
        t = times(each + over)
        tape.lay(x * np.sin(np.clip(np.minimum(t, each + over - t) / over, 0, 1) * np.pi / 2)[:, None], i * 8, -16)
        tape.lay(low(skin(.8), 170), i * 8, -13), tape.lay(low(skin(.5), 170), i * 8 + 1.5, -16)
        if i % 2: tape.lay(horn(above[1] - 12, 5 * BEAT, 1.2, 1.5, .42), i * 8 + 1, -25, .36)
    return tape.hall(3.6, 1900, .7, .7)


def pulse():
    tape = Tape()
    for i, (bass, above) in enumerate(CHORDS):
        for bar in range(2):
            at = i * 8 + bar * 4
            for beat, strong in ((0, 1.), (1.5, .55), (2.5, .75), (3.5, .4)): tape.lay(skin(strong), at + beat, -8, .5 + .06 * (beat % 1))
            for k in range(8):                                # the low strings walk in eighths
                note = bass + (12 if k in (3, 6) else 0)
                tape.lay(bow(note, BEAT * .40, .60), at + k / 2, -8 + (2.5 if k % 4 == 0 else 0) + rng.uniform(-.6, .6), .42)
                tape.lay(bow(note + 12, BEAT * .36, .52), at + k / 2, -13 + (2 if k % 4 == 0 else 0), .62)
        tape.lay(stick(.8), i * 8 + 7, -17, .64), tape.lay(stick(.6), i * 8 + 7.5, -18, .64)
    return tape.hall(1.9, 2600, .30)


def drive():
    tape = Tape()
    steps = (0, 1, 2, 1, 0, 2, 1, 2)                           # through the chord in sixteenths
    for i, (bass, above) in enumerate(CHORDS):
        for bar in range(2):
            at = i * 8 + bar * 4
            for k in range(16):
                note, loud = above[steps[k % 8]], (3 if k % 4 == 0 else 0) + (1.5 if k in (6, 14) else 0)
                tape.lay(bow(note, BEAT * .21, .58, .006, .05), at + k / 4, -16 + loud + rng.uniform(-.8, .8), .30 + .02 * steps[k % 8])
                if k % 2 == 0: tape.lay(bow(note + 12, BEAT * .2, .50, .006, .05), at + k / 4, -22 + loud, .74)
                if k % 2: tape.lay(brush(.5 + .5 * (k % 4 == 3)), at + k / 4, -31, .66)
            for beat, strong in ((.75, .6), (1, 1.), (1.75, .5), (2.75, .6), (3, 1.), (3.25, .5)): tape.lay(stick(strong), at + beat, -14, .60 - .05 * beat)
            tape.lay(skin(.9), at + 2, -11), tape.lay(skin(.7), at + 3.75, -13)
        for note, pan in ((bass + 12, .45), (above[0], .36), (above[2], .58)):      # brass on the change
            tape.lay(horn(note, BEAT * 1.1, .03, .30, .70, 0), i * 8, -19, pan), tape.lay(horn(note, BEAT * .4, .02, .22, .70, 0), i * 8 + 5.5, -21, pan)
        if i % 4 == 3: tape.lay(rise(4), i * 8 + 4, -21, .5), tape.lay(np.stack([metal(196, 3.2, 1.1, .8), metal(197.3, 3.2, 1.1, .8)], 1), i * 8 + 8, -30)
        if i % 2: [tape.lay(skin(.5 + .1 * k), i * 8 + 6 + k / 2, -13, .3 + .13 * k) for k in range(4)]
    return tape.hall(1.7, 3200, .28)


# The theme for a round that may be the last one: (note, beats).
THEME = [(62, 3), (65, 1), (69, 4), (70, 3), (69, 1), (65, 4), (67, 3), (70, 1), (74, 4), (73, 2), (69, 2), (64, 4),
         (74, 3), (72, 1), (69, 4), (72, 3), (69, 1), (65, 4), (70, 2), (69, 2), (65, 2), (62, 2), (64, 4), (61, 4)]


def last():
    tape = Tape()
    at = 0
    for note, long in THEME:
        tape.lay(voices(note, long * BEAT * .96, .22 if long < 3 else .4), at, -12, .42), tape.lay(voices(note - 12, long * BEAT * .96, .3), at, -15, .60)
        tape.lay(horn(note - 12, long * BEAT * .93, .08, .3, .62), at, -19, .5)
        at += long
    assert at == BARS * 4
    for i, (bass, above) in enumerate(CHORDS):
        tape.lay(np.stack([metal(hz(bass + 36), 6, .6, .55), metal(hz(bass + 36) * 1.003, 6, .6, .55)], 1), i * 8, -23)       # a bell
        t = times(8 * BEAT)                                   # high strings that tremble
        for j, note in enumerate((above[2] + 12, above[1] + 12)):
            x = saw(hz(note), t, .55) + saw(hz(note) * 1.003, t, .55)
            tape.lay(x * (.6 + .4 * np.sin(2 * np.pi * 4 / BEAT * t)) * np.minimum(1, np.minimum(t, t[-1] - t) / .25), i * 8, -37, .3 + .4 * j)
    return tape.hall(3.2, 2600, .55, .8)


LAYERS = {'fight_calm': calm, 'fight_pulse': pulse, 'fight_drive': drive, 'fight_last': last}


def write(folder, name):
    x = LAYERS[name]().x
    x = low(high(np.concatenate([x, x]), 28), 11000)[WHOLE:]           # the second time round, so that nothing jumps where it begins again
    x = np.tanh(x / np.sqrt((x ** 2).mean()) * .16 * 1.2) / 1.2      # all of them equally loud, and the hardest strokes a little softer
    x *= min(1, db(-1) / np.abs(x).max())
    raw = (x * 32767).astype('<i2').tobytes()
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '2', '-i', '-', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', '-c:a', 'libvorbis', '-q:a', '3', f'{folder}/{name}.ogg'], input=raw, check=True)
    m = x.mean(1)
    print(f'{name}: {len(x) / RATE:.3f} s, peak {20 * np.log10(np.abs(x).max()):.1f}, level {20 * np.log10(np.sqrt((m * m).mean())):.1f} dB')


if __name__ == '__main__':
    for layer in sys.argv[2:] or LAYERS: write(sys.argv[1], layer)
