#!/usr/bin/env python3
"""Makes assets/sounds/*.ogg out of real recordings: python3 make_sounds.py RECORDINGS_FOLDER OUT_FOLDER [name ...]
Which recordings: see "Sounds" in assets/CREDITS.md. They lie in one folder per library, plus "fs" for the ones from Freesound.
The game plays the files as assets/sounds/sounds.json says; how loud each one is in a fight is decided there, not here."""
import os
import sys
from concurrent.futures import ProcessPoolExecutor
import numpy as np
import sound_kit as kit
from sound_kit import (air, bell, bp, cut, db, drive, envelope, fade, finish, hp, level, loop, lp, bite, mix, n, part, peak_at, pitch, quiet, save,
                       shape, sizzle, source, squash, trim, yard, RATE)

SW, FT, IM, F4, F5 = 'Red_Library_Weapons_Swords/', 'Red_Library_Fights/', 'Red_Library_Impacts/', 'Red_Library_Foley_Props_4/', 'Red_Library_Foley_Props_5/'
F2, F3, GN, SG, XP, RX = 'Red_Library_Foley_Props_2/', 'Red_Library_Foley_Props_3/', 'Red_Library_Guns_Misc/', 'SSE_Library_GUNS/', 'SSE_Library_EXPLOSIONS/', 'Red_Library_Explosions/'
V1, V2, SV, CR, FG, WP = 'Red_Library_Voices_Men_1/', 'Red_Library_Voices_Men_2/', 'SSE_Library_VOICES/', 'SSE_Library_CREATURES/', 'SSE_Library_FIGHT/', 'SSE_Library_WEAPONS/'
MT, ME, FI, SF, RK, ND = 'Red_Library_Metal/', 'SSE_Library_METAL/', 'Red_Library_Fire/', 'SSE_Library_FIRE/', 'SSE_Library_ROCKS/', 'SSE_Library_NATURAL_DISASTER/'
recipes = {}


def recipe(f): recipes[f.__name__] = f; return f


# ---- blades ----------------------------------------------------------------------------------------------------------------------
def whoosh(name, at, by=1.0, when=.10, length=.42, top=-7):
    x = pitch(peak_at(SW + name, at, length * by, when * by), by)
    return sizzle(hp(quiet(x), 110), top, 5500, 14000)


@recipe
def swing_blade():                          # Orrek's sword; the edge passes 0.10 s in
    return [yard(whoosh('R26-27', t, b), -24) for t, b in ((2.8, 1), (5.45, .97), (8.05, 1.03), (10.0, 1), (11.85, .95))]
@recipe
def swing_heavy():                          # Holgrun's axe: slow and low, passes 0.20 s in
    out = []
    for t, u in ((3.9, 1.05), (5.85, 6.4), (7.8, 13.9), (9.85, 25.7)):
        air_ = whoosh('R26-31', t, .74, .20, .62, -9)
        cloth = lp(pitch(peak_at('Red_Library_Foley_Props_3/R26-10', {1.05: .4, 6.4: 2.2, 13.9: 7.6, 25.7: 4.8}[u], .5, .16), .8), 1400)
        out.append(yard(mix((level(air_), 0), (level(cloth), -7, .02)), -22))
    return out
@recipe
def swing_knife():                          # Grudge's knife; passes 0.07 s in
    return [yard(whoosh('R26-29', t, 1.18, .07, .30, -5), -25) for t in (5.5, 7.0, 8.9, 10.65, 12.55)]


def smack(i): return level(bite(hp(cut(FT + 'R15-12', whacks()[i % 6], .12, start=.0005, end=.09), 200), 6))
def whacks(): return pick(FT + 'R15-12', 6, .3)
def flesh(stab, at, thump, tat, deep=0.0, wet=-6, i=0):
    """A blade going into a body: the slap of the blow, the tear, a dull weight below."""
    s = sizzle(hp(cut(SW + stab, at, .42), 260), -12)
    t = bite(bell(lp(cut(FT + thump, tat, .30), 3200), 95, 5 + deep), 5)
    return mix((level(t), 0), (level(s), wet, .004), (smack(i), -5))
@recipe
def hit_blade():
    pairs = zip((3.85, 5.55, 7.55, 9.65, 11.95), pick(FT + 'R15-23', 5, .3))
    return [yard(mix(flesh('R26-30', a, 'R15-23', b, i=int(a)), (level(sizzle(cut(SW + 'R26-32', c, .20), -14)), -12)), -24)
            for (a, b), c in zip(pairs, (.7, 3.44, 6.27, 15.31, 17.61))]
@recipe
def hit_axe():
    out = []
    for i, (a, b, c) in enumerate(((1.27, 3.04, 4.32), (11.62, 4.93, 9.45), (19.82, 5.74, 16.69), (11.62, 6.83, 23.02))):
        chop = bite(cut(IM + 'R27-18', a, .45), 7)
        body = bite(bell(lp(cut(FT + 'R15-20', b, .4), 2600), 75, 6), 8, .02)
        cutin = hp(cut(SW + 'R27-07', c, .5), 220)
        out.append(yard(drive(mix((level(body), 0), (level(lp(chop, 6000)), -3), (level(sizzle(cutin, -12)), -9, .02), (smack(i), -3)), 1.6), -22))
    return out
@recipe
def hit_knife():
    return [yard(flesh('R26-30', a, 'R15-23', b, -2, -3, int(a)), -26) for a, b in ((14.2, 5.2), (16.5, 6.1), (18.85, 7.0), (21.0, 7.9))]
@recipe
def bleed():                                # small and wet, it comes twice a second
    return [fade(lp(hp(pitch(cut(SW + 'R27-07', t, .22), 1.15), 180), 4200), .002, .12) for t in (35.1, 43.3, 54.0, 67.9, 72.4)]



# ---- bone: Orrek's lance and rush ------------------------------------------------------------------------------------------------
def crack(at, name='R27-09', length=.4, by=.9): return sizzle(hp(pitch(cut(F4 + name, at, length), by), 90), -13)          # with the creak before it
def snap(at, name='R27-08', length=.35, by=.9): return sizzle(hp(pitch(peak_at(F4 + name, at, length, .006, .4, .002), by), 90), -13)   # only the break


@recipe
def lance_grow():                           # the lance breaks out of his arm, 0.26 s before the throw
    return [yard(mix((level(crack(a, 'R27-09', .30, .85)), -3), (level(crack(b, 'R27-08', .26, .95)), 0, .09), (level(crack(c, 'R27-08', .2, 1.1)), -5, .17)), -24)
            for a, b, c in ((1.37, .23, 5.11), (4.9, 9.68, 3.27), (1.9, 12.91, 15.79))]
@recipe
def lance_throw():
    out = []
    for t, w in ((.33, 3.9), (1.29, 5.85), (2.5, 9.85)):
        arrow = sizzle(hp(pitch(peak_at(WP + 'WEAPArro_Five', t, .6, .08, .4), .82), 150), -9)
        out.append(yard(mix((level(whoosh('R26-31', w, 1.0, .07, .45)), 0), (level(arrow), -2)), -22))
    return out
@recipe
def lance_hit():
    return [yard(drive(mix((level(bite(bell(lp(cut(FT + 'R15-20', a, .4), 2600), 85, 5), 7)), 0), (smack(int(a)), -5), (level(sizzle(hp(cut(WP + 'WEAPArro_Shoot', b, .45), 200), -12)), -3),
                           (level(snap(c)), -3, .012)), 1.5), -22)
            for a, b, c in ((3.04, 2.4, 6.30), (4.93, 4.55, 9.68), (5.74, 7.57, 12.91))]
@recipe
def lance_wall():                           # it splinters on the stone
    return [yard(mix((level(cut(RK + 'ROCK', a, .45)), -3), (level(snap(b, 'R27-08', .45, 1)), 0), (level(sizzle(cut(F5 + 'R27-14', c, .45), -12)), -8, .06)), -18)
            for a, b, c in ((2.65, 12.91, 13.88), (4.54, 9.68, 3.6), (6.67, 12.91, 5.58))]
@recipe
def rush_orrek():                           # a hungry breath, robes and air
    out = []
    for g, c, w in ((1.05, 2.2, 15.6), (6.46, 7.6, 17.7), (9.52, .4, 13.75)):
        growl = lp(hp(cut(CR + 'CREAMnstr_Monster Growls', g, .55, start=.03, end=.3), 90), 3800)
        cloth = sizzle(hp(peak_at(F3 + 'R26-10', c, .5, .08), 120), -14)
        out.append(yard(mix((level(whoosh('R26-31', w, .92, .10, .5)), 0), (level(cloth), -5), (level(growl), -7, .01)), -22))
    return out


# ---- Orrek's scabbard and his cuts -------------------------------------------------------------------------------------------------
DRAWN = SW + 'R26-24'                       # a sword drawn from its sheath and put back
def rings(at, length=.8, by=1.0): return level(air(hp(pitch(cut(SW + 'R26-33', at, length, end=length * .7), by), 500), -12))
@recipe
def draw_blade():                           # out in one breath: the edge passes 0.10 s in
    out = []
    for i, (t, w) in enumerate(((.47, 2.8), (3.98, 8.05), (10.2, 5.45), (16.6, 10.0))):
        scrape = shape(air(hp(pitch(cut(DRAWN, t, .5, start=.004, end=.3), 1.45), 900), -9), .07, .5)
        out.append(yard(mix((level(whoosh('R26-27', w, .88, .10, .5, -6)), 0), (level(scrape), -4), (rings((5.07, .74, 14.26, 18.58)[i], .7, 1.25), -17, .05)), -21))
    return out
@recipe
def sheathe():                              # in, slowly, and the guard clicks shut 0.30 s in
    out = []
    for t, k in ((6.78, 15.8), (13.6, 19.5), (19.42, 12.69)):
        slide = air(hp(cut(DRAWN, t, .29, start=.06, end=.05), 800), -12)
        shut = mix((level(bite(hp(cut('SSE_Library_MECHANICAL/MECHClik', k, .16), 300), 5)), 0), (level(lp(cut('Red_Library_Foley_Props_1/R15-80', first('Red_Library_Foley_Props_1/R15-80') / RATE, .15), 1800)), -5))
        out.append(yard(mix((level(slide), -7), (shut, 0, .295)), -21))
    return out
@recipe
def still_water():                          # he holds his breath and one low note stands in the air
    out = []
    for g, by in ((.27, .62), (.27, .55)):
        note = fade(hp(lp(pitch(source('Red_Library_Music/R05-02')[n(g + .2):n(g + 1.6)], by), 1500), 110)[:n(.95)], .2, .6)
        cloth = lp(peak_at(F3 + 'R26-10', 2.2, .5, .12), 1800)
        out.append(yard(mix((level(note), 0), (level(cloth), -8), (rings(23.42, .9, .8), -14, .08)), -16, 1.1))
    return out
@recipe
def blade_answers():                        # steel catches the blow and throws it back
    out = []
    for a, b in ((.74, .7), (5.07, 3.44), (27.47, 6.27)):
        clang = bite(air(hp(cut(SW + 'R26-33', a, 1.0, end=.7), 250), -10), 5)
        out.append(yard(mix((level(clang), 0), (level(bite(sizzle(cut(SW + 'R26-32', b, .3), -12), 5)), -3), (level(lp(cut(FT + 'R15-20', 3.04, .3), 900)), -7), (rings(a, 1.1, 1.5), -12, .02)), -17, 1.0))
    return out
@recipe
def cuts_open():                            # every cut he left opens at once: many small tears and one deep breath of a blow
    out = []
    for i, tears in enumerate(((3.85, 14.2, 7.55, 21.0), (9.65, 16.5, 5.55, 18.85), (11.95, 21.0, 3.85, 14.2))):
        deep = bite(bell(lp(cut(FT + 'R15-20', (3.04, 4.93, 5.74)[i], .4), 1500), 70, 6), 6)
        wet = [(level(sizzle(hp(pitch(cut(SW + 'R26-30', t, .32), 1.1 - .07 * k), 320), -11)), 1 - 1.5 * k, .015 + .055 * k) for k, t in enumerate(tears)]
        out.append(yard(drive(mix((level(deep), 0), *wet, (smack(i), -4), (level(lp(cut(SW + 'R27-07', (35.1, 43.3, 54.0)[i], .5), 3500)), -6, .10)), 1.4), -19))
    return out


# ---- Holgrun ---------------------------------------------------------------------------------------------------------------------
def orc(name, at, length, by=.86):
    x = pitch(cut(name, at, length, start=.02), by)
    return air(hp(bell(quiet(x), 140, 2), 65), -16, 700, 2300)
@recipe
def orc_effort(): return [yard(orc(CR + 'CREAMnstr_Monster Growls', t, d, .92), -24) for t, d in ((24.43, .6), (42.80, .55), (93.84, .55))]
@recipe
def orc_roar():                             # before the charge and the slam
    return [yard(orc(CR + 'CREAMnstr_Monster Growls', t, d, .93), -20) for t, d in ((26.93, 1.2), (9.52, 1.1), (51.80, 1.1))]
@recipe
def orc_hurt(): return [yard(orc(CR + 'CREAMnstr_Monster Growls', t, d, .96), -25) for t, d in ((6.46, .55), (13.94, .6), (25.77, .55), (32.70, .6), (4.99, .5))]
@recipe
def orc_death(): return [yard(orc(CR + 'CREAMnstr_Monster Growls', t, 1.9, .8), -19) for t in (26.93, 40.18)]
@recipe
def slam():                                 # the axe goes into the ground: the blow, the stones, the rumble. Stereo
    out = []
    for a, b, c in ((2.65, 1.0, 10.15), (4.54, 12.0, 14.77), (6.67, 21.0, 4.62)):
        boom = shape(lp(cut(XP + 'EXPLReal_Dynamite', .06, 1.5, start=.001, end=1.0), 1100), .1, 1.8)
        stone = bite(sizzle(cut(RK + 'ROCK', a, .9, start=.001), -9), 6)
        snap = squash(pitch(cut('fs/136399', c, .3, start=.0005, end=.25), .5), .3)
        debris = sizzle(part('SSE_Library_DIRT_SAND/DIRTMvmt', b + 5, 1.5, .1, .9), -13)
        blow = bite(bell(lp(cut(FT + 'R15-20', 3.04, .4), 1500), 60, 6), 6)
        out.append(yard(drive(mix((level(boom), -2), (level(stone), 0), (level(snap), -5), (level(blow), -3), (level(debris), -13, .15)), 1.6), -15, 1.2, .5, True))
    return out
@recipe
def quake_roll():                           # the crack that runs through the ground (loop)
    x = sizzle(part(ND + 'NATDAval_Landslide', 13.0, 3.4), -10)
    y = part(ND + 'NATDAval_Boulders fall', 34.0, 3.4)
    return [loop(mix((level(hp(x, 70)), 0), (level(hp(y, 45)), -2)), .7)]
@recipe
def quake_hit():
    return [yard(drive(mix((level(bite(bell(cut(RK + 'ROCK', a, .7), 90, 4), 6)), 0), (level(bite(lp(cut(FT + 'R15-20', b, .4), 2500), 6)), -2), (level(sizzle(cut(F4 + 'R26-22', c, .5), -8)), -7, .02)), 1.6), -20)
            for a, b, c in ((2.65, 4.93, 24.03), (6.67, 5.74, 27.91), (4.54, 6.83, 3.42))]
@recipe
def charge():                               # armour, wind and heavy feet
    out = []
    for a, w, r in ((2.2, 7.8, .9), (6.0, 13.75, 4.1), (12.0, 15.6, 7.4)):
        gear = air(hp(part(F5 + 'R27-43', a, .5, .06, .3), 300), -14)
        feet = bell(lp(cut('Red_Library_Footsteps_3/R11-24', r, .5), 3000), 80, 5)
        out.append(yard(mix((level(whoosh('R26-31', w, .7, .13, .6, -10)), 0), (level(feet), -4), (level(gear), -12)), -21))
    return out
@recipe
def charge_hit():                           # a wall of iron arrives
    return [yard(drive(mix((level(bite(bell(lp(cut(FT + 'R15-20', a, .4), 2600), 70, 6), 7, .02)), 0), (level(air(cut(ME + 'METLImpt_Metal hits', b, .4), -14)), -5), (level(bite(cut(FT + 'R19-27', c, .4), 5)), -2), (smack(int(a)), -4)), 1.7), -20)
            for a, b, c in ((3.04, .58, .78), (4.93, 5.15, 3.10), (6.83, 12.82, 5.50))]


# ---- Holgrun's boulders ------------------------------------------------------------------------------------------------------------
STONE, DEBRIS, DRAG = RK + 'ROCK', 'SSE_Library_DIRT_SAND/DIRTMvmt', 'Red_Library_Foley_Props_1/R10-52'
def rock(at, by=.75, length=.6, top=3500): return level(bite(bell(lp(pitch(cut(STONE, at, length), by), top), 75, 5), 5, .02))
@recipe
def boulder_rises():                        # torn out of the ground: earth opens, the stone settles 0.24 s in
    out = []
    for a, d, g in ((2.64, .77, 4.0), (6.66, 5.92, 12.0), (4.54, 10.36, 21.0)):
        earth = sizzle(cut(DEBRIS, d, 1.0, start=.01, end=.6), -12)
        out.append(yard(drive(mix((level(sizzle(part(DRAG, g, .35, .03, .15), -12)), -2), (level(earth), -4, .03), (rock(a), 0, .20), (level(lp(cut(FT + 'R15-20', 4.93, .4), 700)), -3)), 1.5), -18))
    return out
@recipe
def boulder_knock():                        # the axe sends it off: iron on stone
    out = []
    for i, (a, b) in enumerate(((4.54, .58), (6.66, 5.15), (2.64, 12.82))):
        iron = bite(air(hp(cut(ME + 'METLImpt_Metal hits', b, .4), 300), -13), 5)
        out.append(yard(drive(mix((rock(a, .9, .5, 5000), 0), (level(iron), -5), (smack(i), -5), (level(sizzle(cut(DEBRIS, (5.92, 23.73, 24.77)[i], .5, end=.35), -10)), -10, .04)), 1.6), -19))
    return out
@recipe
def boulder_roll():                         # loop
    x = part(ND + 'NATDAval_Boulders fall', 20.0, 3.2); t = np.arange(len(x)) / RATE
    y = sizzle(part(DRAG, 8.0, 3.2), -12)
    turns = .72 + .28 * np.cos(2 * np.pi * t / .2)          # it isn't quite round
    return [loop(mix((level(bell(lp(x, 2200), 80, 5)) * turns, 0), (level(hp(y, 200)), -7)), .6)]
@recipe
def boulder_breaks():
    out = []
    for i, (a, c, d) in enumerate(((2.64, 3.61, 5.92), (4.54, 11.4, 10.36), (6.66, 7.5, .77))):
        crack_ = bite(sizzle(cut(F4 + 'R26-22', c, .6), -9), 6)
        out.append(yard(drive(mix((rock(a, .8), 0), (level(crack_), -2), (level(sizzle(cut(DEBRIS, d, 1.3, end=.8), -10)), -7, .08), (rock((6.66, 2.64, 4.54)[i], 1.25, .4), -8, .17)), 1.5), -18))
    return out
@recipe
def stone_crunch():                         # teeth that go through stone: two bites and a swallow
    out = []
    for i, (a, b) in enumerate(((3.61, 11.4), (7.5, 24.03))):
        def bitten(at, by, s): return mix((level(bite(sizzle(pitch(cut(F4 + 'R26-22', at, .3), by), -9), 5)), 0), (level(lp(snap(s, 'R27-08', .3, .7), 4500)), -2, .01), (level(hp(cut(DEBRIS, 5.92, .3, end=.2), 400)), -9, .04))
        gulp = orc(CR + 'CREAMnstr_Monster Growls', (42.80, 24.43)[i], .5, .8)
        out.append(yard(mix((bitten(a, 1.0, 9.68), 0), (bitten(b, 1.15, 12.91), -4, .24), (level(gulp), -7, .42)), -23))
    return out
@recipe
def wall_slam():                            # a body between him and the wall
    out = []
    for i, (a, b) in enumerate(((3.04, 2.64), (5.74, 6.66))):
        body = bite(bell(lp(cut(FT + 'R15-20', a, .45), 2200), 65, 7), 7, .02)
        out.append(yard(drive(mix((level(body), 0), (rock(b, .7, .7), -1, .008), (level(bite(cut(FT + 'R19-27', (.78, 5.50)[i], .4), 5)), -4), (level(sizzle(cut(DEBRIS, (10.36, 23.73)[i], 1.0, end=.6), -10)), -11, .09)), 1.7), -17, .9))
    return out
@recipe
def pit_opens():                            # the ground sinks and a ring of stones comes up. Stereo
    boom = shape(lp(cut(XP + 'EXPLReal_Dynamite', .06, 1.8, start=.001, end=1.2), 700), .15, 2.2)
    slide = fade(part(ND + 'NATDAval_Landslide', 13.0, 2.2), .02, 1.4)
    stones = [(rock(a, .7, .6), -5 - k, .06 + .07 * k) for k, a in enumerate((2.64, 4.54, 6.66, 2.64, 4.54))]
    return [yard(drive(mix((level(boom), 0), (level(sizzle(slide, -11)), -5), *stones), 1.6), -14, 1.4, .5, True)]


# ---- guns ------------------------------------------------------------------------------------------------------------------------
@recipe
def ak_shot():                              # a real AK, recorded up close at a range
    out = []
    for i, t in enumerate((.06, 4.62, 10.15, 14.77, 19.64, 21.66, 24.12, 26.33)):
        x = cut('fs/136399', t, .40, start=.0005, end=.25)
        body = shape(cut(GN + 'R11-48', .24, .40, start=.001, end=.2), .01, .34)
        thump = shape(lp(cut(XP + 'EXPLReal_Hand', .03, .2, start=.001, end=.12), 190), .02, .22)
        out.append(drive(mix((level(sizzle(squash(bell(x, 2600, 4, 2), .42), -14)), 0), (level(sizzle(pitch(body, 1.12 + .02 * (i % 3)), -9)), -4), (level(thump), -6)), 1.8))
    return out
@recipe
def gun_echo():                             # one long echo for a whole burst. Stereo
    out = []
    for t in (.14, 4.30, 8.69):
        x = hp(cut(SG + 'GUNRif_Rifle shots with good', t, 1.9, end=1.2), 130)
        x[:n(.09)] *= np.linspace(0, 1, n(.09)) ** 2
        out.append(yard(lp(x, 5200), -8, 1.1, .4, True))
    return out
@recipe
def awp_fire():                             # heavier than anything else he carries. Stereo
    out = []
    for t, c in ((3.75, 21.66), (5.85, 14.77), (14.85, 4.62)):
        x = cut('fs/182435', t, 1.5, start=.0005, end=1.0)
        boom = shape(lp(cut(XP + 'EXPLReal_Hand', .03, .7, start=.001, end=.4), 210), .05, .8)
        crackle = pitch(cut('fs/136399', c, .4, start=.0005, end=.3), .85)
        out.append(yard(drive(mix((level(sizzle(x, -14)), 0), (level(boom), -9), (level(squash(crackle, .3)), -3)), 1.4), -13, 1.6, .6, True))
    return out
@recipe
def awp_bolt():                             # up, back, forward, down: fills the time until the next shot
    x = SG + 'GUNMech_Cocking bolt'
    return [yard(air(hp(quiet(cut(x, t, .80, start=.004, end=.1)), 140), -13), -26) for t in (.19, 2.45)]
@recipe
def gun_ready():                            # another gun comes up and is loaded
    return [yard(air(hp(quiet(cut(name, t, d, end=.1)), 130), -13), -26) for name, t, d in ((GN + 'R12-25', .24, .62), (SG + 'GUNMech_Cocking a rifle', .55, .55))]
@recipe
def shell_drop():                           # brass on stone
    return [yard(air(hp(cut(SG + 'GUNMisc-FLARE', t, d), 900), -10), -22) for t, d in ((2.67, .35), (5.04, .45), (9.6, .5))]
def blast(body, at, by, last, low, snap):
    """One heavy shot: the crack of the powder, the body, the push in the chest."""
    x = shape(cut(body, at, 1.0, start=.0005, end=.5), .05, last)
    crackle = pitch(cut('fs/136399', snap, .22, start=.0005, end=.2), by * .72)
    push = shape(lp(cut(XP + 'EXPLReal_Hand', .03, .7, start=.001, end=.4), 170), .04, low)
    grain = shape(hp(cut('fs/530117', .0, .35, start=.0005, end=.3), 300), .02, .4)
    return drive(mix((level(sizzle(pitch(x, by), -8)), 0), (level(squash(crackle, .4)), 1), (level(push), -2), (level(grain), -7)), 2.4)
@recipe
def shotgun():                              # both barrels cut short. Stereo
    return [yard(blast(name, t, by, .75, .5, c), -11, 1.1, .6, True)
            for name, t, by, c in ((GN + 'R11-48', .24, 1.0, .06), (SG + 'GUNShotg_Classic', 2.19, 1.05, 4.62), (GN + 'R11-48', .24, .95, 14.77), (SG + 'GUNShotg_Classic', 6.51, 1.0, 21.66))]
@recipe
def shotgun_rage():
    return [yard(blast(name, t, by, 1.1, .8, c), -9, 1.3, .6, True)
            for name, t, by, c in ((GN + 'R11-48', .24, .84, 10.15), (SG + 'GUNShotg_Classic', 9.5, .86, 19.64), (GN + 'R11-57', 4.18, .9, 24.12))]
def click(name, at, length=.2, gain=-13): return air(hp(quiet(cut(name, at, length)), 160), gain)
@recipe
def reload_open(): return [yard(click(GN + 'R12-24', .14, .30), -26), yard(click(GN + 'R12-24', 1.85, .30), -26)]
@recipe
def reload_shell(): return [yard(click(SG + 'GUNMech_Loading shotgun', t, .2), -26) for t in (4.64, 6.09, 8.09, 1.95)]
@recipe
def reload_close(): return [yard(mix(click(SG + 'GUNMech_Loading a clip', t, .3), (click(SG + 'GUNMech_Loading shotgun', 14.75, .16), 0, .01)), -25) for t in (1.35, 4.55, 5.8)]
@recipe
def hit_bullet():                           # short: up to ten a second
    return [mix((level(bite(bell(lp(cut(FT + 'R15-14', a, .16), 2600), 110, 4), 6)), 0), (smack(int(a)), -6), (level(sizzle(hp(cut(SW + 'R26-30', b, .13), 700), -10)), -6)) for a, b in zip(softs(5), (3.85, 7.55, 11.95, 16.5, 21.0))]
@recipe
def hit_awp():
    return [yard(drive(mix((level(bite(bell(lp(cut(FT + 'R19-27', a, .45), 3000), 80, 5), 8, .02)), 0), (smack(int(a)), -2), (level(sizzle(cut(SW + 'R27-07', b, .4), -10)), -6), (level(snap(c)), -6)), 1.6), -22)
            for a, b, c in ((.78, 9.45, 6.30), (3.10, 16.69, 9.68), (5.50, 4.32, 12.91))]
@recipe
def hit_buckshot():
    return [yard(mix((level(bite(bell(lp(cut(FT + 'R15-20', a, .35), 2600), 85, 5), 7)), 0), (smack(int(a) + 1), -3), (level(sizzle(cut(FT + 'R15-18', b, .4), -10)), -5)), -24) for a, b in zip((3.04, 4.93, 5.74), debris_hits(3))]
def onsets(name, apart=.25, below=-14, most=99, length=None):
    """The clean single hits in a recording."""
    x = source(name); e = envelope(x, 4)[::96]; step = 96 / RATE
    top = np.percentile(e, 99.7); out = []; last = -9
    for i in range(6, len(e) - 6):
        if e[i] > top * db(below) and e[i] > 3.2 * e[max(0, i - 12):i - 3].mean() and i * step - last > apart: out.append(i * step); last = i * step
    return out[:most]
def softs(k): return pick(FT + 'R15-14', k, .2)
def debris_hits(k): return pick(FT + 'R15-18', k, .4)
def pick(name, k, apart):
    t = onsets(name, apart); x = source(name)
    if len(t) < k: raise SystemExit(f'{name}: only {len(t)} single hits')
    loud = [np.abs(x[n(a):n(a + .12)]).max() for a in t]; mid = np.median(loud)
    best = sorted(range(len(t)), key=lambda i: abs(np.log(loud[i] / mid)))[:k]
    return [t[i] for i in sorted(best)]
@recipe
def bullet_wall():                          # chips fly off the stone
    return [yard(mix((level(sizzle(hp(cut(F4 + 'R26-22', a, .22), 200), -6)), 0), (level(lp(cut(FT + 'R15-13', .0, .12) if False else cut(RK + 'ROCK', b, .15), 1500)), -5)), -20)
            for a, b in ((7.49, 2.65), (11.39, 4.54), (19.05, 6.67), (38.77, 2.65), (15.3, 4.54))]
@recipe
def ricochet():
    return [yard(air(hp(cut('SSE_Library_BULLETS/BLLTRico_Rifle', t, d, end=.4), 250), -12), -16) for t, d in ((.19, .9), (3.62, 1.1), (8.18, .8), (9.65, .9))]


# ---- things that are thrown ------------------------------------------------------------------------------------------------------
@recipe
def pin():                                  # a pin is pulled, the lever flies off
    return [yard(mix(click('SSE_Library_MECHANICAL/MECHClik', a, .12, -10), (click('SSE_Library_MECHANICAL/MECHClik', b, .2, -10), -3, .11)), -27) for a, b in ((12.69, 15.8), (10.49, 19.5))]
@recipe
def throw():                                # an arm, a sleeve
    return [yard(mix((level(whoosh('R26-29', w, .9, .08, .36, -12)), 0), (level(sizzle(hp(cut(F3 + 'R26-10', c, .3), 200), -14)), -4)), -26) for w, c in ((14.6, 3.81), (16.8, 9.04), (18.8, 10.42))]
@recipe
def clink():                                # steel on paving
    return [yard(mix((level(air(hp(pitch(cut(ME + 'METLImpt_Metal hits', a, .28), 1.45), 350), -12)), 0), (level(air(hp(pitch(cut(ME + 'METLImpt_Metal hits', b, .2), 1.7), 500), -12)), -8, .13)), -20)
            for a, b in ((.58, 5.15), (10.42, 12.82), (15.31, .58))]
@recipe
def boom_grenade():                         # Stereo
    out = []
    for name, t, c in (('EXPLReal_Explosion; bomb', .04, .06), ('EXPLReal_Dynamite', .06, 10.15), ('EXPLReal_Grenade', .04, 21.66)):
        x = shape(sizzle(cut(XP + name, t, 2.6, start=.0005, end=1.6), -7, 3500, 13000), .5, 3.6)
        snap = squash(pitch(cut('fs/136399', c, .3, start=.0005, end=.25), .6), .4)
        low = shape(lp(cut(XP + 'EXPLReal_Hand', .03, .9, start=.001, end=.6), 120), .08, 1.0)
        rubble = sizzle(part('SSE_Library_DIRT_SAND/DIRTMvmt', 5.9 + 2 * t, 1.6, .3, .9), -13)
        out.append(yard(drive(mix((level(x), 0), (level(snap), -3), (level(low), -9), (level(rubble), -17, .45)), 1.35), -13, 1.6, .6, True))
    return out
@recipe
def boom_flash():                           # all crack, hardly any bass. Stereo
    out = []
    for t in (.06, .24):
        x = cut(GN + ('R11-48' if t > .1 else 'R23-27'), .24 if t > .1 else .18, .9, start=.001, end=.7)
        snap = cut('fs/136399', 14.77 + t * 0, .3, start=.001, end=.25)
        out.append(yard(drive(mix((level(hp(sizzle(x, -5, 4000, 15000), 220)), 0), (level(hp(snap, 700)), 0)), 3.0), -11, 1.3, .7, True))
    return out
@recipe
def ringing():                              # what a flashbang leaves in the ears
    t = np.arange(n(2.4)) / RATE
    x = sum(g * np.sin(2 * np.pi * f * t + 3 * np.sin(2 * np.pi * w * t) / 40) for f, g, w in ((3150, 1, .7), (3163, .8, .4), (4720, .22, .9), (6310, .08, .5)))
    return [fade(x * (1 - np.exp(-t / .03)) * np.exp(-t / .85), .01, .5)]
GLASS = ((3.67, 1.72, .5), (13.72, 3.93, 1.3), (1.50, 3.67, 2.1))      # two pieces, and where in the fire
@recipe
def molotov_break():                        # a bottle, then the fuel goes up. Stereo
    out = []
    for g, h, f in GLASS:
        glass = mix(level(cut('SSE_Library_GLASS/GLASCrsh_Small', g, .45, end=.25)), (level(cut('SSE_Library_GLASS/GLASCrsh_Small', h, .4, end=.25)), -4, .05))
        whoomp = shape(sizzle(hp(peak_at(FI + 'R09-57', f, 1.6, .12, .4), 70), -9), .3, 2.6)
        push = shape(cut(SF + 'FIREWhsh', .25, .7, start=.01, end=.4), .1, 1.0)
        out.append(yard(mix((level(sizzle(hp(glass, 350), -9)), 0), (level(whoomp), -4, .06), (level(push), -5, .05)), -16, .8, .5, True))
    return out
@recipe
def fire_big():                             # burning ground (loop)
    a = sizzle(part(FI + 'R09-65', 4.0, 12.0), -13)
    b = sizzle(part(FI + 'R09-66', 12.0, 12.0), -14)
    c = lp(part(SF + 'FIREBrst', 36.0, 12.0), 500)
    return [loop(mix((level(hp(a, 80)), 0), (level(hp(b, 60)), -9), (level(hp(c, 50)), -12)), 1.5)]
@recipe
def burn():                                 # fire on skin
    return [yard(mix((level(sizzle(hp(part(FI + 'R09-65', t, .5, .05, .3), 400), -9)), 0), (level(lp(cut(FT + 'R15-14', s, .15), 900)), -8, .02)), -26) for t, s in zip((3.0, 9.3, 17.1, 25.4), softs(4))]


# ---- Strafe's leaps --------------------------------------------------------------------------------------------------------------
@recipe
def leap():
    out = []
    for w, c, s in ((14.6, 2.2, 0), (16.8, 7.6, 1), (18.8, .4, 2)):
        push = hp(cut('Red_Library_Footsteps_1/R10-10', scuffs()[s], .22), 120)
        cloth = sizzle(hp(peak_at(F3 + 'R26-10', c, .4, .08), 180), -14)
        out.append(yard(mix((level(whoosh('R26-29', w, .82, .10, .42, -11)), -1), (level(cloth), -5), (level(sizzle(push, -10)), -3)), -26))
    return out
def scuffs(): return pick('Red_Library_Footsteps_1/R10-10', 3, .3)
@recipe
def landing():                              # two boots and his kit
    out = []
    for i, t in enumerate(boots(3)):
        foot = bell(cut(BOOTS, t, .25), 110, 4)
        out.append(yard(mix((level(foot), 0), (level(pitch(foot, 1.07)), -3, .028), (level(gear_bit(i)), -13, .02)), -25))
    return out
BOOTS = 'Red_Library_Footsteps_2/R10-50'
def boots(k): return pick(BOOTS, k, .3)
def gear_bit(i): return air(hp(cut(F5 + 'R27-41', (1.1, 3.4, 5.2, 7.3)[i % 4], .3, end=.2), 500), -14)
@recipe
def stumble():
    return [yard(sizzle(hp(cut('Red_Library_Footsteps_1/R10-10', t, .4), 110), -10), -26) for t in scuffs()[:2]]


# ---- Grudge ----------------------------------------------------------------------------------------------------------------------
@recipe
def grit():                                 # he sets his teeth and takes it: leather, a chain, a hard breath
    return [yard(mix((level(air(hp(cut(F4 + 'R26-20', a, .5, start=.03), 160), -14)), -4), (level(hp(cut(V1 + 'R15-34', b, .6, start=.02), 110)), 0, .05)), -24) for a, b in ((3.8, 11.44), (8.4, 5.72))]
@recipe
def relief():                               # and shakes it off
    return [yard(hp(quiet(cut(V1 + 'R15-30', t, .8, start=.05, end=.4)), 130), -24) for t in (12.18, 32.40)]
@recipe
def carve():                                # a knife drawn through at full speed
    out = []
    for w, s in ((8.9, .47), (10.65, 6.74), (12.55, 13.53)):
        steel = air(hp(cut(SW + 'R26-24', s, .4, start=.03, end=.25), 1200), -10)
        out.append(yard(mix((level(whoosh('R26-29', w, 1.0, .10, .42, -5)), 0), (level(whoosh('R26-31', w + 1, 1.0, .10, .45)), -4), (level(steel), -11)), -22))
    return out
@recipe
def carve_shadow():                         # his shadow does it again
    return [yard(lp(pitch(x, .8), 3600), -7, 1.0, .3) for x in carve()[:2]]
@recipe
def rage_on():                              # Stereo
    out = []
    for t, by in ((51.80, 1.15), (4.99, 1.12)):
        beast = air(hp(pitch(cut(CR + 'CREAMnstr_Monster Growls', t, 1.35, start=.02, end=.5), by), 80), -16, 700, 2300)
        growl = air(hp(cut(V1 + 'R15-31', 4.51, .5, start=.01, end=.2), 100), -15)
        beat = lp(cut(XP + 'EXPLReal_Heavy', .03, 1.2, end=1.0), 160)
        out.append(yard(drive(mix((level(beast), 0), (level(growl), -7), (level(beat), -11)), 1.3), -15, 1.0, .5, True))
    return out
@recipe
def rage_pulse():                           # his heart, for as long as it lasts (loop)
    x = source('SSE_Library_HUMAN/HMNHart_Human heartbeat; fast')
    e = envelope(lp(x, 200), 30)[::480]                               # find how long one beat is, then take eight whole ones
    e = e - e.mean(); ac = np.correlate(e, e, 'full')[len(e) - 1:]; beat = (30 + int(np.argmax(ac[30:90]))) * .01
    y = x[n(6):n(6 + beat * 8 + .1)]
    return [loop(bell(hp(y, 35), 90, 5), .1)]
@recipe
def rage_off(): return [yard(hp(quiet(cut(V1 + 'R15-30', t, .85, start=.03, end=.45)), 120), -22) for t in (4.82, 27.41)]
@recipe
def leap_heavy():
    return [yard(mix((level(whoosh('R26-31', w, .8, .14, .62)), 0), (level(sizzle(hp(peak_at(F3 + 'R26-10', c, .5, .1), 120), -14)), -4)), -22) for w, c in ((3.9, 7.6), (17.7, 2.2))]
@recipe
def execute():                              # the end of somebody. Stereo
    out = []
    for a, b in ((1.37, .78), (4.9, 5.50)):
        out.append(yard(drive(mix((level(bite(bell(cut(FT + 'R19-27', b, .5), 65, 6), 8, .02)), 0), (smack(int(b)), -2), (level(snap(a, 'R27-09', .6, .7)), -2, .01), (level(lp(cut(XP + 'EXPLReal_Grenade', .04, 1.4, end=1.1), 400)), -1),
                                  (level(sizzle(cut(SW + 'R27-07', 9.45, .5), -10)), -5, .03)), 2.0), -12, 1.2, .5, True))
    return out


# ---- people ----------------------------------------------------------------------------------------------------------------------
def voice(name, at, length, by=1.0, top=-17): return air(hp(quiet(pitch(cut(name, at, length, lead=.012, start=.008, end=length * .4), by)), 110), top)
@recipe
def orrek_hurt(): return [yard(voice(V2 + 'R26-08', t, d, .9), -25) for t, d in ((12.93, .5), (40.82, .55), (45.27, .6), (57.23, .5), (74.56, .42), (108.84, .55))]
@recipe
def orrek_death(): return [yard(voice(V2 + 'R26-08', t, d, .86), -20) for t, d in ((111.45, 1.45), (45.27, 1.0))]
@recipe
def orrek_effort(): return [yard(voice(V2 + 'R27-23', t, d, .92), -26) for t, d in ((3.17, .45), (31.23, .6))]
@recipe
def strafe_hurt(): return [yard(voice(V2 + 'R19-16', t, d), -25) for t, d in ((2.0, .5), (4.47, .37), (7.96, .55))] + [yard(voice(V2 + 'R27-23', t, d, 1.1), -25) for t, d in ((92.80, .5), (47.79, .5))]
@recipe
def strafe_death(): return [yard(voice(V2 + 'R27-23', t, d, 1.08), -19) for t, d in ((94.17, 1.5), (51.58, 1.25))]
@recipe
def grudge_hurt(): return [yard(voice(name, t, d, by), -25) for name, t, d, by in ((V1 + 'R15-34', 5.72, .5, .96), (V1 + 'R15-34', 11.44, .6, .97), (V1 + 'R15-31', .26, .38, .95), (V1 + 'R21-08', 2.93, .55, .95), (V1 + 'R21-08', 9.58, .5, .97))]
@recipe
def grudge_death(): return [yard(voice(V1 + 'R21-11', t, d, .92), -19) for t, d in ((12.02, .95), (2.99, 1.0))]
@recipe
def body_fall():
    return [yard(bell(x, 80, 4), -22) for x in (cut(FT + 'R09-79', 1.42, .8), cut(FT + 'R15-19', 6.19, .7), cut(FG + 'FGHTBf_Body falls on dirt', 8.07, .8), cut(FG + 'FGHTBf_Body falls on dirt', 1.63, .8))]
@recipe
def weapon_drop(): return [yard(air(hp(cut(MT + 'R16-31', .34, .9, end=.6), 200), -14), -18), yard(air(hp(cut(SW + 'R26-33', 41.32, .9, end=.6), 200), -14), -18)]


# ---- feet: boots on old paving with some sand, a different pair for each ---------------------------------------------------------
def feet(name, k, apart, low=0, grit_=-9, by=1.0, length=.24):
    out = []
    dirt = pick('Red_Library_Footsteps_3/R11-13', k, .3)
    for t, d in zip(pick(name, k, apart), dirt):
        foot = bell(pitch(cut(name, t, length * by), by), 110, low)
        sand = sizzle(hp(cut('Red_Library_Footsteps_3/R11-13', d, .2), 500), -10)
        out.append(yard(fade(mix((level(foot), 0), (level(sand), grit_, .006)), .001, .08), -27))
    return out
@recipe
def step_orrek(): return feet('Red_Library_Footsteps_2/R10-53', 6, .4, 1, -8)
@recipe
def step_holgrun(): return [mix(x, (level(gear_bit(i)), -19 - 16)) for i, x in enumerate(feet('Red_Library_Footsteps_2/R10-49', 6, .4, 6, -10, .85, .3))]
@recipe
def step_strafe(): return feet(BOOTS, 6, .4, 0, -7)
@recipe
def step_grudge(): return feet('Red_Library_Footsteps_3/R11-14', 6, .4, 3, -7, .95)
@recipe
def gear_orrek(): return [yard(air(hp(cut('SSE_Library_CHAINS/CHAIN', t, .3), 900), -14), -26) for t in (1.51, 3.86, 8.53)]


# ---- Tack: old workshop guns, planks and nails -----------------------------------------------------------------------------------
def shot(body, at, by, crackle, crack_by, last, low, heat=1.7):
    """A small gun: a real shot, the snap of another one on top, a little push below. It is over after `last` seconds."""
    x = shape(squash(pitch(cut(body, at, last * 1.3 * by, start=.0005, end=last * .7), by), .35), .012, last)
    snap_ = shape(squash(pitch(cut('fs/136399', crackle, last * crack_by, start=.0005, end=last * .6), crack_by), .4), .01, last * .8)
    push = shape(lp(cut(XP + 'EXPLReal_Hand', .03, .2, start=.001, end=.12), low), .02, .2)
    return drive(mix((level(sizzle(hp(x, 90), -10)), 0), (level(sizzle(snap_, -14)), -3), (level(push), -7)), heat)
@recipe
def brad_shot():                            # a light, dry pistol
    return [yard(shot(b, t, by, c, 1.25, .34, 230), -21) for b, t, by, c in ((GN + 'R12-23', .72, 1.12, .06), (SG + 'GUNRif_Very', .02, 1.0, 4.62), (GN + 'R12-23', 1.48, 1.16, 10.15), (SG + 'GUNRif_Very', 2.07, 1.05, 14.77), (GN + 'R12-23', 6.79, 1.12, 19.64))]
@recipe
def longspan_shot():                        # a long rifle: rounder and deeper than Strafe's
    return [shot(b, t, by, c, .84, .46, 170) for b, t, by, c in ((SG + 'GUNRif_30', .11, 1.0, 4.62), (SG + 'GUNRif_30', 3.18, 1.02, 14.77), (SG + 'GUNRif_30', 6.32, .98, 21.66), (SG + 'GUNRif_Browning', .01, 1.0, 24.12), (SG + 'GUNRif_30', 3.18, .96, 26.33))]
@recipe
def stitcher_shot():                        # small and quick, up to eleven a second, with its own clatter
    out = []
    for i, t in enumerate(pick(SG + 'GUNAuto_Tommy', 6, .09)):
        clack = shape(cut(SG + 'GUNMech_38', (1.84, 9.93, 20.0, 26.14, 28.70, 34.14)[i], .09, start=.0005), .01, .1)
        out.append(mix(shot(SG + 'GUNAuto_Tommy', t, 1.12, (.06, 4.62, 10.15, 14.77, 19.64, 21.66)[i], 1.4, .2, 260, 1.5), (level(clack), -9, .02)))
    return out
@recipe
def wrecker_fire():                         # a thump in the tube, then the hiss of the shell. Stereo
    out = []
    for a, b in ((1.02, 1.35), (10.34, 11.03)):
        thump = bite(bell(shape(cut(SG + 'GUNArtl_Mortar', a, 1.0, start=.0005, end=.6), .06, .9), 90, 5), 6, .02)
        tube = squash(pitch(cut(SG + 'GUNMisc-TEAR', .02, .6, start=.0005, end=.4), .8), .3)
        hiss = sizzle(hp(shape(cut(SG + 'GUNArtl_Bazooka shooting', b, 1.4, start=.001, end=.8), .1, 1.4), 200), -8)
        out.append(yard(drive(mix((level(thump), 0), (level(tube), -1), (level(hiss), -5, .015)), 1.8), -13, 1.2, .55, True))
    return out
def small(i, by): return hp(pitch(cut(SG + 'GUNMisc-FLARE', (2.67, 5.04, 9.6)[i % 3], .3 * by, end=.15 * by), by), 700)
@recipe
def nail_spray():                           # nails and splinters come down on the stone
    out = []
    for k in range(3):
        r = np.random.default_rng(40 + k)
        bits = [(level(air(small(i, r.uniform(.5, .95)), -14)), -4 - r.uniform(0, 12) - 10 * t, t) for i, t in enumerate(np.sort(r.uniform(.0, .75, 17)))]
        wood = sizzle(hp(cut(F4 + 'R27-08', (9.68, 12.91, 6.30)[k], .5), 250), -11)
        out.append(yard(mix(*bits, (level(wood), 0), (level(chop(k, .3, .8)), -2, .04)), -17))
    return out
@recipe
def roll():                                 # a shoulder on the ground, cloth, gravel, up again
    out = []
    for c, g, b in ((2.2, 0, 1.42), (7.6, 1, 1.42), (.4, 2, 1.42)):
        cloth = sizzle(hp(peak_at(F3 + 'R26-10', c, .5, .12), 170), -13)
        gravel = sizzle(hp(cut('Red_Library_Footsteps_1/R10-10', scuffs()[g], .45, start=.03, end=.3), 260), -11)
        body = bell(lp(cut(FT + 'R09-79', b, .35), 1500), 95, 4)
        out.append(yard(mix((level(cloth), 0), (level(gravel), -3, .1), (level(body), -4, .13), (level(whoosh('R26-29', 14.6 + 2.1 * g, .8, .1, .45, -12)), -4)), -25))
    return out


KNOCKS, CHOPS = (1.83, 4.04, 6.34, 8.91), (3.89, 5.46, 7.73, 11.39, 12.96, 15.23, 18.89, 22.73, 26.39, 27.96, 33.90)
def knock(i, by=1.0): return bite(sizzle(pitch(cut('Red_Library_Foley_Props_1/R12-47', KNOCKS[i % 4], .28 * by, start=.001, end=.18 * by), by), -13), 4)
def chop(i, length=.2, by=1.0): return sizzle(pitch(cut(F2 + 'R22-30', CHOPS[i % 11], length * by, start=.001, end=length * by * .6), by), -12)
@recipe
def build_timber():                         # planks slam together, two quick blows of the hammer
    out = []
    for i, (a, b, c) in enumerate(((0, .13, .25), (2, .12, .23), (4, .14, .27))):
        plank = bell(lp(cut('SSE_Library_WOOD/WOODImpt_Wooden object', .03, .4), 5000), 170, 4)
        out.append(yard(mix((level(plank), 0), (level(chop(a, .2, .8)), -3), (level(knock(i)), -1, b), (level(knock(i + 1, 1.05)), -2, c)), -21))
    return out
@recipe
def build_stone():                          # one block grinds onto another
    out = []
    for a, b, g in ((2.65, 24.03, .3), (4.54, 27.91, 5.2), (6.67, 3.42, 9.4)):
        block = bell(pitch(cut(RK + 'ROCK', a, .5), .8), 120, 4)
        grind = sizzle(hp(cut('Red_Library_Foley_Props_1/R10-52', g, .4, start=.05, end=.2), 200), -13)
        chips = sizzle(hp(cut(F4 + 'R26-22', b, .4), 300), -9)
        out.append(yard(mix((level(block), 0, .1), (level(grind), -6), (level(chips), -9, .13)), -19))
    return out
ANVIL, PLATE = (6.25, 7.84, 10.48, 13.10, 14.66, 18.59, 21.16), (.03, 2.23, 3.93)
def anvil(i, length=.5, by=1.0): return hp(pitch(cut(ME + 'METLImpt_Blacksmith', ANVIL[i % 7], length * by, start=.001, end=length * by * .7), by), 200)
@recipe
def build_steel():                          # a plate drops into place and is struck home
    return [yard(mix((level(lp(bell(cut(ME + 'METLCrsh', PLATE[i], .5, end=.35), 130, 4), 7000)), 0), (level(anvil(i, .4, .8)), -7, .15), (level(anvil(i + 2, .4, .85)), -8, .28)), -20) for i in range(3)]
@recipe
def struck_timber():                        # a bullet goes into the planks
    return [yard(mix((level(bite(chop(i, .16, 1.05), 5)), 0), (level(sizzle(hp(cut(F4 + 'R27-08', s, .14), 700), -10)), -7)), -23) for i, s in ((1, 6.30), (3, 9.68), (5, 12.91), (7, 3.27), (9, 15.79))]
@recipe
def struck_steel():                         # and against a plate
    return [yard(mix((level(bite(air(hp(shape(pitch(cut(ME + 'METLImpt_Metal hits', t, .4 * by, start=.0005, end=.25), by), .02, .55), 180), -13), 4)), 0), (level(shape(anvil(i, .3, .7), .01, .4)), -6), (level(lp(cut(RK + 'ROCK', 2.65, .12), 1500)), -6)), -20)
            for i, (t, by) in enumerate(((.58, .9), (5.15, .95), (12.82, .9), (15.31, .85), (10.42, .92)))]
@recipe
def break_timber():                         # the planks give way
    out = []
    for a, s, w in ((4.95, 12.91, 0), (11.04, 9.68, 3), (24.17, 6.30, 6)):
        smash = sizzle(bell(cut(F2 + 'R22-32', a, .9, start=.001), 130, 3), -11)
        out.append(yard(mix((level(smash), 0), (level(snap(s, 'R27-08', .4, .85)), -2), (level(chop(w, .3, .7)), -4, .09), (level(chop(w + 1, .25, .9)), -9, .3)), -18))
    return out
@recipe
def break_stone():
    return [yard(mix((level(bite(bell(cut(RK + 'ROCK', a, .7), 100, 4), 5)), 0), (level(sizzle(part(ND + 'NATDAval_Rocks', b, 1.3, .01, .7), -11)), -4, .05)), -18) for a, b in ((2.65, .4), (4.54, 11.3), (6.67, 14.2))]
@recipe
def break_steel():
    return [yard(mix((level(bite(cut(ME + 'METLCrsh', a, .9, end=.6), 4)), 0), (level(air(hp(cut(ME + 'METLImpt_Metal objects', .68, 1.6, end=.9), 200), -15)), -5, .1), (level(lp(part(ME + 'METLMvmt-GIRDERS', b, .5, .03, .3), 3500)), -8)), -17) for a, b in ((.03, 28.43), (3.93, 12.4))]
# ---- what stands in the arena ------------------------------------------------------------------------------------------------------
@recipe
def wall_falls():                           # a crack through the stone, then the wall comes down in blocks and scree
    out = []
    for i, (a, b, c) in enumerate(((2.64, .4, 3.61), (4.54, 11.3, 11.4), (6.66, 14.2, 7.5))):
        crack_ = bite(sizzle(cut(F4 + 'R26-22', c, .6), -10), 5)
        scree = sizzle(part(ND + 'NATDAval_Rocks', b, 2.3, .05, 1.2), -12)
        blocks = [(rock((6.66, 2.64, 4.54)[(i + k) % 3], by, .5, 2800), v, t) for k, (by, v, t) in enumerate(((.7, -2, .22), (.85, -4, .41), (.62, -5, .66), (1.0, -9, .93)))]
        out.append(yard(drive(mix((rock(a, .62), 0), (level(crack_), -3), (level(scree), -5, .10), *blocks), 1.5), -17, 1.0, .55))
    return out
@recipe
def wall_cracks():                          # it holds, but chips come off
    return [yard(mix((rock(a, 1.05, .35, 5000), 0), (level(sizzle(cut(F4 + 'R26-22', c, .35), -10)), -5), (level(sizzle(cut(DEBRIS, d, .8, end=.5), -11)), -9, .07)), -20) for a, c, d in ((4.54, 24.03, 5.92), (2.64, 7.5, 23.73), (6.66, 3.61, 24.77))]
@recipe
def timber_falls():                         # a beam gives way and the rest lands on the floor
    out = []
    for a, s, w in ((4.95, 12.91, 0), (11.04, 9.68, 3), (24.17, 6.30, 6)):
        smash = sizzle(bell(pitch(cut(F2 + 'R22-32', a, .9, start=.001), .8), 110, 4), -11)
        out.append(yard(mix((level(snap(s, 'R27-08', .5, .7)), 0), (level(smash), -1, .06), (level(chop(w, .3, .6)), -4, .30), (level(chop(w + 1, .3, .75)), -7, .47), (level(chop(w + 2, .25, .95)), -11, .66)), -18, .9))
    return out
@recipe
def bones_fall():                           # dry and hollow
    t = pick(F4 + 'R27-09', 5, .4)
    return [yard(mix((level(bite(cut(F4 + 'R27-09', t[i], .4), 4)), 0), (level(pitch(cut(F4 + 'R27-09', t[i + 1], .4), .85)), -3, .11), (level(cut(F4 + 'R27-09', t[i + 2], .3)), -6, .27),
                     (level(sizzle(cut(DEBRIS, (5.92, 23.73, 24.77)[i], 1.1, end=.7), -10)), -7, .08), (rock(2.64, 1.2, .3), -9, .2)), -19) for i in range(3)]
@recipe
def trap_set():                             # iron put on the ground, a spring drawn until it catches
    out = []
    for a, r, c in ((4.0, 17.38, 9.93), (6.13, 3.08, 20.0)):
        table = bell(lp(cut(F2 + 'R19-09', a, .3), 3000), 140, 3)
        ratchet = pitch(quiet(part(SG + 'GUNMech_Pistol', r, .3, .01, .05)), .62)
        out.append(yard(mix((level(table), -2), (level(ratchet), -4, .05), (level(anvil(int(a), .18, 1.1)), -12, .01), (click(SG + 'GUNMech_38', c, .12), -14, .46)), -24))
    return out
@recipe
def spikes_up():                            # iron teeth jump out of the floor
    out = []
    for m, s in ((4.56, .7), (24.07, 6.27)):
        steel = air(hp(cut(SW + 'R26-32', s, .35), 900), -11)
        out.append(yard(drive(mix((level(bite(hp(cut(WP + 'WEAPArmr', m, .35), 150), 6)), 0), (level(steel), -5, .01), (level(anvil(int(m), .4, 1.2)), -7), (level(bell(lp(cut(ME + 'METLCrsh', 2.23, .2), 900), 120, 4)), -4)), 1.5), -20))
    return out
@recipe
def spring_up():                            # a leaf of steel lets go and hums
    return [yard(mix((level(bite(cut(WP + 'WEAPBow', b, .4), 5)), 0), (level(air(shape(pitch(cut(WP + 'WEAPSwrd_Machete', .17, 1.2 * by, end=.8), by), .05, .9), -14)), -3, .01), (level(whoosh('R26-31', w, 1.0, .12, .5)), -4, .02)), -21) for b, by, w in ((5.13, 1.35, 3.9), (8.85, 1.5, 9.85))]
@recipe
def tin_down():                             # a tin box full of things is set down
    return [yard(mix((level(bell(lp(cut(ME + 'METLImpt_Metal barrel', a, .3, end=.2), 4000), 180, 3)), 0), (level(air(hp(part('Red_Library_Foley_Props_1/R15-81', .62, .5, .01, .3), 500), -14)), -11, .03)), -22) for a in (.15, 4.14)]
@recipe
def tin_open():                             # latch, lid, and what is inside
    out = []
    for l, h, c in ((5.58, 4.56, .70), (7.13, 26.11, 1.1)):
        lid = hp(cut(WP + 'WEAPArmr', h, .5, end=.3), 180)
        out.append(yard(mix((click('SSE_Library_MECHANICAL/MECHLock', l, .3), 0), (level(lid), -12, .2), (level(air(hp(part('Red_Library_Foley_Props_1/R15-81', c, .8, .02, .5), 500), -14)), -18, .3)), -21))
    return out
@recipe
def loot_take():                            # something heavy goes into a canvas bag
    return [yard(mix((level(sizzle(hp(cut('Red_Library_Foley_Props_1/R17-26', a, .35, start=.01, end=.2), 150), -13)), 0), (level(gear_bit(i)), -9, .05)), -26) for i, a in enumerate((3.0, 11.0, 22.0))]
@recipe
def tool_pick():                            # a plan of the next piece: wood in the hand
    return [yard(mix((level(chop(i, .09, 1.5)), 0), (level(sizzle(hp(cut(F3 + 'R26-10', c, .18), 400), -14)), -10)), -27) for i, c in ((2, 3.81), (6, 9.04), (8, 10.42))]
@recipe
def bottle():                               # the cork, then a few swallows
    out = []
    for c, g in ((1.66, 1.99), (8.71, 1.51)):
        cork = bite(cut(F5 + 'R30-41', c, .2), 4)
        gulps = [(level(lp(bell(pitch(cut(F5 + 'R30-23', t, .24), by), 380, 5), 2600)), -5 - i, .34 + .21 * i) for i, (t, by) in enumerate(((g, .8), (10.61, .72), (g, .76)))]
        out.append(yard(mix((level(cork), 0), *gulps), -27))
    return out
@recipe
def bandage():                              # cloth is torn, wound and pulled tight
    out = []
    for r, c in ((7.53, 11.6), (9.87, 12.0)):
        tear = sizzle(hp(pitch(cut('Red_Library_Foley_Props_4/R20-12', r, .4, start=.01), .75), 200), -12)
        wraps = [(level(sizzle(hp(cut(F2 + 'R21-42', c + 1.3 * i, .26, start=.03, end=.15), 250), -13)), -6 - 2 * (i % 2), .5 + .2 * i) for i in range(3)]
        out.append(yard(mix((level(tear), 0), *wraps), -27))
    return out
@recipe
def smoke_hiss():                           # the can empties. Stereo
    burst = [shape(sizzle(hp(part('SSE_Library_AIR/AIRBrst_Carbon dioxide fire extinguisher; long', 1.09 + d, 3.2, .01, 1.8), 400), -10), .15, 2.5) for d in (0, .21)]
    steam = [shape(hp(part('Red_Library_Air_Industry/R17-34', t, 3.2, .03, 1.8), 500), .9, 6) for t in (3.0, 9.0)]
    return [np.stack([mix((level(b), -2), (level(s), -1)) for b, s in zip(burst, steam)], 1)]
@recipe
def mag_out(): return [yard(mix(click(SG + 'GUNMech_38', a, .14), (level(sizzle(hp(cut(SG + 'GUNMech_Slide', 1.61, .14), 400), -14)), -24, .05)), -26) for a in (1.84, 9.93)]
@recipe
def mag_in(): return [yard(click(SG + 'GUNMech_Loading a clip', t, .26), -26) for t in (1.35, 5.8)]
@recipe
def slide_back(): return [yard(click(SG + 'GUNMech_Slide', t, .4), -26) for t in (5.25, 7.16)]
@recipe
def shell_in():                             # a fat shell slides into the tube
    return [yard(mix((level(air(hp(pitch(cut(ME + 'METLFric', t, .3, start=.03, end=.12), .9), 200), -14)), -5), (level(lp(cut(ME + 'METLImpt_Metal barrel', 1.42, .2), 2200)), 0, .24)), -24) for t in (.61, 3.04)]
@recipe
def step_tack(): return [mix(x, (level(gear_bit(i)), -19 - 17)) for i, x in enumerate(feet('Red_Library_Footsteps_4/R27-45', 6, .3, 2, -8, .95))]
@recipe
def tack_hurt(): return [yard(voice(V2 + 'R27-23', t, d, 1.05), -25) for t, d in ((35.05, .37), (43.72, .4), (48.84, .43), (100.45, .55))]
@recipe
def tack_death(): return [yard(voice(V1 + 'R21-11', 7.92, .95, 1.03), -19), yard(voice(V1 + 'R21-11', 5.09, 1.0, 1.0), -19)]


# ---- Hask, and the wolf he turns into --------------------------------------------------------------------------------------------
WG, WB, WT = CR + 'CREAHmn-WEREWOLF_Werewolf growls', CR + 'CREAHmn-WEREWOLF_Werewolf; heavy', CR + 'CREAHmn-WEREWOLF_Tired'
@recipe
def night_shot():                           # an old heavy pistol, alone in the dark. Stereo
    return [yard(shot(b, t, by, c, .96, .5, 190), -12, 1.0, .4, True) for b, t, by, c in ((GN + 'R12-23', .72, .88, .06), (GN + 'R12-23', 1.48, .9, 10.15), (GN + 'R12-23', 6.79, .88, 19.64), (GN + 'R12-23', 1.48, .86, 24.12))]
SWISH = (6.75, 8.31, 11.32, 13.71, 16.14, 20.09, 36.20)
def claws(i, by, when=.10, length=.42):
    """Four nails through the air, one after the other."""
    nails = [(level(pitch(peak_at(WP + 'WEAPWhip_Whip swishes; several', SWISH[(i + k) % 7], .3 * by, when * by, .3), by * (1 + .06 * k))), -3 * abs(k - 1), .016 * k) for k in range(3)]
    return mix((level(whoosh('R26-29', (5.5, 7.0, 8.9, 10.65, 12.55)[i % 5], .8, when, length, -8)), 0), *[(sizzle(hp(x, 180), -9), g - 5, t) for x, g, t in nails])
@recipe
def swing_claw(): return [yard(claws(i, .85), -24) for i in range(4)]                                        # the nails pass 0.10 s in
def ripped(i, by=1.0): return sizzle(hp(pitch(cut(F4 + 'R20-12', (7.53, 9.87, 1.46)[i % 3], .22 * by, start=.001, end=.12), by), 250), -12)
@recipe
def hit_claw():                             # flesh, and cloth torn in stripes
    out = []
    for i, (a, b) in enumerate(((3.85, 3.04), (7.55, 4.93), (11.95, 5.74), (16.5, 6.83))):
        out.append(yard(drive(mix((flesh('R26-30', a, 'R15-20', b, 2, -5, i), 0), (level(ripped(i, .8)), -7, .008), (level(ripped(i + 1, .7)), -10, .035), (level(sizzle(cut(SW + 'R27-07', (4.32, 9.45, 16.69, 23.02)[i], .3), -12)), -8, .01)), 1.4), -23))
    return out
@recipe
def camera_set():                           # a strap round a post, a latch
    return [yard(mix((level(sizzle(hp(cut(F4 + 'R26-20', a, .35, start=.02), 200), -13)), -3), (level(lp(cut(F2 + 'R19-09', b, .2), 2500)), 0, .16), (click(SG + 'GUNMech_38', c, .12), -11, .3)), -26) for a, b, c in ((3.8, 11.10, 28.70), (5.6, 7.71, 34.14))]
@recipe
def shutter():                              # the shutter, the bulb burns out
    out = []
    for a, m in ((.21, 3.90), (13.85, 10.61)):
        bulb = shape(sizzle(hp(cut('Red_Library_Foley_Props_1/R16-13', m, .5, start=.0005, end=.3), 900), -8), .03, .55)
        out.append(yard(mix((click(GN + 'R12-26', a, .16, -10), 0), (level(bulb), -13, .02), (click(GN + 'R12-26', a, .12, -10), -7, .15)), -21))
    return out
@recipe
def remote():                               # a switch in his hand
    return [yard(mix(click('SSE_Library_MECHANICAL/MECHSwtch', a, .1), (click('SSE_Library_MECHANICAL/MECHSwtch', b, .1), -2, .12)), -27) for a, b in ((1.55, 3.83), (2.28, 4.45))]
@recipe
def turn_hush():                            # bones move, cloth tears, a man's breath becomes a growl. 1.1 s
    out = []
    for s, g in ((0, 6.30), (1, 1.33)):
        bones = [(level(snap(t, 'R27-08', .28, .72)), -2 - 2 * (k % 2), at) for k, (t, at) in enumerate(zip(((6.30, 9.68, 12.91, 3.27), (12.91, 6.30, 15.79, 9.68))[s], (.12, .36, .62, .86)))]
        breath = level(voice(V1 + 'R15-34', (11.44, 5.72)[s], .6, .85))
        growl = level(air(hp(pitch(cut(WB if s == 0 else WG, g, 1.0, start=.5, end=.1), .88), 70), -14, 700, 2300))
        out.append(yard(drive(mix(*bones, (level(crack(1.37, 'R27-09', .5, .7)), -5, .05), (breath, -4), (growl, 0, .30), (level(ripped(s, .6)), -9, .5), (level(ripped(s + 1, .55)), -9, .78)), 1.3), -20))
    return out
def wolf(name, at, length, by=.9, start=.02): return air(hp(bell(quiet(pitch(cut(name, at, length * by, start=start, end=length * .4), by), 8), 150, 3), 60), -15, 700, 2300)
@recipe
def wolf_roar():                            # it stands there. Stereo
    out = []
    for a, b in ((1.33, 9.52), (22.96, 93.84)):
        beast = level(orc(CR + 'CREAMnstr_Monster Growls', b, 1.5, .84))
        out.append(yard(drive(mix((level(wolf(WG, a, 2.1, .86)), 0), (beast, -4, .03), (level(wolf(WB, 6.30, 1.0, .8)), -7, .1)), 1.3), -14, 1.3, .5, True))
    return out
@recipe
def wolf_growl(): return [yard(wolf(n_, t, d, .92), -24) for n_, t, d in ((WB, 6.30, .8), (WG, 1.33, .7), (WG, 22.96, .75))]
@recipe
def wolf_leap():
    out = []
    for w, c, g in ((3.9, 7.6, (WG, 1.33)), (17.7, 2.2, (WG, 22.96))):
        fur = lp(sizzle(hp(peak_at(F3 + 'R26-10', c, .5, .1), 100), -14), 3500)
        out.append(yard(mix((level(whoosh('R26-31', w, .74, .14, .62)), 0), (level(fur), -4), (level(wolf(*g, .7, .98)), -2)), -22))
    return out
def scratch(i): return sizzle(hp(cut(F4 + 'R26-22', (3.42, 24.03, 27.91, 7.49)[i % 4], .3, end=.2), 900), -8)
@recipe
def wolf_land():                            # half a ton of wolf. Stereo
    out = []
    for a, b, d in ((2.65, 3.04, 1.0), (6.67, 5.74, 12.0)):
        body = bite(bell(lp(cut(FT + 'R15-20', b, .45), 1300), 62, 6), 6, .02)
        thud = bell(lp(cut(FT + 'R09-79', 1.42, .5), 900), 70, 5)
        stone = bite(sizzle(cut(RK + 'ROCK', a, .6, start=.001), -10), 4)
        debris = sizzle(part('SSE_Library_DIRT_SAND/DIRTMvmt', d + 5, 1.2, .1, .8), -13)
        out.append(yard(drive(mix((level(body), 0), (level(thud), 0), (level(stone), -4), (level(scratch(int(d))), -8, .03), (level(debris), -13, .1)), 1.5), -16, 1.0, .5, True))
    return out
@recipe
def wolf_slip():                            # fur and air, one scratch on the stone
    return [yard(mix((level(lp(whoosh('R26-29', w, .72, .09, .4, -14), 5000)), 0), (level(lp(hp(peak_at(F3 + 'R26-10', c, .4, .08), 140), 4000)), -3), (level(scratch(i)), -13)), -26) for i, (w, c) in enumerate(((14.6, 2.2), (16.8, 7.6), (18.8, .4)))]
@recipe
def wolf_sniff():                           # it draws the air in twice, then listens
    return [yard(mix((level(wolf(WT, a, .42, 1.12, .06)), -3), (level(wolf(WT, b, .7, 1.0, .08)), 0, .36)), -24) for a, b in ((30.8, 72.1), (70.7, 30.8))]
def glide(x, start, end, up, down):
    """Bends the pitch: from `start` up to 1 within `up` seconds, and down to `end` within the last `down` seconds."""
    t = np.arange(len(x)) / RATE; last = t[-1]
    by = 1 - (1 - start) * np.exp(-3 * t / up) - (1 - end) * np.clip((t - last + down) / down, 0, 1) ** 1.6
    at = np.cumsum(by); at = at[at < len(x) - 2]
    return np.interp(at, np.arange(len(x)), x)
@recipe
def wolf_howl():                            # real wolves in Yellowstone; the shout is full after half a second. Stereo
    low = fade(glide(pitch(source('fs/500646')[n(29.5):n(31.4)], .5), .7, .7, .8, 1.6), .15, 1.3)
    return [yard(hp(mix((level(fade(glide(source(name)[n(a):n(a + d)], .7, .7, .8, 1.6), .1, 1.0)), 0), (level(low), -15, .05)), 120), -13, 2.2, .45, True)
            for name, a, d in (('fs/519592', 28.65, 4.3), ('fs/519592', 20.0, 3.9), ('fs/500646', 11.8, 4.2))]
@recipe
def step_hush():                            # a wide soft paw and its nails
    out = []
    for i, t in enumerate(pick('Red_Library_Footsteps_2/R10-48', 6, .15)):
        paw = lp(bell(pitch(cut('Red_Library_Footsteps_2/R10-48', t, .24 * .75), .75), 95, 5), 1600)
        nails = [(level(hp(cut(F4 + 'R26-22', (7.49, 11.39, 19.05)[(i + k) % 3], .05), 1800)), -15 - 2 * k, .012 + .017 * k) for k in range(3)]
        out.append(yard(mix((level(paw), 0), *nails), -27))
    return out
@recipe
def hush_hurt(): return [yard(wolf(m, t, d, by), -24) for m, t, d, by in ((WT, 41.09, .7, .95), (WG, 28.78, .65, .92), (WG, 1.33, .55, 1.12), (WG, 22.96, .55, 1.15), (WB, 29.94, .7, .95))]
@recipe
def hush_death(): return [yard(wolf(WT, t, d, .86), -18) for t, d in ((58.11, 2.2), (52.77, 2.1))]
@recipe
def hask_pant():                            # he is a man again, on his knees
    return [yard(hp(quiet(part(WT, t, 1.6, .05, .6)), 150), -25) for t in (42.39, 48.87)]
@recipe
def step_hask(): return feet('Red_Library_Footsteps_3/R11-13', 6, .3, 1, -8, .97)
@recipe
def hask_hurt(): return [yard(voice(V2 + 'R26-08', t, d, .97), -25) for t, d in ((104.55, .6), (110.10, .6), (117.67, .6), (58.27, .42), (42.18, .6))]
@recipe
def hask_death(): return [yard(voice(V2 + 'R26-08', t, d, .94), -19) for t, d in ((60.98, 1.27), (32.05, 1.2))]


# ---- Orsin: cards of heavy paper, traps of iron -----------------------------------------------------------------------------------
PG = F2 + 'R17-54'                          # pages
def flick(at, length=.18, by=1.0): return sizzle(hp(pitch(cut(PG, at, length * by, start=.001, end=length * by * .6), by), 350), -10)
def slap(by, length=.32): return sizzle(pitch(cut('Red_Library_Foley_Props_1/R15-04', .98, length * by, start=.001, end=length * by * .7), by), -11)      # a newspaper on a table
@recipe
def card_throw():                           # flicked off the fingers, it cuts the air; leaves the hand 0.06 s in
    out = []
    for i, t in enumerate((3.27, 8.47, 10.79, 13.20)):
        swish = pitch(peak_at(WP + 'WEAPWhip_Whip swishes; several', SWISH[i + 2], .34, .09, .3), 1.45)
        out.append(yard(mix((level(bite(flick(t, .16, 1.15), 5)), 0, .03), (level(sizzle(hp(swish, 400), -9)), -2), (level(whoosh('R26-29', (5.5, 7.0, 8.9, 10.65)[i], 1.3, .07, .24)), -6)), -26))
    return out
@recipe
def card_hit():                             # an edge of stiff paper, a small cut
    return [yard(mix((level(bite(slap(1.15, .2), 5)), 0), (smack(i), -3), (level(sizzle(hp(cut(SW + 'R26-30', b, .2), 500), -11)), -5), (level(lp(cut(FT + 'R15-14', a, .15), 900)), -4)), -25)
            for i, (a, b) in enumerate(zip(softs(4), (3.85, 7.55, 11.95, 16.5)))]
@recipe
def card_wall():                            # it sticks in the joint and shivers
    out = []
    for i, (a, t) in enumerate(((3.89, 3.27), (7.73, 13.20), (12.96, 10.79))):
        shiver = flick(t, .3, .9); shiver = shiver * (.75 + .25 * np.sin(2 * np.pi * 23 * np.arange(len(shiver)) / RATE))
        out.append(yard(mix((level(bite(chop(i * 2, .1, 1.35), 4)), 0), (level(shiver), -7, .02)), -22))
    return out
@recipe
def giant_card():                           # a card as big as a door comes down flat. Stereo
    out = []
    for r, b in ((.36, 3.04), (4.24, 5.74)):
        board = bite(bell(shape(cut('SSE_Library_WOOD/WOODImpt_Battering ram hits', r, .9, start=.001, end=.6), .08, 1.1), 90, 4), 5, .02)
        paper = slap(.55, .6)
        dust = sizzle(part('SSE_Library_DIRT_SAND/DIRTMvmt', 5.5 + r, 1.2, .1, .9), -12)
        gust = shape(lp(cut(SF + 'FIREWhsh', .25, .7, start=.01, end=.4), 700), .1, 1.0)
        out.append(yard(drive(mix((level(board), 0), (level(paper), 0), (level(gust), -6, .03), (level(dust), -14, .1), (smack(int(b)), -5)), 1.5), -15, 1.1, .5, True))
    return out
@recipe
def coat_leap():                            # the long coat opens
    out = []
    for i, (t, w) in enumerate(((8.34, 14.6), (12.58, 16.8), (4.44, 18.8))):
        coat = lp(sizzle(hp(peak_at(F3 + 'R24-18', t, .5, .12, .5), 130), -13), 6000)
        flap = sizzle(hp(peak_at(F5 + 'R27-32', 4.0 + 5 * i, .5, .12, .4), 160), -13)
        out.append(yard(mix((level(coat), -5), (level(flap), 0, .05), (level(whoosh('R26-29', w, .8, .1, .45, -11)), -1)), -25))
    return out
@recipe
def card_draw():                            # out of the sleeve
    return [yard(mix((level(flick(a, .22, 1.0)), 0), (level(flick(b, .12, 1.3)), -5, .10)), -27) for a, b in ((9.12, 3.27), (13.20, 8.47), (10.79, 13.20))]
@recipe
def card_play():                            # laid down hard; something wakes under it
    out = []
    for i, (t, g) in enumerate(((3.27, .19), (8.47, 5.67), (10.79, 12.75))):
        breath = lp(pitch(part(CR + 'CREAMisc-TREE', g, .8, .12, .5), .8), 700)
        gust = shape(lp(cut(SF + 'FIREWhsh', .25, .6, start=.02, end=.4), 1100), .1, .8)
        out.append(yard(mix((level(bite(slap(.85, .3), 6)), 0), (level(flick(t, .2, .9)), -4, .01), (level(bell(lp(cut(F2 + 'R19-09', 23.96, .3), 900), 110, 4)), -2), (level(breath), -9, .06), (level(gust), -8, .02)), -18))
    return out
@recipe
def card_set():                             # face down, and under it iron is wound tight
    return [yard(mix((level(slap(1.0, .2)), 0), (level(lp(cut(F2 + 'R19-09', a, .2), 1500)), -3), (level(pitch(quiet(part(SG + 'GUNMech_Pistol', r, .28, .01, .06)), .55)), -8, .10), (level(air(hp(cut('SSE_Library_CHAINS/CHAIN', c, .3), 700), -14)), -13, .16)), -22) for a, r, c in ((4.0, 17.38, 1.51), (6.13, 3.08, 3.86))]
@recipe
def boss_call():                            # wind and a gong that swells for 1.15 s. Stereo
    out = []
    for a in (15.0, 13.2):
        swell = fade(source('Red_Library_Music/R05-03')[n(a):n(a + 1.2)], .3, .06); swell = swell * np.linspace(.12, 1, len(swell)) ** 1.5
        dark = fade(source('SSE_Library_DESIGNED/DSGNRmbl_Low')[n(a - 8):n(a - 6.75)], .6, .08)
        out.append(yard(mix((level(lp(swell, 6000)), 0), (level(dark), -4)), -14, 1.2, .5, True))
    return out
@recipe
def boss_card():                            # and the card strikes the ground. Stereo
    out = []
    for r, c in ((14.19, 10.15), (16.63, 14.77)):
        door = bite(bell(cut('SSE_Library_WOOD/WOODImpt_Battering ram hits', r, 1.0, start=.001, end=.6), 70, 5), 6, .02)
        boom = shape(lp(cut(XP + 'EXPLReal_Heavy', .03, 1.6, start=.001, end=1.0), 260), .1, 1.8)
        gong_ = fade(source('Red_Library_Music/R05-02')[n(.27):n(2.4)], .002, 1.6)
        out.append(yard(drive(mix((level(door), 0), (level(boom), -3), (level(slap(.5, .6)), -2), (level(pitch(gong_, .8)), -13)), 1.5), -13, 1.6, .5, True))
    return out
@recipe
def crumble():                              # a creature falls back into chips and dust
    out = []
    for a, s_, t in ((.4, 5.58, 1.37), (11.4, 13.88, 4.9), (14.2, 3.6, 1.9)):
        stones = sizzle(hp(part(ND + 'NATDAval_Rocks', a, 1.0, .01, .7), 160), -12)
        out.append(yard(mix((level(stones), 0), (level(crack(t, 'R27-09', .5, .8)), -3), (level(sizzle(hp(cut(F5 + 'R27-14', s_, .5), 200), -12)), -5, .12), (level(sizzle(part('SSE_Library_DIRT_SAND/DIRTMvmt', 5 + a % 5, 1.3, .2, .9), -11)), -9, .15)), -20))
    return out
@recipe
def trap_wakes():                           # iron stirs under the card
    return [yard(mix((level(pitch(click(SG + 'GUNMech_38', c, .14), .7)), 0), (level(air(hp(cut('SSE_Library_CHAINS/CHAIN', t, .35), 500), -14)), -5, .02)), -23) for c, t in ((9.93, 8.53), (26.14, 1.51))]
@recipe
def jaw_snap():                             # an iron trap as wide as a man
    out = []
    for h, a, p in ((13.45, 1, .03), (35.77, 4, 3.93)):
        iron = bite(bell(pitch(cut(WP + 'WEAPArmr', h, .5, start=.0005, end=.35), .82), 200, 3), 7)
        out.append(yard(drive(mix((level(iron), 0), (level(anvil(a, .7, .62)), -6), (level(lp(cut(ME + 'METLCrsh', p, .4), 1400)), -2), (level(snap(12.91, 'R27-08', .3, .8)), -9, .01), (level(air(hp(cut('SSE_Library_CHAINS/CHAIN', 3.86, .5), 500), -14)), -15, .1)), 1.7), -18))
    return out
@recipe
def chain_drop():                           # a blade on a chain comes down; 0.5 s
    return [yard(mix((level(air(hp(part(F4 + 'R26-19', t, .55, .02, .08), 300), -14)), 0), (level(whoosh('R26-31', w, .8, .40, .6)), -3)), -22) for t, w in ((first(F4 + 'R26-19') / RATE + .2, 3.9), (first(F4 + 'R26-19') / RATE + 1.6, 9.85))]
@recipe
def verdict():                              # the trapdoor of a gallows and an axe in the wood. Stereo
    out = []
    for name, t, a in (('1', .71, .36), ('2', .12, 7.08)):
        fall = bite(cut('SSE_Library_WOOD/WOODImpt_Gallows trap being sprung ' + name, t, 1.1, start=.001, end=.7), 5)
        axe = bite(bell(cut(IM + 'R27-18', (1.27, 19.82)[int(name) - 1], .5), 90, 4), 6)
        out.append(yard(drive(mix((level(fall), 0), (level(axe), -1), (level(anvil(3, .6, .7)), -11), (smack(int(a)), -6)), 1.6), -16, 1.0, .5, True))
    return out
@recipe
def mirror_break():                         # a mirror bursts. Stereo
    out = []
    for a, b in ((34.64, 3.67), (11.24, 13.72)):
        pane = sizzle(cut('SSE_Library_GLASS/GLASBrk', a, 1.0, start=.001, end=.6), -10)
        out.append(yard(mix((level(bite(hp(pane, 250), 4)), 0), (level(cut('SSE_Library_GLASS/GLASCrsh_Small', b, .6, end=.4)), -6, .07), (level(bell(lp(cut(FT + 'R15-20', 3.04, .3), 700), 90, 4)), -5)), -16, .9, .6, True))
    return out
@recipe
def mirror_ring():                          # a shot glances off the glass
    return [yard(mix((level(air(cut(F, t, .6, start=.001, end=.4), -13)), 0), (level(shape(toll('R04-36', .9, by), .02, 1.0)), -9), (level(hp(cut('SSE_Library_BULLETS/BLLTRico_Rifle', r, .7, end=.4), 500)), -8)), -17)
            for F, t, by, r in ((F5 + 'R28-32', 28.30, 1.5, .19), ('Red_Library_Foley_Props_1/R15-86', .16, 1.35, 3.62), (F5 + 'R28-32', 8.99, 1.6, 8.18))]
@recipe
def fuse():                                 # the writ catches and smoulders for half a second
    return [yard(mix((level(sizzle(hp(cut('Red_Library_Foley_Props_1/R16-13', m, .6, start=.004, end=.2), 300), -10)), 0), (level(sizzle(hp(part(SF + 'FIREBurn_Heavy', t, .62, .1, .08), 400), -12)), -5, .05), (level(flick(p, .2, .9)), -7)), -24) for m, t, p in ((.64, 2.2, 3.27), (3.90, 5.0, 8.47))]
@recipe
def fire_gust():                            # paper goes up in one flame. Stereo
    out = []
    for f, p in ((.5, 6.19), (1.3, 11.03)):
        whoomp = bite(shape(sizzle(hp(peak_at(FI + 'R09-57', f, 1.5, .06, .4, .003), 60), -8), .2, 2.0), 4, .04)
        push = shape(cut(SG + 'GUNArtl_Bazooka shooting', p, .8, start=.001, end=.5), .08, .9)
        roar = shape(sizzle(cut(CR + 'CREADrgn_Dragon spits flame', .57, 1.3, end=.8), -11), .15, 1.6)
        out.append(yard(drive(mix((level(whoomp), 0), (level(lp(push, 1800)), 0), (level(roar), -5, .02)), 1.4), -15, 1.0, .5, True))
    return out
@recipe
def blades_turn():                          # nine blades circle, slowly faster, and the steel hums. 5.2 s
    r = np.random.default_rng(9); t, out = .0, []
    hum = source(WP + 'WEAPSwrd_Machete')[n(.6):n(3.4)]
    hum = np.concatenate([loop(hum, .5)] * 3)[:n(5.1)]
    while t < 4.6:
        k = len(out)
        x = hp(whoosh('R26-31', (3.9, 5.85, 7.8, 9.85, 13.75, 15.6, 17.7)[k % 7], .72 + .07 * t, .34, .95, -9), 260)
        out.append((level(x), -r.uniform(0, 2), t)); t += .46 - .045 * t
    return [yard(fade(mix(*out, (level(air(hp(hum, 300), -12)) * np.linspace(.4, 1, len(hum)), -11)), .3, .4), -18)]
@recipe
def blades_burst():                         # all of them fly out. Stereo
    out = []
    for k in range(2):
        parts = [(level(whoosh('R26-27', (2.8, 5.45, 8.05, 10.0, 11.85)[(i + k) % 5], .9 + .08 * i, .06, .34)), -1.5 * i, .022 * i) for i in range(4)]
        ring = [(level(air(hp(cut(SW + 'R26-32', c, .5, end=.35), 700), -11)), -7 - i, .02 + .05 * i) for i, c in enumerate(((.7, 6.27, 15.31), (3.44, 17.61, .7))[k])]
        out.append(yard(drive(mix(*parts, *ring, (level(bite(cut(WP + 'WEAPArmr', 24.07, .3), 5)), -5)), 1.3), -15, 1.0, .55, True))
    return out
def tick(i):                                # the escapement: a dry click and the wooden case around it
    metal = shape(cut('SSE_Library_MECHANICAL/MECHClik', (12.69, 10.49)[i % 2], .07, start=.0005), .006, .06)
    return mix((level(metal), -3), (level(shape(bell(cut(F2 + 'R19-36', (2.91, 5.92)[i % 2], .07, start=.0005), (900, 700)[i % 2], 5), .01, .08)), 0))
@recipe
def clock():                                # an old clock, twice as fast as it should, and one far stroke. 5.4 s. Stereo
    stroke = toll('R04-41', 3.6)
    ticks = [(tick(i), -3 * (i % 2), .22 + .24 * i) for i in range(21)]
    return [yard(mix((level(stroke), -9), (level(pitch(stroke, .84)), -15, 2.9), *ticks), -17, 1.2, .5, True)]
@recipe
def step_orsin(): return feet('Red_Library_Footsteps_1/R10-23', 6, .3, 1, -10, .97)[:5]
@recipe
def orsin_hurt(): return [yard(voice(V2 + 'R27-23', t, d, .95), -25) for t, d in ((32.62, .6), (91.52, .6), (71.94, .45), (84.96, .43))] + [yard(voice(V1 + 'R21-12', 8.15, .25, .95), -25)]
@recipe
def orsin_death(): return [yard(voice(V2 + 'R27-23', t, d, .95), -19) for t, d in ((87.20, .9), (22.42, 1.2))]


# ---- what climbs out of Orsin's cards --------------------------------------------------------------------------------------------
def beast(name, at, length, by=.9, low=70, start=.03, bright=-15):
    return air(hp(quiet(pitch(cut(CR + name, at, length * by, start=start, end=length * .4), by), 8), low), bright, 700, 2300)
YOUNG, OLD, DRAGON = 'CREABeast_Young', 'CREABeast_Mythical beast groans and screams; lower', 'CREADrgn_Dragon screams'
WINGS = 'Red_Library_Animals_Birds/R21-40b'
@recipe
def moth_wings():                           # big dry wings
    return [yard(lp(sizzle(hp(pitch(part(WINGS, t, .95 * .9, .04, .3), .9), 110), -14), 8000), -24) for t in (1.0, 2.2, 3.4, 4.6)]
def rasp(at, length, by=1.25): return level(beast('CREADino_Large alligator hiss', at, length, by, 400, .04))
@recipe
def moth_cry(): return [yard(mix((rasp(t, .5), 0), (level(lp(pitch(part(WINGS, w, .45, .03, .2), .9), 6000)), -5)), -23) for t, w in ((1.30, 1.2), (13.26, 7.9), (15.0, 13.0))]
@recipe
def ash_puff():                             # a cloud of ash is beaten out of the wings. Stereo
    out = []
    for t, d in ((1.6, 5.2), (13.4, 7.4)):
        gust = shape(lp(cut(SF + 'FIREWhsh', .25, .9, start=.01, end=.6), 1300), .1, 1.2)
        ash = shape(sizzle(hp(part('SSE_Library_DIRT_SAND/DIRTMvmt', d, 1.6, .03, 1.1), 500), -8), .2, 2.2)
        out.append(yard(mix((level(gust), 0), (level(ash), -5, .03), (level(lp(pitch(part(WINGS, t, .4, .02, .2), .75), 3000)), -4)), -18, .8, .5, True))
    return out
BELLS = 'Red_Library_Bells_Horns_Whistles/'
def toll(name, last, by=1.0, skip=0.0):
    x = source(BELLS + name); a = first(BELLS + name) + n(skip)
    return hp(fade(pitch(x[a:a + n(last * by)], by), .001, last * .65), 60)
@recipe
def bell_hit():                             # bronze against a body
    out = []
    for i, (t, b) in enumerate(((3.04, 1.0), (4.93, .94), (5.74, 1.06))):
        bronze = lp(shape(toll('R04-41', 1.0, b), .03, 1.4), 3500)
        out.append(yard(drive(mix((level(bite(bell(lp(cut(FT + 'R15-20', t, .4), 2400), 80, 6), 7)), 0), (level(bite(bronze, 4)), -3), (smack(i), -5)), 1.5), -19))
    return out
@recipe
def bell_toll():                            # one stroke that rolls over the yard. Stereo
    return [yard(mix((level(bite(toll('R04-42', 3.0, b), 3)), 0), (level(shape(lp(cut(XP + 'EXPLReal_Heavy', .03, .9, end=.7), 200), .05, .9)), -8), (level(sizzle(part('SSE_Library_DIRT_SAND/DIRTMvmt', 6.0 + i, 1.2, .1, .9), -12)), -20, .06)), -13, 1.6, .5, True) for i, b in enumerate((1.32, 1.24))]
@recipe
def bell_swing():                           # the pole creaks, the bell is dragged through the air
    return [yard(mix((level(whoosh('R26-31', w, .7, .24, .7, -11)), 0), (level(hp(part(BELLS + 'R05-01', c, .6, .1, .3), 200)), -10)), -22) for w, c in ((3.9, 1.0), (17.7, 6.0))]
@recipe
def warden_voice(): return [yard(air(hp(quiet(pitch(cut(V2 + 'R26-08', t, d * .74, start=.03, end=d * .3), .74)), 80), -16), -19) for t, d in ((46.95, 1.5), (26.49, 1.0), (42.18, .9))]
def twigs(at, length): return sizzle(hp(cut(F3 + 'R22-38', at, length, start=.004, end=length * .5), 200), -12)
@recipe
def branches():                             # thorns and dry wood move
    return [yard(mix((level(twigs(a, .5)), 0), (level(snap(b, 'R27-08', .25, 1.05)), -4, .06)), -24) for a, b in ((9.9, 6.30), (5.62, 9.68), (9.54, 3.27), (14.46, 15.79))]
@recipe
def briar_burst():                          # brambles shoot out of the ground
    out = []
    for a, b in ((5.62, 0), (9.54, 1)):
        wood = [(level(snap(t, 'R27-08', .3, .8 + .08 * i)), -1.5 * i, .055 * i) for i, t in enumerate(((12.91, 9.68, 6.30, 3.27, 15.79), (9.68, 15.79, 12.91, 6.30, 3.27))[b])]
        earth = bite(bell(lp(cut(RK + 'ROCK', (4.54, 6.67)[b], .6), 2500), 80, 4), 4)
        out.append(yard(mix((level(earth), -1), *wood, (level(twigs(a, .9)), -3, .05), (level(sizzle(hp(cut(F5 + 'R27-14', 13.88 - 10.2 * b, .7), 200), -12)), -5, .16)), -18))
    return out
@recipe
def horns_hit():                            # antlers run into somebody
    return [yard(drive(mix((level(bite(bell(lp(cut(FT + 'R15-20', a, .4), 2600), 85, 5), 7)), 0), (level(bite(chop(int(a), .2, .75), 4)), -3), (level(snap(s, 'R27-08', .25, .95)), -7, .01), (smack(int(a)), -5)), 1.5), -21) for a, s in ((3.04, 6.30), (4.93, 9.68), (6.83, 3.27))]
@recipe
def stag_voice(): return [yard(beast(name, t, d, by, 90), -17) for name, t, d, by in ((YOUNG, 11.46, 1.0, 1.4), (YOUNG, .62, 1.0, 1.45), ('CREADino_Mastodon', .07, 1.1, 1.35))]
HOOVES = (145.25, 146.16, 148.83, 158.78, 161.48, 164.20, 165.09)
@recipe
def step_hoof(): return [yard(mix((level(bell(cut(F4 + 'R26-18', t, .2, start=.001, end=.12), 160, 4)), 0), (level(sizzle(hp(cut('Red_Library_Footsteps_3/R11-13', d, .18), 500), -10)), -12, .006)), -25) for t, d in zip(HOOVES[:6], pick('Red_Library_Footsteps_3/R11-13', 6, .3))]
@recipe
def stones_move():                          # the tortoise walks
    out = []
    for i, (a, g) in enumerate(((2.65, .3), (4.54, 5.2), (6.67, 9.4), (4.54, 14.0))):
        out.append(yard(mix((level(bell(lp(pitch(cut(RK + 'ROCK', a, .3), .75), 2200), 90, 5)), 0, .06), (level(lp(cut('Red_Library_Foley_Props_1/R10-52', g, .4, start=.08, end=.2), 4000)), -4)), -24))
    return out
@recipe
def tortoise_voice(): return [yard(mix((level(beast('CREAMisc-TREE', t, d, .82, 50)), 0), (level(lp(part(ND + 'NATDAval_Rocks', 12.0 + d, 1.0, .2, .6), 1500)), -9)), -19) for t, d in ((.19, 1.6), (4.1, 1.5), (12.75, 1.5))]
@recipe
def jaws():                                 # a big mouth closes on somebody
    out = []
    for a, s_, r in ((3.04, 12.91, 2.65), (4.93, 9.68, 6.67), (5.74, 6.30, 4.54)):
        out.append(yard(drive(mix((level(bite(bell(lp(cut(FT + 'R15-20', a, .45), 2400), 72, 6), 8, .02)), 0), (level(bite(pitch(cut(RK + 'ROCK', r, .25), .85), 5)), -5), (level(snap(s_, 'R27-08', .35, .72)), -4, .012), (level(sizzle(cut(SW + 'R27-07', 9.45, .4), -11)), -8, .02), (smack(int(a)), -5)), 1.6), -20))
    return out
@recipe
def stone_shelter():                        # slabs close over a friend
    return [yard(mix((level(sizzle(part('Red_Library_Foley_Props_1/R10-52', g, .9, .1, .3), -13)), -3), (level(bell(pitch(cut(RK + 'ROCK', a, .6), .7), 80, 5)), 0, .42), (level(pitch(cut(RK + 'ROCK', b, .5), .85)), -4, .62)), -18) for g, a, b in ((2.0, 2.65, 4.54), (20.0, 6.67, 2.65))]
@recipe
def church_bells():                         # the towers on its head begin to ring. Stereo
    return [yard(mix((level(toll('R28-05', 2.8, .9, s)), 0), (level(toll('R04-45', 2.6, .8)), -4, .12)), -13, 1.6, .5, True) for s in (3.0, 9.0)]
@recipe
def bones():                                # dry bones knock together
    out = []
    for k in range(4):
        r = np.random.default_rng(60 + k); hits = (22.57, 28.91, 42.81, 48.12, 50.54, 54.84, 58.54)
        bits = [(level(bell(shape(pitch(cut(F2 + 'R22-29', hits[(i + k) % 7], .16, start=.0005, end=.1), r.uniform(.7, 1.1)), .012, .16), 1100, 3)), -r.uniform(0, 9), r.uniform(0, .42)) for i in range(8)]
        out.append(yard(mix(*bits, (level(sizzle(part('Red_Library_Foley_Props_1/R15-80', .09 + .1 * k, .5, .01, .2), -14)), -6)), -22))
    return out
@recipe
def bones_hit():
    return [yard(drive(mix((level(bite(bell(lp(cut(FT + 'R15-20', a, .4), 2500), 72, 6), 8, .02)), 0), (level(snap(s_, 'R27-08', .35, .85)), -2, .008), (level(crack(c, 'R27-09', .4, .95)), -7, .02), (smack(int(a)), -4)), 1.6), -20) for a, s_, c in ((4.93, 12.91, 1.37), (5.74, 9.68, 4.9), (6.83, 6.30, 1.9))]
@recipe
def regent_voice(): return [yard(mix((level(beast(OLD, t, d, .8, 45)), 0), (level(beast('CREAMnstr_Deep', b, d, .9, 45)), -5, .1)), -15, 1.3, .5, True) for t, d, b in ((5.67, 2.0, .3), (9.4, 1.6, 2.2), (12.6, 1.8, 9.5))]
@recipe
def dread():                                # the breath of a grave goes through the yard. Stereo
    out = []
    for a, w in ((3.0, 2.0), (9.0, 9.0)):
        low = fade(source('SSE_Library_DESIGNED/DSGNRmbl_Low')[n(a):n(a + 2.4)], .10, 1.6)
        ghost = lp(part('SSE_Library_WIND/WINDTonl_Spooky', w, 2.3, .2, 1.6), 2500)
        breath = beast('CREAMnstr_Monster breathing', .46 + a, 1.6, .85, 50, .1)
        out.append(yard(mix((level(low), 0), (level(ghost), -8), (level(breath), -4), (level(shape(lp(cut(XP + 'EXPLReal_Heavy', .03, .9, end=.7), 180), .05, .9)), -3)), -12, 1.6, .4, True))
    return out
@recipe
def step_giant():                           # something of several tons
    out = []
    for a, r in ((1.42, 2.65), (1.42, 4.54), (1.42, 6.67)):
        thud = bell(lp(cut(FT + 'R09-79', a, .28), 700), 58, 6)
        out.append(yard(mix((level(bite(thud, 4, .02)), 0), (level(lp(pitch(cut(RK + 'ROCK', r, .5), .7), 2500)), -4), (level(sizzle(part('SSE_Library_DIRT_SAND/DIRTMvmt', 5 + r, .7, .03, .5), -12)), -14, .04)), -19))
    return out
@recipe
def angel_wakes():                          # stone moves, bronze hums, a hand sweeps the strings of a piano. Stereo
    out = []
    for p, g in ((15.2, 14.0), (23.07, 12.0)):
        strings = fade(source('Red_Library_Music/R21-46')[n(p):n(p + 3.0)], .3, 1.9)
        swell = fade(source('Red_Library_Music/R05-03')[n(g):n(g + 2.6)], .8, 1.4)
        stone = part('Red_Library_Foley_Props_1/R10-52', 3.0 + g, 1.6, .2, .8)
        out.append(yard(mix((level(hp(strings, 250)), -8), (level(hp(swell, 150)), 0), (level(lp(stone, 4000)), -2), (level(bell(pitch(cut(RK + 'ROCK', 2.65, .6), .7), 80, 5)), -3, .1)), -12, 1.8, .6, True))
    return out
@recipe
def sun_ray():                              # cold light like a drawn blade
    out = []
    for s, m in ((.47, 3.90), (6.74, 10.61), (13.53, .64)):
        steel = air(hp(cut(SW + 'R26-24', s, .6, start=.02, end=.4), 700), -11)
        out.append(yard(mix((level(steel), -2), (level(whoosh('R26-31', 7.8, 1.05, .07, .45)), 0), (level(shape(sizzle(hp(cut('Red_Library_Foley_Props_1/R16-13', m, .4, start=.002), 900), -9), .05, .6)), -7)), -17))
    return out
@recipe
def sun_hit(): return [yard(mix((level(bite(lp(cut(FT + 'R15-14', a, .2), 2400), 6)), 0), (smack(i), -5), (level(shape(sizzle(hp(cut('Red_Library_Foley_Props_1/R16-13', m, .3, start=.001), 800), -9), .03, .4)), -4)), -22) for i, (a, m) in enumerate(zip(softs(3), (3.90, 8.72, 10.61)))]
@recipe
def dawn_rise():                            # 1.4 s of light gathering. Stereo
    x = source('Red_Library_Music/R05-03'); out = []
    for g, p in ((18.6, 15.2), (17.2, 23.07)):
        swell = fade(x[n(g):n(g + 1.45)], .5, .05); swell = swell * np.linspace(.1, 1, len(swell)) ** 1.4
        strings = fade(source('Red_Library_Music/R21-46')[n(p):n(p + 1.45)][::-1].copy(), .3, .01)
        out.append(yard(mix((level(hp(swell, 180)), 0), (level(hp(strings, 120)), -5)), -14, 1.2, .6, True))
    return out
@recipe
def dawn_burst():                           # and it breaks. Stereo
    out = []
    for i, p in enumerate((15.2, 23.07)):
        push = shape(cut(XP + 'EXPLReal_Heavy', .03, 1.6, start=.001, end=1.1), .08, 1.8)
        glow = shape(sizzle(hp(peak_at(FI + 'R09-57', (.5, 1.3)[i], 1.6, .05, .4, .003), 200), -7), .15, 2.0)
        strings = bite(fade(source('Red_Library_Music/R21-46')[n(p):n(p + 2.2)], .002, 1.5), 5)
        out.append(yard(drive(mix((level(lp(push, 900)), 0), (level(bite(glow, 5, .03)), 0), (level(hp(strings, 120)), -9), (level(anvil(i * 3, .8, .6)), -10)), 1.3), -12, 1.7, .6, True))
    return out
@recipe
def dragon_roar():                          # Stereo
    return [yard(drive(mix((level(beast(DRAGON, t, d, .84, 45)), 0), (level(beast('CREAMnstr_Elephant', 18.59 + i, 1.6, .7, 45)), -6, .05), (level(beast('CREADrgn_Two', u, 1.6, .8, 45)), -7, .1)), 1.4), -13, 1.6, .5, True) for i, (t, d, u) in enumerate(((3.60, 2.2, 9.03), (28.54, 2.2, 11.67)))]
@recipe
def dragon_hurt(): return [yard(beast(DRAGON, t, 1.0, .95, 50), -18) for t in (9.06, 16.96, 35.55)]
@recipe
def dragon_death(): return [yard(mix((level(beast(DRAGON, t, 2.6, .72, 40)), 0), (level(beast(OLD, 5.67, 2.4, .75, 40)), -4, .4)), -12, 1.6, .5, True) for t in (41.04, 81.06)]
@recipe
def dragon_breath():                        # two seconds of fire out of a throat. Stereo
    out = []
    for a, b, c, g in ((5.82, 12.0, 5.0, 7.20), (.57, 27.0, 12.0, 13.85)):
        flame = sizzle(hp(part(FI + 'R09-66', b, 2.4, .03, .7), 70), -9)
        crackle = sizzle(part(FI + 'R09-65', c, 2.4, .1, .9), -12)
        start_ = shape(cut(CR + 'CREADrgn_Dragon spits flame', a, 1.8 if a > 1 else 1.35, start=.004, end=1.0), .5, 2.5)
        out.append(yard(drive(mix((level(flame), 0), (level(crackle), -5), (level(start_), -2), (level(beast('CREAMnstr_Panther', g, 1.9, 1.0, 50)), -8)), 1.5), -14, 1.2, .5, True))
    return out


# ---- more of his cards, and the cards themselves -----------------------------------------------------------------------------------
@recipe
def cards_new():                            # three new cards are fanned out: a riffle that ends with a tap
    out = []
    for k, a in enumerate((9.12, 13.20)):
        riffle = [(level(flick((3.27, 8.47, 10.79, 13.20)[(i + k) % 4], .07, 1.35)), -3 - .5 * abs(i - 4), .030 * i + .0012 * i * i) for i in range(9)]
        out.append(yard(mix(*riffle, (level(flick(a, .2, .95)), -1, .40), (level(slap(1.3, .12)), -4, .47)), -26))
    return out
@recipe
def card_taken():                           # and one of them goes into the deck
    return [yard(mix((level(flick(a, .2, 1.1)), 0), (level(slap(1.25, .16)), -1, .13), (level(lp(cut(F2 + 'R19-09', b, .15), 1400)), -5, .135)), -26) for a, b in ((10.79, 4.0), (3.27, 6.13))]
@recipe
def card_grows():                           # a card stops in the air and snaps open like a sail. Stereo
    out = []
    for t, w in ((4.44, 3.9), (12.58, 9.85)):
        sail = bite(sizzle(hp(pitch(peak_at(F3 + 'R24-18', t, .8 * .8, .05, .5, .003), .8), 90), -11), 5, .02)
        flap = lp(pitch(peak_at(F5 + 'R27-32', 4.0, .7, .10, .5), .75), 4000)
        out.append(yard(drive(mix((level(sail), 0), (level(slap(.6, .5)), -2), (level(whoosh('R26-31', w, .72, .08, .6)), -4), (level(flap), -6, .12), (level(lp(cut(FT + 'R15-20', 3.04, .3), 260)), -4)), 1.3), -17, .9, .5, True))
    return out
@recipe
def card_landing():                         # two feet on a big card: it gives, and shivers
    out = []
    for i, (a, t) in enumerate(((.03, 3.27), (.03, 13.20))):
        plank = bell(lp(pitch(cut('SSE_Library_WOOD/WOODImpt_Wooden object', a, .35), .8 + .06 * i), 2600), 130, 4)
        shiver = flick(t, .4, .7); shiver = shiver * (.7 + .3 * np.sin(2 * np.pi * 15 * np.arange(len(shiver)) / RATE))
        out.append(yard(mix((level(plank), 0), (level(slap(.8, .28)), -3), (level(shiver), -9, .03)), -22))
    return out
@recipe
def leap_down():                            # from high up: the coat, the wind, half a second to the ground
    return [yard(mix((level(lp(sizzle(hp(pitch(peak_at(F3 + 'R24-18', t, .8 * .85, .42 * .85, .6), .85), 120), -13), 7000)), 0), (level(whoosh('R26-31', w, .66, .44, .8, -10)), -2), (level(hp(peak_at(F5 + 'R27-32', 9.0, .6, .1, .4), 160)), -6)), -23) for t, w in ((8.34, 5.85), (4.44, 13.75))]
def wet(at, length, by=1.0): return hp(pitch(cut(F5 + 'R30-23', at, length * by, start=.004, end=length * by * .5), by), 180)
def hound(name, at, length, by): return wolf(name, at, length, by)
@recipe
def hound_voice():                          # smaller and faster than a wolf, and wet in the throat
    return [yard(mix((level(hound(n_, t, d, by)), 0), (level(wet(g, .3, .8)), -11, .04)), -23) for n_, t, d, by, g in ((WG, 1.33, .5, 1.32, 8.0), (WG, 22.96, .5, 1.38, 10.61), (WB, 6.30, .55, 1.28, 8.0), (WG, 28.78, .5, 1.3, 10.61))]
@recipe
def hound_howl():                           # Stereo
    return [yard(hp(mix((level(fade(glide(source(name)[n(a):n(a + d)], .75, .72, .35, .8), .06, .6)), 0), (level(wet(8.0, .5, .7)), -18, .1)), 170), -13, 1.8, .45, True) for name, a, d in (('fs/519592', 21.4, 2.1), ('fs/500646', 13.0, 2.1))]
@recipe
def ink_spill():                            # it runs apart into a puddle, or rises out of one
    return [yard(mix((level(wet(a, .7, .62)), 0), (level(wet(b, .4, .9)), -5, .22), (level(lp(sizzle(hp(cut(FT + 'R19-27', c, .4), 200), -12), 5000)), -6)), -20) for a, b, c in ((8.0, 10.61, 2.2), (10.61, 8.0, 5.0))]
@recipe
def step_hound():
    return [yard(mix((level(lp(bell(pitch(cut('Red_Library_Footsteps_2/R10-48', t, .16 * 1.1), 1.1), 140, 3), 2200)), 0), (level(hp(cut(F4 + 'R26-22', (7.49, 11.39, 19.05)[i % 3], .04), 2200)), -12, .01)), -28) for i, t in enumerate(pick('Red_Library_Footsteps_2/R10-48', 6, .15))]
@recipe
def candles():                              # a dozen small flames flare up, and a little bell. Stereo
    out = []
    for i, (f, b) in enumerate(((.5, 1.12), (1.3, 1.0))):
        flare = lp(shape(sizzle(hp(peak_at(FI + 'R09-57', f, 1.6, .30, .5), 90), -11), .5, 2.4), 6500)
        glow = fade(source('Red_Library_Music/R05-03')[n(14.0 + i):n(16.0 + i)], .5, 1.2)
        out.append(yard(mix((level(flare), 0), (level(shape(toll('R04-36', 1.6, b), .05, 2.2)), -10, .28), (level(hp(glow, 200)), -6)), -15, 1.4, .5, True))
    return out
@recipe
def wax_breath():                           # there is somebody under the wax: a flame gutters in a slow breath
    return [yard(mix((level(lp(hp(quiet(part(WT, t, 1.0, .1, .5)), 160), 2600)), 0), (level(lp(sizzle(hp(peak_at(FI + 'R09-57', f, .9, .2, .4), 120), -12), 5000)), -3, .05)), -21) for t, f in ((42.39, .5), (48.87, 1.3), (30.8, .5))]
@recipe
def crook():                                # the staff is swung with a lamp on it
    return [yard(mix((level(whoosh('R26-31', w, .8, .20, .6, -11)), 0), (level(air(hp(part(F4 + 'R26-19', first(F4 + 'R26-19') / RATE + c, .5, .04, .2), 500), -14)), -9, .08), (level(hp(part(BELLS + 'R05-01', 1.0 + c, .4, .08, .2), 300)), -13)), -23) for w, c in ((5.85, .2), (15.6, 1.6))]
@recipe
def ox_voice():                             # a bellow out of a chest of stone
    return [yard(mix((level(beast('CREADino_Mastodon', t, d, by, 55)), 0), (level(beast(YOUNG, 11.46, d, by * .9, 55)), -5, .06), (level(lp(part(ND + 'NATDAval_Rocks', 12.0 + d, .9, .15, .5), 1500)), -11)), -17) for t, d, by in ((.07, 1.4, .78), (.07, 1.1, .92))]
@recipe
def gate_slam():                            # a barrier drops and the ground jumps. Stereo
    out = []
    for r, m, a in ((14.19, 0, 2.65), (16.63, 2, 6.67)):
        door = bite(bell(cut('SSE_Library_WOOD/WOODImpt_Battering ram hits', r, .9, start=.001, end=.6), 75, 5), 6, .02)
        iron = bite(cut(ME + 'METLCrsh', PLATE[m], .7, start=.001, end=.5), 4)
        stone = bell(lp(cut(RK + 'ROCK', a, .7), 3000), 75, 5)
        coins = [(level(hp(cut('Red_Library_Foley_Props_1/R15-81', .62 + .2 * i, .4, end=.3), 1200)), -16 - 2 * i, .10 + .12 * i) for i in range(2)]
        out.append(yard(drive(mix((level(door), 0), (level(iron), -4), (level(stone), -2, .008), *coins, (level(sizzle(part('SSE_Library_DIRT_SAND/DIRTMvmt', 5 + a, 1.2, .1, .9), -12)), -15, .1)), 1.6), -14, 1.2, .5, True))
    return out
@recipe
def cellar_opens():                         # two doors fly open and briars whip out. Stereo
    out = []
    for name, t, a in (('2', .12, 5.62), ('1', .71, 9.54)):
        doors = bite(cut('SSE_Library_WOOD/WOODImpt_Gallows trap being sprung ' + name, t, .8, start=.001, end=.5), 5)
        whips = [(level(pitch(peak_at(WP + 'WEAPWhip_Whip swishes; several', SWISH[i + 2], .34, .09, .3), .9 + .1 * i)), -3 - i, .05 + .07 * i) for i in range(4)]
        cane = [(level(snap(b, 'R27-08', .28, .9 + .07 * i)), -5 - i, .07 + .06 * i) for i, b in enumerate((9.68, 3.27, 6.30))]
        out.append(yard(drive(mix((level(doors), 0), *whips, *cane, (level(twigs(a, .9)), -3, .08)), 1.3), -16, .9, .5, True))
    return out
@recipe
def lantern_opens():                        # hinges, glass, and a sigh as the light gets out. Stereo
    out = []
    for c, w, g in ((1.0, 2.0, 28.30), (6.0, 9.0, 8.99)):
        hinge = hp(part(BELLS + 'R05-01', c, .5, .01, .3), 250)
        glass = shape(air(cut(F5 + 'R28-32', g, .6, start=.001, end=.4), -13), .02, .8)
        sigh = lp(part('SSE_Library_WIND/WINDTonl_Spooky', w, 1.8, .12, 1.3), 3000)
        light = shape(lp(sizzle(hp(peak_at(FI + 'R09-57', .5, 1.4, .08, .4, .01), 90), -11), 6000), .15, 1.8)
        out.append(yard(mix((level(hinge), -4), (level(glass), -7, .04), (level(sigh), -4, .06), (level(light), 0, .05)), -15, 1.4, .5, True))
    return out
@recipe
def lantern_set():                          # an iron post goes into the ground and the lamp swings from it
    return [yard(mix((level(anvil(a, .4, .8)), -4), (level(lp(cut(RK + 'ROCK', b, .3), 1600)), 0), (level(air(hp(part(BELLS + 'R05-01', c, .9, .05, .5), 250), -15)), -8, .22)), -21) for a, b, c in ((2, 4.54, 1.0), (5, 6.67, 6.0))]
@recipe
def magpie():                               # quick wings, a chatter, two cards. Stereo
    out = []
    for k, w in enumerate((1.0, 3.4)):
        wings = lp(sizzle(hp(pitch(part(WINGS, w, 1.1 * 1.35, .05, .4), 1.35), 200), -13), 9000)
        x = source('Red_Library_Animals_Birds/R30-35'); e = envelope(x, 20); at = [n(1.5), n(3.0)][k] + int(np.argmax(e[[n(1.5), n(3.0)][k]:][:n(1.5)]))
        note = hp(fade(x[max(0, at - n(.03)):at + n(.05)], .008, .03), 900)
        chatter = [(level(air(drive(pitch(note, .52 + .03 * ((i * 5) % 3)), 3), -10)), -8 - 1.2 * abs(i - 2), .24 + .085 * i) for i in range(7)]
        cards = [(level(flick(t, .2, 1.1)), -5, d) for t, d in ((8.47, .46), (10.79, .62))]
        out.append(yard(mix((level(wings), 0), *chatter, *cards), -18, .8, .5, True))
    return out
@recipe
def seal_stamp():                           # hot wax hisses, a heavy die comes down on it 0.30 s in
    out = []
    for m, a, c in ((.64, 2.65, 1), (3.90, 6.67, 4)):
        hiss = shape(sizzle(hp(cut('Red_Library_Foley_Props_1/R16-13', m, .7, start=.05, end=.4), 700), -10), .3, 1.2)
        thump = bite(bell(lp(cut(FT + 'R15-20', 5.74, .4), 1800), 80, 6), 7, .02)
        out.append(yard(drive(mix((level(hiss), -9, .02), (level(thump), 0, .30), (level(anvil(c, .5, .55)), -7, .30), (level(lp(cut(RK + 'ROCK', a, .3), 1200)), -4, .30), (level(wet(8.0, .3, .7)), -9, .33), (level(hp(fade(source('Red_Library_Music/R05-03')[n(14.0):n(15.6)], .3, 1.1), 200)), -12, .32)), 1.4), -18))
    return out
def frost(i): return hp(cut('SSE_Library_GLASS/GLASCrsh_Small', (3.67, 13.72)[i % 2], .35, end=.25), 1500)
@recipe
def winter_comes():                         # frost runs over the stones, then the wind takes over; 6.4 s. Stereo
    r = np.random.default_rng(21); cracks = []
    for i in range(16):
        t = .02 + .055 * i * (1 + .02 * i); cracks.append((level(shape(pitch(cut(F5 + 'R27-14', (3.6, 5.58, 13.88)[i % 3], .12, start=.0005), r.uniform(1.5, 2.3)), .004, .12)), -5 - r.uniform(0, 7), t))
    late = [(level(shape(pitch(cut(F5 + 'R27-14', (3.6, 5.58, 13.88)[i % 3], .1, start=.0005), r.uniform(1.6, 2.6)), .004, .1)), -13 - r.uniform(0, 6), 1.6 + i * .5 + r.uniform(0, .3)) for i in range(9)]
    gale = lp(hp(part('Red_Library_Nature_Wind/R27-27', 12.0, 6.2, .5, 2.0), 200), 5000)
    ghost = lp(part('SSE_Library_WIND/WINDTonl_Spooky', 4.0, 5.5, .8, 2.5), 2800)
    return [yard(mix(*cracks, *late, (level(frost(0)), -6, .5), (level(frost(1)), -8, .72), (level(gale), -6, .15), (level(ghost), -13, .4), (level(bell(lp(cut(RK + 'ROCK', 4.54, .5), 1500), 80, 4)), -4)), -15, 1.4, .6, True)]
@recipe
def winter_breaks():                        # Stereo
    return [yard(mix((level(bite(hp(cut('SSE_Library_GLASS/GLASBrk', a, .9, start=.001, end=.6), 700), 3)), -3), (level(frost(i)), -5, .06), (level(sizzle(hp(part(ND + 'NATDAval_Rocks', .4, .9, .01, .6), 700), -9)), -4)), -17, 1.0, .6, True) for i, a in enumerate((11.24, 34.64))]


# ---- rounds, the place, the menu -------------------------------------------------------------------------------------------------
@recipe
def gong(): return [yard(hp(fade(source('Red_Library_Music/R05-02')[n(.27):n(5.3)], .002, 3.4), 40), -18, 1.4, .5, True)]
@recipe
def horn(): return [yard(sizzle(hp(fade(source('Red_Library_Bells_Horns_Whistles/R12-46')[n(.0):n(3.4)], .03, .9), 90), -22), -12, 1.6, .5, True)]
@recipe
def bell_low(): return [yard(hp(fade(source('Red_Library_Bells_Horns_Whistles/R04-42')[first('Red_Library_Bells_Horns_Whistles/R04-42'):][:n(4.5)], .002, 2.8), 60), -16, 1.6, .5, True)]
def first(name): x = np.abs(source(name)); return max(0, int(np.argmax(x > x.max() * .3)) - n(.01))
@recipe
def wind():                                 # the courtyard: wind, a few birds far off. Stereo loop
    d = 38.0
    x = np.stack([level(bell(hp(part('Red_Library_Nature_Wind/R27-27', a, d), 90), 160, -5, 1.5)) for a in (1.0, 5.0)], 1)
    x = x[:n(d)]
    for name, a, length, at, pan, g in (('R01-32', .3, 4.9, 5.0, .3, -19), ('R04-34', 6.0, 5.5, 14.0, .8, -22), ('R01-32', .3, 4.9, 24.5, .75, -22), ('R30-35', 1.5, 4.0, 31.0, .2, -23)):
        b = lp(hp(fade(quiet(part('Red_Library_Animals_Birds/' + name, a, length)), .3, .8), 1200), 6000)
        b = yard(level(b), -4, 1.6, .5, True) * db(g)
        k = n(at); m = min(len(b), len(x) - k)
        x[k:k + m] += b[:m] * np.array([1.4 * np.cos(pan * np.pi / 2), 1.4 * np.sin(pan * np.pi / 2)])
    return [loop(x, 4.0)]
@recipe
def fire_small(): return [loop(hp(sizzle(part(FI + 'R09-65', t, d), -13), 90), 2.0) for t, d in ((18.0, 16.0), (28.0, 14.0))]
@recipe
def menu_move(): return [click('SSE_Library_MECHANICAL/MECHClik', t, .08, -10) for t in (12.69, 10.49)]
@recipe
def menu_press(): return [mix(click('SSE_Library_MECHANICAL/MECHClik', a, .16, -10), (lp(cut(RK + 'ROCK', 2.65, .1), 400), -10)) for a in (15.8, 19.5)]


STRIKES = {'awp_fire': 2, 'shotgun': 2, 'shotgun_rage': 2, 'boom_grenade': 3, 'boom_flash': 1, 'slam': 3, 'execute': 2, 'molotov_break': 1, 'landing': 1, 'lance_wall': 1,
           'hit_blade': 1, 'hit_axe': 2, 'hit_knife': 1, 'hit_bullet': 1, 'hit_awp': 2, 'hit_buckshot': 1, 'wrecker_fire': 2, 'build_steel': 0, 'break_timber': 1, 'break_stone': 1, 'wall_falls': 2, 'timber_falls': 1, 'bones_fall': 1, 'break_steel': 1, 'spikes_up': 1, 'hit_claw': 1, 'wolf_land': 2, 'giant_card': 2, 'boss_card': 2, 'card_grows': 1, 'gate_slam': 2, 'cellar_opens': 1, 'jaw_snap': 2, 'verdict': 2, 'mirror_break': 1, 'fire_gust': 1, 'card_hit': 1, 'bell_hit': 2, 'horns_hit': 1, 'jaws': 2, 'bones_hit': 1, 'briar_burst': 1, 'dawn_burst': 2, 'sun_hit': 1, 'quake_hit': 2, 'charge_hit': 2, 'lance_hit': 1, 'blade_answers': 1, 'cuts_open': 1, 'boulder_knock': 2, 'boulder_breaks': 1, 'wall_slam': 2, 'pit_opens': 2}      # dB by which the first moment stands out
LOOPS = {'quake_roll', 'boulder_roll', 'fire_big', 'rage_pulse', 'wind', 'fire_small'}
PEAKY = {'ak_shot', 'brad_shot', 'longspan_shot', 'stitcher_shot', 'wrecker_fire', 'struck_timber', 'struck_steel', 'tool_pick', 'mag_out', 'mag_in', 'night_shot', 'shutter', 'remote', 'card_wall', 'slide_back', 'awp_fire', 'shotgun', 'shotgun_rage', 'boom_grenade', 'boom_flash', 'slam', 'execute', 'shell_drop', 'clink', 'menu_move', 'menu_press', 'pin', 'reload_shell', 'reload_open', 'reload_close'}


def run(name):
    kit.RAW, out = os.environ['VOR_RECORDINGS'], os.environ['VOR_SOUNDS']
    kit._rng = np.random.default_rng(abs(sum(ord(c) * 31 ** i for i, c in enumerate(name))) % 2 ** 32)
    made = recipes[name]()
    for i, x in enumerate(made):
        looped = name in LOOPS
        if not looped: x = trim(x)
        if name in STRIKES: x = kit.strike(x, STRIKES[name])
        x = finish(x, -24 if looped else -13 if name in PEAKY else -16, looped=looped)
        save(f'{out}/{name}_{i + 1}.ogg' if len(made) > 1 else f'{out}/{name}.ogg', x)
    return name, len(made)


if __name__ == '__main__':
    if len(sys.argv) < 3: raise SystemExit(__doc__)
    os.environ['VOR_RECORDINGS'], os.environ['VOR_SOUNDS'] = sys.argv[1], sys.argv[2]
    names = sys.argv[3:] or list(recipes)
    with ProcessPoolExecutor() as pool:
        jobs = {name: pool.submit(run, name) for name in names}
        bad = 0
        for name, job in jobs.items():
            try: print(*job.result())
            except BaseException as e: bad += 1; print('FAILED', name, repr(e)[:300])
    sys.exit(bad > 0)
