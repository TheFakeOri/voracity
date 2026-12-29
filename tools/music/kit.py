"""Turns written notes into recordings: instruments, drums, synthesizers, a hall and the levels. Used by tools/make_themes.py.
The instruments come out of the MuseScore General sound library (MIT licence, see assets/CREDITS.md), played by FluidSynth; drums, noises and synthesizers are calculated here.
On Ubuntu: apt install fluidsynth musescore-general-soundfont-lossless, and Python with numpy and scipy."""
import ctypes as C
import os
import re
import subprocess
import zlib
import numpy as np
from scipy.signal import butter, sosfilt, sosfiltfilt, fftconvolve

RATE = 48000
LIBRARY = os.environ.get('SOUNDFONT', '/usr/share/sounds/sf2/MuseScore_General_Full.sf2')


def n(seconds): return int(round(seconds * RATE))
def db(x): return 10 ** (x / 20)
def hz(note): return 440 * 2 ** ((note - 69) / 12)
def times(seconds): return np.arange(n(seconds)) / RATE
def low(x, f, order=2): return sosfilt(butter(order, min(f, RATE * .49) / (RATE / 2), 'low', output='sos'), x, axis=0)
def high(x, f, order=2): return sosfilt(butter(order, f / (RATE / 2), 'high', output='sos'), x, axis=0)
def band(x, a, b, order=2): return sosfilt(butter(order, np.array([a, b]) / (RATE / 2), 'band', output='sos'), x, axis=0)
def shelf(x, f, gain):                       # raises or lowers everything above f
    return x + (db(gain) - 1) * high(x, f, 1)
def bell(x, f, gain, width=1.): return x + (db(gain) - 1) * band(x, f * 2 ** (-width / 2), min(f * 2 ** (width / 2), RATE * .45), 1)


# ---------------------------------------------------------------- notes
STEPS = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
def tone(name):
    m = re.fullmatch(r'([A-G])([#b]*)(-?\d)', name)
    if not m: raise SystemExit(f'"{name}" is no note')
    return STEPS[m[1]] + m[2].count('#') - m[2].count('b') + 12 * (int(m[3]) + 1)


def line(text, beats=4, vel=88, start=0., shift=0):
    """'D4:1 F4:.5 r:1 [D4 F4]:2 | ...' -> [(beat, length, note, velocity)]. A note may end in ! (accent), !! (hard), ? (soft), ' (short), ~ (held into the next one).
    A length stays until another one is given. Every | has to be at the end of a bar of `beats`."""
    out, at, long = [], 0., 1.
    for word in re.findall(r"\[[^\]]*\]\S*|\S+", text.replace("|", " | ")):
        if word == '|':
            if abs(at / beats - round(at / beats)) > 1e-6: raise SystemExit(f'a bar ends at beat {at} in: {text[:90]}')
            continue
        body, length, marks = re.fullmatch(r"([^:!?'~]+)[!?'~]*(?::([\d.]+))?[!?'~]*", word)[1], re.search(r':([\d.]+)', word), re.sub(r"[^!?'~]", '', word)
        if length: long = float(length[1])
        v = vel + 14 * marks.count('!') - 20 * marks.count('?')
        keep = .45 if "'" in marks else 1.06 if '~' in marks else .94
        if body != 'r':
            for name in body.strip('[]').split(): out.append((start + at, long * keep, tone(name) + shift, v))
        at += long
    if abs(at / beats - round(at / beats)) > 1e-6: raise SystemExit(f'the last bar ends at beat {at} in: {text[:90]}')
    return out


KINDS = {'': (0, 4, 7), 'm': (0, 3, 7), '7': (0, 4, 7, 10), 'm7': (0, 3, 7, 10), 'maj7': (0, 4, 7, 11), 'mmaj7': (0, 3, 7, 11), 'dim': (0, 3, 6), 'dim7': (0, 3, 6, 9), 'm7b5': (0, 3, 6, 10), 'aug': (0, 4, 8), 'sus4': (0, 5, 7), 'sus2': (0, 2, 7),
         '5': (0, 7), 'add9': (0, 4, 7, 14), 'madd9': (0, 3, 7, 14), 'm6': (0, 3, 7, 9), '6': (0, 4, 7, 9), '7b9': (0, 4, 7, 10, 13), 'm9': (0, 3, 7, 10, 14), 'maj9': (0, 4, 7, 11, 14), '9': (0, 4, 7, 10, 14)}
class Chord:
    def __init__(self, name):
        m = re.fullmatch(r'([A-G][#b]*)([^/]*)(?:/([A-G][#b]*))?', name)
        self.name, self.root = name, tone(m[1] + '0') % 12
        self.tones = [(self.root + k) % 12 for k in KINDS[m[2]]]
        self.bass = tone(m[3] + '0') % 12 if m[3] else self.root
        self.fifth = self.tones[2] if len(self.tones) > 2 else self.tones[-1]
    def up(self, k, lowest):                 # the k-th tone of the chord, counted from `lowest` upwards
        ladder = [p for p in range(lowest, lowest + 12) if p % 12 in self.tones]
        return ladder[k % len(ladder)] + 12 * (k // len(ladder))


def chords(text, beats=4):
    """One word for each bar: 'Dm' | 'Dm,A' two halves | '.' the same again. -> [(beat, length, Chord)]"""
    out, last = [], None
    for bar, word in enumerate(text.replace('|', ' ').split()):
        names = [last] if word == '.' else word.split(',')
        for i, name in enumerate(names): out.append((bar * beats + i * beats / len(names), beats / len(names), Chord(name)))
        last = names[-1]
    return out


def at_beat(prog, beat): return next(c for b, l, c in reversed(prog) if b <= beat + 1e-6)
def length_of(prog): return prog[-1][0] + prog[-1][1]


def pad(prog, lowest=50, highest=74, voices=4, vel=70, join=True):
    """Held chords; each voice goes to the nearest tone of the next chord."""
    out, was = [], None
    for b, l, c in prog:
        all_ = [p for p in range(lowest, highest + 1) if p % 12 in c.tones]
        if was is None:
            mid = (lowest + highest) / 2
            now = sorted(sorted(all_, key=lambda p: abs(p - mid))[:voices])
        else:
            now, left = [], set(all_)
            for p in was:
                if not left: break
                q = min(left, key=lambda x: (abs(x - p), x)); now.append(q); left.discard(q)
            missing = [t for t in c.tones[:3] if t not in {p % 12 for p in now}]      # no chord without its third
            for t in missing:
                doubled = [p for p in now if sum(q % 12 == p % 12 for q in now) > 1]
                if doubled:
                    p = doubled[-1]; now.remove(p); now.append(min((x for x in all_ if x % 12 == t), key=lambda x: abs(x - p)))
            now.sort()
        was = now
        for p in now:
            near = [q for q in (p - 1, p + 1) if q in now]                       # no two voices a half step apart: the root goes, for the basses have it, or else what was added to the chord
            if near and (p % 12 == c.root or (p % 12 in c.tones[3:] and near[0] % 12 != c.root)): continue
            out.append((b, l * (1.03 if join else .92), p, vel))
    return out


def arp(prog, pattern, step=.5, lowest=50, vel=80, keep=.9, accents=None):
    """pattern: which tone of the chord comes next, counted from `lowest`; '.' is a rest."""
    out, words = [], pattern.split()
    count = int(round(length_of(prog) / step))
    for k in range(count):
        w = words[k % len(words)]
        if w == '.': continue
        v = vel + (accents[k % len(accents)] if accents else 0)
        b, l, c = next(x for x in reversed(prog) if x[0] <= k * step + 1e-6)
        out.append((k * step, min(step * keep, b + l - k * step) if keep > 1 else step * keep, c.up(int(w), lowest), v))      # the pedal goes up when the chord changes
    return out


def bass(prog, pattern, lowest=28, vel=92, per=4.):
    """pattern: 'beat:length:what' for each `per` beats, what = 1 (the bass note), 5, 8 (an octave up), 3 or a number of half steps with + or -."""
    out, words = [], [w.split(':') for w in pattern.split()]
    for k in range(int(round(length_of(prog) / per))):
        for word in words:
            b, l, what = float(word[0]), float(word[1]), word[2]
            c = at_beat(prog, k * per + b)
            root = lowest + (c.bass - lowest) % 12
            if what.endswith('!'): v, what = vel + 14, what[:-1]
            elif what.endswith('?'): v, what = vel - 16, what[:-1]
            else: v = vel
            if what == '1': p = root
            elif what == '8': p = root + 12
            elif what == '5': p = root + (c.fifth - c.bass) % 12
            elif what == '3': p = root + (c.tones[1] - c.bass) % 12
            elif what == '7': p = root + (c.tones[-1] - c.bass) % 12
            else: p = root + int(what)
            out.append((k * per + b, l * .94, p, v))
    return out


def grid(text, step=.25, note=60, vel=88, times_=1, start=0.):
    """'X..x..-.' -> hits: X hard, x normal, - soft, o very soft."""
    text = re.sub(r'[\s|]', '', text) * times_
    loud = {'X': 24, 'x': 0, '-': -26, 'o': -44}
    return [(start + k * step, step * .9, note, max(12, min(127, vel + loud[ch]))) for k, ch in enumerate(text) if ch != '.']


def moved(notes, beats=0., shift=0, vel=0): return [(b + beats, l, p + shift, v + vel) for b, l, p, v in notes]
def only(notes, a, b): return [x for x in notes if a <= x[0] < b]
def again(notes, every, count): return [x for k in range(count) for x in moved(notes, k * every)]


# ---------------------------------------------------------------- the sound library
class Player:
    one = None
    def __init__(self):
        self.lib = lib = C.CDLL('libfluidsynth.so.3')
        for f in ('new_fluid_settings', 'new_fluid_synth'): getattr(lib, f).restype = C.c_void_p
        s = C.c_void_p(lib.new_fluid_settings())
        lib.fluid_settings_setnum(s, b'synth.sample-rate', C.c_double(RATE)); lib.fluid_settings_setnum(s, b'synth.gain', C.c_double(.5))
        lib.fluid_settings_setint(s, b'synth.reverb.active', 0); lib.fluid_settings_setint(s, b'synth.chorus.active', 0); lib.fluid_settings_setint(s, b'synth.polyphony', 512)
        self.synth = C.c_void_p(lib.new_fluid_synth(s))
        self.font = lib.fluid_synth_sfload(self.synth, LIBRARY.encode(), 1)
        if self.font < 0: raise SystemExit(f'{LIBRARY} could not be read')
        lib.fluid_synth_set_interp_method(self.synth, -1, 7)

    def play(self, instrument, events, length):
        """events: (sample, function name, arguments), sorted."""
        lib, y = self.lib, self.synth
        lib.fluid_synth_system_reset(y)
        channel = 9 if instrument[0] == 128 else 0
        if lib.fluid_synth_program_select(y, channel, self.font, *instrument) != 0: raise SystemExit(f'no instrument {instrument}')
        lib.fluid_synth_cc(y, channel, 91, 0); lib.fluid_synth_cc(y, channel, 93, 0)
        out, spot = np.zeros((2, length), np.float32), 0
        for when, what, *args in events + [(length, None)]:
            when = min(when, length)
            if when > spot:
                left, right = out[0, spot:when], out[1, spot:when]
                a, b = np.zeros(when - spot, np.float32), np.zeros(when - spot, np.float32)
                lib.fluid_synth_write_float(y, when - spot, a.ctypes.data_as(C.c_void_p), 0, 1, b.ctypes.data_as(C.c_void_p), 0, 1)
                left[:], right[:] = a, b
                spot = when
            if what: getattr(lib, 'fluid_synth_' + what)(y, channel, *args)
        return out.T.astype(np.float64)


# Seconds that an instrument needs until it is heard. It starts that much ahead, as players do.
SPEAKS = {(21, 48): .055, (31, 48): .07, (41, 48): .075, (51, 48): .08, (21, 49): .13, (31, 49): .13, (41, 49): .13, (51, 49): .13, (21, 44): .06, (41, 44): .08, (17, 52): .10, (17, 53): .05, (17, 60): .06,
          (17, 57): .03, (17, 58): .015, (17, 56): .015, (17, 61): .03, (17, 68): .06, (17, 70): .025, (17, 77): .08, (17, 22): .035, (17, 23): .035, (17, 21): .035, (17, 40): .11, (17, 110): .11, (17, 42): .09,
          (17, 78): .08, (17, 19): .055, (17, 20): .02, (40, 45): .02, (50, 45): .015, (0, 29): .015}


def loudness(x):
    """Of the parts that can be heard, in dB, about as an ear weighs it."""
    w = shelf(high(x, 60), 1500, 4)
    if w.ndim == 1: w = np.stack([w, w], 1)
    k = n(.2); blocks = (w[:len(w) // k * k].reshape(-1, k, 2) ** 2).mean((1, 2))
    if not len(blocks) or blocks.max() <= 0: return -120.
    heard = blocks[blocks > blocks.max() * db(-24) ** 2]
    heard = heard[heard > heard.mean() * .1]
    return 10 * np.log10(heard.mean())


# ---------------------------------------------------------------- one piece of music
class Music:
    def __init__(self, bpm, bars, beats=4, seed=1, swing=0., hall=(2.2, 3200)):
        self.beat, self.beats, self.bars, self.swing = 60 / bpm, beats, bars, swing
        self.whole = n(bars * beats * self.beat)
        self.layers, self.seed, self.hall_ = {}, seed, hall
        self.sends = {}
        self.rng = np.random.default_rng(seed)

    def _tape(self, table, layer):
        if layer not in table: table[layer] = np.zeros((self.whole, 2))
        return table[layer]

    def lay(self, layer, x, wet=.25, start=0):
        """Goes round: what lasts beyond the end is heard at the beginning."""
        for tape, k in ((self._tape(self.layers, layer), 1.), (self._tape(self.sends, layer), wet)):
            if k == 0: continue
            spot = start % self.whole
            left = x * k
            while len(left):
                m = min(len(left), self.whole - spot)
                tape[spot:spot + m] += left[:m]
                left, spot = left[m:], 0

    def when(self, beat):
        if self.swing:
            half = beat * 2 % 2
            if abs(half - 1) < .02: beat += self.swing / 2
        return beat * self.beat

    def _finish(self, layer, x, level, pan, wide, wet, hp, lp, eq, warm, start):
        if hp: x = high(x, hp)
        if lp: x = low(x, lp)
        for f, gain, width in eq: x = bell(x, f, gain, width)
        if warm:
            p = np.abs(x).max() + 1e-9
            x = np.tanh(x / p * warm) / np.tanh(warm) * p
        mid, side = x.mean(1), (x[:, 0] - x[:, 1]) / 2 * wide
        angle = (pan + 1) * np.pi / 4
        x = np.stack([(mid + side) * np.cos(angle), (mid - side) * np.sin(angle)], 1) * 1.414
        self.lay(layer, x * db(level - loudness(x)), wet, start)

    def part(self, layer, instrument, notes, level=-22., pan=0., wide=1., wet=.25, hp=None, lp=None, eq=(), warm=0., loose=.006, uneven=5, dyn=None, tail=3.5):
        """Lets an instrument (bank, number) or a drum kit play. level: how loud it is on its own;
        loose, uneven: how far the players are from a machine; dyn: [(beat, 0..1)] the swelling of an instrument whose bank is 17 or higher."""
        rng = np.random.default_rng(zlib.crc32(f'{self.seed} {layer} {instrument} {len(notes)} {level}'.encode()))
        early = SPEAKS.get(instrument, .004)
        lead = .06 + early                                    # room for what comes too early
        whole = self.whole / RATE
        events = []
        for b, l, p, v in notes:
            t = lead + self.when(b) - early + rng.normal(0, loose)
            v = int(np.clip(v + rng.normal(0, uneven), 8, 127))
            events.append((max(0, n(t)), 1, 'noteon', int(p), v)); events.append((max(1, n(t + l * self.beat)), 0, 'noteoff', int(p)))
        if instrument[0] in (17, 18, 21, 26, 31, 41, 51):
            points = dyn or [(0, .75)]
            for t in np.arange(0, whole, .04):
                events.append((n(lead + t), -1, 'cc', 2, int(np.clip(127 * np.interp(t / self.beat, *zip(*points)), 1, 127))))
            events.append((0, -1, 'cc', 2, int(127 * points[0][1])))
        events.sort(key=lambda e: (e[0], e[1]))
        Player.one = Player.one or Player()
        x = Player.one.play(instrument, [(e[0], *e[2:]) for e in events], n(lead + whole + tail))
        x[-n(.5):] *= np.linspace(1, 0, n(.5))[:, None]
        if instrument[0] in (21, 31, 41, 51) and instrument[1] == 48:                    # quick strokes of a bow begin with a bite, which the library leaves out
            quick = [(b, l, p, v) for b, l, p, v in notes if l * self.beat < .33]
            if quick:
                ev = sorted([(max(0, n(lead + self.when(b))), 1, 'noteon', int(p), int(np.clip(v + 6, 8, 127))) for b, l, p, v in quick] + [(n(lead + self.when(b) + .16), 0, 'noteoff', int(p)) for b, l, p, v in quick], key=lambda e: (e[0], e[1]))
                y = high(Player.one.play((instrument[0] - 1, 45), [(e[0], *e[2:]) for e in ev], len(x)), 500)
                x = x + y * db(loudness(x) - loudness(y) - 7)
        self._finish(layer, x, level, pan, wide, wet, hp, lp, eq, warm, -n(lead))

    def hits(self, layer, sound, notes, level=-22., pan=0., wide=1., wet=.25, hp=None, lp=None, eq=(), warm=0., loose=.004, uneven=4, spread=0.):
        """Lets something calculated play: sound(note, seconds, 0..1) -> one or two channels. spread: how far the strokes wander to the sides."""
        rng = np.random.default_rng(zlib.crc32(f'{self.seed} {layer} {len(notes)} {level} hits'.encode()))
        made, out = {}, np.zeros((self.whole + n(9), 2))
        for b, l, p, v in notes:
            v = float(np.clip(v + rng.normal(0, uneven), 8, 127)) / 127
            key = (p, round(l, 4), round(v * 24))
            if key not in made: made[key] = sound(p, l * self.beat, v)
            x = made[key]
            if x.ndim == 1: x = np.stack([x, x], 1)
            if spread:
                a = (np.clip(rng.uniform(-spread, spread), -1, 1) + 1) * np.pi / 4
                x = x * np.array([np.cos(a), np.sin(a)]) * 1.414
            k = max(0, n(.05 + self.when(b) + rng.normal(0, loose)))
            m = min(len(x), len(out) - k)
            out[k:k + m] += x[:m]
        self._finish(layer, out, level, pan, wide, wet, hp, lp, eq, warm, -n(.05))

    def duck(self, layer, beats, depth=.6, back=.22):
        """What the kick drum does to held chords: they make room for it."""
        g = np.ones(self.whole)
        for b in beats:
            t = times(back * 2.2); k = (np.arange(len(t)) + n(b * self.beat)) % self.whole
            g[k] = np.minimum(g[k], 1 - depth * np.exp(-(t / back) ** 2 * 2))
        self.layers[layer] *= g[:, None]
        if layer in self.sends: self.sends[layer] *= g[:, None]

    def done(self):
        """The layers with their hall, each {name: samples}."""
        out = {}
        r = room(*self.hall_, seed=self.seed)
        for name, x in self.layers.items():
            s = self.sends[name]
            size = self.whole
            ir = np.zeros((size, 2)); m = min(size, len(r)); ir[:m] = r[:m]
            tail = np.fft.irfft(np.fft.rfft(high(s, 160), axis=0) * np.fft.rfft(ir, axis=0), size, axis=0)
            out[name] = x + tail
        return out


TARGET = (-12, -7.5, -8.5, -8, -7.5, -9, -12, -16.5, -23)      # how a full mix is spread over the octaves from 45 Hz up, in dB of the whole
def balance(parts, much=.7, most=7.):
    """Moves the whole mix towards that, gently and with the same filter for every layer, so that they still fit."""
    size = len(next(iter(parts.values())))
    f = np.fft.rfftfreq(size, 1 / RATE)
    s = (np.abs(np.fft.rfft(sum(parts.values()), axis=0)) ** 2).sum(1)
    mids = 45 * 2. ** np.arange(9)
    have = np.array([10 * np.log10(s[(f >= c / 2 ** .5) & (f < c * 2 ** .5)].sum() / s.sum() + 1e-9) for c in mids])
    change = np.clip((np.array(TARGET) - have) * much, -most, most)
    g = db(np.interp(np.log2(np.maximum(f, 1)), np.log2(mids), change))[:, None]
    return {k: np.fft.irfft(np.fft.rfft(x, axis=0) * g, size, axis=0) for k, x in parts.items()}


def room(seconds, dark, seed=1):
    """The echo of a hall, 1 = as loud as what is played in it. Treble dies first."""
    rng = np.random.default_rng(seed + 900)
    t = times(seconds * 1.15)
    x = np.zeros((len(t), 2))
    for a, b, last, gain in ((120, 500, 1., .9), (500, 1600, .9, 1.), (1600, 4200, .62, .7), (4200, 9000, .34, .4)):
        x += band(rng.standard_normal((len(t), 2)), a, b) * 10 ** (-3 * t / (seconds * last))[:, None] * gain
    x = low(x, dark * 2.2, 1) * np.minimum(1, t / .018)[:, None]
    for k in range(9):                                         # the first walls
        at = n(rng.uniform(.011, .075)); x[at, k % 2] += np.abs(x).max() * rng.uniform(.4, 1.) * (1 if k % 3 else -1)
    return x / np.sqrt((x ** 2).sum(0).mean())


# ---------------------------------------------------------------- calculated instruments: (note, seconds, loudness 0..1)
_noise = np.random.default_rng(77)
def hiss(seconds): return _noise.standard_normal(n(seconds))


def boom(note, seconds, v):
    """A very large drum, more felt than heard, with a stroke of skin on top."""
    t = times(2.6); f = hz(note)
    x = np.sin(2 * np.pi * (f * t + f * 1.6 * (1 - np.exp(-t * 26)) / 26)) * np.exp(-t * 2.4)
    x += .5 * np.sin(2 * np.pi * (f * 2.02 * t + f * 3 * (1 - np.exp(-t * 40)) / 40)) * np.exp(-t * 6)
    x += .42 * v * low(hiss(2.6), 1500) * np.exp(-t * 42) + .12 * v * band(hiss(2.6), 90, 420) * np.exp(-t * 9)
    return np.tanh(x * (1 + v)) * v


def kick(note, seconds, v):
    t = times(.5); f = hz(note)
    x = np.sin(2 * np.pi * (f * t + f * 5.5 * (1 - np.exp(-t * 55)) / 55)) * np.exp(-t * 8.5)
    return np.tanh((x + .30 * high(hiss(.5), 2500) * np.exp(-t * 320) + .12 * np.sin(2 * np.pi * 1900 * t) * np.exp(-t * 260)) * 1.9) * v


def snare(note, seconds, v):
    t = times(.42); f = hz(note)
    x = .75 * np.sin(2 * np.pi * (f * t + f * .7 * (1 - np.exp(-t * 60)) / 60)) * np.exp(-t * 24) + .4 * np.sin(2 * np.pi * f * 1.78 * t) * np.exp(-t * 34)
    return np.tanh((x + band(hiss(.42), 900, 9500, 1) * (.75 * np.exp(-t * 17) + .8 * np.exp(-t * 90))) * 1.5) * v


def clap(note, seconds, v):
    t = times(.35); g = sum(np.exp(-np.maximum(0, t - d) * 170) * (t >= d) for d in (0, .011, .022)) + .75 * np.exp(-np.maximum(0, t - .03) * 19) * (t >= .03)
    return band(hiss(.35), 800, 5200, 1) * g * v


def hat(note, seconds, v):
    """note 60 = shut; the higher, the longer it rings."""
    fall = 62 * 2 ** (-(note - 60) / 4); t = times(min(.9, 6 / fall + .03))
    ring = sum(np.sign(np.sin(2 * np.pi * f * t)) for f in (3140, 4207, 5371, 6218, 7480, 8111)) / 6
    return high(hiss(len(t) / RATE)[:len(t)] * .8 + ring, 7200) * np.exp(-t * fall) * v


def anvil(note, seconds, v):
    t = times(1.6); f = hz(note)
    x = sum(a * np.sin(2 * np.pi * f * k * t + k) * np.exp(-t * d) for k, a, d in ((1, .5, 5), (2.756, 1, 5.5), (5.404, .8, 8), (8.933, .55, 12), (13.34, .35, 20)))
    return (x + high(hiss(1.6), 3000) * np.exp(-t * 200)) * v


def tick(note, seconds, v):
    """The escapement of a clock. 72 = tick, 67 = tock."""
    t = times(.09); f = hz(note) * 3.3
    x = np.sin(2 * np.pi * f * t) * np.exp(-t * 95) + .6 * np.sin(2 * np.pi * f * 2.71 * t) * np.exp(-t * 150) + .7 * band(hiss(.09), 2500, 8000) * np.exp(-t * 330)
    return x * v


def chime(note, seconds, v):
    """A church bell: with the minor third that makes it sad."""
    t = times(6.5); f = hz(note)
    parts = ((.5, .55, .45), (1, .8, .6), (1.19, .55, .8), (1.5, .35, 1.1), (2, .75, .9), (2.52, .28, 1.7), (3.01, .26, 2.1), (4.1, .18, 3.0), (5.4, .10, 4.5))
    x = np.stack([sum(a * np.sin(2 * np.pi * f * k * (1 + s * .0009) * t + k * 2) * np.exp(-t * d) for k, a, d in parts) for s in (-1, 1)], 1)
    return x * (np.minimum(1, t / .002) * (1 + .5 * np.exp(-t * 30)))[:, None] * v


def saws(f, t, count, apart, rng):
    x = np.zeros((len(t), 2))
    for i in range(count):
        d = apart * ((i / max(1, count - 1)) * 2 - 1); side = (.5 + .42 * (-1) ** i * (abs(d) / max(apart, 1e-9)))
        phase = (f * 2 ** (d / 12) * t + rng.uniform()) % 1
        w = 2 * phase - 1
        dt = f * 2 ** (d / 12) / RATE                            # rounds the edge, so that nothing whistles
        a = phase < dt; w[a] -= (2 * phase[a] / dt - (phase[a] / dt) ** 2 - 1) * 1.
        b = phase > 1 - dt; q = (phase[b] - 1) / dt; w[b] -= (q * q + 2 * q + 1)
        x += w[:, None] * np.array([np.sqrt(1 - side), np.sqrt(side)])
    return x / np.sqrt(count)


def sweep(x, cut, res=.25):
    """A filter that opens and shuts: cut in Hz for every sample. Worked out in short pieces that overlap."""
    size, hop = 1024, 256
    w = np.hanning(size + 1)[:-1]
    pads = np.pad(x, ((size, size), (0, 0)))
    out = np.zeros_like(pads); f = np.fft.rfftfreq(size, 1 / RATE)
    for k in range(0, len(pads) - size, hop):
        c = cut[min(len(cut) - 1, max(0, k - size // 2))]
        q = f / c
        g = 1 / np.sqrt(1 + q ** 6) + res * np.exp(-((np.log2(np.maximum(q, 1e-3))) / .28) ** 2)
        out[k:k + size] += np.fft.irfft(np.fft.rfft(pads[k:k + size] * w[:, None], axis=0) * g[:, None], size, axis=0) * w[:, None]
    return out[size:-size] / 1.5


def synth(count=3, apart=.12, cut=(400, 3800), fall=6., attack=.004, release=.08, res=.25, sub=0., drive=0.):
    """Makes a synthesizer. cut: Hz of the filter when shut, and right after the stroke."""
    rng = np.random.default_rng(5)
    def sound(note, seconds, v):
        t = times(seconds + release); f = hz(note)
        x = saws(f, t, count, apart, rng)
        if sub: x += sub * np.sin(2 * np.pi * f * t)[:, None] * 1.4
        x = sweep(x, cut[0] + (cut[1] - cut[0]) * (.35 + .65 * v) * np.exp(-t * fall), res)
        if drive: x = np.tanh(x * drive) / np.tanh(drive)
        return x * (np.minimum(1, t / attack) * np.clip((seconds + release - t) / release, 0, 1) ** 1.5)[:, None] * v
    return sound


def pulse(width=.5, fall=3., vibrato=0., release=.03):
    """The voice of an old game console."""
    def sound(note, seconds, v):
        t = times(seconds + release); f = hz(note)
        phase = f * t + vibrato * np.sin(2 * np.pi * 5.6 * t) * np.clip((t - .16) / .2, 0, 1) * .5
        x = sum(np.sin(np.pi * h * width) / h * np.cos(2 * np.pi * h * (phase - width / 2)) for h in range(1, int(min(40, 15000 / f)) + 1))
        return x * np.exp(-t * fall) * np.minimum(1, t / .002) * np.clip((seconds + release - t) / release, 0, 1) * v
    return sound


def triangle(note, seconds, v):
    t = times(seconds + .02); f = hz(note)
    x = np.round((2 * np.abs(2 * ((f * t) % 1) - 1) - 1) * 7.5) / 7.5
    return low(x, 7000) * np.minimum(1, t / .002) * np.clip((seconds + .02 - t) / .02, 0, 1) * v


def rise(note, seconds, v):
    """Air that gets louder and brighter up to a stroke. It ends where it is written to end."""
    t = times(seconds); k = t / t[-1]
    x = np.stack([hiss(seconds), hiss(seconds)], 1)
    return sweep(x, 300 + 8500 * k ** 2, .1) * (k ** 2.6 * np.minimum(1, (t[-1] - t) / .02))[:, None] * v


def drop(note, seconds, v):
    """A tone that falls into the deep."""
    t = times(seconds); f = hz(note)
    return np.tanh(1.6 * np.sin(2 * np.pi * np.cumsum(f * (.42 + .58 * np.exp(-t * 2.2))) / RATE)) * np.exp(-t * 1.6) * np.minimum(1, t / .003) * v


def backwards(sound):
    def turned(note, seconds, v):
        x = sound(note, seconds, v)[::-1]
        return x[-n(seconds):] if len(x) > n(seconds) else np.concatenate([np.zeros((n(seconds) - len(x),) + x.shape[1:]), x])
    return turned


# ---------------------------------------------------------------- out of the studio
def write(path, x, quality='1'):
    raw = (np.clip(x, -1, 1) * 32767).astype('<i2').tobytes()
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '2', '-i', '-', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', '-c:a', 'libvorbis', '-q:a', quality, path], input=raw, check=True)
