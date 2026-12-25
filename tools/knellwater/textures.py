#!/usr/bin/env python3
"""Paints the tiling textures of Knellwater from noise: base colour, occlusion-roughness-metal and normal maps.
Usage: textures.py OUT_FOLDER [NAME...]   Needs numpy, scipy and Pillow. Nothing is taken from photographs."""
import pathlib, sys
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree

N = 1024


def rng(seed): return np.random.default_rng(seed)


def fractal(seed, beta=2.0, lo=1, hi=512, stretch=(1, 1), n=N):
    """Periodic noise with a power spectrum of 1/f^beta between lo and hi waves per tile, spread to 0..1."""
    f = np.fft.fftfreq(n) * n
    fy, fx = np.meshgrid(f * stretch[1], f * stretch[0], indexing="ij")
    r = np.hypot(fx, fy)
    r[0, 0] = 1
    amp = r ** (-beta / 2) * (r >= lo) * (r <= hi)
    amp[0, 0] = 0
    x = np.fft.ifft2(np.fft.fft2(rng(seed).standard_normal((n, n))) * amp).real
    x /= x.std()
    return np.clip(x * 0.22 + 0.5, 0, 1)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blur(x, s): return gaussian_filter(x, s, mode="wrap")


def warp(x, dx, dy):
    yy, xx = np.meshgrid(np.arange(N), np.arange(N), indexing="ij")
    return map_coordinates(x, [yy + dy, xx + dx], order=1, mode="grid-wrap")


def cells(seed, count, bend=0.0, bend_seed=0, jitter=None):
    """Distance to the nearest and second nearest of `count` periodic points, in tiles, and which one it is."""
    p = rng(seed).random((count, 2)) if jitter is None else jitter
    yy, xx = np.meshgrid((np.arange(N) + .5) / N, (np.arange(N) + .5) / N, indexing="ij")
    if bend:
        xx = xx + bend * (fractal(bend_seed, 2.4, 2, 64) - .5)
        yy = yy + bend * (fractal(bend_seed + 1, 2.4, 2, 64) - .5)
    d, i = cKDTree(p, boxsize=1).query(np.stack([yy % 1, xx % 1], -1).reshape(-1, 2) % 1, k=2, workers=1)
    return d[:, 0].reshape(N, N), d[:, 1].reshape(N, N), i[:, 0].reshape(N, N)


def cracks(seed, count, bend, width):
    a, b, _ = cells(seed, count, bend, seed + 7)
    fade = smooth(.42, .62, fractal(seed + 20, 2.2, 1, 12))        # they come and go
    return (1 - smooth(0, width, b - a)) * fade


def normal_map(h, metres, depth):
    """`depth` is the height of h=1 in metres, `metres` the side of the tile."""
    s = depth * N / metres
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * .5 * s
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * .5 * s
    n = np.stack([-gx, gy, np.ones_like(h)], -1)                   # green points up, as glTF wants it
    return n / np.linalg.norm(n, axis=-1, keepdims=True) * .5 + .5


def cavity(h, r=6, k=6): return np.clip(1 + (h - blur(h, r)) * k, 0, 1)


def mix(a, b, t):
    t = np.asarray(t)[..., None]
    return np.asarray(a) * (1 - t) + np.asarray(b) * t


def lerp(a, b, t): return a * (1 - t) + b * t


GREYER = dict(stone=.55, flag=.45)                              # the evening sun brings warmth enough


def save(out, name, colour, rough, occ, h, metres, depth, metal=0.0, alpha=None, quality=88):
    def u8(x): return (np.clip(x, 0, 1) * 255 + .5).astype(np.uint8)
    colour = np.asarray(colour)
    if name in GREYER: colour = colour.mean(-1, keepdims=True) + (colour - colour.mean(-1, keepdims=True)) * GREYER[name]
    base = u8(colour * 1.135)                           # models carry tints up to 1.33, stored as 0..1
    if alpha is not None: Image.fromarray(np.dstack([base, u8(alpha)])).save(out / f"{name}_base.png", optimize=True)
    else: Image.fromarray(base).save(out / f"{name}_base.jpg", quality=quality, subsampling=0)
    orm = np.stack([occ, rough, np.broadcast_to(np.asarray(metal, float), h.shape)], -1)
    Image.fromarray(u8(orm)).save(out / f"{name}_orm.jpg", quality=quality)
    Image.fromarray(u8(normal_map(h, metres, depth))).save(out / f"{name}_normal.jpg", quality=quality + 4, subsampling=0)


# Colours are what a screen shows (sRGB), 0..1.
def ridges(seed, beta, lo, hi, stretch=(1, 1)):
    """Sharp crests where the noise crosses its middle, 0..1."""
    return 1 - np.clip(np.abs(fractal(seed, beta, lo, hi, stretch) - .5) * 4.5, 0, 1)


def pitting(seed):
    """Weathered holes of every size, in patches."""
    p = smooth(.60, .72, fractal(seed, 1.5, 24, 240)) * smooth(.42, .62, fractal(seed + 1, 2, 2, 24))
    return np.clip(p + .8 * smooth(.64, .76, fractal(seed + 2, 1.2, 70, 400)) * smooth(.45, .6, fractal(seed + 3, 2, 3, 30)), 0, 1)


def stone(out):
    """Hewn limestone, 2.5 m."""
    big, mid, fine = fractal(1, 2.6, 1, 24), fractal(2, 1.9, 6, 256), fractal(3, 1.0, 60, 512)
    crest = ridges(5, 2.1, 4, 200)
    pits = pitting(8)
    crack = cracks(9, 14, .30, .0045) + .6 * cracks(31, 46, .22, .003)
    tool = fractal(14, 1.2, 10, 400, (.12, 1)) * smooth(.35, .65, fractal(15, 2.2, 1, 10))   # strokes of the chisel
    h = .34 * big + .30 * mid + .10 * crest + .10 * fine + .14 * tool - .26 * pits - .5 * np.clip(crack, 0, 1)
    h = (h - h.min()) / np.ptp(h)
    c = mix([.43, .415, .39], [.60, .585, .55], smooth(.2, .8, .5 * mid + .5 * fractal(21, 1.7, 1, 200)))
    c = mix(c, [.53, .465, .37], .50 * smooth(.5, .8, fractal(22, 2.0, 1, 90)))           # iron in the stone
    c = mix(c, [.37, .39, .41], .45 * smooth(.52, .8, fractal(23, 1.9, 1, 90)))
    c = c * (.84 + .32 * mid[..., None]) * (.90 + .20 * fine[..., None])
    c = c * (1 - .5 * np.clip(crack, 0, 1) - .30 * pits)[..., None]
    c = c * (.66 + .34 * cavity(h, 7, 6))[..., None]
    for seed, count, tone in ((41, 110, [.66, .66, .59]), (43, 46, [.55, .50, .30]), (45, 90, [.31, .31, .30])):   # lichen: pale, yellow, black
        d, _, i = cells(seed, count, .07, seed + 1)
        size = rng(seed + 2).random(count)[i] ** 2 * .040 + .005
        spot = (1 - smooth(size * .7, size, d + .022 * (mid - .5) + .012 * (fine - .5))) * (.5 + .5 * smooth(.2, .9, d / size))
        spot = spot * smooth(.45, .6, fractal(seed + 3, 2, 1, 8)) * (.6 + .4 * crest)
        c = mix(c, tone, .5 * np.clip(spot, 0, 1))
        h = h + .02 * spot
    save(out, "stone", c, .80 + .16 * (1 - mid) - .06 * big, .55 + .45 * cavity(h, 8, 7), h, 2.5, .055)


def flag(out):
    """Worn paving, 2.5 m: smoother than the walls, polished on its high spots by feet."""
    big, mid, fine = fractal(101, 2.8, 1, 16), fractal(102, 1.9, 5, 256), fractal(103, 1.1, 60, 512)
    layers = np.abs(((warp(fractal(104, 2.6, 1, 24), 14 * (mid - .5), 14 * (fine - .5)) * 8) % 1) - .5) * 2   # slate splits in steps
    step = smooth(.0, .10, layers)
    crack = cracks(109, 9, .34, .004) + .5 * cracks(131, 30, .25, .0025)
    pits = pitting(108)
    scratch = fractal(110, .9, 20, 512, (.10, 1)) * smooth(.45, .7, fractal(111, 2, 1, 8))
    h = .36 * big + .28 * mid + .08 * fine + .12 * step - .18 * pits + .06 * scratch - .5 * np.clip(crack, 0, 1)
    h = (h - h.min()) / np.ptp(h)
    worn = smooth(.45, .75, blur(h, 5))
    c = mix([.365, .37, .375], [.52, .515, .50], smooth(.2, .8, .5 * mid + .5 * fractal(121, 1.7, 1, 200)))
    c = mix(c, [.455, .405, .335], .5 * smooth(.5, .8, fractal(122, 2.0, 1, 80)))
    c = mix(c, [.315, .335, .36], .45 * smooth(.52, .8, fractal(123, 1.9, 1, 80)))
    c = c * (.84 + .32 * mid[..., None]) * (.91 + .18 * fine[..., None]) * (.92 + .14 * worn[..., None]) * (.95 + .10 * scratch[..., None])
    c = c * (1 - .45 * np.clip(crack, 0, 1) - .22 * pits - .10 * (1 - step))[..., None] * (.70 + .30 * cavity(h, 7, 6))[..., None]
    save(out, "flag", c, .86 - .26 * worn + .10 * (fine - .5), .6 + .4 * cavity(h, 8, 6), h, 2.5, .038)


def earth(out):
    """Trodden soil with grit and pebbles, 3 m."""
    big, mid, fine = fractal(201, 2.4, 1, 24), fractal(202, 1.8, 8, 200), fractal(203, .8, 80, 512)
    h = .5 * big + .35 * mid + .15 * fine
    c = mix([.235, .185, .135], [.36, .295, .22], smooth(.25, .75, .6 * mid + .4 * big))
    c = c * (.8 + .4 * fine[..., None])
    for seed, count, size, tone in ((211, 420, .013, .42), (213, 1700, .007, .38), (215, 5200, .0042, .34)):
        d, _, i = cells(seed, count, .012, seed + 1)
        g = rng(seed + 2)
        r = (g.random(count) * .7 + .3)[i] * size * (g.random(count) < .75)[i]
        k = np.sqrt(np.clip(1 - (d / np.maximum(r, 1e-5)) ** 2, 0, 1))
        on = smooth(0, .35, k)
        shade = (tone + .16 * (g.random(count) - .5))[i][..., None] * np.stack([1 + .06 * (g.random(count) - .5)[i], np.full((N, N), .97), .90 + .08 * (g.random(count) - .5)[i]], -1)
        c = mix(c, shade * (.75 + .5 * mid[..., None]), on)
        h = h + k * size * 14
    h = (h - h.min()) / np.ptp(h)
    c = c * (.6 + .4 * cavity(h, 5, 6))[..., None]
    save(out, "earth", c, .93 - .08 * smooth(.6, .9, h), .45 + .55 * cavity(h, 6, 7), h, 3.0, .055)


def moss(out):
    """Cushions of moss and short grass, 1.6 m."""
    h = np.zeros((N, N))
    lump = fractal(301, 2.2, 2, 30)
    for seed, count, k in ((311, 260, .5), (313, 1500, .3), (315, 9000, .2)):
        d, _, i = cells(seed, count, .02, seed + 1)
        r = .75 / np.sqrt(count)
        h = np.maximum(h * .9, 0) + k * np.sqrt(np.clip(1 - (d / r) ** 2, 0, 1)) * (.6 + .4 * rng(seed + 2).random(count)[i])
    tuft = fractal(320, .4, 120, 512)
    h = h * .7 + .35 * lump + .16 * tuft
    h = (h - h.min()) / np.ptp(h)
    c = mix([.095, .125, .035], [.30, .345, .10], smooth(.2, .85, h + .25 * (tuft - .5)))
    c = mix(c, [.40, .37, .14], .55 * smooth(.55, .85, fractal(322, 2.2, 1, 18)))                # dry patches
    c = mix(c, [.13, .20, .07], .5 * smooth(.55, .8, fractal(323, 2.2, 1, 12)))
    c = c * (.75 + .5 * tuft[..., None]) * (.55 + .45 * cavity(h, 5, 5))[..., None]
    save(out, "moss", c, np.full((N, N), .95), .35 + .65 * smooth(.1, .7, h), h, 1.6, .055)


def wood(out):
    """Old oak, grain along v, 1.6 m."""
    bend = (fractal(401, 3.0, 1, 5) - .5) * 26
    ring = warp(fractal(402, 1.4, 6, 400, (1, 18)), bend, 0)
    fibre = warp(fractal(403, .7, 60, 512, (1, 40)), bend, 0)
    split = 1 - smooth(.0, .055, np.abs(warp(fractal(404, 2.0, 3, 90, (1, 22)), bend, 0) - .5))
    split = split * smooth(.55, .7, fractal(405, 2.2, 1, 10))
    h = .5 * ring + .3 * fibre - .8 * split
    h = (h - h.min()) / np.ptp(h)
    c = mix([.20, .155, .115], [.40, .335, .265], smooth(.2, .8, .65 * ring + .35 * fibre))
    c = mix(c, [.46, .445, .42], .55 * smooth(.4, .8, fractal(406, 2.2, 1, 14)))                 # silvered by weather
    c = mix(c, [.17, .19, .12], .5 * smooth(.6, .85, fractal(407, 2.2, 1, 12)))
    c = c * (1 - .7 * split)[..., None] * (.8 + .4 * fibre[..., None])
    save(out, "wood", c, .84 + .10 * (1 - ring), .5 + .5 * cavity(h, 5, 5), h, 1.6, .014)


def bark(out):
    """Furrowed bark, 1.6 m."""
    bend = (fractal(451, 2.6, 1, 12) - .5) * 50
    furrow = ridges(452, 1.9, 5, 70, (1, 4.5))
    furrow = warp(np.maximum(furrow, .7 * ridges(453, 1.7, 9, 120, (1, 5))), bend, 0)
    across = ridges(454, 1.7, 6, 90, (3, 1)) * .4
    mid, fine = fractal(455, 1.8, 6, 200, (1, 3)), fractal(456, .9, 60, 512, (1, 2))
    h = 1 - smooth(.35, 1.0, furrow) - .3 * smooth(.6, 1, across) * (1 - furrow)
    h = .62 * h + .25 * mid + .13 * fine
    h = (h - h.min()) / np.ptp(h)
    c = mix([.115, .10, .085], [.37, .335, .29], smooth(.15, .85, h))
    c = mix(c, [.29, .32, .20], .45 * smooth(.6, .85, fractal(457, 2.0, 1, 40)) * smooth(.4, .8, h))
    c = c * (.8 + .4 * fine[..., None])
    save(out, "bark", c, np.full((N, N), .93), .35 + .65 * smooth(.1, .7, h), h, 1.6, .040)


def bronze(out):
    """Bell bronze after a century in the rain, 2 m. Runs go down along v."""
    big, mid, fine = fractal(501, 2.2, 1, 40), fractal(502, 1.8, 6, 256), fractal(503, .9, 60, 512)
    run = warp(fractal(504, 1.6, 4, 300, (1, 14)), (fractal(505, 2.6, 1, 10) - .5) * 30, 0)
    pit = pitting(506)
    green = smooth(.30, .52, .22 * run + .48 * big + .3 * mid)
    pale = smooth(.48, .72, .40 * run + .35 * mid + .25 * fractal(507, 2.0, 2, 80)) * green
    h = .4 * mid + .2 * fine + .22 * green + .15 * pale - .25 * pit
    h = (h - h.min()) / np.ptp(h)
    c = mix([.20, .135, .08], [.45, .32, .175], smooth(.2, .85, .8 * mid + .2 * run))
    c = mix(c, [.185, .355, .315], green * .92)
    c = mix(c, [.42, .61, .53], .70 * pale)
    c = c * (.80 + .40 * fine[..., None]) * (1 - .35 * pit)[..., None] * (.75 + .25 * cavity(h, 5, 5))[..., None]
    save(out, "bronze", c, .40 + .42 * green + .16 * (fine - .5), .65 + .35 * cavity(h, 6, 5), h, 2.0, .010, 1 - .92 * green)


def iron(out):
    """Wrought iron, rusting, 1 m."""
    big, mid, fine = fractal(551, 2.2, 1, 30), fractal(552, 1.8, 8, 256), fractal(553, .8, 80, 512)
    rust = smooth(.5, .72, .6 * big + .4 * mid)
    h = .5 * mid + .2 * fine + .3 * rust * fine
    h = (h - h.min()) / np.ptp(h)
    c = mix([.11, .11, .115], [.19, .185, .18], mid)
    c = mix(c, mix([.24, .125, .065], [.40, .215, .10], fine), rust * .85)
    save(out, "iron", c, .52 + .38 * rust + .1 * (fine - .5), .7 + .3 * cavity(h, 5, 5), h, 1.0, .006, 1 - .85 * rust)


def leaf_outline(kind, g):
    """Half width of a leaf along its length, 0..1."""
    t = np.linspace(0, 1, 80)
    w = np.sin(np.pi * t ** .8) ** .9 * .30
    if kind: w = w * (1 + .22 * np.abs(np.sin(t * np.pi * 5.5)))           # lobed
    return t, w


def leaves(out):
    """A 2 x 2 sheet of leafy twigs in autumn colours, seen from above, with cut-out alpha."""
    size, cell = 1024, 512
    col = np.zeros((size, size, 3)); alpha = np.zeros((size, size)); height = np.zeros((size, size))
    palettes = [([.42, .17, .08], [.60, .32, .13]), ([.50, .29, .11], [.66, .48, .20]), ([.33, .10, .06], [.52, .20, .09]), ([.46, .36, .14], [.40, .17, .08])]
    yy, xx = np.meshgrid(np.arange(size) + .5, np.arange(size) + .5, indexing="ij")
    g = rng(600)
    for q in range(4):
        ox, oy = q % 2 * cell, q // 2 * cell
        n = 120
        for k in range(n):
            # leaves sit along three crooked twigs that start at the bottom middle
            twig = k % 3
            along = (k + g.random()) / n
            a0 = (twig - 1) * .55 + g.normal(0, .05)
            x = ox + cell / 2 + np.sin(a0) * along * cell * .40 + g.normal(0, 24)
            y = oy + cell * .92 - np.cos(a0) * along * cell * .72 + g.normal(0, 20)
            ang = a0 + g.choice([-1, 1]) * g.uniform(.3, 1.3)
            length = g.uniform(40, 72)
            length = min(length, (min(x - ox, ox + cell - x, y - oy, oy + cell - y) - 6) / .8)
            if length < 30: continue
            dx, dy = xx - x, yy - y
            box = (np.abs(dx) < length) & (np.abs(dy) < length)
            u = (dx * np.sin(ang) - dy * np.cos(ang)) / length + .15
            v = (dx * np.cos(ang) + dy * np.sin(ang)) / length
            t, w = leaf_outline(k % 2, g)
            half = np.interp(u, t, w, left=0, right=0)
            inside = np.clip((half - np.abs(v)) * length * .7 + .5, 0, 1) * box * (u > 0) * (u < 1)
            vein = np.exp(-(v * length / 1.6) ** 2) + .55 * np.exp(-((((u - np.abs(v) * .9) * 9) % 1 - .5) * 9) ** 2) * (np.abs(v) < half)
            lo, hi = palettes[(q + (g.random() < .3)) % 4]
            tone = lerp(np.array(lo), np.array(hi), g.random()) * g.uniform(.72, 1.08)
            tone = np.clip(tone + g.normal(0, .02, 3), .03, .95)
            fold = .82 + .36 * smooth(-.2, .25, v)
            c = tone * (fold * (1 + .30 * np.clip(vein, 0, 1)))[..., None]
            c = mix(c, [.28, .15, .07], .6 * smooth(.7, 1.0, np.abs(v) / np.maximum(half, 1e-3)) * inside)
            shadow = np.clip(np.roll(np.roll(inside, 7, 0), 4, 1), 0, 1)
            col = col * (1 - .35 * shadow * (alpha > 0))[..., None]
            col = mix(col, c, inside)
            height = lerp(height, .4 + .5 * k / n + .12 * np.abs(v) / .3, inside)
            alpha = np.maximum(alpha, inside)
    known = alpha > .5                                                             # colour bleeds outwards, so edges don't go dark
    w = known.astype(float)
    f, s = col * w[..., None], w
    for r in (3, 9, 27):
        b = gaussian_filter(s, r) + 1e-6
        fill = np.stack([gaussian_filter(f[..., i], r) for i in range(3)], -1) / b[..., None]
        col = np.where((known | (b < 1e-3))[..., None], col, fill); known |= b > 1e-3
    col = np.where(alpha[..., None] > 0, col, np.where(known[..., None], col, [.45, .22, .08]))
    save(out, "leaves", col, np.full((size, size), .78), np.full((size, size), 1.), height, 1.2, .06, alpha=alpha)


def ripple(out):
    """Water: red and green hold the slope of the waves, blue a cloudy noise for everything that must not look even."""
    n = 512
    f = np.fft.fftfreq(n) * n
    fy, fx = np.meshgrid(f, f, indexing="ij"); r = np.hypot(fx, fy); r[0, 0] = 1
    wind = np.abs(fx * .82 + fy * .57) / r
    amp = r ** -2.1 * (r >= 3) * (r <= 90) * (.25 + .75 * wind ** 2)
    spec = np.fft.fft2(rng(701).standard_normal((n, n))) * amp
    sx, sy = np.fft.ifft2(spec * 1j * fx).real, np.fft.ifft2(spec * 1j * fy).real
    k = .16 / np.std([sx, sy])
    im = np.stack([.5 + sx * k, .5 + sy * k, fractal(702, 2.0, 1, 200, n=n)], -1)
    Image.fromarray((np.clip(im, 0, 1) * 255 + .5).astype(np.uint8)).save(out / "ripple.png", optimize=True)


ALL = dict(ripple=ripple, stone=stone, flag=flag, earth=earth, moss=moss, wood=wood, bark=bark, bronze=bronze, iron=iron, leaves=leaves)


def run(job):
    out, name = job
    ALL[name](out)
    return name


if __name__ == "__main__":
    if len(sys.argv) < 2: sys.exit(__doc__)
    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    with ProcessPoolExecutor(4) as pool:
        for done in pool.map(run, [(folder, n) for n in (sys.argv[2:] or ALL)]): print(done)
