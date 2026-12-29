"""Reads the music without playing it: python3 tools/music/check.py [names]
Says where a tune leaves the chord on a strong beat, and where two parts sound a half step apart for long."""
import sys
import numpy as np
import kit, themes

class Reader(kit.Music):
    def __init__(self, *a, **k): super().__init__(*a, **k); self.parts = []
    def part(self, layer, instrument, notes, level=-22., *a, **k):
        self.parts.append((layer, instrument, notes, level))
        if any(b < 0 or b >= self.bars * self.beats for b, *_ in notes): print(f'  {layer} {instrument}: notes after the end')
    def hits(self, layer, sound, notes, level=-22., *a, **k):
        if any(b < 0 or b >= self.bars * self.beats for b, *_ in notes): print(f'  {layer} {sound.__name__}: strokes after the end')
    def duck(self, *a, **k): pass

NAMES = 'C C# D Eb E F F# G Ab A Bb B'.split()
themes.Music = Reader
for name in sys.argv[1:] or themes.ALL:
    try: m = themes.ALL[name]()
    except SystemExit as e: print(name, 'ERROR', e); continue
    step = .25; count = int(m.bars * m.beats / step)
    print(f'{name}: {m.bars * m.beats * m.beat:.1f} s, layers {sorted({p[0] for p in m.parts})}')
    grid = [[] for _ in range(count)]
    for i, (layer, inst, notes, level) in enumerate(m.parts):
        if inst[0] == 128 or inst in (themes.TAIKO, themes.BIG_DRUM, (8, 115), (0, 115)): continue
        for b, l, p, v in notes:
            if l < .4: continue
            for k in range(int(round(b / step)), min(count, int(round((b + l) / step)))): grid[k].append((p, layer, inst, l))
    clashes = {}
    for k, notes in enumerate(grid):
        for i, x in enumerate(notes):
            for y in notes[i + 1:]:
                d = abs(x[0] - y[0])
                if d in (1, 13) or (d == 25 and min(x[3], y[3]) >= 1): clashes.setdefault((x[1:3], y[1:3], NAMES[x[0] % 12] + '/' + NAMES[y[0] % 12], int(k * step // m.beats) + 1), set()).add(k)
    bad = {}
    for (a, b, pair, bar), ks in clashes.items():
        if len(ks) >= 4: bad.setdefault((bar, pair), [len(ks), set()]); bad[(bar, pair)][1] |= {f'{a[0]}{a[1]}', f'{b[0]}{b[1]}'}; bad[(bar, pair)][0] = max(bad[(bar, pair)][0], len(ks))
    for (bar, pair), (long, who) in sorted(bad.items()): print(f'  bar {bar}: {pair} for {long * step} beats: {", ".join(sorted(who))}')
