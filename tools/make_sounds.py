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
        growl = lp(hp(cut(CR + 'CREAMnstr_Monster', g, .55, start=.03, end=.3), 90), 3800)
        cloth = sizzle(hp(peak_at(F3 + 'R26-10', c, .5, .08), 120), -14)
        out.append(yard(mix((level(whoosh('R26-31', w, .92, .10, .5)), 0), (level(cloth), -5), (level(growl), -7, .01)), -22))
    return out


# ---- Holgrun ---------------------------------------------------------------------------------------------------------------------
def orc(name, at, length, by=.86):
    x = pitch(cut(name, at, length, start=.02), by)
    return air(hp(bell(quiet(x), 140, 2), 65), -16, 700, 2300)
@recipe
def orc_effort(): return [yard(orc(CR + 'CREAMnstr_Monster', t, d, .92), -24) for t, d in ((24.43, .6), (42.80, .55), (93.84, .55))]
@recipe
def orc_roar():                             # before the charge and the slam
    return [yard(orc(CR + 'CREAMnstr_Monster', t, d, .93), -20) for t, d in ((26.93, 1.2), (9.52, 1.1), (51.80, 1.1))]
@recipe
def orc_hurt(): return [yard(orc(CR + 'CREAMnstr_Monster', t, d, .96), -25) for t, d in ((6.46, .55), (13.94, .6), (25.77, .55), (32.70, .6), (4.99, .5))]
@recipe
def orc_death(): return [yard(orc(CR + 'CREAMnstr_Monster', t, 1.9, .8), -19) for t in (26.93, 40.18)]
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
    return [yard(drive(mix((level(bite(bell(lp(cut(FT + 'R15-20', a, .4), 2600), 70, 6), 7, .02)), 0), (level(air(cut(ME + 'METLImpt_Metal', b, .4), -14)), -5), (level(bite(cut(FT + 'R19-27', c, .4), 5)), -2), (smack(int(a)), -4)), 1.7), -20)
            for a, b, c in ((3.04, .58, .78), (4.93, 5.15, 3.10), (6.83, 12.82, 5.50))]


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
    return [yard(air(hp(cut(SG + 'GUNMisc', t, d), 900), -10), -22) for t, d in ((2.67, .35), (5.04, .45), (9.6, .5))]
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
    return [yard(mix((level(air(hp(pitch(cut(ME + 'METLImpt_Metal', a, .28), 1.45), 350), -12)), 0), (level(air(hp(pitch(cut(ME + 'METLImpt_Metal', b, .2), 1.7), 500), -12)), -8, .13)), -20)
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
        glass = mix(level(cut('SSE_Library_GLASS/GLASCrsh', g, .45, end=.25)), (level(cut('SSE_Library_GLASS/GLASCrsh', h, .4, end=.25)), -4, .05))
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
        beast = air(hp(pitch(cut(CR + 'CREAMnstr_Monster', t, 1.35, start=.02, end=.5), by), 80), -16, 700, 2300)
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
           'hit_blade': 1, 'hit_axe': 2, 'hit_knife': 1, 'hit_bullet': 1, 'hit_awp': 2, 'hit_buckshot': 1, 'quake_hit': 2, 'charge_hit': 2, 'lance_hit': 1}      # dB by which the first moment stands out
LOOPS = {'quake_roll', 'fire_big', 'rage_pulse', 'wind', 'fire_small'}
PEAKY = {'ak_shot', 'awp_fire', 'shotgun', 'shotgun_rage', 'boom_grenade', 'boom_flash', 'slam', 'execute', 'shell_drop', 'clink', 'menu_move', 'menu_press', 'pin', 'reload_shell', 'reload_open', 'reload_close'}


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
