"""The music itself: one piece for the menu and one for each fighter. Every piece has layers of the same length that the game lays over each other as a fight grows:
calm is always there, pulse comes when opponents meet, drive when they hurt each other, last after an ultimate, near the end and in a round that may decide the match.
So calm has to stand alone, and all four have to fit together. The words that notes are written in are explained in kit.py. To hear a change: python3 tools/make_themes.py --out /tmp orrek"""
from kit import *

# Instruments of the sound library
VIOLINS, VIOLAS, CELLI, BASSES = (21, 48), (31, 48), (41, 48), (51, 48)           # short or lively
LONG_VIOLINS, LONG_VIOLAS, LONG_CELLI, LONG_BASSES = (21, 49), (31, 49), (41, 49), (51, 49)
TREMBLING, TREMBLING_CELLI, PLUCKED, PLUCKED_CELLI, PLUCKED_BASSES = (21, 44), (41, 44), (20, 45), (40, 45), (50, 45)
VIOLIN, CELLO, FIDDLE = (17, 40), (17, 42), (17, 110)
HORNS, TROMBONES, TUBA, TRUMPET, BRASS, MUTED = (17, 60), (17, 57), (17, 58), (17, 56), (17, 61), (17, 59)
CHOIR, SOPRANO, VOICE = (17, 52), (17, 53), (17, 85)
PIANO, SOFT_PIANO, HARPSICHORD, CELESTA, GLOCKENSPIEL, MUSIC_BOX, VIBRAPHONE, MARIMBA, HARP, TIMPANI = (0, 0), (8, 0), (0, 6), (0, 8), (0, 9), (0, 10), (0, 11), (0, 12), (0, 46), (0, 47)
TAIKO, BIG_DRUM, KIT, POWER, JAZZ, BRUSHES, ORCHESTRA = (0, 116), (8, 116), (128, 0), (128, 16), (128, 32), (128, 40), (128, 48)


def swell(bars, beats, a=.45, b=.95):        # louder and softer again over every so many bars
    out = []
    for k in range(0, 64, bars): out += [(k * beats, a), ((k + bars * .62) * beats, b)]
    return out


def menu():
    """Voracity itself: a step up through D minor that never quite arrives. The fight's own last layer has the same tune."""
    m = Music(80, 24, seed=3, hall=(3.4, 2800))
    prog = chords('Dm . Bb . Gm . A . Dm . F . Bb Gm Asus4 A  Gm Dm/F Eb Bb/D Gm Dm Asus4 A7')
    tune = line('D4:3 F4:1 | A4:4 | Bb4:3 A4:1 | F4:4 | G4:3 Bb4:1 | D5:4 | C#5:2 A4 | E4:4 | D5:3 C5:1 | A4:4 | C5:3 A4:1 | F4:4 | Bb4:3 A4:1 | G4:2 D4 | E4:4 | C#4:4 |'
                'r:4 | r:4 | r:4 | r:4 | r:4 | r:4 | r:4 | r:4')
    bridge = line('Bb4:1.5 A4:.5 G4:2 | A4:1.5 F4:.5 D4:2 | G4:1.5 F4:.5 Eb4:1 Bb4 | D5:3 C5:1 | D5:1.5 C5:.5 Bb4:1 G4 | F5:1.5 E5:.5 D5:1 A4 | D5:2 E5 | C#5:3 A4:1', start=64)
    # On the title: a piano in an empty hall, a cello, and something breathing under it.
    m.part('calm', SOFT_PIANO, arp(prog, '0 2 3 4 5 4 3 2', .5, 45, 62, keep=2.2, accents=[12, 0, 0, 4, 6, 0, -4, -4]), -25, -.15, 1.1, .5, lp=5200)
    m.part('calm', PIANO, bass(prog, '0:4:1', 26, 66), -27, 0, 1, .5, lp=2600)
    m.part('calm', LONG_CELLI, pad(prog, 45, 62, 3, 60), -28, .15, 1.2, .5, dyn=swell(2, 4, .35, .7))
    m.part('calm', LONG_BASSES, bass(prog, '0:4:1', 26, 64), -30, 0, .8, .3)
    m.part('calm', CELLO, moved(tune, shift=-12), -23, .12, .8, .55, dyn=swell(2, 4, .5, .9), loose=.012)
    m.part('calm', CELLO, moved(bridge, shift=-12, vel=-6), -24.5, .12, .8, .55, dyn=swell(2, 4, .5, .85), loose=.012)
    m.hits('calm', boom, [(b, 1, 33, 52) for b in (0, 16, 32, 48, 64, 80)], -30, 0, 1, .6)
    # In the menus: the whole orchestra, that has all the time in the world.
    m.part('pulse', CELLI, bass(prog, '0:.5:1! .5:.5:1? 1:.5:1? 1.5:.5:5 2:.5:1 2.5:.5:1? 3:.5:8 3.5:.5:5?', 38, 78), -23, .2, 1, .25, dyn=[(0, .6), (32, .75), (64, .8), (95, .95)])
    m.part('pulse', BASSES, bass(prog, '0:1:1! 1.5:.5:1 2:1:1 3:.5:1?', 26, 80), -23, .1, .8, .2, lp=1800)
    m.part('pulse', VIOLAS, arp(prog, '2 1 0 1 2 1 3 1', .5, 55, 66, .55, [10, 0, 0, 0, 6, 0, 4, 0]), -28, -.3, 1, .3)
    m.part('pulse', HORNS, moved(only(tune, 0, 32), vel=-6), -23, -.2, 1, .45, dyn=swell(4, 4, .45, .8))
    m.part('pulse', LONG_VIOLINS, moved(only(tune, 32, 64), shift=12), -22, -.3, 1.1, .45, dyn=swell(4, 4, .55, .9))
    m.part('pulse', HORNS, moved(only(tune, 32, 64), vel=-8), -24, -.2, 1, .45, dyn=swell(4, 4, .45, .8))
    m.part('pulse', LONG_VIOLINS, moved(bridge, shift=12), -20.5, -.25, 1.1, .45, dyn=[(64, .55), (92, 1), (96, .8)])
    m.part('pulse', HORNS, bridge, -22, -.2, 1, .45, dyn=[(64, .5), (92, .95), (96, .7)])
    m.part('pulse', CHOIR, pad(prog, 50, 70, 4, 74), -25, 0, 1.3, .6, dyn=[(0, .25), (30, .5), (32, .55), (60, .75), (64, .6), (93, 1), (96, .5)])
    m.part('pulse', TAIKO, grid('X.....x.x...x.-.', .25, 45, 74, 24), -25, -.1, 1.1, .4, uneven=8)
    m.part('pulse', TAIKO, grid('....' * 4 + '............x-xX', .25, 52, 74, 12), -28, .35, 1, .4)
    m.hits('pulse', boom, [(b, 1, 33, 92 if b % 32 == 0 else 74) for b in range(0, 96, 8)], -24, 0, 1, .4)
    m.part('pulse', TIMPANI, [(b + k * .25, .25, 45, 34 + 6 * k) for b in (28, 60, 92) for k in range(16)], -25, .2, 1, .4)
    m.hits('pulse', rise, [(60, 4, 60, 80), (92, 4, 60, 100), (28, 4, 60, 70)], -31, 0, 1.2, .3)
    m.part('pulse', ORCHESTRA, [(b, 4, 49, 84) for b in (0, 32, 64)], -30, 0, 1.2, .5, hp=300)
    m.part('pulse', HARP, [(62 + k * .125, 1, p, 60 + 2 * k) for k, p in enumerate(tone(x) for x in 'A3 C#4 E4 A4 B4 C#5 E5 A5 B5 C#6 E6 A6'.split())], -29, -.35, 1, .5)
    return m


def orrek():
    """The Hollow Blade: a flute, a koto and a great deal of empty room, until he draws."""
    m = Music(104, 16, seed=11, hall=(2.6, 3000))
    prog = chords('D5 . Bb . Gm . Eb A5  D5 . Bb Gm . Eb A5 .')
    flute = line('A4:3 Bb4:1 | A4:4 | r:1 D5:2 Bb4:1 | A4:4 | G4:1.5 A4:.5 Bb4:2 | G4:3 r:1 | Eb4:1 G4 Bb4:2 | A4:4 | r:2 D5:1 Eb5 | D5:4 | Bb4:1.5 A4:.5 D5:2 | G4:4 | r:1 G4 A4 Bb4 | Eb5:2 D5:1 Bb4 | A4:4 | r:4')
    m.part('calm', (17, 77), flute, -23, .1, .7, .6, loose=.015, dyn=swell(2, 4, .45, .85))
    m.part('calm', (0, 107), arp(prog, '0 2 . 3 . . 1 . . 4 . . 3 . . .', .5, 50, 70, 1.8), -25, -.35, .8, .45, uneven=9)
    m.part('calm', LONG_CELLI, bass(prog, '0:4:1 0:4:5?', 38, 58), -30, .1, 1.1, .4, dyn=swell(2, 4, .3, .7))
    m.part('calm', LONG_BASSES, bass(prog, '0:4:1', 26, 60), -31, 0, .7, .3)
    m.hits('calm', chime, [(b, 1, 50, 70) for b in (0, 32)], -32, .3, 1, .6, hp=140)
    m.part('pulse', TAIKO, grid('X..-x.-.X.x.-.x. X..-x.-.X.x.x-xx', .25, 43, 86, 8), -19.5, -.1, 1, .3, uneven=8)
    m.part('pulse', TAIKO, grid('....x.......x..- ....x.....x.x.x.', .25, 55, 80, 8), -25, .35, 1, .3)
    m.hits('pulse', boom, [(b, 1, 31, 96) for b in range(0, 64, 4)], -23, 0, 1, .25)
    m.part('pulse', BASSES, bass(prog, '0:.5:1! .75:.25:1? 1.5:.5:1 2:.5:8 2.75:.25:1? 3:.5:5 3.5:.5:1', 26, 88), -21, 0, .8, .15, lp=2200, dyn=[(0, .85)])
    m.part('pulse', (0, 106), arp(prog, '0 . 0 2 . 0 3 . 2 . 0 1 . 2 0 .', .25, 50, 84, .8, [16, 0, 0, 6, 0, 0, 10, 0]), -24, -.4, .8, .25, uneven=8)
    draw = ('D5:.5 Eb5 D5:.25 Bb4 A4:.5 D5:1! A4 | r:.5 D5:.25 Eb5 G5:.5 Eb5 D5:1 Bb4:.5 A4 | F5:.5 D5 Bb4:.25 D5 F5:.5 A5:1! F5 | D5:.5 Bb4 A4 Bb4 D5:1 F5 |'
            'G5:.5 A5:.25 G5 D5:.5 Bb4 G4:1! D5 | r:.5 G4:.25 A4 Bb4:.5 D5 G5:1 D5 | Eb5:.5 G5 Bb5:.25 G5 Eb5:.5 D5:1 Bb4 | A4:.5 E5 A5:.25 E5 A4:.5 A5:1! r |'
            'D5:.5 Eb5 D5:.25 Bb4 A4:.5 D5:1! A5 | r:.5 D5:.25 Eb5 G5:.5 A5 Bb5:1 A5:.5 G5 | F5:.5 D5 Bb4:.25 D5 F5:.5 A5:1! D5 | G5:.5 A5:.25 G5 D5:.5 Bb4 D5:1 G5 |'
            'Bb5:.5 A5 G5 D5 G5:1 Bb5 | Eb5:.5 G5 Bb5:.25 G5 Eb5:.5 Bb5:1! G5 | A5:1! E5:.5 A5 E5:1 A4 | A4:.25 A4 A4 A4 E5 E5 E5 E5 A5:1! r')
    m.part('drive', VIOLINS, line(draw, vel=92), -19, -.2, 1.1, .28, dyn=[(0, .95)])
    m.part('drive', (0, 107), line(draw, vel=88, shift=-12), -24, .3, .9, .25)
    m.part('drive', CELLI, arp(prog, '0 0 1 0 2 0 1 0', .25, 38, 82, .6, [14, 0, 6, 0]), -23, .25, 1, .2, dyn=[(0, .85)])
    m.part('drive', TAIKO, grid('x-xxx-x-x-xxx-xx', .25, 62, 82, 16), -24, .4, 1, .25, uneven=9)
    m.hits('drive', hat, grid('..x...x...x...x.', .25, 60, 70, 16), -34, .2)
    m.part('drive', TROMBONES, bass(prog, '0:1:1! 2.5:.5:1 3:1:5', 38, 92), -25, .1, 1, .3, dyn=[(0, .8)])
    m.hits('drive', rise, [(28, 4, 60, 90), (60, 4, 60, 100)], -29, 0, 1.2, .3)
    m.part('last', CHOIR, pad(prog, 50, 69, 4, 90), -21, 0, 1.3, .5, dyn=swell(4, 4, .6, 1))
    m.part('last', HORNS, moved(flute, vel=8), -20, -.15, 1, .4, dyn=swell(2, 4, .7, 1))
    m.part('last', LONG_VIOLINS, moved(flute, shift=12), -22, -.3, 1.1, .4, dyn=swell(2, 4, .6, .95))
    m.hits('last', anvil, [(b, 1, 74, 80) for b in range(2, 64, 4)], -30, .3, 1, .4)
    m.part('last', ORCHESTRA, [(b, 4, 49, 100) for b in (0, 16, 32, 48)], -28, 0, 1.2, .4, hp=250)
    return m


def holgrun():
    """The Quarry King: a work song without words. The hammer falls on two and on four."""
    m = Music(84, 16, seed=12, hall=(3.0, 2400))
    prog = chords('Cm . Ab Bb Cm . Ab G  Fm . Cm . Ab Bb G G7')
    song = line('C3:2 Eb3:1 F3 | G3:3 F3:1 | Eb3:2 C3 | D3:3 Bb2:1 | C3:2 Eb3:1 F3 | G3:3 Bb3:1 | C4:2 Ab3 | G3:4 |'
                'Ab3:2 G3:1 F3 | C4:3 Ab3:1 | G3:2 Eb3:1 F3 | G3:3 C3:1 | Eb3:2 Ab3 | F3:2 Bb3 | B3:2 D4 | G3:3 r:1')
    m.part('calm', (17, 70), song, -24, .15, .8, .5, dyn=swell(2, 4, .5, .85), loose=.014)
    m.part('calm', LONG_BASSES, bass(prog, '0:4:1', 24, 66), -27, 0, .8, .4, dyn=swell(2, 4, .4, .75))
    m.part('calm', LONG_CELLI, pad(prog, 43, 58, 3, 58), -30, -.1, 1.2, .5, dyn=swell(4, 4, .3, .65))
    m.hits('calm', anvil, [(b, 1, 62, 54) for b in range(3, 64, 8)], -36, .45, 1, .9, lp=4200)
    m.hits('calm', boom, [(b, 1, 28, 60) for b in range(0, 64, 8)], -29, 0, 1, .6)
    m.hits('pulse', boom, grid('X.....x.X.......', .25, 28, 92, 16), -19.5, 0, 1, .25)
    m.part('pulse', BIG_DRUM, grid('X.......X.....x.', .25, 38, 96, 16), -23, 0, 1, .3)
    m.hits('pulse', anvil, grid('....X.......X...', .25, 64, 88, 16), -25, .25, 1, .35)
    m.hits('pulse', clap, grid('....x.......x...', .25, 60, 80, 16), -30, -.2, 1.2, .5, lp=3500)
    m.part('pulse', BASSES, bass(prog, '0:1:1! 1.5:.5:1 2:.75:1 2.75:.25:-2? 3:.5:3 3.5:.5:5', 24, 92), -20.5, 0, .8, .15, lp=1900, dyn=[(0, .9)])
    m.part('pulse', CELLI, bass(prog, '0:1:1! 1.5:.5:1 2:.75:1 2.75:.25:-2? 3:.5:3 3.5:.5:5', 36, 86), -23, .2, 1, .2, dyn=[(0, .85)])
    m.part('drive', TROMBONES, moved(song, vel=12), -19, .1, 1, .3, dyn=[(0, .92)])
    m.part('drive', TUBA, moved(song, shift=-12, vel=10), -22, 0, .8, .25, dyn=[(0, .9)])
    m.part('drive', HORNS, [(b + .5, .4, p, 96) for b, l, p, v in pad(prog, 53, 68, 3)] + [(b + 2.5, .4, p, 88) for b, l, p, v in pad(prog, 53, 68, 3)], -24, -.25, 1, .35, dyn=[(0, .9)])
    m.part('drive', CHOIR, [(b + k, .45, p, 100) for b, l, c in prog for k in (1, 3) for p in (c.up(0, 48), c.up(2, 48))], -23, 0, 1.3, .5, dyn=[(0, .95)])
    m.part('drive', TAIKO, grid('x-..x-x-..x-x-xx', .25, 48, 86, 16), -22, -.3, 1, .3, uneven=8)
    m.hits('drive', anvil, grid('..............x- ....X.......X.xx', .25, 69, 82, 8), -27, .4, 1, .3)
    m.part('last', LONG_VIOLINS, moved(song, shift=24, vel=6), -20, -.2, 1.1, .4, dyn=swell(4, 4, .7, 1))
    m.part('last', CHOIR, moved(song, shift=12, vel=16) + moved(song, vel=16), -19, 0, 1.3, .5, dyn=swell(4, 4, .7, 1))
    m.part('last', TRUMPET, moved(song, shift=12, vel=8), -23, .2, 1, .4, dyn=[(0, .85)])
    m.part('last', TIMPANI, bass(prog, '0:1:1! 2:.5:5 3:.25:1 3.25:.25:1 3.5:.25:1 3.75:.25:1!', 36, 88), -23, .15, 1, .3)
    m.part('last', ORCHESTRA, [(b, 4, 49, 104) for b in (0, 16, 32, 48)], -27, 0, 1.2, .4, hp=250)
    return m


def strafe():
    """The Last Contract: a guitar with a lot of road behind it, and a watch that never stops."""
    m = Music(116, 20, seed=13, hall=(1.9, 3400))
    prog = chords('Em . C B7 Em . C B7 Am . Em . C Am B7 . Em C Am B7')
    call = line('E4:1.5 B4:.5 A4:1 G4 | F#4:1 G4 E4:2 | r:1 G4:.5 A4 G4:1 E4 | D#4:3 r:1 | E4:1.5 B4:.5 A4:1 G4 | B4:1 D5 B4:2 | C5:1.5 B4:.5 G4:1 E4 | F#4:3 r:1 |'
                'C5:1.5 B4:.5 A4:2 | E5:1.5 D5:.5 C5:1 A4 | B4:1.5 A4:.5 G4:2 | E4:3 r:1 | G4:1.5 A4:.5 C5:1 G4 | A4:1.5 B4:.5 C5:1 E5 | D#5:3 B4:1 | F#4:2 B4 |'
                'E5:3 B4:1 | G4:2 E4 | C5:1.5 B4:.5 A4:1 C5 | B4:4')
    m.part('calm', (0, 27), moved(call, shift=-12, vel=-4), -23, .1, .8, .55, lp=4200, loose=.01)
    m.part('calm', (0, 11), [(b, 3, p, 56) for b, l, p, v in pad(prog, 59, 74, 3)], -29, -.35, 1.1, .5)
    m.hits('calm', tick, grid('x...-...x...-...', .25, 72, 60, 20), -37, .3, 1, .25)
    m.part('calm', LONG_CELLI, bass(prog, '0:4:1 0:4:5?', 40, 56), -31, 0, 1.2, .4, dyn=swell(4, 4, .35, .7))
    m.part('calm', (0, 32), bass(prog, '0:2:1 2.5:1.5:5?', 28, 70), -27, 0, .7, .2)
    m.part('pulse', (0, 34), bass(prog, '0:.5:1! .5:.5:1 1:.5:8? 1.5:.5:1 2:.5:1 2.5:.5:5 3:.5:8 3.5:.5:5?', 28, 92), -19.5, 0, .7, .08, warm=1.2)
    m.part('pulse', KIT, grid('x-x-x-x-x-x-x-xx', .25, 42, 74, 20), -30, .3, 1, .1)
    m.part('pulse', KIT, grid('X.....x.X..-....', .25, 36, 96, 20), -22, 0, 1, .1)
    m.part('pulse', KIT, grid('....x.......x...', .25, 37, 92, 20), -26, -.1, 1, .3)
    m.part('pulse', (0, 28), arp(prog, '0 0 2 0 1 0 2 0', .5, 52, 82, .5, [14, 0, 4, 0]), -26, -.4, .9, .15)
    m.part('drive', (0, 29), moved(call, vel=8), -20, .15, .9, .3, hp=180, lp=5200, eq=[(2600, 2, 1.)])
    m.part('drive', (0, 27), moved(call, shift=-12, vel=10), -22, .15, .9, .35)
    m.part('drive', KIT, grid('....X.......X..- ....X.......X.xx', .25, 38, 96, 10), -21, 0, 1, .25)
    m.part('drive', KIT, grid('x.xxx.xxx.xxx.xx', .25, 70, 74, 20), -32, .4, 1, .1)
    m.part('drive', BRASS, [(b + o, .3, p, 100) for b, l, p, v in pad(prog, 55, 71, 4) if b % 16 >= 4 for o in (.5, 1.5)], -24, -.2, 1.1, .3, dyn=[(0, .95)])
    m.part('drive', KIT, [(b, 4, 49, 96) for b in (0, 32, 64)], -28, .3, 1, .25)
    m.part('last', VIOLINS, arp(prog, '4 3 2 3 5 3 2 3', .25, 64, 82, .7, [14, 0, 4, 0]), -23, -.35, 1.1, .3, dyn=[(0, .85)])
    m.part('last', TRUMPET, moved(call, vel=12), -20, .25, .9, .4, dyn=[(0, .9)])
    m.part('last', CHOIR, pad(prog, 52, 71, 4, 90), -24, 0, 1.3, .5, dyn=swell(4, 4, .6, 1))
    m.part('last', KIT, grid('x..x..x...x..x.. x..x..x.x.x.xxxx', .25, 45, 86, 10), -25, -.3, 1, .2)
    return m


def grudge():
    """The Slow Burn: a riff that has been waiting for years. It isn't in a hurry."""
    m = Music(88, 16, seed=14, hall=(1.7, 3000))
    prog = chords('E5 . G5 A5 E5 . C5 B5  A5 . E5 . C5 D5 B5 .')
    riff = ('E2:.75! E2:.25\' G2:.5 E2:.5\' A2:.5 Bb2:.5 A2:.5 G2:.5 | E2:.75! E2:.25\' G2:.5 A2:1 r:.5 D3:.5 B2 | G2:.75! G2:.25\' Bb2:.5 G2:.5\' C3:.5 Bb2 G2 F2 | A2:.75! A2:.25\' C3:.5 A2:.5\' D3 C3 A2 G2 |'
            'E2:.75! E2:.25\' G2:.5 E2:.5\' A2:.5 Bb2:.5 A2:.5 G2:.5 | E2:.75! E2:.25\' G2:.5 A2:1 r:.5 D3:.5 B2 | C3:1.5! C3:.5 B2 A2 G2 E2 | B2:1.5! B2:.5 A2:.5 B2 D3 B2 |'
            'A2:.75! A2:.25\' C3:.5 A2:.5\' D3 Eb3 D3 C3 | A2:.75! A2:.25\' C3:.5 D3:1 r:.5 C3:.5 A2 | E2:.75! E2:.25\' G2:.5 E2:.5\' A2:.5 Bb2:.5 A2:.5 G2:.5 | E2:.75! E2:.25\' G2:.5 A2:1 r:.5 G2:.5 A2 |'
            'C3:1.5! C3:.5 B2 C3 E3 C3 | D3:1.5! D3:.5 C3 D3 F#3 D3 | B2:3! A2:.5 G2 | B2:.5! B2 r:1 F#2:.5 A2 B2 D3')
    lone = line('r:2 E4:.5 G4 A4:1 | B4:3 A4:.5 G4 | r:1 D4 F4:.5 D4 Bb3:1 | A3:4 | r:2 B4:.5 D5 B4:1 | A4:1 G4 E4:2 | G4:1.5 E4:.5 C4:2 | D#4:1 F#4 B3:2 |'
                'r:2 C5:.5 A4 G4:1 | E4:1 G4 A4:2 | r:1 B4:.5 A4 G4:1 E4 | D4:1 E4:3 | G4:1.5 A4:.5 G4:1 E4 | F#4:1.5 A4:.5 D5:2 | B4:4 | r:4')
    m.part('calm', (0, 27), lone, -23, .15, .8, .6, lp=3600, loose=.016)
    m.part('calm', (0, 30), [(b, l * 1.04, p, 58) for b, l, c in prog for p in (c.up(0, 40), c.up(1, 40))], -31, -.2, 1, .5, lp=1100)
    m.part('calm', (17, 16), [(b, l * 1.03, p, 60) for b, l, p, v in pad(prog, 52, 67, 2)], -31, 0, 1.2, .5, lp=2200, dyn=swell(4, 4, .3, .7))
    m.part('calm', KIT, grid('x.......-.......', .25, 36, 60, 16), -30, 0, 1, .3, lp=400)
    m.part('pulse', (0, 34), line(riff, vel=96, shift=0), -19.5, 0, .7, .08, warm=1.6)
    m.part('pulse', POWER, grid('X.....x.....x... X.....x..x......', .25, 36, 104, 8), -20, 0, 1, .12)
    m.part('pulse', POWER, grid('........X....... ........X......-', .25, 38, 100, 8), -20.5, 0, 1, .3)
    m.part('pulse', POWER, grid('x...x...x...x...', .25, 42, 84, 16), -28, .3, 1, .1)
    power = [(b, l, p + k, v) for b, l, p, v in line(riff, vel=104) for k in (0, 7)]
    m.part('drive', (0, 30), power, -20.5, -.65, .5, .14, hp=90, lp=6200, eq=[(450, -2, 1.2)], loose=.010)
    m.part('drive', (0, 29), moved(power, shift=0), -21.5, .65, .5, .14, hp=90, lp=6800, eq=[(700, -2, 1.2)], loose=.012)
    m.part('drive', POWER, grid('..x...x...x...x.', .25, 46, 88, 16), -28, .3, 1, .1)
    m.part('drive', POWER, grid('X' + '.' * 63, .25, 49, 110, 4), -25, -.3, 1, .25)
    m.part('drive', POWER, grid('.' * 56 + 'xx-xX.X.', .25, 45, 100, 4), -23, -.2, 1, .2)
    m.hits('drive', boom, grid('X' + '.' * 31, .25, 28, 100, 8), -23, 0, 1, .15)
    m.part('last', (0, 29), moved(lone, vel=20), -18.5, .1, .8, .4, hp=250, lp=5600, eq=[(1800, 2.5, 1.)])
    m.part('last', (17, 18), [(b, l * 1.03, p, 90) for b, l, p, v in pad(prog, 52, 71, 4)], -23, -.2, 1.2, .35, dyn=[(0, .85)])
    m.part('last', CHOIR, pad(prog, 52, 69, 4, 92), -24, 0, 1.3, .5, dyn=swell(4, 4, .6, 1))
    m.part('last', TROMBONES, bass(prog, '0:1.4:1! 1.5:.4:1 2:1.8:1', 40, 100), -23, .1, 1, .25, dyn=[(0, .92)])
    return m


def tack():
    """The Barricade: whatever lies around makes a rhythm, and the fiddle has already found the way out."""
    m = Music(120, 20, seed=15, swing=.10, hall=(1.4, 3800))
    prog = chords('G . F C G . F D  Em . C G F C D .  G F C D')
    reel = line('G4:.5 B4 D5 B4 G5:1! D5 | E5:.5 D5 B4 G4 A4:1 B4 | C5:.5 A4 F4 A4 C5:1! F5 | E5:.5 C5 G4 C5 E5:1 D5 | G4:.5 B4 D5 B4 G5:1! B5 | A5:.5 G5 E5 D5 B4:1 G4 | A4:.5 C5 F5 C5 A5:1! F5 | F#5:.5 D5 A4 D5 F#5:1 r |'
                'G5:.5 F#5 E5 B4 G4:1 B4 | E5:.5 F#5 G5 E5 B4:1 E5 | E5:.5 D5 C5 G4 E4:1 G4 | D5:.5 B4 G4 B4 D5:1 G5 | F5:.5 E5 C5 A4 F4:1 A4 | G4:.5 C5 E5 G5 E5:1 C5 | D5:.5 F#5 A5 F#5 D5:1 A4 | D5:.5 E5 F#5 G5 A5:1! r |'
                'B5:.5 G5 D5 G5 B5:1 G5 | A5:.5 F5 C5 F5 A5:1 F5 | G5:.5 E5 C5 E5 G5:1 C5 | A4:.5 D5 F#5 A5 D5:1! r')
    easy = line('D4:1.5 E4:.5 G4:2 | B4:1.5 A4:.5 G4:2 | A4:1.5 G4:.5 F4:2 | E4:3 r:1 | D4:1.5 E4:.5 G4:2 | D5:1.5 B4:.5 G4:2 | A4:1.5 C5:.5 A4:1 F4 | F#4:3 r:1 |'
                'G4:1.5 B4:.5 E5:2 | D5:1 B4 G4:2 | C5:1.5 B4:.5 G4:1 E4 | D4:3 r:1 | F4:1.5 A4:.5 C5:2 | G4:1.5 C5:.5 E5:1 C5 | D5:3 A4:1 | F#4:2 r | B4:1.5 A4:.5 G4:2 | A4:1.5 G4:.5 F4:2 | G4:1 E4 C4 E4 | D4:3 r:1')
    m.part('calm', (17, 22), easy, -24, .1, .8, .45, dyn=swell(2, 4, .5, .85), loose=.014)
    m.part('calm', (0, 25), arp(prog, '0 2 3 2 4 2 3 2', .5, 48, 66, 1.6, [12, 0, 0, 0, 5, 0, 0, 0]), -25, -.3, 1, .3, uneven=8)
    m.part('calm', (0, 32), bass(prog, '0:2:1 2:2:5?', 31, 70), -26, 0, .7, .15)
    m.part('calm', KIT, grid('....x.......x...', .25, 37, 50, 20), -36, .3, 1, .3)
    m.part('pulse', KIT, grid('X...x.x.X...x...', .25, 36, 98, 20), -20.5, 0, 1, .15)
    m.hits('pulse', clap, grid('....X.......X...', .25, 60, 92, 20), -24, 0, 1.2, .3)
    m.hits('pulse', boom, grid('X.......x.......', .25, 31, 84, 20), -24, 0, 1, .15)
    m.part('pulse', (0, 32), bass(prog, '0:.9:1! 1:.4:1? 1.5:.5:3 2:.9:5 3:.5:3 3.5:.5:-1?', 31, 92), -20.5, 0, .7, .1, warm=1.1)
    m.part('pulse', (0, 105), arp(prog, '0 2 4 3 1 4 2 3', .25, 55, 82, 1.2, [14, 0, 2, 4, 0, 4, 0, 2]), -25, -.35, .9, .2, uneven=8)
    m.part('pulse', KIT, grid('x-xxx-xxx-xxx-xx', .25, 54, 66, 20), -34, .35, 1, .1)
    m.part('drive', FIDDLE, reel, -19, .15, .8, .25, dyn=[(0, .92)])
    m.part('drive', (17, 21), moved(reel, shift=-12, vel=-6), -26, -.2, 1, .2, dyn=[(0, .85)])
    m.part('drive', (0, 25), [(b + o, .35, p, 96 if o % 1 else 80) for b, l, p, v in pad(prog, 50, 69, 4) for o in (.5, 1, 1.5, 2.5, 3, 3.5)], -25, .4, 1, .12)
    m.part('drive', KIT, grid('....X.-.....X.-x ....X.-...x.X.xx', .25, 38, 92, 10), -23, 0, 1, .2)
    m.part('drive', (0, 115), grid('x..x..x...x.x...', .25, 72, 80, 20), -31, .5, .8, .2)
    m.hits('drive', anvil, grid('........x.......', .25, 76, 80, 20), -33, .3, 1, .25)
    m.part('last', BRASS, moved(easy, shift=0, vel=16), -19.5, 0, 1.1, .3, dyn=[(0, .92)])
    m.part('last', (17, 78), moved(easy, shift=12, vel=8), -24, -.25, .8, .4, dyn=[(0, .85)])
    m.part('last', VIOLINS, moved(reel, vel=4), -23, -.2, 1.1, .3, dyn=[(0, .9)])
    m.part('last', KIT, grid('x..x..x.x..x..xx', .25, 41, 92, 20), -24, -.2, 1, .2)
    m.part('last', KIT, [(b, 4, 49, 100) for b in (0, 16, 32, 48, 64)], -28, .3, 1, .25)
    return m


def hask():
    """The Night Warden: a hunter's horn in five, and something in the wood that answers."""
    m = Music(100, 14, beats=5, seed=16, hall=(3.2, 2300))
    prog = chords('Em . F . Em . C B  Am . Em F B .', 5)
    horn = line('E3:3 B3:2 | B3:5 | C4:3 A3:2 | F3:5 | E3:3 B3:2 | E4:3 D4:2 | C4:2 G3:3 | F#3:5 | A3:3 E4:2 | E4:2 C4:1 A3:2 | G3:3 B3:2 | A3:3 F3:2 | F#3:3 B3:2 | D#4:3 B3:2', 5)
    box = line('r:1 B5:.5 G5 E5:1 r:2 | r:2 F#5:.5 G5 B5:1 r | r:1 C6:.5 A5 F5:1 r:2 | r:5 | r:1 B5:.5 G5 E5:1 r:2 | r:2 G5:.5 B5 E6:1 r | r:1 E6:.5 C6 G5:1 r:2 | r:2 D#6:1 B5 r |'
               'r:1 C6:.5 A5 E5:1 r:2 | r:5 | r:1 B5:.5 G5 E5:1 r:2 | r:1 A5:.5 C6 F6:1 r:2 | r:1 D#6:.5 B5 F#5:1 r:2 | r:5', 5)
    m.part('calm', HORNS, horn, -24, -.2, .9, .8, dyn=swell(2, 5, .35, .75), loose=.014, lp=2600)
    m.part('calm', CELESTA, box, -29, .4, .8, .7)
    m.part('calm', TREMBLING_CELLI, pad(prog, 40, 57, 2, 54), -31, .2, 1.2, .5, dyn=swell(2, 5, .2, .7))
    m.part('calm', LONG_BASSES, bass(prog, '0:5:1', 28, 62, 5), -28, 0, .8, .4, dyn=swell(2, 5, .4, .75))
    m.hits('calm', boom, grid('x..-................', .25, 28, 62, 14), -29, 0, 1, .3, lp=300)
    ost = arp(prog, '0 0 2 0 0 3 0 2 0 1', .5, 40, 88, .55, [18, 0, 0, 14, 0, 0, 14, 0, 10, 0])
    m.part('pulse', CELLI, ost, -20.5, .2, 1, .2, dyn=[(0, .9)])
    m.part('pulse', BASSES, bass(prog, '0:.5:1! 1.5:.5:1 3:.5:1 4:.5:5', 28, 92, 5), -20.5, 0, .8, .15, lp=1800, dyn=[(0, .9)])
    m.part('pulse', TAIKO, grid('X..-..x.-...X.-.x.-.', .25, 41, 90, 14), -20, -.1, 1, .3, uneven=8)
    m.hits('pulse', boom, grid('X.....x.....X.......', .25, 28, 92, 14), -22, 0, 1, .2)
    m.part('pulse', (0, 115), grid('....x...x.......x.-.', .25, 60, 70, 14), -34, .5, .8, .5)
    hunt = line('E5:1.5! D#5:.5 E5:1 B4 G4 | A4:1.5! G4:.5 F#4:1 G4 B4 | F5:1.5! E5:.5 F5:1 C5 A4 | C5:1.5 B4:.5 A4:1 F4 A4 | E5:1.5! D#5:.5 E5:1 G5 B5 | A5:1.5! G5:.5 F#5:1 E5 B4 | G5:1.5! F#5:.5 E5:1 C5 G4 | D#5:1.5 F#5:.5 B5:1 F#5 D#5 |'
                'E5:1.5! D5:.5 C5:1 A4 E5 | A5:1.5 G5:.5 E5:1 C5 A4 | B4:1.5! D5:.5 E5:1 G5 E5 | F5:1.5! E5:.5 C5:1 A4 C5 | D#5:1.5! E5:.5 F#5:1 B5 A5 | F#5:1 D#5 B4 F#4 B4', 5)
    m.part('drive', VIOLINS, hunt, -19, -.25, 1.1, .3, dyn=[(0, .95)])
    m.part('drive', VIOLAS, moved(hunt, shift=-12), -22.5, .1, 1, .25, dyn=[(0, .9)])
    m.part('drive', TROMBONES, bass(prog, '0:1.3:1! 1.5:.4:1 3:.9:5 4:.9:1', 40, 98, 5), -22, .15, 1, .3, dyn=[(0, .92)])
    m.part('drive', TAIKO, grid('x-xx-xx-x-xxx-x-xxxx', .25, 57, 84, 14), -24, .35, 1, .25, uneven=9)
    m.hits('drive', rise, [(35 - 5, 5, 60, 90), (65, 5, 60, 104)], -28, 0, 1.2, .3)
    m.part('last', CHOIR, moved(horn, shift=12, vel=18) + moved(horn, vel=14), -19.5, 0, 1.3, .55, dyn=swell(2, 5, .65, 1))
    m.part('last', HORNS, moved(horn, shift=12, vel=18), -20, -.2, 1, .45, dyn=swell(2, 5, .75, 1))
    m.part('last', TREMBLING, pad(prog, 72, 88, 3, 84), -25, -.2, 1.2, .4, dyn=swell(2, 5, .4, .95))
    m.part('last', TIMPANI, bass(prog, '0:.5:1! 1.5:.5:1 3:.5:5 4:.25:1 4.25:.25:1 4.5:.25:1 4.75:.25:1', 40, 90, 5), -22, .1, 1, .3)
    m.part('last', ORCHESTRA, [(b, 4, 49, 100) for b in (0, 20, 40)], -28, 0, 1.2, .4, hp=250)
    return m


def orsin():
    """The House Always: a tango in which only one of the two knows the steps."""
    m = Music(116, 20, seed=17, hall=(1.8, 3400))
    prog = chords('Am . E7 . E7 . Am . Dm Am B7 E7 F Dm E7 .  Am Dm E7 Am')
    tango = line("E4:.5! A4 C5 E5 D#5:1 E5 | C5:1.5 B4:.5 A4:2 | D5:.5! B4 G#4 B4 E5:1 D5 | B4:3 r:1 | B4:.5! D5 F5 E5 D5:1 B4 | G#4:1.5 A4:.5 B4:1 D5 | C5:1.5 B4:.5 A4:1 E5 | A4:3 r:1 |"
                 "F5:1.5! E5:.5 D5:1 A4 | E5:1.5 D5:.5 C5:1 A4 | D#5:1.5! F#5:.5 A5:1 F#5 | G#5:1.5 F5:.5 E5:1 D5 | C5:.5! F5 A5 F5 C5:1 A4 | D5:1.5 E5:.5 F5:1 D5 | E5:1 G#5 B5:2 | G#5:1 E5 r:2 |"
                 "A5:1.5! G#5:.5 A5:1 E5 | F5:1.5 E5:.5 D5:1 A4 | G#4:.5! B4 D5 F5 E5:1 G#4 | A4:2! r")
    slow = moved(tango, shift=0)
    m.part('calm', (17, 23), moved(slow, vel=-10), -23.5, .1, .9, .4, dyn=swell(2, 4, .45, .8), loose=.012)
    m.part('calm', PLUCKED_CELLI, bass(prog, '0:1:1 1.5:.5:5? 2:1:8 3:1:5', 40, 72), -26, .25, 1, .3)
    m.part('calm', SOFT_PIANO, [(b + o, .5, p, 54) for b, l, p, v in pad(prog, 55, 69, 3) for o in (1.5, 3)], -30, -.35, 1, .4)
    m.part('calm', (0, 32), bass(prog, '0:1.4:1 2:1:5?', 28, 66), -28, 0, .7, .2)
    m.part('pulse', (0, 32), bass(prog, '0:1.4:1! 1.5:.5:1 2:.9:5 3:.9:8', 28, 96), -20, 0, .7, .12, warm=1.1)
    m.part('pulse', PIANO, bass(prog, '0:1.2:1! 1.5:.4:1 2:.8:5 3:.8:8', 33, 96), -23, -.2, 1, .2)
    m.part('pulse', PLUCKED, [(b + o, .4, p, 88 if o != 1.5 else 104) for b, l, p, v in pad(prog, 57, 74, 4) for o in (1, 1.5, 2, 3)], -24, -.3, 1.1, .25)
    m.part('pulse', BRUSHES, grid('X.....x.X...x...', .25, 36, 90, 20), -24, 0, 1, .15)
    m.part('pulse', (8, 115), grid('x..x-.x.x...x.xx', .25, 85, 80, 20), -32, .4, .9, .3)
    m.part('pulse', KIT, grid('......x.....x...', .25, 37, 88, 20), -28, .1, 1, .25)
    m.part('drive', VIOLINS, moved(tango, vel=10), -19, -.2, 1.1, .28, dyn=[(0, .95)])
    m.part('drive', (17, 23), moved(tango, shift=-12, vel=8), -22, .3, 1, .2, dyn=[(0, .92)])
    m.part('drive', CELLI, [(b + o, l2, p, v) for b, l, c in prog for o, l2, p, v in ((0, .4, c.up(0, 45), 104), (.75, .2, c.up(0, 45), 78), (1, .4, c.up(1, 45), 92), (2, .4, c.up(2, 45), 104), (3, .3, c.up(1, 45), 92), (3.5, .3, c.up(2, 45), 92))], -23, .25, 1, .2, dyn=[(0, .92)])
    m.part('drive', JAZZ, grid('....x..-....x.-x', .25, 38, 82, 20), -26, 0, 1, .2)
    m.part('drive', JAZZ, grid('x...x-.xx...x-.x', .25, 51, 78, 20), -31, .3, 1, .15)
    m.hits('drive', boom, grid('X...............', .25, 33, 88, 20), -25, 0, 1, .15)
    m.part('last', TRUMPET, moved(tango, vel=14), -20.5, .2, .9, .35, dyn=[(0, .92)])
    m.part('last', PIANO, moved(tango, shift=12, vel=16) + moved(tango, vel=12), -22, -.25, 1.1, .3)
    m.part('last', CHOIR, pad(prog, 52, 69, 4, 90), -23.5, 0, 1.3, .5, dyn=swell(4, 4, .55, 1))
    m.part('last', TROMBONES, bass(prog, '0:1.2:1! 1.5:.4:1 2:.8:5 3:.8:8', 40, 98), -23, .1, 1, .25, dyn=[(0, .9)])
    m.part('last', TIMPANI, bass(prog, '0:1:1! 3:.25:5 3.25:.25:5 3.5:.25:5 3.75:.25:5', 40, 88), -25, 0, 1, .3)
    return m


def maud():
    """The Last Arbiter: a game by strict rules, in which every voice answers the one before it."""
    m = Music(104, 16, seed=18, hall=(2.3, 3000))
    prog = chords('Dm Gm C F Bb Em7b5 A7 Dm  Dm Gm C F Bb Gm A7 Dm'.replace('Bb Gm A7 Dm', 'Gm Bb A7 Dm'))
    subject = line('D5:.5 F5 A5 F5 D5 E5 F5 A5 | G5:.5 Bb5 A5 G5 F5 D5 G5:1 | E5:.5 G5 C5 E5 G5 F5 E5 G5 | F5:.5 A5 C5 F5 A5 G5 F5:1 | D5:.5 F5 Bb4 D5 F5 Eb5 D5 F5 | E5:.5 G5 Bb5 G5 E5 D5 Bb4:1 | C#5:.5 E5 A4 C#5 E5 G5 F5 E5 | D5:1.5 E5:.5 F5:1 A4 |'
                   'A5:1.5 G5:.25 F5 E5:.5 F5 D5 A4 | Bb5:1.5 A5:.25 G5 F5:.5 G5 D5 Bb4 | G5:1.5 F5:.25 E5 D5:.5 E5 C5 G4 | A5:1.5 G5:.25 F5 E5:.5 F5 C5 A4 | Bb5:.5 G5 D5 G5 Bb5 A5 G5 F5 | F5:.5 D5 Bb4 D5 F5 G5 A5 Bb5 | A5:.5 G5 E5 C#5 A4 C#5 E5 G5 | F5:.5 E5 D5 A4 D5:2')
    answer = line('D3:1 A3 F3 D3 | G3:1 D3 Bb3 G3 | C4:1 G3 E3 C3 | F3:1 C4 A3 F3 | Bb3:1 F3 D3 Bb2 | E3:1 G3 Bb3 G3 | A3:1 E3 C#3 A2 | D3:1 F3 A3 D3 |'
                  'F4:1 D4 A3:.5 D4 F4 A4 | G4:1 D4 Bb3:.5 D4 G4 Bb4 | E4:1 C4 G3:.5 C4 E4 G4 | F4:1 C4 A3:.5 C4 F4 A4 | G4:1 D4 Bb3 G3 | D4:1 F4 Bb3 D4 | C#4:1 E4 A3 C#4 | D4:1 A3 F3 D3')
    m.part('calm', HARPSICHORD, arp(prog, '0 2 3 2 4 2 3 2', .5, 50, 74, .95), -26, -.2, 1, .4, lp=7000)
    m.part('calm', (17, 68), line('A4:3 F4:1 | D5:2 Bb4 | G4:3 E4:1 | A4:4 | Bb4:2 D5 | G4:2 Bb4 | A4:2 G4 | F4:4 | D5:3 A4:1 | Bb4:2 G4 | E4:2 G4 | C5:2 A4 | D5:2 Bb4 | F4:2 Bb4 | C#5:2 E4 | D4:4'), -25, .2, .8, .5, dyn=swell(2, 4, .45, .8))
    m.part('calm', PLUCKED_BASSES, bass(prog, '0:1:1 2:1:5?', 26, 74), -27, 0, .8, .3)
    m.part('calm', LONG_VIOLAS, pad(prog, 50, 65, 3, 56), -32, .1, 1.2, .5, dyn=swell(4, 4, .3, .65))
    m.part('pulse', (128, 56), grid('X..xX.x.x.xxX-x- X..xX.x.xxxxX.xx', .25, 38, 74, 8), -26, .1, 1, .25, uneven=7)
    m.part('pulse', BIG_DRUM, grid('X.......x.......', .25, 40, 88, 16), -22, 0, 1, .3)
    m.part('pulse', CELLI, answer, -20.5, .25, 1, .22, dyn=[(0, .88)])
    m.part('pulse', BASSES, bass(prog, '0:.9:1! 1:.9:5 2:.9:1 3:.9:5?', 26, 88), -21.5, .05, .8, .15, lp=2000, dyn=[(0, .88)])
    m.part('pulse', PLUCKED, arp(prog, '. 2 . 3 . 2 . 4', .5, 57, 82), -27, -.35, 1.1, .25)
    m.part('pulse', HARPSICHORD, arp(prog, '0 2 1 3 2 4 3 2', .25, 50, 82, .9), -27, -.3, 1, .25)
    m.part('drive', VIOLINS, moved(subject, vel=8), -19, -.3, 1.1, .28, dyn=[(0, .95)])
    m.part('drive', HARPSICHORD, moved(subject, vel=14), -23.5, -.05, 1, .25)
    m.part('drive', VIOLAS, arp(prog, '3 2 1 2 3 2 4 2', .25, 53, 80, .6, [12, 0, 4, 0]), -25, .1, 1, .2, dyn=[(0, .85)])
    m.part('drive', TIMPANI, bass(prog, '0:.5:1! 1.5:.5:1 2:.5:5 3:.25:1 3.5:.25:1', 38, 90), -23, .1, 1, .3)
    m.part('drive', (128, 56), grid('........x.x.xxxx', .25, 38, 86, 16), -28, .2, 1, .25)
    m.hits('drive', tick, grid('x...x...x...x...', .25, 60, 90, 16), -34, .3, 1, .3)
    m.part('last', TRUMPET, line('D5:3 A4:1 | G4:2 Bb4 | C5:3 G4:1 | A4:4 | F5:3 D5:1 | Bb4:2 G4 | A4:2 C#5 | D5:4 | F5:3 D5:1 | D5:2 Bb4 | E5:3 C5:1 | F5:2 C5 | G5:3 D5:1 | F5:2 D5 | E5:2 C#5 | D5:4', vel=98), -20.5, .2, .9, .4, dyn=[(0, .92)])
    m.part('last', CHOIR, pad(prog, 53, 72, 4, 92), -21.5, 0, 1.3, .5, dyn=swell(4, 4, .6, 1))
    m.part('last', HORNS, moved(answer, vel=10), -22.5, -.2, 1, .35, dyn=[(0, .85)])
    m.hits('last', chime, [(b, 1, 62, 88) for b in range(0, 64, 16)], -29, 0, 1, .4, hp=200)
    m.part('last', ORCHESTRA, [(b, 4, 49, 100) for b in (0, 32)], -28, 0, 1.2, .4, hp=250)
    return m


def ismene():
    """The Unpicked: threads that run over and under each other, three, three and two, and never once stop."""
    m = Music(138, 24, seed=19, hall=(2.7, 3300))
    prog = chords('Bm . G . D . F# . Bm . G . Em . F# .  G A Bm . G A F# F#')
    thread = ('F#5:.75 B5 D6:.5 C#6:.75 B5 F#5:.5 | B5:3 A5:1 | G5:.75 B5 D6:.5 B5:.75 G5 D5:.5 | G5:3 F#5:1 | F#5:.75 A5 D6:.5 E6:.75 D6 A5:.5 | F#6:3 E6:1 | C#6:.75 A#5 F#5:.5 G5:.75 F#5 E5:.5 | F#5:4 |'
              'F#5:.75 B5 D6:.5 C#6:.75 D6 F#6:.5 | F#6:3 D6:1 | G6:.75 D6 B5:.5 D6:.75 B5 G5:.5 | B5:3 D6:1 | E6:.75 B5 G5:.5 B5:.75 E6 G6:.5 | G6:3 E6:1 | F#6:.75 C#6 A#5:.5 C#6:.75 F#6 E6:.5 | C#6:4 |'
              'D6:.75 B5 G5:.5 D6:1.5 B5:.5 | E6:.75 C#6 A5:.5 E6:1.5 C#6:.5 | F#6:.75 D6 B5:.5 F#6:1.5 D6:.5 | F#6:3 B5:1 | G6:.75 D6 B5:.5 G6:1.5 D6:.5 | A6:.75 E6 C#6:.5 A6:1.5 E6:.5 | F#6:.75 C#6 A#5:.5 C#6:.75 F#6 A#6:.5 | F#6:2 C#6:1 A#5')
    song = line('F#4:4 | B4:3 C#5:1 | D5:4 | B4:3 A4:1 | A4:4 | D5:3 E5:1 | C#5:4 | A#4:4 | B4:4 | F#5:3 D5:1 | G5:4 | D5:3 B4:1 | E5:4 | G5:3 E5:1 | F#5:4 | C#5:4 | D5:4 | E5:4 | F#5:3 D5:1 | B4:4 | D5:2 G5 | E5:2 A5 | F#5:4 | C#5:4')
    m.part('calm', HARP, arp(prog, '0 2 4 5 4 2 3 1', .5, 47, 68, 2., [12, 0, 0, 10, 0, 0, 8, 0]), -24.5, -.25, 1.1, .45, uneven=8)
    m.part('calm', SOPRANO, song, -25, .15, 1, .7, dyn=swell(4, 4, .3, .75), loose=.012)
    m.part('calm', LONG_CELLI, pad(prog, 42, 59, 3, 56), -30, .1, 1.2, .5, dyn=swell(4, 4, .3, .65))
    m.part('calm', LONG_BASSES, bass(prog, '0:4:1', 28, 60), -31, 0, .8, .3)
    m.part('pulse', VIOLAS, arp(prog, '0 2 3 1 2 4 3 2', .25, 54, 80, .6, [16, 0, 0, 14, 0, 0, 14, 0]), -23, -.35, 1, .22, dyn=[(0, .85)])
    m.part('pulse', CELLI, bass(prog, '0:.7:1! 1.5:.7:1! 3:.7:5! .75:.25:8? 2.25:.25:8? 3.5:.25:8?', 35, 88), -20.5, .2, 1, .2, dyn=[(0, .92)])
    m.part('pulse', PLUCKED_BASSES, bass(prog, '0:1:1! 1.5:1:1 3:1:5', 28, 92), -22, 0, .8, .2)
    m.part('pulse', TAIKO, grid('X..-..x.-.-.X.-.', .25, 47, 82, 24), -21.5, -.1, 1, .3, uneven=8)
    m.hits('pulse', tick, grid('x.-x.-x.x.-x.-x.', .25, 77, 84, 24), -31, .45, 1, .2)
    m.hits('pulse', boom, [(b, 1, 35, 90) for b in range(0, 96, 4)], -23.5, 0, 1, .2)
    m.part('drive', VIOLINS, line(thread, vel=92, shift=-12), -19, -.2, 1.1, .3, dyn=[(0, .95)])
    m.part('drive', HARP, line(thread, vel=96), -24, .3, 1, .3)
    m.part('drive', (0, 15), arp(prog, '4 2 3 5 3 4 2 3', .25, 59, 80, .9, [14, 0, 0, 12, 0, 0, 12, 0]), -26, .4, 1, .2)
    m.part('drive', TAIKO, grid('x.xx.xx.x.xx.xxx', .25, 60, 84, 24), -24, .35, 1, .25, uneven=9)
    m.part('drive', KIT, grid('....x.......x...', .25, 39, 74, 24), -29, 0, 1.2, .4)
    m.hits('drive', rise, [(28, 4, 60, 80), (60, 4, 60, 90), (92, 4, 60, 100)], -29, 0, 1.2, .3)
    m.part('last', CHOIR, moved(song, vel=14) + moved(song, shift=-12, vel=10), -19.5, 0, 1.3, .5, dyn=swell(4, 4, .65, 1))
    m.part('last', LONG_VIOLINS, moved(song, shift=12, vel=10), -20, -.3, 1.1, .4, dyn=swell(4, 4, .7, 1))
    m.part('last', HORNS, moved(song, vel=6), -22, .2, 1, .4, dyn=swell(4, 4, .6, .9))
    m.part('last', TIMPANI, bass(prog, '0:.5:1! 1.5:.5:1 3:.5:5', 35, 92), -23, .1, 1, .3)
    m.part('last', ORCHESTRA, [(b, 4, 49, 100) for b in (0, 32, 64)], -28, 0, 1.2, .4, hp=250)
    return m


def halden():
    """The Last One Out: alarms, machines, and somebody who walks towards them."""
    m = Music(140, 24, seed=20, hall=(1.6, 3600))
    prog = chords('Em . . . F . Em . Em . . . C . B .  Am . C . F . B .')
    call = line('E4:4 | G4:3 F#4:1 | E4:4 | B3:4 | F4:4 | A4:3 G4:1 | E4:4 | r:4 | E4:4 | B4:3 A4:1 | G4:4 | E4:4 | G4:4 | C5:3 B4:1 | F#4:4 | D#4:4 | A4:4 | C5:3 E5:1 | G4:4 | E5:3 D5:1 | C5:4 | A4:4 | B4:4 | F#4:4')
    deep, wide = synth(3, .10, (90, 1700), 9, .004, .05, .5, 1.1, 1.6), synth(7, .22, (500, 2600), .6, .25, .5, .1)
    stab, line_ = synth(5, .18, (300, 5200), 11, .003, .06, .35, 0, 1.4), synth(2, .08, (350, 3000), 16, .003, .04, .7)
    m.hits('calm', wide, [(b, l * 1.02, p, 66) for b, l, p, v in pad(prog, 52, 67, 3)], -28, 0, 1.4, .5, lp=2400)
    m.hits('calm', synth(2, .06, (110, 420), 1, .02, .2, .2, 1.), bass(prog, '0:4:1', 28, 74), -27, 0, .5, .1)
    m.part('calm', (0, 27), moved(call, vel=-8), -26, .2, .9, .7, lp=3800)
    m.hits('calm', kick, grid('X.......-.......', .25, 28, 60, 24), -30, 0, 1, .2, lp=260)
    m.hits('calm', line_, arp(prog, '0 . 2 . 0 . 3 .', .5, 64, 54, .4), -35, -.5, 1, .6)
    beat = 'X.....x.....X... X.....x...x.X...'
    m.hits('pulse', kick, grid(beat, .25, 29, 104, 12), -19, 0, 1, .03)
    m.hits('pulse', snare, grid('....X.......X...', .25, 55, 100, 24), -20.5, 0, 1, .18)
    m.hits('pulse', hat, grid('x.x.x.x.x.x.x.xx', .25, 60, 80, 24), -30, .25, 1, .05)
    m.hits('pulse', deep, arp(prog, '0 0 . 0 0 . 0 1 0 . 0 0 1 . 0 0', .25, 28, 86, .85, [22, 0, 0, 8, 0, 0, 14, 0]), -19.5, 0, .5, .04)
    m.part('drive', (0, 30), [(b + o, l2, p, 108) for b, l, c in prog for o, l2 in ((0, .4), (.75, .4), (1.5, .4), (2.25, .2), (2.5, .2), (3, .45), (3.5, .2)) for p in (40 + (c.bass - 4) % 12, 47 + (c.bass - 4) % 12)], -20, -.5, .6, .1, hp=90, lp=6000, loose=.007)
    m.part('drive', (0, 30), [(b + o, l2, p, 104) for b, l, c in prog for o, l2 in ((0, .4), (.75, .4), (1.5, .4), (2.25, .2), (2.5, .2), (3, .45), (3.5, .2)) for p in (40 + (c.bass - 4) % 12, 47 + (c.bass - 4) % 12)], -20.5, .5, .6, .1, hp=100, lp=5400, loose=.009)
    m.hits('drive', line_, arp(prog, '0 3 2 4 1 3 2 5 0 4 2 3 1 5 3 2', .25, 64, 92, .7, [14, 0, 0, 6]), -23, .1, 1.3, .25)
    m.hits('drive', hat, grid('..x...x...x...x.', .25, 66, 90, 24), -28, -.2, 1, .08)
    m.hits('drive', snare, grid('.......-.-.....- .......-.-....xx', .25, 57, 90, 12), -26, 0, 1, .15)
    m.hits('drive', rise, [(28, 4, 60, 90), (60, 4, 60, 100), (92, 4, 60, 110)], -27, 0, 1.2, .2)
    m.hits('drive', boom, [(b, 1, 28, 104) for b in (0, 32, 64)], -23, 0, 1, .2)
    m.hits('last', stab, [(b, l, p, v + 16) for b, l, p, v in call] + [(b, l, p + 12, v + 6) for b, l, p, v in call], -20, 0, 1.3, .35)
    m.part('last', BRASS, moved(call, vel=14), -21, .1, 1.1, .35, dyn=[(0, .92)])
    m.part('last', CHOIR, pad(prog, 52, 71, 4, 92), -22.5, 0, 1.3, .5, dyn=swell(4, 4, .6, 1))
    m.part('last', VIOLINS, arp(prog, '3 2 1 2 3 2 4 2', .25, 64, 84, .6, [14, 0, 4, 0]), -25, -.3, 1.1, .25, dyn=[(0, .88)])
    m.part('last', POWER, [(b, 4, 49, 104) for b in (0, 16, 32, 48, 64, 80)], -27, .3, 1, .25)
    return m


def vorago():
    """The Long Hunger: drowned bells, monks who have forgotten the words, and a very slow heart."""
    m = Music(72, 14, seed=21, hall=(4.2, 2100))
    prog = chords('Cm . Db . Cm . Bbm Cm  Fm . Db . G G')
    chant = line('C3:2 Db3:1 C3 | Eb3:3 Db3:1 | F3:2 Eb3:1 Db3 | Db3:4 | C3:2 Eb3:1 F3 | G3:3 Eb3:1 | F3:2 Db3 | C3:4 | Ab3:2 G3:1 F3 | C4:3 Ab3:1 | F3:2 Ab3:1 Db4 | F3:4 | G3:2 B3:1 D4 | G3:4')
    m.part('calm', CHOIR, moved(chant), -25, 0, 1.2, .8, dyn=swell(2, 4, .3, .7), lp=2200, loose=.014)
    m.part('calm', LONG_BASSES, bass(prog, '0:4:1', 24, 64), -27, 0, .8, .4, dyn=swell(2, 4, .4, .75))
    m.hits('calm', chime, line('C4:4 | r:2 G4 | F4:4 | r:3 Ab3:1 | C4:4 | r:2 Eb4 | Db4:4 | r:4 | C4:4 | r:2 F4 | Db4:4 | r:3 F4:1 | D4:4 | r:2 G3', vel=62), -29, .25, 1.2, .9, lp=2600)
    m.hits('calm', boom, grid('X.-.............', .25, 24, 66, 14), -27, 0, 1, .4, lp=320)
    m.part('calm', (17, 19), [(b, l * 1.03, p, 50) for b, l, p, v in pad(prog, 48, 60, 2)], -33, 0, 1.1, .6, lp=1300, dyn=[(0, .4)])
    m.part('pulse', TAIKO, grid('X..xx.-.X.x.-xx. X..xx.-.X.xxx.xx', .25, 41, 90, 7), -20, -.15, 1, .35, uneven=8)
    m.hits('pulse', boom, grid('X.......X.....x.', .25, 24, 96, 14), -20.5, 0, 1, .25)
    m.part('pulse', CELLI, bass(prog, '0:.45:1! .5:.2:1? .75:.2:1? 1:.45:8 1.5:.45:1 2:.45:1! 2.5:.2:1? 2.75:.2:1? 3:.45:8 3.5:.45:5', 36, 90), -20.5, .2, 1, .25, dyn=[(0, .92)])
    m.part('pulse', BASSES, bass(prog, '0:.9:1! 1:.9:1? 2:.9:1! 3:.9:5', 24, 92), -20.5, 0, .8, .2, lp=1700, dyn=[(0, .92)])
    m.part('pulse', KIT, grid('..x...x...x...x.', .25, 54, 70, 14), -33, .4, 1, .4)
    snake = ('G4:.25 Ab4 G4 F4 E4 F4 G4:.5 C5:.5! Db5:.25 C5 Bb4:.5 Ab4 | G4:.5! Ab4:.25 G4 F4 E4 Db4 E4 G4:1 C5 | F4:.25 Ab4 Db5 C5 Db5 Eb5 F5:.5 Ab5:.5! F5:.25 Eb5 Db5:.5 C5 | Db5:.5! Eb5:.25 Db5 C5 Bb4 Ab4 C5 Db5:1 Ab4 |'
             'G4:.25 Ab4 G4 F4 E4 F4 G4:.5 C5:.5! Eb5:.25 D5 C5:.5 G5 | Eb5:.5! F5:.25 Eb5 D5 C5 B4 D5 C5:1 G4 | Bb4:.5 Db5:.25 C5 Db5 F5 Eb5 Db5 F5:.5! Ab5 Gb5 F5 | Eb5:.25 D5 C5 B4 C5:.5 G4 C5:2! |'
             'C5:.25 Db5 C5 Bb4 Ab4 G4 F4:.5 C5:.5! F5:.25 G5 Ab5:.5 F5 | C6:.5! Bb5:.25 Ab5 G5 F5 E5 G5 F5:1 C5 | Ab5:.25 Bb5 Ab5 F5 Db5 F5 Ab5:.5 Db6:.5! C6:.25 Bb5 Ab5:.5 F5 | F5:.5! Gb5:.25 F5 Eb5 Db5 C5 Eb5 Db5:1 Ab4 |'
             'G4:.25 B4 D5 F5 G5 F5 D5 B4 D5:.5! Ab5:.25 G5 F5:.5 D5 | G5:.5! Ab5:.25 G5 F5 D5 B4 D5 G4:1 G5')
    snake = snake.replace('E4 F4 G4:.5 C5:.5! Db5', 'Eb4 F4 G4:.5 C5:.5! Db5').replace('F4 E4 Db4 E4 G4', 'F4 Eb4 Db4 Eb4 G4').replace('E4 F4 G4:.5 C5:.5! Eb5', 'Eb4 F4 G4:.5 C5:.5! Eb5').replace('G5 F5 E5 G5 F5:1', 'G5 F5 Eb5 G5 F5:1')
    m.part('drive', VIOLINS, line(snake, vel=94), -19, -.2, 1.1, .32, dyn=[(0, .95)])
    m.part('drive', (17, 111), line(snake, vel=80), -27, .3, .8, .35, dyn=[(0, .85)])
    m.part('drive', VIOLAS, line(snake, vel=88, shift=-12), -22.5, .1, 1, .3, dyn=[(0, .92)])
    m.part('drive', TAIKO, grid('x-xx-xx-x-xx-xxx', .25, 60, 84, 14), -23.5, .35, 1, .3, uneven=9)
    m.part('drive', TROMBONES, bass(prog, '0:1.8:1! 2:.9:1 3:.9:5', 36, 98), -22, .1, 1, .35, dyn=[(0, .92)])
    m.hits('drive', rise, [(28, 4, 60, 96), (52, 4, 60, 104)], -28, 0, 1.2, .3)
    m.part('last', CHOIR, moved(chant, shift=12, vel=22) + moved(chant, vel=22) + moved(chant, shift=-12, vel=14), -18.5, 0, 1.3, .55, dyn=swell(2, 4, .75, 1))
    m.part('last', (17, 19), [(b, l * 1.03, p, 96) for b, l, p, v in pad(prog, 48, 72, 5)] + bass(prog, '0:4:1', 24, 96), -21, 0, 1.2, .4, dyn=[(0, .85)])
    m.hits('last', chime, line('C4:4 | G4:4 | F4:4 | Db4:4 | C4:4 | Eb4:4 | Db4:4 | C4:4 | C4:4 | F4:4 | Db4:4 | F4:4 | D4:4 | G4:4', vel=96), -24, .2, 1.2, .5, hp=150)
    m.part('last', HORNS, moved(chant, shift=12, vel=16), -21, -.2, 1, .45, dyn=swell(2, 4, .7, 1))
    m.part('last', ORCHESTRA, [(b, 4, 49, 104) for b in (0, 16, 32, 48)], -28, 0, 1.2, .5, hp=250)
    return m


def phase():
    """The Wrong Side of the Door: a machine that counts in threes in a room that counts in fours."""
    m = Music(126, 20, seed=22, hall=(2.4, 4200))
    prog = chords('F#m7 . Dmaj7 . Bm7 . C# . F#m7 . Dmaj7 . E . C#7 .  Dmaj7 E F#m7 C#7')
    call = line('C#5:3 A4:1 | E5:4 | F#4:3 A4:1 | C#5:4 | D5:3 B4:1 | F#4:4 | G#4:2 C#5 | E#5:4 | C#5:3 E5:1 | F#5:4 | E5:3 C#5:1 | A4:4 | B4:3 G#4:1 | E5:4 | C#5:2 B4 | G#4:4 | F#4:2 A4 | G#4:2 B4 | A4:2 C#5 | E#5:2 C#5'.replace('E#5', 'F5'))
    bells, thick, deep = synth(2, .07, (500, 4200), 14, .003, .12, .5), synth(7, .20, (450, 3000), .5, .30, .6, .1), synth(3, .10, (100, 1500), 8, .004, .06, .4, 1.1, 1.3)
    chain = arp(prog, '0 2 4 1 3 5', .25, 61, 78, .8, [16, 0, 0])
    m.hits('calm', bells, arp(prog, '0 2 4 1 3 5', .5, 61, 62, .8, [16, 0, 0]), -29, -.3, 1.2, .7)
    m.hits('calm', thick, [(b, l * 1.03, p, 62) for b, l, p, v in pad(prog, 54, 71, 4)], -27, 0, 1.4, .5, lp=2300)
    m.part('calm', (0, 5), moved(call, vel=-12), -26, .2, 1, .6)
    m.hits('calm', synth(2, .05, (110, 360), 1, .03, .2, .2, 1.1), bass(prog, '0:4:1', 30, 76), -27, 0, .5, .1)
    m.hits('calm', backwards(chime), [(b, 4, 73, 50) for b in (12, 28, 44, 60, 76)], -34, .4, 1.2, .6)
    four = [(b, .3, 30, 100) for b in range(80)]
    m.hits('pulse', kick, four, -19.5, 0, 1, .03)
    m.hits('pulse', hat, grid('..x...x...x...x.', .25, 64, 80, 20), -28.5, .2, 1, .08)
    m.hits('pulse', hat, grid('x-xxx-xxx-xxx-xx', .25, 60, 66, 20), -33, -.3, 1, .05)
    m.hits('pulse', deep, bass(prog, '.25:.22:1 .5:.22:1! .75:.22:1 1.25:.22:1 1.5:.22:1! 1.75:.22:8 2.25:.22:1 2.5:.22:1! 2.75:.22:1 3.25:.22:5 3.5:.22:1! 3.75:.22:8', 30, 88), -20, 0, .5, .05)
    m.hits('pulse', clap, grid('....X.......X...', .25, 60, 84, 20), -25, 0, 1.2, .3)
    m.hits('drive', bells, chain, -21.5, -.15, 1.4, .3)
    m.hits('drive', bells, moved(chain, .75, 12, -24)[:-3], -29, .45, 1.2, .4)
    m.hits('drive', synth(5, .16, (400, 5200), 5, .003, .14, .3, 0, 1.2), moved(call, vel=12), -20, .05, 1.2, .35)
    m.hits('drive', thick, [(b, l, p, 90) for b, l, p, v in pad(prog, 54, 73, 4)], -22.5, 0, 1.5, .3)
    m.duck('drive', range(80), .45, .2)
    m.hits('drive', snare, grid('....x.......x..- ....x.....-.x.xx', .25, 54, 88, 10), -24, 0, 1, .25)
    m.hits('drive', rise, [(28, 4, 60, 90), (60, 4, 60, 100), (76, 4, 60, 104)], -27, 0, 1.2, .25)
    m.hits('drive', drop, [(b, 3, 42, 100) for b in (0, 32, 64)], -25, 0, 1, .1)
    m.part('last', LONG_VIOLINS, moved(call, shift=12, vel=12), -20, -.25, 1.1, .4, dyn=swell(4, 4, .7, 1))
    m.part('last', CHOIR, pad(prog, 54, 73, 4, 94), -21, 0, 1.3, .5, dyn=swell(4, 4, .6, 1))
    m.part('last', HORNS, moved(call, shift=-12, vel=14), -21.5, .2, 1, .4, dyn=swell(4, 4, .7, 1))
    m.part('last', TAIKO, grid('X..x..x.X..x..xx', .25, 47, 92, 20), -22, 0, 1, .3, uneven=8)
    return m


def fulmar():
    """The Flat Horizon: a march for one aeroplane and an orchestra, played by something that only knows squares."""
    m = Music(132, 20, seed=23, hall=(1.9, 3800))
    prog = chords('Bb . Ab Eb Bb . F . Gm . Eb F Bb Eb F .  Gb Ab Bb F')
    fly = line('F4:1.5 Bb4:.5 D5:1.5 C5:.5 | Bb4:1 F5:2 D5:1 | C5:1.5 Eb5:.5 Ab5:1 G5 | G5:3 Eb5:1 | F5:1.5 D5:.5 Bb4:1.5 C5:.5 | D5:1 F5 Bb5:2 | A5:1.5 G5:.5 F5:1 C5 | F5:3 r:1 |'
               'G5:1.5 Bb5:.5 D6:1.5 C6:.5 | Bb5:1 G5 D5:2 | Eb5:1.5 G5:.5 Bb5:1 Eb6 | C6:2 A5 | Bb5:1.5 F5:.5 D5:1 F5 | G5:1.5 Bb5:.5 Eb6:1 Bb5 | C6:1.5 D6:.5 C6:1 A5 | F5:2 r:.5 F5 G5 A5 |'
               'Bb5:3 Db6:1 | C6:3 Eb6:1 | D6:2 F6 | C6:1 A5 F5 r')
    wide, thin = pulse(.5, .9, .05), pulse(.25, 5.)
    m.part('calm', HORNS, moved(fly, shift=-12, vel=-10), -24, -.15, 1, .6, dyn=swell(2, 4, .4, .75))
    m.hits('calm', pulse(.5, 7.), arp(prog, '0 2 4 3 5 4 2 3', .5, 58, 56, .8), -32, .3, 1, .5, lp=5200)
    m.part('calm', LONG_CELLI, pad(prog, 43, 60, 3, 58), -29, .1, 1.2, .45, dyn=swell(4, 4, .35, .7))
    m.part('calm', LONG_BASSES, bass(prog, '0:4:1', 26, 60), -30, 0, .8, .3)
    m.part('pulse', (128, 56), grid('X.xxX.x.X.xxX-x- X.xxX.x.X.xxXxxx', .25, 38, 78, 10), -23.5, .1, 1, .2, uneven=7)
    m.part('pulse', KIT, grid('X.......X.......', .25, 36, 100, 20), -21, 0, 1, .15)
    m.hits('pulse', triangle, bass(prog, '0:.45:1! .5:.45:8 1:.45:5 1.5:.45:8 2:.45:1! 2.5:.45:8 3:.45:5 3.5:.45:8', 34, 96), -20, 0, .6, .06)
    m.part('pulse', PLUCKED_BASSES, bass(prog, '0:1:1! 1:1:5 2:1:1 3:1:5', 34, 90), -22, 0, .8, .2)
    m.hits('pulse', thin, arp(prog, '. 0 1 2 . 1 2 3', .25, 58, 80, .7), -27.5, -.35, 1, .15)
    m.hits('drive', wide, moved(fly, vel=12), -20, .05, 1, .2, lp=9000)
    m.hits('drive', thin, arp(prog, '0 1 2 3 4 3 2 1', .25, 70, 80, .8, [12, 0, 0, 0]), -26, .4, 1, .2)
    m.part('drive', VIOLINS, moved(fly, vel=8), -20.5, -.3, 1.1, .3, dyn=[(0, .92)])
    m.part('drive', KIT, grid('....X.......X... ....X.......X.xx', .25, 38, 94, 10), -22, 0, 1, .2)
    m.part('drive', KIT, grid('x.x.x.x.x.x.x.x.', .25, 42, 78, 20), -30, .3, 1, .08)
    m.part('drive', TROMBONES, bass(prog, '0:.9:1! 1.5:.4:1 2:.9:5 3.5:.4:1', 34, 96), -23, .15, 1, .25, dyn=[(0, .9)])
    m.hits('drive', rise, [(28, 4, 60, 86), (60, 4, 60, 100), (76, 4, 60, 90)], -29, 0, 1.2, .25)
    m.part('last', TRUMPET, moved(fly, vel=16), -19.5, .15, 1, .35, dyn=[(0, .95)])
    m.part('last', HORNS, moved(fly, shift=-12, vel=18), -20, -.2, 1, .35, dyn=[(0, .95)])
    m.part('last', CHOIR, pad(prog, 53, 72, 4, 92), -23, 0, 1.3, .5, dyn=swell(4, 4, .6, 1))
    m.part('last', TIMPANI, bass(prog, '0:.5:1! 1.5:.5:1 2:.5:5 3:.25:1 3.25:.25:1 3.5:.5:5', 34, 90), -23, 0, 1, .3)
    m.part('last', KIT, [(b, 4, 49, 102) for b in (0, 16, 32, 48, 64)], -27, .3, 1, .25)
    return m


def vesna():
    """The Hundred Eyes: a lullaby at a grave that nobody came to, and what learned to hum it."""
    m = Music(132, 28, beats=3, seed=24, hall=(3.0, 2700))
    prog = chords('C#m . A . F#m . G# . C#m . E . A F#m G# .  F#m . C#m . A . E . F#m A G# .', 3)
    lull = line('G#4:2 E4:1 | C#4:3 | A4:2 E4:1 | C#4:3 | F#4:2 A4:1 | C#5:3 | B#4:2 G#4:1 | D#4:3 | G#4:2 E4:1 | C#5:3 | B4:2 G#4:1 | E4:3 | C#5:2 A4:1 | A4:2 F#4:1 | G#4:3 | B#4:3 |'
                'A4:2 F#4:1 | C#5:3 | G#4:2 E4:1 | C#5:3 | E5:2 C#5:1 | A4:3 | G#4:2 B4:1 | E4:3 | F#4:2 A4:1 | C#5:2 E5:1 | D#5:3 | B#4:3'.replace('B#4', 'C5'), 3)
    r = np.random.default_rng(6)
    def swarm(notes, k): return [(b + i * step, step * .95, p + int(r.choice((0, 0, 0, 1, -1))), v) for b, l, p, v in notes for step in (k,) for i in range(int(round(l / step)))]
    m.part('calm', MUSIC_BOX, moved(lull, shift=12), -24, .2, .9, .6, loose=.014)
    m.part('calm', TREMBLING, pad(prog, 61, 78, 3, 50), -31, -.25, 1.3, .5, dyn=swell(4, 3, .2, .65))
    m.part('calm', LONG_CELLI, bass(prog, '0:3:1 0:3:5?', 37, 60, 3), -28, .1, 1.1, .4, dyn=swell(4, 3, .35, .7))
    m.part('calm', (17, 20), [(b, l * 1.02, p, 56) for b, l, p, v in pad(prog, 49, 64, 3)], -31, 0, 1, .5, lp=2200, dyn=[(0, .5)])
    m.hits('calm', chime, [(b, 1, 61, 56) for b in (0, 48)], -33, .3, 1.1, .8, lp=3000)
    m.part('pulse', CELLI, bass(prog, '0:.9:1! 1:.45:5 1.5:.45:8? 2:.45:5 2.5:.45:8?', 37, 90, 3), -20.5, .2, 1, .22, dyn=[(0, .92)])
    m.part('pulse', PLUCKED_BASSES, bass(prog, '0:1:1!', 25, 96, 3), -21, 0, .8, .2)
    m.part('pulse', TAIKO, grid('X...x.-.x.-. X...x.-.x.xx', .25, 43, 86, 14), -21, -.1, 1, .3, uneven=8)
    m.hits('pulse', boom, grid('X...........', .25, 25, 92, 28), -22, 0, 1, .2)
    m.part('pulse', PLUCKED, arp(prog, '. . 2 . 3 .', .5, 61, 84), -25, -.35, 1.1, .3)
    m.part('pulse', KIT, grid('....x...x...', .25, 37, 70, 28), -31, .4, 1, .4)
    m.part('drive', TREMBLING, moved(lull, shift=12, vel=14) + moved(lull, vel=8), -19.5, -.2, 1.2, .3, dyn=[(0, .95)])
    m.part('drive', VIOLINS, swarm(pad(prog, 64, 80, 3, 80), .25), -23, -.45, 1.1, .25, dyn=swell(2, 3, .55, .98), uneven=10)
    m.part('drive', VIOLAS, swarm(pad(prog, 52, 68, 3, 78), .25), -24, .45, 1.1, .25, dyn=swell(2, 3, .55, .98), uneven=10)
    m.part('drive', TAIKO, grid('x-xx-xx-xx-x', .25, 60, 84, 28), -23.5, .35, 1, .25, uneven=9)
    m.part('drive', TROMBONES, bass(prog, '0:.9:1! 1:.9:1 2:.9:5', 37, 96, 3), -23, .1, 1, .3, dyn=[(0, .9)])
    m.hits('drive', rise, [(45, 3, 60, 96), (81, 3, 60, 104), (21, 3, 60, 80)], -28, 0, 1.2, .3)
    m.part('last', SOPRANO, moved(lull, shift=12, vel=20), -20, .1, 1, .5, dyn=swell(4, 3, .7, 1))
    m.part('last', CHOIR, moved(lull, vel=16) + moved(lull, shift=-12, vel=16), -19.5, 0, 1.3, .55, dyn=swell(4, 3, .7, 1))
    m.part('last', (17, 19), [(b, l * 1.03, p, 92) for b, l, p, v in pad(prog, 49, 73, 5)] + bass(prog, '0:3:1', 25, 92, 3), -23, 0, 1.2, .4, dyn=[(0, .8)])
    m.part('last', TIMPANI, bass(prog, '0:1:1! 1:.5:1 2:.25:5 2.25:.25:5 2.5:.25:5 2.75:.25:5', 37, 88, 3), -23, .1, 1, .3)
    m.part('last', ORCHESTRA, [(b, 3, 49, 100) for b in (0, 24, 48, 72)], -28, 0, 1.2, .4, hp=250)
    return m


def paradox():
    """The Borrowed Hour: sixty strokes a minute. The second half is the first one, played from the end."""
    m = Music(120, 20, seed=25, hall=(2.6, 3500))
    prog = chords('Am Am F F Dm Dm Em E Am F  F Am E Em Dm Dm F F Am Am')
    first = ('A4:1 C5 E5:2 | B4:1 C5 A4:2 | F4:1 A4 C5:2 | A4:1 C5 F5:2 | D5:1 F5 A5:2 | F5:1 E5 D5:2 | B4:1 E5 G5:2 | G#4:1 B4 E5:2 | C5:1 E5 A5:2 | A5:1 F5 C5:2')
    there = line(first)
    back = [(80 - b - l / .94, l, p, v) for b, l, p, v in there][::-1]
    tune = there + back
    m.hits('calm', tick, [(b, 1, 72 if b % 2 == 0 else 67, 74) for b in range(80)], -31, .15, 1, .35)
    m.part('calm', CELESTA, moved(tune, shift=12, vel=-14), -26, -.25, .9, .6)
    m.part('calm', SOFT_PIANO, arp(prog, '0 2 4 2', 1, 45, 58, 3.), -27, .15, 1.1, .5, lp=4200)
    m.part('calm', LONG_VIOLAS, pad(prog, 50, 67, 3, 56), -30, 0, 1.3, .5, dyn=swell(5, 4, .3, .65))
    m.part('calm', LONG_BASSES, bass(prog, '0:4:1', 28, 60), -30, 0, .8, .3)
    m.hits('calm', backwards(chime), [(b, 4, 69, 60) for b in (36, 76)], -32, .3, 1.2, .5)
    m.part('pulse', CELLI, bass(prog, '0:.45:1! .5:.45:1? 1:.45:8 1.5:.45:1? 2:.45:1! 2.5:.45:1? 3:.45:5 3.5:.45:8?', 36, 88), -20.5, .2, 1, .2, dyn=[(0, .92)])
    m.part('pulse', BASSES, bass(prog, '0:.9:1! 2:.9:1 3:.9:5', 28, 92), -20.5, 0, .8, .15, lp=1900, dyn=[(0, .92)])
    m.hits('pulse', tick, grid('x.-.x.-.x.-.x.-.', .25, 72, 96, 20), -27, .35, 1, .2)
    m.hits('pulse', boom, grid('X.......x.......', .25, 28, 92, 20), -21.5, 0, 1, .2)
    m.part('pulse', TAIKO, grid('X.....x.X..x....', .25, 45, 84, 20), -22.5, -.15, 1, .3, uneven=8)
    m.part('pulse', MARIMBA, arp(prog, '0 2 1 3 2 4 3 2', .5, 57, 78, .8, [10, 0, 0, 0]), -26, -.4, 1, .25)
    run = arp(prog, '0 1 2 3 4 3 2 1', .25, 64, 82, .6, [14, 0, 4, 0])
    m.part('drive', VIOLINS, moved(tune, vel=12), -19.5, -.25, 1.1, .3, dyn=[(0, .95)])
    m.part('drive', VIOLAS, run, -23.5, .2, 1.1, .25, dyn=[(0, .88)])
    m.part('drive', GLOCKENSPIEL, moved(tune, shift=12), -31, .4, 1, .4)
    m.part('drive', TROMBONES, bass(prog, '0:1.4:1! 1.5:.4:1 2:1.4:5 3.5:.4:1', 40, 96), -23, .1, 1, .3, dyn=[(0, .9)])
    m.part('drive', TAIKO, grid('x-xxx-x-x-xxx-xx', .25, 60, 84, 20), -24, .35, 1, .25, uneven=9)
    m.part('drive', KIT, grid('....x.......x...', .25, 38, 84, 20), -26, 0, 1, .3)
    m.hits('drive', rise, [(36, 4, 60, 100), (76, 4, 60, 100)], -28, 0, 1.2, .3)
    m.part('last', CHOIR, pad(prog, 52, 72, 5, 94), -20, 0, 1.3, .5, dyn=swell(5, 4, .65, 1))
    m.part('last', HORNS, moved(tune, shift=-12, vel=16), -20, -.2, 1, .4, dyn=[(0, .92)])
    m.part('last', LONG_VIOLINS, moved(tune, shift=12, vel=10), -21.5, -.3, 1.1, .4, dyn=[(0, .92)])
    m.hits('last', chime, [(b, 1, 57, 96) for b in range(0, 80, 8)], -26, .1, 1.1, .4, hp=150)
    m.part('last', TIMPANI, bass(prog, '0:1:1! 2:.5:5 3:.25:1 3.25:.25:1 3.5:.25:1 3.75:.25:1', 40, 88), -23, .1, 1, .3)
    m.part('last', ORCHESTRA, [(b, 4, 49, 102) for b in (0, 40)], -28, 0, 1.2, .4, hp=250)
    return m


# How a round that was won ends: beats per minute, the last words of the tune, the chord it comes home to, who plays it, and what strikes. (seconds: about four)
SAX = (17, 66)
TRIUMPHS = {
    'orrek': (104, 'A4:.5 Bb4 D5:1 G5:.5 A5:3.5!', 'D5', [(17, 77), VIOLINS, (0, 107)], TAIKO),
    'holgrun': (92, 'G3:1 Ab3:.5 Bb3 C4:4!', 'C', [TROMBONES, HORNS, CHOIR], anvil),
    'strafe': (116, 'E4:.5 G4 A4 B4 D#5:1 E5:3!', 'Em', [(0, 29), TRUMPET, (0, 27)], KIT),
    'grudge': (88, "E3:.5 G3 A3 Bb3 B3 D4 E4:3!", 'E5', [(0, 29), (0, 30)], POWER),
    'tack': (120, 'D5:.5 E5 G5 B5 A5 F#5 G5:3!', 'G', [FIDDLE, BRASS, (0, 105)], KIT),
    'hask': (92, 'B3:1 E4 F#4:.5 G4 B4:3.5!', 'Em', [HORNS, CHOIR], TAIKO),
    'orsin': (116, 'E5:.5 F5 E5 D5 B4 G#4 A4:3!', 'Am', [(17, 23), VIOLINS, PIANO], KIT),
    'maud': (104, 'A4:.5 D5 F5 E5 D5 C#5 D5:3!', 'D', [HARPSICHORD, TRUMPET, VIOLINS], TIMPANI),
    'ismene': (138, 'F#5:.75 B5 D6:.5 C#6:.75 A#5 F#5:.5 B5:4!', 'Bm', [VIOLINS, HARP, CHOIR], TAIKO),
    'halden': (140, 'E4:.75 G4 A4:.5 B4:.75 D5 D#5:.5 E5:4!', 'E5', [BRASS, (0, 30)], kick),
    'vorago': (72, 'G3:.5 Ab3 B3:1 C4:3!', 'C', [CHOIR, HORNS, (17, 19)], boom),
    'phase': (126, 'F#5:.75 C#5 E5:.5 G#5:.75 A5 C#6:.5 F#5:4!', 'F#m9', ['bells', LONG_VIOLINS], kick),
    'fulmar': (132, 'F4:.5 Bb4 D5 F5 Eb5 A5 Bb5:4!', 'Bb', ['square', TRUMPET, HORNS], (128, 56)),
    'vesna': (112, 'G#4:.5 C#5 E5 D#5 C5 D#5 C#5:3!', 'C#m', [MUSIC_BOX, SOPRANO, TREMBLING], TAIKO),
    'paradox': (120, 'A4:.5 C5 E5 A5 E5 C5 A4:3!', 'Am', [CELESTA, VIOLINS, CHOIR], tick),
}


def triumph(name):
    bpm, words, home, players, stroke = TRIUMPHS[name]
    tune = line(words, .5)
    last = tune[-1][0]
    m = Music(bpm, int(np.ceil((last * 60 / bpm + 5.2) * bpm / 240)), seed=31 + len(name), hall=(2.8, 3000))
    for i, who in enumerate(players):
        pan = (0, -.25, .25)[i % 3]
        if who == 'bells': m.hits('all', synth(2, .07, (500, 4200), 5, .003, .4, .5), tune, -19, 0, 1.2, .4)
        elif who == 'square': m.hits('all', pulse(.5, .9, .05), tune, -21, 0, 1, .3)
        else: m.part('all', who, moved(tune, shift=12 if who in (HORNS, CHOIR, TREMBLING) and tune[0][2] < 55 else 0, vel=14), -19 - 1.5 * i, pan, 1, .4, dyn=[(0, .7), (last, .95), (last + 3, .3)])
    c = Chord(home)
    chord = [(last, 3., p, 100) for p in range(48, 73) if p % 12 in c.tones]
    m.part('all', HORNS if name not in ('strafe', 'grudge', 'halden', 'phase') else (17, 18) if name == 'grudge' else BRASS, chord[:5], -23, -.1, 1.1, .5, dyn=[(0, .9), (last + 3, .3)])
    m.part('all', LONG_CELLI, [(last, 3., 36 + c.root % 12, 104), (last, 3., 43 + c.root % 12, 92)], -23, .1, 1, .4, dyn=[(0, .9), (last + 3, .3)])
    beats = sorted({b for b, *_ in tune})
    hits = [(b, .5, 45, 74 + 5 * k) for k, b in enumerate(beats)]
    if callable(stroke): m.hits('all', stroke, [(b, l, 72 if stroke is tick else 64 if stroke is anvil else 30, v) for b, l, _, v in hits], -25, 0, 1, .3)
    else: m.part('all', stroke, [(b, l, 38 if stroke[0] == 128 else 45, v) for b, l, _, v in hits], -25, 0, 1, .3)
    m.hits('all', boom, [(last, 1, 30, 120)], -20, 0, 1, .4)
    m.part('all', ORCHESTRA, [(last, 4, 49, 108)], -26, 0, 1.2, .4, hp=250)
    return m


ALL = {f.__name__: f for f in (menu, orrek, holgrun, strafe, grudge, tack, hask, orsin, maud, ismene, halden, vorago, phase, fulmar, vesna, paradox)}
