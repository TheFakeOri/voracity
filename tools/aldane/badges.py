"""Puts the pictures on Aldane's badges: a ring of tarnished gold with the points of his crown. badges.py WORK. Started by make.py."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')).replace(os.sep, '/') + '/'; W = sys.argv[1] + '/'; O = REPO + 'assets/ui/aldane/'; os.makedirs(O, exist_ok=True); N = 768
y, x = np.mgrid[0:N, 0:N]; X, Y = (x - N / 2 + .5) / (N / 2), -(y - N / 2 + .5) / (N / 2); R, A = np.hypot(X, Y), np.arctan2(X, Y)
def ss(a, b, v): t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def cloudy(s, seed, octaves=4):
    r = np.random.default_rng(seed); o = np.zeros((N, N)); w = 0
    for k in range(octaves): n = int(s * 2 ** k) + 2; o += np.asarray(Image.fromarray(r.random((n, n)).astype(np.float32)).resize((N, N), Image.BICUBIC)) * .5 ** k; w += .5 ** k
    return o / w
def blur(a, k): return np.asarray(Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(k)), float) / 255
def ground(c=(.30, .19, .045), seed=3):
    c = np.array(c); n = cloudy(4, seed); rays = .5 + .5 * np.sin(A * 14 + n * 5); return np.array([.022, .018, .014]) + c * (np.exp(-R * R * 1.9) * (.35 + .9 * n))[..., None] + c * (.16 * rays ** 4 * ss(.15, .8, R))[..., None]
def load(n, scale=1., dx=0., dy=0., light=1.18, tone=(1, 1, 1)):
    im = Image.open(W + 'i_' + n + '.png').convert('RGBA'); s = int(N * scale); im = im.resize((s, s), Image.LANCZOS); c = Image.new('RGBA', (N, N)); c.paste(im, ((N - s) // 2 + int(dx * N), (N - s) // 2 + int(dy * N))); f = np.asarray(c, float) / 255; f = f.copy(); f[..., :3] = np.clip(f[..., :3] * light * np.array(tone), 0, 1) ** .88; return f
def over(img, L, glow=(.40, .27, .08)):
    a = L[..., 3]; soft, line = blur(a, 22), np.clip(blur(a, 3) * 2.2, 0, 1); img = img * (1 - .5 * soft[..., None]) + np.array(glow) * (soft * .30)[..., None]; img = img * (1 - line[..., None]) + np.array([.012, .010, .010]) * line[..., None]; return img * (1 - a[..., None]) + L[..., :3] * a[..., None]
def finish(img, name):
    img = np.clip(img, 0, 1) * (ss(.99, .60, R) * .5 + .5)[..., None]; seg = np.abs(((A / (2 * np.pi) * 12 + .5) % 1) - .5) * 2                    # 0 at a point
    tip = .885 - .085 * np.clip(1 - seg * 2.6, 0, 1); ring = ss(tip - .004, tip + .004, R) * ss(.985, .975, R); lit = .50 + .42 * np.clip(-X * .5 + Y * .8, -1, 1) + .16 * np.cos((R - .925) / .05 * 1.5); worn = cloudy(18, 8)
    gold = np.array([.70, .50, .20]) * (lit * (.45 + .85 * worn))[..., None]; gold = gold * (1 - (ss(.55, .75, cloudy(9, 12)) * .55)[..., None]); edge = np.maximum(ss(.012, 0, np.abs(R - tip)), ss(.012, 0, np.abs(R - .978))); gold = gold * (1 - .8 * edge[..., None])
    gem = np.hypot((np.abs(((A / (2 * np.pi) * 12) % 1) - .5)) / 12 * 2 * np.pi * .935, R - .935); g = ss(.026, .020, gem); gold = gold * (1 - g[..., None]) + (np.array([.02, .02, .025]) + .5 * np.exp(-((gem - .007) / .006) ** 2)[..., None] * .5) * g[..., None]
    shade = ss(tip - .10, tip, R) * .55; img = img * (1 - shade[..., None]); img = img * (1 - ring[..., None]) + gold * ring[..., None]
    Image.fromarray((np.dstack([np.clip(img, 0, 1), ss(.992, .980, R)]) * 255).astype(np.uint8), 'RGBA').resize((256, 256), Image.LANCZOS).save(O + name + '.png')
def drawn(f, k=2):
    im = Image.new('RGBA', (N * k, N * k)); f(ImageDraw.Draw(im), N * k); return np.asarray(im.resize((N, N), Image.LANCZOS), float) / 255
finish(over(ground(), load('tatters', 1.0, 0, 0, 1.35, (1.15, .92, .55))), 'tatters')
finish(over(ground((.20, .17, .11)), load('mask', .98, 0, .02, .80, (1, .95, .84))), 'pallid_mask')
finish(over(ground((.24, .12, .04)), load('curtain', 1.10)), 'stage_curtain')
f = load('exit', 1.0, 0, -.06); pit = ss(1.0, .80, np.hypot(X / .62, (Y + .50) / .20)); g = ground(); g = g * (1 - .92 * pit[..., None]) + np.array([.55, .38, .12]) * (np.exp(-((np.hypot(X / .62, (Y + .50) / .20) - 1) / .05) ** 2) * .55)[..., None]; finish(over(g, f), 'exit_stage')
# Script: a page of the play, and one line of it struck out
def page(d, n):
    q = lambda *p: [(n * (.5 + a * .5), n * (.5 - b * .5)) for a, b in p]; rng = np.random.default_rng(4); c, s = np.cos(-.16), np.sin(-.16); turn = lambda a, b: (a * c - b * s, a * s + b * c)
    left = [(-.42 + .018 * rng.uniform(-1, 1), v) for v in np.linspace(.62, -.62, 16)]; bottom = [(u, -.62 + .035 * rng.uniform(-1, 1)) for u in np.linspace(-.42, .42, 14)]; right = [(.42 + .018 * rng.uniform(-1, 1), v) for v in np.linspace(-.62, .62, 16)]
    d.polygon(q(*[turn(*p) for p in left + bottom + right]), fill=(214, 192, 142, 255)); ink = (52, 38, 22, 255)
    for i, v in enumerate(np.linspace(.44, -.46, 8)):
        long = rng.uniform(.18, .33) if i else .12; a = -.31 if i else -.14; w = []
        for t in np.linspace(0, 1, 46): w.append(turn(a + t * (long + .31 if i else .28), v + .013 * np.sin(t * 60 + i) + .010 * np.sin(t * 137 + 2 * i)))
        d.line(q(*w), fill=ink, width=int(n * (.0085 if i else .016)), joint='curve')
    d.line(q(turn(-.37, -.085), turn(-.1, -.055), turn(.12, -.09), turn(.36, -.05)), fill=(168, 36, 22, 255), width=int(n * .030), joint='curve')
L = drawn(page); stain = cloudy(5, 9)[..., None]; L[..., :3] = L[..., :3] * (.62 + .62 * stain); L[..., :3] *= (.80 + .20 * ss(-.7, .6, Y - X * .3))[..., None]; g = over(ground(), L)
def quill(d, n):
    q = lambda *p: [(n * (.5 + a * .5), n * (.5 - b * .5)) for a, b in p]; a, b = np.array([.33, -.07]), np.array([.66, .66]); way = (b - a) / np.hypot(*(b - a)); side = np.array([-way[1], way[0]]); rng = np.random.default_rng(2); l, r = [], []
    for t in np.linspace(.16, 1, 34): c = a + (b - a) * t + side * .07 * np.sin(t * 2.6); w = .115 * np.sin(min(1, (t - .16) / .84 * 1.05) ** .6 * np.pi) ** .7 if t < .995 else 0; l.append(c + side * w * (1 + rng.uniform(-.16, .05))); r.append(c - side * w * .75 * (1 + rng.uniform(-.2, .05)))
    d.polygon(q(*l, *r[::-1]), fill=(26, 23, 26, 255)); d.line(q(*[a + (b - a) * t + side * .07 * np.sin(t * 2.6) for t in np.linspace(0, .97, 20)]), fill=(150, 122, 74, 255), width=int(n * .012), joint='curve')
finish(over(g, drawn(quill), (0, 0, 0)), 'script')
# Lost Carcosa: a black star between two pale suns, over the towers at the lake
g = np.array([.030, .022, .014]) + np.array([.52, .37, .13]) * (np.exp(-((Y + .30) / .42) ** 2) * (.55 + .6 * cloudy(3, 5)))[..., None]
for cx, cy, r in ((-.40, .34, .20), (.46, .16, .145)): d = np.hypot(X - cx, Y - cy); g = g + np.array([.55, .42, .19]) * (np.exp(-np.maximum(d - r, 0) / .13) * .45)[..., None]; k = ss(r + .008, r - .008, d); g = g * (1 - k[..., None]) + np.array([.90, .80, .54]) * (.80 + .25 * cloudy(10, 7))[..., None] * k[..., None]
water = ss(-.42, -.44, Y); g = g * (1 - water[..., None]) + (np.array([.060, .046, .026]) + np.array([.42, .31, .12]) * (ss(.55, .8, .5 + .5 * np.sin(Y * 95 + 4 * cloudy(6, 14))) * .5 * np.exp(-((X) / .55) ** 2))[..., None]) * water[..., None]
def city(d, n):
    rng = np.random.default_rng(12)
    for u in np.linspace(-.86, .86, 19): h, w = rng.uniform(.08, .46) * (1.15 - .6 * abs(u)), rng.uniform(.022, .045); lean = rng.uniform(-.035, .035); p = [(u - w, -.44), (u - w * .8 + lean * .8, -.44 + h * .72), (u - w * 1.1 + lean * .8, -.44 + h * .74), (u + lean, -.44 + h * 1.25), (u + w * 1.1 + lean * .8, -.44 + h * .74), (u + w * .8 + lean * .8, -.44 + h * .72), (u + w, -.44)]; d.polygon([(n * (.5 + a * .5), n * (.5 - b * .5)) for a, b in p], fill=(17, 13, 10, 255))
L = drawn(city); g = g * (1 - L[..., 3:]) + L[..., :3] * L[..., 3:]
def star(d, n):
    p = []
    for i in range(16): a = i / 16 * 2 * np.pi + .12; r = (.42 if i % 4 == 0 else .25) if i % 2 == 0 else .085; p.append((n * (.5 + (.05 + np.sin(a) * r) * .5), n * (.5 - (.13 + np.cos(a) * r) * .5)))
    d.polygon(p, fill=(9, 8, 11, 255))
finish(over(g, drawn(star), (.75, .55, .22)), 'lost_carcosa')
# the effect: a line of the play, struck out, in the plain style of the other effects
ref = Image.open(REPO + 'assets/ui/lasting/seconds.png').convert('RGBA'); n = ref.size[0]; back = np.asarray(ref, float); mark = tuple(int(v) for v in back[n // 2, int(n * .155)][:3]) if back[n // 2, int(n * .155)][:3].sum() > 300 else (246, 211, 142)
im = ref.resize((n * 8, n * 8), Image.LANCZOS); a = im.getchannel('A'); base = tuple(int(v) for v in back[int(n * .1), n // 2][:3]); im = Image.new('RGBA', im.size, base + (255,)); shade = Image.linear_gradient('L').resize(im.size); im = Image.composite(im, Image.new('RGBA', im.size, tuple(int(v * 1.35) for v in base) + (255,)), shade); d = ImageDraw.Draw(im); u = n * 8
P = lambda *p: [(a * u, b * u) for a, b in p]; w = int(u * .052)
d.line(P((.26, .16), (.74, .16), (.74, .84), (.26, .84), (.26, .16), (.5, .16)), fill=mark + (255,), width=w, joint='curve')
for v, e in ((.32, .62), (.68, .58)): d.line(P((.37, v), (e, v)), fill=mark + (255,), width=w)
d.line(P((.13, .56), (.87, .44)), fill=base + (255,), width=int(w * 3.0)); d.line(P((.13, .56), (.87, .44)), fill=(226, 84, 58, 255), width=int(w * 1.5)); im.putalpha(a); im.resize((n, n), Image.LANCZOS).save(REPO + 'assets/ui/lasting/off_limits.png')
