"""Makes the sounds and the music of Aldane: heavy cloth, paper, porcelain, and a waltz from the ball in the second act that is a little wrong.
All of it is calculated, only his voice is Orsin's, from behind a mask. It needs nothing but Blender, like tools/make_phase_sounds.py, whose tools it uses:
  blender -b --python tools/make_aldane_sounds.py -- assets/sounds [name ...]
How loud each one is: assets/sounds/sounds.json"""
import os
kit = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'make_phase_sounds.py'), encoding='utf-8').read()
exec(kit[kit.index('import os'):kit.index('@recipe\ndef fallout_shot')])                       # band, moving, tone, put, hall ...
rng = np.random.default_rng(1895)


def flutter(s, rate0, rate1, lo=250, hi=2600, deep=.8):
    """Cloth in the wind: noise that opens and closes, never quite regularly."""
    t = times(s); r = np.interp(t, np.linspace(0, s, 14), np.interp(np.linspace(0, 1, 14), (0, 1), (rate0, rate1)) * rng.uniform(.75, 1.3, 14)); w = np.abs(np.sin(np.pi * np.cumsum(r) / RATE)) ** 1.6
    return band(noise(s), lo, hi) * (1 - deep + deep * w) + .5 * band(noise(s), 90, 420) * (1 - deep + deep * np.roll(w, int(.012 * RATE)))
def snap(p=1.): return put([(fall(band(noise(.10), 700 * p, 5200 * p), 60, .0004), 0, 0), (fall(tone(.12, 190 * p, 85 * p), 40, .001), -5, 0), (fall(band(noise(.22), 250 * p, 1500 * p), 22, .004), -6, .008)])      # the end of a heavy strip
def rustle(s, many, lo=1800, hi=9500):       # paper: many small creases
    out = np.zeros(int(s * RATE) + 4000)
    for _ in range(many): a = int(rng.beta(1.6, 2.2) * s * RATE); c = fall(band(noise(rng.uniform(.006, .035)), lo * rng.uniform(.7, 1.6), hi), rng.uniform(90, 330), .0004) * rng.uniform(.15, 1) ** 2; out[a:a + len(c)] += c[:len(out) - a]
    return out
def porcelain(p=1., by=26): return fall(sum(np.sin(2 * np.pi * 1130 * p * r * times(.4) + i) * np.exp(-times(.4) * by * i * .7) / (1 + .7 * i) for i, r in enumerate((1, 1.63, 2.41, 3.37, 4.18))), by, .0004)
def breath(s, *vowel):                       # nobody says anything, but it sounds as if
    x = noise(s); return sum(moving(x, v, .16) * g for v, g in zip(vowel, (1, .6, .35)))


@recipe
def robe_cracks(): return [hall(put([(swell(flutter(.16, 18, 34), 1.4), -8, 0), (snap(1 + .07 * i), 0, .13), (snap(.86 + .06 * i), -5, .17 + .012 * i), (snap(1.2 - .05 * i), -8, .205), (flutter(.34, 26, 12) * np.exp(-times(.34) * 9), -9, .15)]), .7, .14) for i in range(4)]
@recipe
def cloth_lashes(): return [put([(snap(1.05 - .08 * i), 0, 0), (fall(tone(.16, 160 - 9 * i, 62), 30, .001), -2, .002), (fall(band(noise(.05), 2600, 9000), 90, .0003), -8, 0)]) for i in range(3)]
@recipe
def cloth_slaps(): return [hall(put([(snap(.80 + .08 * i), 0, 0), (flutter(.22, 22, 10) * np.exp(-times(.22) * 14), -9, .02)]), .5, .12) for i in range(2)]
@recipe
def robe_gathers(): return [put([(swell(flutter(.42, 8, 16, 300, 2200), .9)[::1], -4, 0), (flutter(.40, 14, 7, 200, 1700) * np.exp(-times(.40) * 6), -2, .38), (snap(.7), -13, .40)])]
@recipe
def robe_drags(): return [fall(moving(noise(.30), (420, 900 + 90 * i, 380)), 9, .07) + .35 * fall(band(noise(.30), 2200, 5200), 12, .06) for i in range(5)]
@recipe
def page_opens(): return [hall(put([(rustle(.34, 46), 0, 0), (fall(moving(noise(.30), (900, 2600, 1200)), 9, .05), -7, .03), (fall(tone(.5, 98, 92), 7, .02), -14, .06), (snap(1.5), -16, .30)]), 1.0, .20) for _ in range(2)]
@recipe
def page_closes(): return [put([(rustle(.24, 28), 0, 0), (snap(1.25), -9, .19)])]
@recipe
def quill_writes():                          # three strokes and a line through all of it
    out = []
    for i in range(2):
        parts, at = [], 0.
        for s in (.10, .07, .12, .30): t = times(s); parts.append((band(noise(s), 2300, 7600) * (.55 + .45 * np.sin(2 * np.pi * np.cumsum(np.linspace(70, 120, len(t))) / RATE)) * np.sin(np.pi * np.linspace(.04, .97, len(t))) ** .6, -2 if s < .2 else 0, at)); at += s + .035
        out.append(hall(put(parts + [(fall(tone(1.2, 73.4, 72), 3.2, .01), -5, at - .30), (fall(tone(1.2, 77.8, 77), 3.2, .01), -9, at - .30), (porcelain(.42, 6), -20, at - .28)]), 1.4, .24))
    return out
@recipe
def line_crossed():                          # the page is torn, and something notices
    out = []
    for i in range(2):
        s = .34; rip = band(noise(s), 1100, 9500) * np.abs(np.sin(2 * np.pi * np.cumsum(np.linspace(60, 210 + 20 * i, int(s * RATE))) / RATE)) ** 2.5
        out.append(hall(put([(swell(rip, .4), -3, 0), (rustle(.3, 30), -6, .02), (fall(tone(.9, 110, 41), 6, .001), 0, .02), (fall(band(noise(.10), 300, 3000), 45, .0004), -4, .01), (breath(.9, (700, 480), (1150, 820), (2600, 2300)) * np.exp(-times(.9) * 3.5), -13, .12)]), 1.4, .26))
    return out
@recipe
def mask_raised(): return [hall(put([(flutter(.30, 16, 9) * np.exp(-times(.30) * 6), -7, 0), (porcelain(.62, 12), -9, .12), (swell(breath(.5, (420, 700), (900, 1150), (2300, 2600)), .8), -9, .05), (fall(tone(1.0, 131, 129), 4, .06), -9, .12)]), 1.3, .28) for _ in range(2)]
@recipe
def mask_knocks(): return [hall(put([(porcelain(1.0 + .09 * i, 24), -2, 0), (porcelain(.53 + .05 * i, 17), -5, .003), (fall(tone(.16, 260, 170), 32, .0006), -3, 0), (breath(.7, (650, 420), (1100, 760), (2500, 2200)) * np.exp(-times(.7) * 5), -14, .06)]), 1.0, .22) for i in range(3)]
@recipe
def stage_drapes():                          # rings along a rod, and seven metres of velvet
    out = []
    for i in range(2):
        rings = [(steel(.07, 2100 + 160 * rng.uniform(-1, 1), 70), -17 - 3 * rng.random(), .02 + .30 * (k / 11) ** 1.3) for k in range(12)]
        out.append(hall(put(rings + [(moving(noise(.62), (240, 900, 420)) * np.sin(np.pi * np.linspace(.03, .98, int(.62 * RATE))) ** .7, 0, 0), (flutter(.72, 9, 15, 160, 1500), -4, .04), (fall(tone(.35, 88, 52), 13, .004), -2, .40), (snap(.62), -6, .40)]), 1.1, .22))
    return out
@recipe
def stage_left(): return [hall(put([(moving(noise(.30), (1500, 700, 260)) * np.exp(-times(.30) * 5), -2, 0), (flutter(.36, 30, 10, 180, 2000) * np.exp(-times(.36) * 6), 0, .02), (fall(tone(.30, 170 - 8 * i, 58), 14, .01), -4, .06), (swell(breath(.22, (600, 380), (1000, 700), (2400, 2100)), 1.2), -14, .10)]), .8, .20) for i in range(2)]
@recipe
def robes_empty(): return [put([(flutter(.42, 13, 6, 140, 1300) * np.exp(-times(.42) * 7), 0, 0), (fall(band(noise(.16), 90, 600), 24, .004), -3, .12), (fall(band(noise(.10), 120, 800), 34, .003), -7, .25)]) for _ in range(2)]
def choir(s, hz, vowel=(480, 820, 2500), voices=7):
    t = times(s); out = np.zeros(len(t))
    for v in range(voices):
        f = hz * (1 + rng.normal(0, .0035)) * (1 + .0055 * np.sin(2 * np.pi * rng.uniform(4.4, 5.8) * t + rng.uniform(0, 6))); ph = 2 * np.pi * np.cumsum(f) / RATE + rng.uniform(0, 6)
        for h in range(1, max(2, min(26, int(5200 / hz)))): out += np.sin(h * ph) / h ** .8 * sum(np.exp(-((h * hz - F) / (90 + F * .10)) ** 2) * g for F, g in zip(vowel, (1, .55, .16)))
    return out
@recipe
def carcosa_calls(): s = 1.5; return [hall(put([(swell(choir(s, 110) + choir(s, 116.5), 1.6), -4, 0), (swell(tone(s, 41, 55), 1.4), -2, 0), (swell(moving(noise(s), (300, 2400)), 2.4), -11, 0), (porcelain(.32, 4), -16, .02)]), 1.4, .30)]
@recipe
def black_stars_rise(): return [hall(put([(fall(tone(2.2, 62, 31), 2.0, .002), 0, 0), (fall(band(noise(.6), 60, 700), 8, .002), -4, 0), (fall(choir(2.6, 146.8) + choir(2.6, 155.6) + choir(2.6, 220), 1.5, .08), -4, .04), *[(porcelain(.30 + .11 * k, 5), -16 - k, .06 + .11 * k) for k in range(5)], (fall(moving(noise(1.6), (2600, 500)), 3, .03), -13, .02)]), 2.6, .34, 2200)]
@loop
def carcosa_stands(): s = 7.0; t = times(s); return [around(put([(choir(s, 73.4, voices=5) + .7 * choir(s, 77.8, voices=5), -3, 0), (band(noise(s), 60, 210) * (1 + .5 * np.sin(2 * np.pi * t / 3.5)), -5, 0), (moving(noise(s), (500, 1300, 600, 1100, 500)), -14, 0)], s), .8)]
@recipe
def first_act(): return [hall(put([(fall(choir(1.5, 220, voices=4) + choir(1.5, 233.1, voices=4), 2.8, .12), -4, 0), (breath(.9, (500, 720, 450), (900, 1200, 800), (2400, 2600, 2300)) * np.sin(np.pi * np.linspace(0, 1, int(.9 * RATE))), -7, .05), (porcelain(.7, 9), -17, 0)]), 1.6, .32)]
@recipe
def second_act(): return [hall(put([(fall(choir(1.8, 155.6) + choir(1.8, 164.8) + choir(1.8, 233.1), 2.2, .06), -2, 0), (breath(1.1, (700, 420, 760), (1200, 800, 1250), (2600, 2200, 2700)) * np.sin(np.pi * np.linspace(0, 1, int(1.1 * RATE))), -5, .05), (fall(tone(1.2, 82, 58), 3, .01), -2, 0), (breath(.8, (450, 800), (850, 1300), (2300, 2700)), -10, .5)]), 1.8, .34)]
@recipe
def mask_comes_off(): return [hall(put([(porcelain(.8, 14), -7, 0), (porcelain(.41, 7), -9, .012), (swell(moving(noise(.35), (400, 3000)), 1.6), -9, 0), (fall(tone(2.4, 70, 29), 1.7, .003), 0, .32), (fall(choir(2.6, 98) + choir(2.6, 103.8) + choir(2.6, 138.6) + choir(2.6, 207.7), 1.3, .05), -1, .32), (breath(2., (800, 380), (1300, 700), (2700, 2100)) * np.exp(-times(2.) * 1.6), -8, .36)]), 2.4, .36, 2400)]


def behind(x):                               # a voice in a hollow of porcelain
    x = level(band(x, 110, 5200)); d = int(RATE / 430); y = x.copy()
    for k in range(1, 7): y[d * k:] += x[:-d * k] * .52 ** k * (-1) ** k
    return y
def slower(x, by): return np.interp(np.arange(0, len(x) - 1, by), np.arange(len(x)), x)
@recipe
def aldane_hurt(): return [hall(put([(behind(slower(shipped(f'orsin_hurt_{i + 1}'), .87)), 0, 0), (flutter(.24, 24, 12) * np.exp(-times(.24) * 9), -12, 0)]), .5, .12) for i in range(4)]
@recipe
def aldane_death(): return [hall(put([(behind(slower(shipped(f'orsin_death_{i + 1}'), .80)), 0, 0), (breath(1.4, (600, 300), (1000, 650), (2400, 2000)) * np.exp(-times(1.4) * 2), -11, .5), (flutter(.6, 14, 5, 120, 1200) * np.exp(-times(.6) * 4), -3, .42), (fall(band(noise(.3), 70, 500), 15, .004), -4, .72), (porcelain(.9, 20), -10, 1.02), (porcelain(.84, 20), -15, 1.14)]), 1.2, .20) for i in range(2)]
@recipe
def aldane_returns(): return [hall(put([(swell(flutter(.55, 7, 20, 160, 1700), 1.2), -2, 0), (fall(tone(.9, 65, 98), 4, .2), -5, 0), (snap(.7), -5, .54), (fall(choir(1.4, 146.8, voices=5), 2.6, .08), -8, .5), (porcelain(.6, 10), -18, .56)]), 1.3, .26)]


# ---- the waltz
BPM, BARS = 96, 32; BEAT = 60 / BPM; LONG = BARS * 3 * BEAT; NAMES = dict(C=0, D=2, E=4, F=5, G=7, A=9, B=11)
def hertz(p): k = NAMES[p[0]] + p.count('#') - p[1:].count('b'); return 440 * 2 ** ((k - 9 + 12 * (int(p[-1]) - 4)) / 12)
def bowed(s, hz, soft=.09, players=4):       # a few violins that don't quite agree
    t = times(s); out = np.zeros(len(t)); body = lambda f: .35 + np.exp(-((f - 480) / 260) ** 2) + .8 * np.exp(-((f - 1150) / 420) ** 2) + .55 * np.exp(-((f - 2700) / 900) ** 2)
    for _ in range(players):
        ph = 2 * np.pi * np.cumsum(hz * (1 + rng.normal(0, .0028)) * (1 + .0048 * np.minimum(1, t / .35) * np.sin(2 * np.pi * rng.uniform(4.8, 5.9) * t + rng.uniform(0, 6)))) / RATE + rng.uniform(0, 6)
        for h in range(1, min(24, int(7000 / hz)) + 1): out += np.sin(h * ph) / h ** 1.05 * body(h * hz)
    e = np.minimum(1, t / soft) ** .8 * np.minimum(1, (s - t) / .10).clip(0); return (level(out) + .02 * band(noise(s), 1500, 6000)) * e
def plucked(s, hz, bright=.5):               # a string that is let go: what is left of each turn goes round again, a little duller
    k = int(round(RATE / hz)); x = band(noise(max(.02, 4 * k / RATE)), 0, 900 + 5200 * bright)[:k]; x = level(x - x.mean()); out = np.empty((int(s * RATE) // k + 1, k)); lose = .5 ** (1 / (hz * (.55 if hz < 200 else .32)))
    for row in out: row[:] = x; x = lose * (.5 * x + .5 * np.roll(x, 1)) if bright < .4 else lose * (.75 * x + .25 * np.roll(x, 1))
    y = out.reshape(-1)[:int(s * RATE)]; return y * np.minimum(1, (s - times(s)[:len(y)]) / .05)
def box(s, hz): return fall(sum(np.sin(2 * np.pi * hz * r * times(s)) * np.exp(-times(s) * b) * g for r, g, b in ((1, 1, 1.6), (2.0, .25, 3), (3.01, .30, 6), (5.42, .16, 12), (8.9, .07, 22))), .8, .001)
def drum(s, hz): return put([(fall(sum(np.sin(2 * np.pi * hz * r * times(s)) * g for r, g in ((1, 1), (1.5, .5), (1.99, .3), (2.44, .2))), 3.4, .003), 0, 0), (fall(band(noise(.06), 100, 1200), 60, .001), -10, 0)])
CHORDS = 'Am Am Bb Bb E E Am Am  F F Dm Dm Bb Bb E E  Am Am Eb Eb Dm Dm E E  F Bb Gm Eb Am Bb E E'.split()
TONES = dict(Am=('A', 'C', 'E'), Bb=('Bb', 'D', 'F'), E=('E', 'G#', 'B'), F=('F', 'A', 'C'), Dm=('D', 'F', 'A'), Eb=('Eb', 'G', 'Bb'), Gm=('G', 'Bb', 'D'))
TUNE = [('E5', 0, 2), ('F5', 2, 1), ('E5', 3, 2), ('C5', 5, 1), ('D5', 6, 2), ('F5', 8, 1), ('Bb4', 9, 3), ('B4', 12, 2), ('G#4', 14, 1), ('E5', 15, 1), ('D5', 16, 1), ('B4', 17, 1), ('C5', 18, 2), ('B4', 20, 1), ('A4', 21, 3),
        ('C5', 24, 2), ('F5', 26, 1), ('A5', 27, 2), ('G5', 29, 1), ('F5', 30, 2), ('E5', 32, 1), ('D5', 33, 3), ('Bb4', 36, 1), ('D5', 37, 1), ('F5', 38, 1), ('Bb5', 39, 2), ('A5', 41, 1), ('G#5', 42, 3), ('B4', 45, 3),
        ('E5', 48, 2), ('F5', 50, 1), ('E5', 51, 2), ('A5', 53, 1), ('Bb5', 54, 2), ('G5', 56, 1), ('Eb5', 57, 3), ('F5', 60, 2), ('E5', 62, 1), ('D5', 63, 2), ('A4', 65, 1), ('G#4', 66, 2), ('B4', 68, 1), ('E5', 69, 3),
        ('F5', 72, 2), ('C5', 74, 1), ('D5', 75, 3), ('Bb4', 78, 2), ('D5', 80, 1), ('Eb5', 81, 3), ('C5', 84, 1), ('B4', 85, 1), ('A4', 86, 1), ('Bb4', 87, 3), ('G#4', 90, 3), ('B4', 93, 2), ('D5', 95, 1)]
class Score:
    def __init__(s): s.sides = np.zeros((2, int(LONG * RATE)))
    def play(s, x, beat, gain=0., side=0., late=.012):
        a = int((beat * BEAT + max(0, rng.normal(0, late))) * RATE); at = (a + np.arange(len(x))) % s.sides.shape[1]                       # what is left at the end goes on at the beginning
        for e, w in enumerate((np.cos((side + 1) * np.pi / 4), np.sin((side + 1) * np.pi / 4))): np.add.at(s.sides[e], at, x * db(gain) * w)
    def out(s, wet=.42, long_=2.6):
        got = []
        for e in range(2): tail = band(noise(long_), 130, 3000) * np.exp(-times(long_) * 5.5 / long_); n = s.sides.shape[1]; w = np.fft.irfft(np.fft.rfft(s.sides[e]) * np.fft.rfft(tail, n), n); got.append(s.sides[e] + wet * w / (np.abs(w).max() + 1e-9) * np.abs(s.sides[e]).max())
        return [np.stack(got, 1)]
def low(c, octave): return hertz(TONES[c][0] + str(octave))
@loop
def theme_aldane_calm():                     # a music box in another room, not wound up for years
    m = Score()
    for p, at, d in TUNE:
        if (at // 24) % 2 == 0 or d > 1: m.play(box(2.6, hertz(p) * (1 + .006 * np.sin(at * .9))), at, -7 - 3 * (d < 2), .25, .02)
    for b in range(0, BARS, 2):
        for i, t in enumerate(TONES[CHORDS[b]]): m.play(bowed(6 * BEAT + .5, hertz(t + '3') * (1 if b % 8 != 6 else 1.004), 1.1, 3), b * 3, -17, -.5 + .5 * i)
        m.play(bowed(6 * BEAT + .4, low(CHORDS[b], 2), .9, 3), b * 3, -15, -.1)
    return m.out(.55, 3.4)
@loop
def theme_aldane_pulse():                    # one, two, three
    m = Score()
    for b, c in enumerate(CHORDS):
        m.play(plucked(1.6, low(c, 2), .35), b * 3, 0, -.15)
        for beat in (1, 2):
            for i, t in enumerate(TONES[c]): m.play(plucked(.55, hertz(t + ('4' if t[0] in 'CDEFG' else '3')), .6), b * 3 + beat + .02 * i, -9 - 2 * (beat == 2), -.4 + .4 * i)
        if b % 4 == 3: m.play(plucked(.8, hertz(TONES[c][2] + '2'), .35), b * 3 + 2.5, -5, -.15)
    return m.out(.34, 2.0)
@loop
def theme_aldane_drive():                    # the strings begin to hurry
    m = Score()
    for b, c in enumerate(CHORDS):
        for k in range(12): t = TONES[c][(0, 1, 2, 1)[k % 4]]; m.play(bowed(.19, hertz(t + '4') * (2 if k % 12 in (6, 7, 8) else 1), .015, 3), b * 3 + k / 4, -6 - 3 * (k % 4 > 0), .35, .006)
        m.play(bowed(2.2 * BEAT, low(c, 2) * (1 if b % 2 else 2), .03, 4), b * 3, -3, -.4); m.play(bowed(.7 * BEAT, hertz(TONES[c][1] + '3'), .03, 4), b * 3 + 2.2, -6, -.4)
        m.play(drum(1.2, 68), b * 3, -4, 0); m.play(drum(.8, 102), b * 3 + 2, -11, .1)
        if b % 2: m.play(drum(.8, 102), b * 3 + 2.5, -10, .1)
    return m.out(.32, 1.8)
@loop
def theme_aldane_last():                     # and now everybody has to dance
    m = Score()
    for p, at, d in TUNE: m.play(bowed(d * BEAT + .08, hertz(p), .05, 6), at, -4, .3); m.play(bowed(d * BEAT + .08, hertz(p) / 2, .05, 4), at, -8, .1)
    for b in range(0, BARS, 2):
        for i, t in enumerate(TONES[CHORDS[b]]): m.play(level(choir(6 * BEAT + .3, hertz(t + '3'), voices=4)) * np.minimum(1, times(6 * BEAT + .3) / .25), b * 3, -11, -.6 + .6 * i)
        m.play(level(choir(6 * BEAT + .3, low(CHORDS[b], 2), voices=5)) * np.minimum(1, times(6 * BEAT + .3) / .2), b * 3, -8, 0)
    for b in range(BARS): m.play(drum(1.8, 55), b * 3, -3, -.05); [m.play(drum(.6, 82), b * 3 + q, -13 + 3 * q, .05) for q in ((2, 2.5) if b % 4 != 3 else (1, 1.5, 2, 2.33, 2.66))]
    return m.out(.40, 2.6)
@recipe
def triumph_aldane():                        # he bows
    out = put([(bowed(1.0, hertz('E5'), .04, 6), -4, 0), (bowed(.55, hertz('F5'), .03, 6), -4, BEAT * 1.5), (bowed(.55, hertz('E5'), .03, 6), -4, BEAT * 2.25), (bowed(3.6, hertz('A5'), .08, 7), -3, BEAT * 3), (bowed(3.6, hertz('A4'), .08, 5), -7, BEAT * 3),
               *[(plucked(1.6, hertz(p), .4), -5 - i, BEAT * 1.5 * j + .03 * i) for j, c in enumerate(('A2 C4 E4', 'E2 B3 G#4', 'A2 E4 C5')) for i, p in enumerate(c.split())], (level(choir(4, 110)) * np.minimum(1, times(4) / .4), -7, BEAT * 3), (level(choir(4, 164.8)) * np.minimum(1, times(4) / .4), -10, BEAT * 3), (level(choir(4, 261.6)) * np.minimum(1, times(4) / .4), -11, BEAT * 3), (drum(2, 55), -3, BEAT * 3), (box(3, hertz('Bb5')), -12, BEAT * 7)])
    return [hall(out * np.minimum(1, (len(out) - np.arange(len(out))) / (1.6 * RATE)), 2.8, .36)]


exec(kit[kit.index('def loudness(x):'):])
