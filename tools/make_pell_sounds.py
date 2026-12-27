#!/usr/bin/env python3
"""Makes the songs and sounds of Ambrose Pell: python3 tools/make_pell_sounds.py assets/sounds [name ...]
Organ pipes, bones, a drowned choir and drums. All of it is calculated, except his voice, which is made from one that is in assets/sounds already.
The songs come from assets/characters/pell.json: every note there gets a sound of its own for each song it is in, and every verse music to play
to for each pace, which is exactly as long as the verse, so that the game can start it at any point of the song. Needs numpy, scipy and ffmpeg.
How loud each one is: assets/sounds/sounds.json. `--cues` prints the lines for it."""
import json
import os
import subprocess
import sys
import numpy as np
from scipy.signal import fftconvolve
import make_menu_sounds as calc
from make_menu_sounds import RATE, n, db, low, high, noise, times, halls, drum, metal, put, sweep, room

rng = calc.rng
pell = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../assets/characters/pell.json')))
TEMPOS = sorted({b for s in pell['music']['speeds'] for b in s['beats']})     # steps for each beat, of which 60 are a second
BEAT = 0.0                                 # seconds, see paced()
TONES = {t: i for i, t in enumerate(('c', 'cs', 'd', 'ds', 'e', 'f', 'fs', 'g', 'gs', 'a', 'as', 'b'))}
SONGS = {a['id']: a['song'] for a in pell['abilities'].values() if 'song' in a}
recipes, LOOPS, WIDE = {}, set(), set()


def recipe(f): recipes[f.__name__] = f; return f
def paced(tempo, make, *how):
    def go(): globals()['BEAT'] = tempo / 60; return make(*how)
    return go
def level(x, to=1.0): return x / (np.abs(x).max() + 1e-9) * to
def hz(tone): return 440 * 2 ** ((TONES[tone[:-1]] + 12 * int(tone[-1]) - 57) / 12)


# ---- pipes
STOPS = {   # (times the tone, how loud, how fast the higher partials fall, how many of them, how much reed)
    'reed': [(1, 1.0, .85, 14, 1), (1, .55, 1.5, 8, 0), (2, .38, 1.4, 7, 0), (.5, .22, 1.8, 5, 0)],
    'flute': [(1, 1.0, 2.9, 5, 0), (2, .26, 3.0, 3, 0), (3, .07, 3.0, 2, 0), (.5, .20, 2.6, 3, 0)],
    'great': [(1, 1.0, 1.0, 14, .6), (.5, .62, 1.3, 10, 0), (2, .50, 1.25, 8, 0), (3, .22, 1.4, 5, 0), (4, .24, 1.4, 5, 0), (.25, .34, 1.6, 6, 0)],
}


def pipe(f, seconds, stops='reed', loop=False, trem=0.0):
    """One key held down. In a loop everything comes round again after `seconds`."""
    t, x = times(seconds), np.zeros(n(seconds))
    whole = (lambda v: round(v * seconds) / seconds) if loop else (lambda v: v)
    for i, (r, g, fall, count, reed) in enumerate(STOPS[stops]):
        for side in (-1, 1):                                   # two pipes for each stop, never quite in tune
            base, turn = f * r * (1 + side * (.0011 + .0006 * i)), rng.uniform(0, 6.28)
            for h in range(1, count + 1):
                if base * h > 9000: break
                loud = h ** -fall * (1 + 1.4 * reed * np.exp(-((base * h - 1250) / 700) ** 2))
                x += g * .5 * loud * np.sin(2 * np.pi * whole(base * h) * t + turn * h)
    if trem: x *= 1 + trem * np.sin(2 * np.pi * whole(5.6) * t)
    return x


def breath(f, seconds):
    """The wind that finds the edge of the pipe."""
    t = times(seconds)
    x = high(low(noise(seconds), min(9000, f * 6)), f * 1.4)
    return level(x * (np.exp(-t * 60) + .10 * np.exp(-t * 5)))


def shaped(x, attack, hold, release):
    t = np.arange(len(x)) / RATE
    return x * np.minimum(1, t / attack) * np.where(t < hold, 1, np.exp(-np.maximum(0, t - hold) * 6.9 / release))


def bar(f, seconds=.6, fall=9.0, hollow=.5):
    """A bone or a bar of wood that is struck, over a hollow."""
    t, x = times(seconds), 0
    for i, (r, g) in enumerate(((1, 1), (2.76, .42), (5.4, .22), (8.9, .10))): x = x + g * np.sin(2 * np.pi * f * r * t) * np.exp(-t * fall * (1 + 1.7 * i))
    knock = high(low(noise(seconds), 5200), 900) * np.exp(-t * 320)
    return level(x * np.minimum(1, t / .0008)) + hollow * level(knock)


def voices(f, seconds, loop=False, vowel=((430, 1.0), (820, .55), (2500, .12)), size=6):
    """Men far below, holding a tone."""
    t, x = times(seconds), np.zeros(n(seconds))
    whole = (lambda v: round(v * seconds) / seconds) if loop else (lambda v: v)
    for v in range(size):
        base, turn = f * (1 + (v - (size - 1) / 2) * .0035), rng.uniform(0, 6.28)
        wave = .010 * np.sin(2 * np.pi * whole(4.6 + .25 * v) * t + turn) * 5
        for h in range(1, 24):
            if base * h > 3600: break
            loud = sum(g * np.exp(-((base * h - c) / (110 + c * .10)) ** 2) for c, g in vowel) + .02
            x += loud / size * np.sin(2 * np.pi * whole(base * h) * t + h * (turn + wave))
    return x


# ---- what the keys sound like
def march_note(tone):
    f = hz(tone); s = .85
    return put([(shaped(pipe(f, s, 'reed'), .007, .26, .30), 0, 0), (breath(f, .2), -19, 0), (drum(130, 60, 12, .5, .3), -13, 0)])
def water_note(tone):
    f = hz(tone); s = 1.6; t = times(.5)
    drop = np.sin(2 * np.pi * np.cumsum(f * 2 * (1 + .35 * np.exp(-t * 60))) / RATE) * np.exp(-t * 14)
    return put([(shaped(pipe(f, s, 'flute', trem=.10), .012, .45, .90), 0, 0), (breath(f, .3), -22, 0), (drop, -13, 0)])
def bones_note(tone):
    f = hz(tone)
    return put([(bar(f, .7, 8.0), 0, 0), (shaped(pipe(f * 2, .35, 'flute'), .004, .05, .16), -9, 0), (bar(f * .5, .3, 20, .9), -10, .004)])
def great_note(tone):
    f = hz(tone); s = 1.3
    return put([(shaped(pipe(f, s, 'great'), .008, .34, .62), 0, 0), (breath(f, .25), -21, 0), (drum(110, 44, 7, .3, .5), -10, 0)])
KEYS = {'drowned_march': ('march', march_note, 'reed', 'march_note'), 'low_water': ('water', water_note, 'flute', 'water_note'), 'loose_bones': ('bones', bones_note, 'flute', 'bones_note'), 'unresolved': ('great', great_note, 'great', 'great_note')}


def tones(song, held=False): return sorted({q[2] for v in SONGS[song]['verses'] for q in v['easy'] + v['hard'] if not held or len(q) > 3}, key=hz)


for song, (short, make, stop, _) in KEYS.items():
    for tone in tones(song):
        recipes[f'pell_{short}_{tone}'] = lambda make=make, tone=tone, wet=.20 if song != 'unresolved' else .30: [halls(make(tone), 1.3 if wet < .3 else 2.2, wet)]
    for tone in tones(song, True):
        name = f'pell_{short}_{tone}_held'
        LOOPS.add(name); recipes[name] = lambda tone=tone, stop=stop: [pipe(hz(tone), 2.0, stop, True, .10 if stop == 'flute' else .03)]


# ---- the music under the songs. Chords by the beat, one letter each.
CHORDS = {'D': ('d2', 'd3', 'f3', 'a3'), 'A': ('a1', 'cs3', 'e3', 'a3'), 'G': ('g1', 'd3', 'g3', 'as3'), 'B': ('as1', 'd3', 'f3', 'as3'), 'C': ('c2', 'e3', 'g3', 'c4'), 'F': ('f1', 'c3', 'f3', 'a3')}
HARMONY = {'drowned_march': ('DDDDGGAA', 'DDDDGGAD', 'DDBFGAAD'), 'low_water': ('DDBCBBFA', 'DDFFGGAD', 'DDCFFGAD'), 'loose_bones': ('DDDADBAD', 'DDCDDBAD', 'DDCAGCAD'), 'unresolved': ('DADDBBFCDCBBAAAD', 'DDCCBBAADDGGBAAD'), 'pulse': ('DDDDDDDD',)}


class Tape:
    """As long as so many beats, and whatever rings over the end comes in again at the beginning."""
    def __init__(self, beats): self.x = np.zeros((n(beats * BEAT), 2))
    def lay(self, sound, gain, beat, pan=.5):
        s = sound if sound.ndim > 1 else np.stack([sound * np.cos(pan * np.pi / 2), sound * np.sin(pan * np.pi / 2)], 1) * 1.4142
        s = level(s) * db(gain); k = (np.arange(len(s)) + n(beat * BEAT)) % len(self.x); np.add.at(self.x, k, s)
    def hall(self, seconds, wet, dark=2600):
        r = room(seconds, dark); m = len(self.x); two = np.concatenate([self.x] * (2 + len(r) // m))
        self.x = self.x + wet * np.stack([fftconvolve(two[:, i], r[:, i])[len(two) - m:len(two)] for i in (0, 1)], 1); return self


def snare(seconds=.16, tight=34.0):
    t = times(seconds); return level(high(low(noise(seconds), 7000), 700) * np.exp(-t * tight) + .8 * np.sin(2 * np.pi * 186 * t) * np.exp(-t * 40))
def tramp(seconds=.30):
    """Many wet boots, not quite together."""
    x = np.zeros(n(seconds + .1))
    for _ in range(7):
        t = times(.18); s = low(noise(.18), rng.uniform(500, 1500)) * np.exp(-t * rng.uniform(22, 40)); a = n(max(0, rng.normal(.02, .014))); x[a:a + len(s)] += s
    return level(x)
def tick(accent=False): return bar(1960 if accent else 1480, .09, 60, 1.2)
def shells(seconds=.12): t = times(seconds); return level(high(noise(seconds), 4200) * np.exp(-t * 38) * (.6 + .4 * np.sin(2 * np.pi * 31 * t)))
def pad(tape, chords, gain, kind, seconds_over=.35):
    """Chords held from one change to the next."""
    i = 0
    while i < len(chords):
        j = i
        while j < len(chords) and chords[j] == chords[i]: j += 1
        s = (j - i) * BEAT + seconds_over; t = times(s); fade = np.minimum(1, t / .10) * np.minimum(1, (s - t) / seconds_over)
        for k, tone in enumerate(CHORDS[chords[i]][1:]): tape.lay((voices(hz(tone), s) if kind == 'choir' else pipe(hz(tone), s, kind, trem=.05 if kind == 'flute' else 0)) * fade, gain - 1.5 * k, i, .25 + .25 * k)
        i = j


def march(verse):
    c = HARMONY['drowned_march'][verse]; T = Tape(8)
    for b in range(8):
        T.lay(shaped(pipe(hz(CHORDS[c[b]][0]), .5, 'great'), .008, .20, .22), -5, b); T.lay(tramp(), -9, b, .4 + .2 * (b % 2))
        T.lay(drum(120, 50, 5, .4, .9), -3 if b % 4 == 0 else -9 if b % 2 == 0 else -30, b); T.lay(snare(), -12 if b % 2 else -17, b, .6)
        for e, g in ((.5, -20), (.75, -23)): T.lay(snare(.09, 60), g, b + e, .6)
        if b % 4 == 3: [T.lay(snare(.06, 80), -24 + 2 * i, b + .5 + i / 12, .6) for i in range(6)]
        for i, tone in enumerate(CHORDS[c[b]][1:]): T.lay(shaped(pipe(hz(tone), .22, 'reed'), .008, .06, .10), -19, b + .5, .3 + .2 * i)
    pad(T, c, -15, 'choir')
    if verse == 2: T.lay(level(metal(146.8, 2.6, 1.6, .7)), -14, 0); T.lay(level(metal(146.8, 2.6, 1.6, .7)), -16, 4)
    return [T.hall(1.6, .22).x]
def water(verse):
    c = HARMONY['low_water'][verse]; T = Tape(8); pad(T, c, -8, 'flute', .6); pad(T, c, -15, 'choir', .8)
    for b in range(8):
        T.lay(shaped(pipe(hz(CHORDS[c[b]][0]), .9, 'flute'), .05, .35, .45), -6 if b % 2 == 0 else -14, b)
        for e in range(2): tone = CHORDS[c[b]][1 + (b * 2 + e) % 3]; T.lay(bar(hz(tone) * 4, .5, 7, .1), -21, b + e * .5, .2 + .6 * ((b * 2 + e) % 5) / 4)
        T.lay(level(low(high(noise(.5), 1800), 6000) * np.sin(np.pi * times(.5) / .5) ** 2), -30, b + .25, .3 + .4 * (b % 2)); T.lay(drum(80, 42, 6, .05, .7), -13 if b % 4 == 0 else -40, b)
    return [T.hall(3.2, .34, 2000).x]
def bones(verse):
    c = HARMONY['loose_bones'][verse]; T = Tape(8)
    for b in range(8):
        r = CHORDS[c[b]]; T.lay(bar(hz(r[0]) * 2, .4, 11, .5), -3, b); T.lay(bar(hz(r[0]) * 3, .3, 14, .4), -8, b + .5)
        for e, g in ((0, -20), (.25, -25), (.5, -14), (.75, -22)): T.lay(shells(), g, b + e, .7)
        for e in (.5,): [T.lay(shaped(pipe(hz(tone) * 2, .16, 'flute'), .004, .04, .08), -13, b + e, .25 + .25 * i) for i, tone in enumerate(r[1:])]
        for e, p, g in ((0, 1310, -14), (.25, 990, -22), (.5, 1470, -17), (.75, 1110, -19)): T.lay(bar(p * rng.uniform(.98, 1.02), .10, 50, 1.4), g, b + e, .3)
        T.lay(drum(140, 62, 13, .5, .3), -8 if b % 2 == 0 else -40, b); T.lay(snare(.10, 55), -17 if b % 2 else -40, b)
        if b % 4 == 3: [T.lay(bar(900 + 160 * i, .08, 60, 1.6), -21, b + .5 + i / 8, .2 + .2 * i) for i in range(4)]
    return [T.hall(.9, .16, 3600).x]
def great(verse):
    c = HARMONY['unresolved'][verse]; T = Tape(16); pad(T, c, -10, 'choir', .5); pad(T, c, -13, 'great', .3)
    for b in range(16):
        r = CHORDS[c[b]]; T.lay(shaped(pipe(hz(r[0]), .55, 'great'), .008, .30, .20), -3, b); T.lay(drum(110, 41, 3.6, .35, 1.4), -1 if b % 4 == 0 else -9 if b % 2 == 0 else -14, b); T.lay(snare(.2, 26), -13 if b % 2 else -40, b, .6)
        for e in range(4): T.lay(shaped(pipe(hz(r[1 + (e + b) % 3]) * 2, .16, 'reed'), .004, .05, .07), -21, b + e / 4, .25 + .5 * (e % 2))
        if b % 8 == 7: [T.lay(snare(.07, 70), -20 + i, b + i / 8, .6) for i in range(8)]
        if b % 8 == 0: T.lay(level(metal(73.4, 3.4, 1.1, .8)), -10, b)
    return [T.hall(2.6, .30, 3000).x]
for short, make, song in (('march', march, 'drowned_march'), ('water', water, 'low_water'), ('bones', bones, 'loose_bones'), ('great', great, 'unresolved')):
    for v in range(len(SONGS[song]['verses'])): 
        for tempo in TEMPOS: LOOPS.add(f'pell_song_{short}_{v + 1}_{tempo}'); recipes[f'pell_song_{short}_{v + 1}_{tempo}'] = paced(tempo, make, v)


# ---- the beat between the songs. Each stage of a run of notes adds a layer.
def pulse(layer):
    T = Tape(8)
    for b in range(8):
        if layer == 0: T.lay(tick(b % 4 == 0), -6 if b % 4 == 0 else -12, b, .5); T.lay(drum(70, 40, 9, .02, .4), -4 if b % 2 == 0 else -9, b)
        if layer == 1: T.lay(shaped(pipe(hz('d2'), .5, 'great'), .01, .16, .22), -4 if b % 2 == 0 else -9, b); T.lay(shaped(pipe(hz('a1' if b % 4 == 3 else 'd2'), .25, 'great'), .01, .06, .12), -13, b + .5)
        if layer == 2: T.lay(tramp(), -4, b, .4 + .2 * (b % 2)); T.lay(snare(), -7 if b % 2 else -14, b, .6); T.lay(snare(.07, 70), -18, b + .5, .6); T.lay(drum(120, 50, 6, .4, .7), -2 if b % 4 == 0 else -40, b)
    if layer == 3: pad(T, 'DDDDBBAA', -6, 'choir', .5); [T.lay(shaped(pipe(hz(t) * 2, .2, 'reed'), .005, .05, .10), -20, b + e, .3 + .4 * (b % 2)) for b in range(8) for e, t in ((0, 'd3'), (.5, 'a3'))]
    return [T.hall(1.8, .20).x]
for k in range(4):
    for tempo in TEMPOS: LOOPS.add(f'pell_pulse_{k}_{tempo}'); recipes[f'pell_pulse_{k}_{tempo}'] = paced(tempo, pulse, k)


# ---- blows, mistakes and everything else
def stab(tones_, seconds, kind='reed', hold=.12, fall=.25): return sum(shaped(pipe(hz(t), seconds, kind), .005, hold, fall) for t in tones_)
def wheeze(seconds, lo, hi):
    t = times(seconds); return level(low(high(noise(seconds), lo), hi) * (1 + .5 * np.sin(2 * np.pi * 23 * t)) * np.minimum(1, t / .01) * np.exp(-t * 9 / seconds * .6))
@recipe
def pell_blow_off(): return [put([(wheeze(.22, 300, 1500 + 100 * i), 0, 0), (shaped(pipe(hz('d3') * (1.03 + .02 * i), .2, 'reed'), .01, .04, .08), -9, .01), (bar(300, .1, 60, 1), -12, 0)]) for i in range(3)]
@recipe
def pell_blow_near(): return [halls(put([(stab(('d3', 'a3'), .5, 'reed', .08, .20) * (1 + .0 * i), 0, 0), (wheeze(.2, 400, 3000), -14, 0), (drum(140 + 6 * i, 60, 11, .5, .35), -5, 0)]), .9, .14) for i in range(3)]
@recipe
def pell_blow_sharp(): return [halls(put([(stab(c, .9, 'great', .14, .36), 0, 0), (stab(('d4', 'a4'), .5, 'reed', .06, .18), -5, 0), (drum(170, 44, 5, .7, .9), -1, 0), (level(metal(587, .9, 6, .8)), -20, 0), (wheeze(.35, 500, 5000), -15, 0)]), 1.6, .22) for c in (('d2', 'd3', 'f3', 'a3'), ('d2', 'a2', 'd3', 'f3'), ('d2', 'd3', 'a3', 'd4'))]
@recipe
def pell_sour(): return [put([(shaped(sum(pipe(f * (1 - .03 * times(.4)[-1]), .4, 'reed') for f in (190 + 13 * i, 203 + 13 * i, 287 + 9 * i)), .004, .10, .18), 0, 0), (bar(210, .15, 40, 1.5), -5, 0), (wheeze(.3, 300, 2200), -10, .02)]) for i in range(3)]
@recipe
def pell_silent_key(): return [put([(bar(420 + 40 * i, .10, 55, 1.6), 0, 0), (wheeze(.18, 250, 900), -12, 0)]) for i in range(3)]
@recipe
def pell_stop(): return [halls(put([(bar(230 + 20 * i, .22, 26, 1.8), -2, 0), (bar(340, .15, 40, 1.4), -7, .07), (level(low(high(noise(.5), 200), 1700) * (times(.5) / .5) ** 1.5 * np.minimum(1, (.5 - times(.5)) / .08)), -8, .05), (level(swell_(.45, hz('d3'))), -8, .06)]), 1.0, .15) for i in range(2)]
def swell_(seconds, f): t = times(seconds); return pipe(f, seconds, 'flute') * (t / seconds) ** 2 * np.minimum(1, (seconds - t) / .05)
@recipe
def pell_lance(): return [put([(level(low(high(noise(.3), 500), 3800) * np.exp(-((times(.3) - .05) / .06) ** 2)), 0, 0), (sweep(520 + 40 * i, 190, 14, .25), -9, 0)]) for i in range(3)]
@recipe
def pell_toll(): return [halls(put([(level(metal(196 + 6 * i, 1.6, 3.2, .8)), -3, 0), (drum(120, 46, 7, .5, .6), 0, 0), (level(low(noise(.5), 1200) * np.exp(-times(.5) * 12)), -6, .01)]), 1.2, .2) for i in range(2)]
@recipe
def pell_ring(): return [halls(put([(level(np.sin(2 * np.pi * np.cumsum(420 + 60 * i + 300 * times(.30)) / RATE) * np.exp(-times(.30) * 16)), -6, 0), (level(low(high(noise(.7), 300), 1800) * np.sin(np.pi * times(.7) / .7) ** 1.5), 0, 0)]), 1.4, .25) for i in range(3)]
@recipe
def pell_tide(): t = times(1.9); return [halls(put([(level(low(high(noise(1.9), 70), 2400) * np.minimum(1, t / .10) * np.exp(-t * 2.4)), 0, 0), (drum(90, 36, 3.4, .3, 1.4), -3, 0), (stab(('d3', 'a3', 'd4', 'f4'), 1.7, 'flute', .5, .8), -5, 0)]), 2.6, .32)]
@recipe
def pell_bone_lands(): return [put([(bar(rng.uniform(380, 520), .22, 24, 1.4), 0, 0), (bar(rng.uniform(600, 900), .16, 34, 1.2), -6, .045), (bar(rng.uniform(700, 1100), .12, 42, 1.0), -10, .10), (drum(120, 60, 16, .5, .25), -5, 0)]) for i in range(4)]
@recipe
def pell_bones_fall():
    out = []
    for i in range(2):
        parts = [(drum(150, 48, 6, .7, .7), 0, 0)]
        for k in range(16): parts.append((bar(rng.uniform(280, 1300), .25, rng.uniform(18, 40), 1.3), rng.uniform(-12, -3), .40 * rng.random() ** 1.6))
        out.append(halls(put(parts), .9, .15))
    return out
@recipe
def pell_step_off(): return [put([(level(low(high(noise(.34), 260), 2200) * np.exp(-((times(.34) - .11) / .07) ** 2)), 0, 0), (bar(180 + 15 * i, .12, 40, .8), -13, .02), (shaped(pipe(hz('a4'), .2, 'flute'), .02, .05, .08), -21, .03)]) for i in range(3)]
@recipe
def pell_burst(): return [halls(put([(drum(170, 58, 9, .9, .5), 0, 0), (stab(('d4', 'f4', 'a4'), .5, 'great', .05, .22), -4, 0), (wheeze(.3, 400, 4200), -8, 0)]), 1.0, .18) for i in range(2)]
@recipe
def pell_clang(): return [put([(level(metal(330 + 40 * i, .5, 9, .8)), -5, 0), (drum(180, 70, 14, 1.0, .3), 0, 0), (stab(('d3',), .22, 'reed', .02, .08), -12, 0)]) for i in range(3)]
@recipe
def pell_wall(): return [put([(level(metal(260 + 50 * i, .4, 12, .7)), -7, 0), (level(low(noise(.25), 1500) * np.exp(-times(.25) * 26)), 0, 0)]) for i in range(3)]
@recipe
def pell_rises():                          # the floor opens, and pipe after pipe comes up through it
    t = times(1.6); T = [(level(low(noise(1.6), 260) * np.minimum(1, t / .2) * np.minimum(1, (1.6 - t) / .5)), 0, 0), (drum(90, 34, 2.6, .8, 1.6), -1, 0)]
    for k in range(18): T.append((level(low(high(noise(.2), 200), 2600) * np.exp(-times(.2) * rng.uniform(18, 40))), rng.uniform(-14, -6), rng.uniform(.0, 1.1)))
    for k, tone in enumerate(('d2', 'a2', 'd3', 'f3', 'a3', 'd4')): s = 1.7 - .14 * k; T.append((shaped(pipe(hz(tone), s, 'great'), .15, s - .5, .45) * np.minimum(1, times(s) / (s * .6)), -7, .14 * k))
    return [halls(put(T), 2.8, .30)]
@recipe
def pell_sinks(): t = times(1.4); return [halls(put([(level(low(noise(1.4), 320) * np.minimum(1, t / .1) * np.exp(-t * 1.6)), 0, 0), (level(sum(pipe(f, 1.4, 'great') for f in (73.4, 110)) * np.exp(-t * 2.4)), -8, 0)]), 2.0, .25)]
@recipe
def pell_finale_march(): return [halls(put([(stab(('d2', 'd3', 'a3', 'd4', 'f4'), 1.6, 'great', .42, .70), 0, 0), (drum(150, 42, 3.4, .7, 1.3), -1, 0), (level(metal(293, 1.6, 3, .8)), -15, 0), (voices(hz('d3'), 1.2) * np.exp(-times(1.2) * 2.4), -8, 0)]), 2.2, .28)]
@recipe
def pell_unresolved():                      # the chord he was looking for: everything opens, and it ends in major
    c = ('d1', 'd2', 'a2', 'd3', 'fs3', 'a3', 'd4', 'fs4', 'a4')
    return [halls(put([(sum(shaped(pipe(hz(t), 4.2, 'great'), .010, 1.6, 2.2) * (1.4 if t in ('d1', 'd2') else 1) for t in c), 0, 0), (drum(140, 33, 1.6, .8, 2.6), -1, 0), (level(sum(voices(hz(t), 3.6) for t in ('d3', 'fs3', 'a3', 'd4')) * np.minimum(1, times(3.6) / .08) * np.exp(-times(3.6) * .9)), -5, 0), (level(metal(146.8, 3.6, 1.2, .9)), -11, 0), (level(low(noise(1.8), 900) * np.exp(-times(1.8) * 4)), -6, 0)]), 3.6, .34)]
@recipe
def pell_flawless(): return [halls(put([(sum(shaped(pipe(hz(t), 1.0, 'flute'), .01, .2, .6) for t in c), 0, 0), (level(metal(1174, 1.1, 4, .7)), -16, .02)]), 2.0, .34) for c in (('d5', 'fs5', 'a5'),)]
for k, c in enumerate((('d4', 'a4'), ('d4', 'f4', 'a4'), ('d4', 'f4', 'a4', 'd5'))): recipes[f'pell_stage_{k + 1}'] = lambda c=c: [halls(put([(sum(pipe(hz(t), .7, 'great') for t in c) * (times(.7) / .7) ** 1.6 * np.minimum(1, (.7 - times(.7)) / .10), 0, 0), (level(metal(587, .9, 5, .7)), -15, .55)]), 1.4, .25)]


def shipped(folder, name):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f'{folder}/{name}.ogg', '-f', 'f32le', '-ac', '1', '-ar', str(RATE), '-'], check=True, capture_output=True).stdout
    return np.frombuffer(raw, '<f4').astype(float)
def older(x, down):
    """An old, thin voice: lower, with more breath in it."""
    k = np.arange(0, len(x) - 1, down); y = np.interp(k, np.arange(len(x)), x); env = low(np.abs(y), 30)
    return level(level(high(y, 120)) + .22 * level(high(low(noise(len(y) / RATE)[:len(y)], 5200), 900) * env[:len(y)]))
@recipe
def pell_hurt(): return [older(shipped(sys.argv[1], f'orsin_hurt_{i}'), .90 + .015 * i) for i in (1, 2, 3, 4)]
@recipe
def pell_death(): return [put([(older(shipped(sys.argv[1], 'orsin_death_1'), .88), 0, 0), (level(sum(pipe(f, 1.8, 'reed') for f in (146.8, 155, 220)) * np.exp(-times(1.8) * 2.2)), -10, .5), (wheeze(1.6, 150, 900), -9, .5)])]


WIDE |= {'pell_unresolved', 'pell_rises', 'pell_finale_march', 'pell_tide', 'pell_flawless'}


def save(path, name, x):
    """As loud as the other sounds of the game before sounds.json: -16 dB over the loudest tenth of a second. Loops keep their length to the sample."""
    x = high(x, 28)if name not in LOOPS else x
    if name not in LOOPS:
        heard = np.abs(x if x.ndim == 1 else x.max(1)) > np.abs(x).max() * db(-52); x = x[:np.nonzero(heard)[0][-1] + n(.02)]
    if x.ndim > 1 and not (name in WIDE or 'song' in name or 'pulse' in name): x = x.mean(1)
    if name not in LOOPS: k = min(n(.03), len(x)); x[-k:] = (x[-k:].T * np.linspace(1, 0, k)).T
    m = x if x.ndim == 1 else x.mean(1); win = n(.1); loud = np.sqrt(np.convolve(m * m, np.ones(win) / win).max()); x = np.tanh(x * min(db(-13) / loud, 3 / np.abs(x).max()) * .9); x *= min(1, db(-1.5) / np.abs(x).max())
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1' if x.ndim == 1 else '2', '-i', '-', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', '-c:a', 'libvorbis', '-q:a', '3' if '_song_' in name or '_pulse_' in name else '4', path], input=(x * 32767).astype('<i2').tobytes(), check=True)


def cues():
    """The lines for sounds.json that follow from the songs."""
    lines = []
    for song, (short, _, _, _) in KEYS.items():
        for t in tones(song): lines.append(f'    "pell_{short}_{t}": {{"files": ["pell_{short}_{t}.ogg"], "volume": {dict(march=-9, water=-7, bones=-6, great=-9)[short]}, "vary": 0, "voices": 3, "reach": 16}},')
        for t in tones(song, True): lines.append(f'    "pell_{short}_{t}_held": {{"files": ["pell_{short}_{t}_held.ogg"], "volume": -13, "vary": 0, "loop": true, "reach": 14}},')
        for v in range(len(SONGS[song]['verses'])):
            for b in TEMPOS: lines.append(f'    "pell_song_{short}_{v + 1}_{b}": {{"files": ["pell_song_{short}_{v + 1}_{b}.ogg"], "volume": -12, "vary": 0, "loop": true, "reach": 13}},')
    lines.append('  "cues"')
    for song, (short, _, _, _) in KEYS.items():
        for t in tones(song):
            lines.append(f'    "note.{song}_{t}": ["pell_{short}_{t}"],')
            lines.append(f'    "sharp.{song}_{t}": ["pell_{short}_{t}", {{"play": "pell_{short}_{t}", "pitch": 2, "volume": -9}}],')
        for t in tones(song, True): lines.append(f'    "sustain.{song}_{t}": ["pell_{short}_{t}_held"],')
        for v in range(len(SONGS[song]['verses'])): lines += [f'    "song.{song}_{v + 1}_{b}": ["pell_song_{short}_{v + 1}_{b}"],' for b in TEMPOS]
    print('\n'.join(lines))


if __name__ == '__main__':
    if len(sys.argv) < 2: raise SystemExit(__doc__)
    if sys.argv[1] == '--cues': cues(); raise SystemExit
    for name in sys.argv[2:] or list(recipes):
        calc.rng = rng = np.random.default_rng(sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 2 ** 32)
        made = recipes[name]()
        for i, x in enumerate(made): save(f'{sys.argv[1]}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{sys.argv[1]}/{name}.ogg', name, x)
        print(name, len(made), round(len(made[0]) / RATE, 3))
