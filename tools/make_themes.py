#!/usr/bin/env python3
"""Plays the music that is written in tools/music and saves it for the game: python3 tools/make_themes.py [names]
Writes theme_<name>_<layer>.ogg and triumph_<name>.ogg to assets/sounds, and how loud they are to sounds.json there. With --out FOLDER it writes a mix of each piece to that folder instead."""
import argparse
import fcntl
import json
import os
import re
import sys
import time
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'music'))
import kit
import themes
from kit import RATE, db, high, loudness

SOUNDS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'sounds')
LEVEL = {'calm': -36.5, 'all': -25.5}          # how loud they are in the game, before the volume the player has chosen: calm alone, and all layers together


def layers(name):
    """Every layer on its own scale from -1 to 1, and by how many dB it is turned down in the game."""
    m = themes.ALL[name]()
    out = kit.balance(m.done())
    for k in out:                                # twice round, so that nothing jumps where it begins again
        x = high(np.concatenate([out[k]] * 2), 30)[m.whole:]
        rms = np.sqrt((x ** 2).mean())
        out[k] = np.tanh(x / (rms * 7)) * rms * 7      # the hardest strokes a little softer
    every = sum(out.values())
    base = LEVEL['all'] - loudness(every)
    quiet = LEVEL['calm'] - loudness(out['calm']) if name != 'menu' else base
    gains = {k: max(base, quiet) if k == 'calm' else base for k in out}
    return m, out, gains


def main():
    a = argparse.ArgumentParser()
    a.add_argument('names', nargs='*'); a.add_argument('--out')
    a = a.parse_args()
    for name in [x for x in a.names or themes.TRIUMPHS if x in themes.TRIUMPHS]:
        x = kit.balance(themes.triumph(name).done(), .6, 6)['all']
        end = np.sqrt((x ** 2).mean(1)); end = int(len(x) - np.argmax(end[::-1] > end.max() * db(-48)))
        x = high(x, 30)[:end]; x[-RATE:] *= np.linspace(1, 0, RATE)[:, None] ** 2
        x = np.tanh(x / np.abs(x).max() * 1.5)
        if a.out: np.save(f'{a.out}/{name}_triumph.npy', x.astype(np.float32))
        else: kit.write(f'{SOUNDS}/triumph_{name}.ogg', x / np.abs(x).max() * db(-2.5))
        print(f'{name}, a round won: {len(x) / RATE:.1f} s, {loudness(x / np.abs(x).max() * db(-2.5)):.1f} dB', flush=True)
    for name in a.names or themes.ALL:
        began = time.time()
        m, parts, gains = layers(name)
        told, volumes = [], {}
        for k, x in parts.items():
            peak = np.abs(x).max(); scale = db(-2.5) / peak
            told.append(f'{k} {loudness(x) + gains[k]:.1f}')
            volumes[f'theme_{name}_{k}'] = round(gains[k] - 20 * np.log10(scale), 1)
            if a.out: np.save(f'{a.out}/{name}_{k}.npy', (x * db(gains[k])).astype(np.float32))
            else: kit.write(f'{SOUNDS}/theme_{name}_{k}.ogg', x * scale)
        mix = sum(x * db(gains[k]) for k, x in parts.items())
        if a.out: kit.write(f'{a.out}/{name}.ogg', mix / np.abs(mix).max() * .9, '5')
        else:
            path = f'{SOUNDS}/sounds.json'
            lock = open(f'{path}.lock', 'w'); fcntl.flock(lock, fcntl.LOCK_EX)      # several may run side by side
            text = open(path).read()
            for sound, volume in volumes.items():
                text, count = re.subn(rf'("{sound}": {{[^}}]*"volume": )-?[\d.]+', rf'\g<1>{volume}', text)
                if not count: print(f'  {sound} is not in sounds.json yet, its volume is {volume}')
            open(path, 'w').write(text)
            lock.close()
        print(f'{name}: {m.whole / RATE:.1f} s, ' + ', '.join(told) + f' dB, peak {20 * np.log10(np.abs(mix).max()):.1f}, took {time.time() - began:.0f} s', flush=True)


if __name__ == '__main__': main()
