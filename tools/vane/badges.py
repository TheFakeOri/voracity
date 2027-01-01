"""Puts the pictures on Vane's badges: the mouth of a bell, green with age. badges.py WORK. Started by make.py."""
import os, sys
src = open(os.path.dirname(os.path.abspath(__file__)) + '/../aldane/badges.py', encoding='utf-8').read(); src = src[src.index('import os, sys'):src.index('def finish(')]
exec(src.replace("os.path.abspath(__file__)", repr(os.path.abspath(__file__))).replace('assets/ui/aldane/', 'assets/ui/vane/'))
def finish(img, name):
    img = np.clip(img, 0, 1) * (ss(.99, .60, R) * .5 + .5)[..., None]; inner = .862; ring = ss(inner - .004, inner + .004, R) * ss(.985, .975, R); worn, rust = cloudy(18, 8), ss(.46, .70, cloudy(7, 31))
    lit = .50 + .42 * np.clip(-X * .5 + Y * .8, -1, 1) + .20 * np.cos((R - .905) / .05 * 1.5) + .10 * np.cos((R - .90) * 210); metal = np.array([.30, .47, .39]) * (lit * (.55 + .75 * worn))[..., None]
    bare = np.array([.52, .39, .20]) * (lit * 1.1)[..., None]; metal = metal * (1 - rust[..., None] * .75) + bare * (rust * .75)[..., None]; edge = np.maximum(ss(.012, 0, np.abs(R - inner)), ss(.012, 0, np.abs(R - .978))); metal = metal * (1 - .8 * edge[..., None])
    metal = metal * (1 - .55 * ss(.010, .002, np.abs(R - .902)))[..., None]; shade = ss(inner - .10, inner, R) * .6; img = img * (1 - shade[..., None]); img = img * (1 - ring[..., None]) + metal * ring[..., None]
    Image.fromarray((np.dstack([np.clip(img, 0, 1), ss(.992, .980, R)]) * 255).astype(np.uint8), 'RGBA').resize((256, 256), Image.LANCZOS).save(O + name + '.png')
def drawn(f, k=2): im = Image.new('RGBA', (N * k, N * k)); f(ImageDraw.Draw(im), N * k); return np.asarray(im.resize((N, N), Image.LANCZOS), float) / 255
def px(p): return N * (.5 + p[0] * .5), N * (.5 - p[1] * .5)
def sheet(): return Image.new('RGBA', (N, N))
def sprite(n):
    im = Image.open(W + 'i_' + n + '.png').convert('RGBA'); return im.crop(im.getchannel('A').point(lambda v: 255 * (v > 20)).getbbox())
def put(c, im, at, size, turn=0., light=1.):
    im = im.resize((max(1, int(im.width * size * N / 2 / im.height)), int(size * N / 2)), Image.LANCZOS).rotate(turn, Image.BICUBIC, expand=True)
    if light != 1: a = im.getchannel('A'); im = Image.eval(im.convert('RGB'), lambda v: min(255, int(v * light))).convert('RGBA'); im.putalpha(a)
    x, y = px(at); c.alpha_composite(im, (max(0, int(x - im.width / 2)), max(0, int(y - im.height / 2)))) if x - im.width / 2 >= 0 and y - im.height / 2 >= 0 else c.paste(im, (int(x - im.width / 2), int(y - im.height / 2)), im)
LINK = sprite('link').rotate(-17, Image.BICUBIC, expand=True); LINK = LINK.crop(LINK.getbbox())
def chain(c, path, size=.26, light=1.25):       # link by link along the way
    path = np.array(path, float); long = np.r_[0, np.cumsum(np.hypot(*np.diff(path, axis=0).T))]; step = size * .80
    for s in np.arange(size * .4, long[-1] - size * .25, step):
        p, q = [np.array([np.interp(s + d, long, path[:, i]) for i in (0, 1)]) for d in (-.03, .03)]; put(c, LINK, (p + q) / 2, size, np.degrees(np.arctan2(q[1] - p[1], q[0] - p[0])) - 90, light)
def along(f, k=40): return [f(t) for t in np.linspace(0, 1, k)]
def polar(r, a): return r * np.cos(np.radians(a)), r * np.sin(np.radians(a))
def whirl(g, r0, r1, a0, a1, color=(.66, .60, .50), rows=5, sharp=1.6):      # the air behind something that goes round
    a = np.degrees(np.arctan2(Y, X)); t = ((a - a0) * np.sign(a1 - a0)) % 360 / abs(a1 - a0); on = (t < 1) * t ** sharp; v = (R - r0) / (r1 - r0); lines = .45 + .55 * np.sin(v * np.pi * 2 * rows + .6 * cloudy(5, 4)) ** 2
    return g + np.array(color) * (on * ss(0, .18, v) * ss(1, .82, v) * lines * .75)[..., None]
def streaks(g, way, at, wide, length, color=(.66, .60, .50), seed=5):       # and behind something that flies straight; `way` in degrees, towards where it goes
    c, s = np.cos(np.radians(way)), np.sin(np.radians(way)); u, v = (X - at[0]) * c + (Y - at[1]) * s, -(X - at[0]) * s + (Y - at[1]) * c; n = np.random.default_rng(seed); out = np.zeros((N, N))
    for k in np.linspace(-1, 1, 9): w, l, h = n.uniform(.010, .026), length * n.uniform(.5, 1) * (1.15 - .45 * abs(k)), n.uniform(.5, 1); out += h * np.exp(-((v - k * wide) / w) ** 2) * ss(-l, -l * .25, u) * ss(0, -.16, u)
    return g + np.array(color) * (np.clip(out, 0, 1) * .85)[..., None]
def arr(c): return np.asarray(c, float) / 255
def lay(g, c, glow=(.30, .30, .25), light=1.15): L = arr(c).copy(); L[..., :3] = np.clip(L[..., :3] * light, 0, 1); return over(g, L, glow)
STONE, RUST, GREEN = (.20, .20, .18), (.27, .17, .09), (.13, .22, .18)
C = sprite('clapper_up')                                                    # the chain's end points down
# Reel: round and round, and the chain shorter with every turn
g = whirl(ground(RUST), .36, .86, -150, 118, rows=4); c = sheet(); chain(c, along(lambda t: polar(.04 + .50 * t ** .8, -250 + 365 * t)), .22); p = polar(.56, 118); put(c, C, p, .92, 118 - 90, 1.25); finish(lay(g, c), 'reel')
# Let Go: it is off, and takes the end of the chain along
g = streaks(ground(STONE), 45, (.20, .20), .30, 1.25); c = sheet(); chain(c, along(lambda t: (-.62 + .70 * t, -.60 + .66 * t + .09 * np.sin(t * 7))), .24); put(c, C, (.24, .24), 1.05, -45, 1.25); finish(lay(g, c), 'let_go')
# Come Home: the chain is taut, and pulls
def pulls(d, n):
    d.polygon([(n * (.5 + u * .5), n * (.5 - v * .5)) for u, v in ((-.66, -.66), (-.60, -.24), (-.43, -.43), (-.24, -.60))], fill=(196, 178, 142, 255))      # to him
g = over(streaks(ground(GREEN), 225, (.10, .10), .30, 1.1), drawn(pulls), (.2, .2, .15)); c = sheet(); chain(c, [(-.46, -.46), (.06, .06)], .24); put(c, C, (.22, .22), .98, -45, 1.25); finish(lay(g, c), 'come_home')
# Anchor: driven into the ground, which doesn't take it well
g = ground(STONE); floor = ss(-.18, -.26, Y); e = np.hypot(X / .74, (Y + .42) / .30); g = g * (1 - floor[..., None]) + (np.array([.20, .18, .15]) * (.45 + .9 * cloudy(14, 21))[..., None]) * floor[..., None]
def cracks(d, n):
    r = np.random.default_rng(6)
    for a in np.linspace(0, 360, 12, endpoint=False):
        p = [(0, -.42)]; l = r.uniform(.45, .85)
        for t in np.linspace(.2, 1, 5): b = np.radians(a + r.uniform(-14, 14)); p.append((np.cos(b) * l * t, -.42 + np.sin(b) * l * t * .42))
        q = [(n * (.5 + x * .5), n * (.5 - y * .5)) for x, y in p]; [d.line(q[i:i + 2], fill=(12, 10, 8, 255), width=int(n * .016 * (1 - i / 6))) for i in range(5)]
L = drawn(cracks); g = g * (1 - L[..., 3:] * floor[..., None]); g = g * (1 - .75 * ss(.50, .28, e) * floor)[..., None]; c = sheet(); chain(c, along(lambda t: (.10 + .46 * t, .28 + .52 * t - .10 * np.sin(t * 3.1))), .24); put(c, C, (-.01, -.10), 1.12, 171, 1.2)
L = arr(c).copy(); L[..., 3] *= ss(-.47, -.40, Y + .035 * np.sin(X * 41) + .03 * np.sin(X * 23 + 1)); g = over(g, np.dstack([np.clip(L[..., :3] * 1.15, 0, 1), L[..., 3]]), (.30, .28, .22))
def rubble(d, n):
    r = np.random.default_rng(9)
    for i in range(26): a = r.uniform(0, 6.28); x, y, s = np.cos(a) * r.uniform(.26, .48), -.43 + np.sin(a) * .09, r.uniform(.025, .075); w = np.sort(r.uniform(0, 6.28, 6)); v = int(r.uniform(74, 142)); d.polygon([(n * (.5 + (x + s * np.cos(b)) * .5), n * (.5 - (y + s * .8 * np.sin(b)) * .5)) for b in w], fill=(v, int(v * .92), int(v * .80), 255))
finish(over(g, drawn(rubble), (0, 0, 0)), 'anchor')
# Counterweight: he is there, and it is here
def swap(d, n):
    for s in (1, -1):
        p = [(s * .60 * np.cos(a), s * (.10 + .52 * np.sin(a))) for a in np.linspace(.50, 2.45, 40)]; l, r_ = [], []
        for i in range(39): a, b = np.array(p[i]), np.array(p[i + 1]); o = np.array([-(b - a)[1], (b - a)[0]]) / np.hypot(*(b - a)); w = .012 + .030 * i / 39; l.append(a + o * w); r_.append(a - o * w)
        tip, way = np.array(p[-1]), np.array(p[-1]) - np.array(p[-3]); way = way / np.hypot(*way); o = np.array([-way[1], way[0]]); poly = l + [tip + o * .115, tip + way * .19, tip - o * .115] + r_[::-1]
        d.polygon([(n * (.5 + x * .5), n * (.5 - y * .5)) for x, y in poly], fill=(196, 178, 142, 255))
g = over(ground(GREEN), drawn(swap), (.2, .2, .15)); c = sheet(); put(c, sprite('counter'), (-.42, -.04), .92, 0, 1.35); put(c, C, (.44, .02), .74, 20, 1.25); finish(lay(g, c), 'counterweight')
# Ride: behind it, heels in the dirt
g = streaks(ground(RUST), 180, (.30, -.05), .42, 1.0); c = sheet(); im = sprite('ride'); chain(c, [(-.50, .20), (-.08, .17)], .20); put(c, im, (.26, -.10), 1.28, 0, 1.35); put(c, C, (-.60, .22), .62, 84, 1.25); finish(lay(g, c), 'ride')
# Death Knell: everybody hears it
g = ground((.34, .22, .10)); r = np.hypot(X, Y - .02)
for k, q in enumerate((.50, .63, .76)): g = g + np.array([.62, .45, .22]) * (np.exp(-((r - q) / .018) ** 2) * (.9 - .22 * k))[..., None]
c = sheet(); put(c, sprite('bell'), (0, -.06), 1.30, 0, 1.25); L = arr(c).copy(); L[..., 3] *= ss(-.64, -.44, Y); L[..., :3] = np.clip(L[..., :3] * 1.15, 0, 1); finish(over(g, L, (.45, .32, .15)), 'death_knell')
