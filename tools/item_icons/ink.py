"""Turns a rendered model into an ink drawing: flat muted colours, solid black shadows, hatching where light turns to shade, a thick outline, a blot of the group's colour behind it."""
import cv2, numpy as np
from scipy import ndimage as nd
def hexc(h): return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], np.float32) / 255
def blur(a, s): return cv2.GaussianBlur(a.astype(np.float32), (0, 0), max(s, .3))
def step(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def film(x): x = np.maximum(x, 0) * .8; return np.clip((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0, 1) ** (1 / 2.2)
def grain(n, seed, scales):
    r = np.random.default_rng(seed); a = sum(blur(r.standard_normal((n, n)), s * n / 640) * s * w for s, w in scales); return (a / a.std()).astype(np.float32)
BLACK = hexc("0b0a0c"); BLOT = {"weapon": ("8f4a30", "5c2c1f"), "body": ("5f7050", "38452f"), "abilities": ("566488", "323b57")}
def slope(v): return np.hypot(cv2.Sobel(v, cv2.CV_32F, 1, 0), cv2.Sobel(v, cv2.CV_32F, 0, 1))

def draw(c, a, N, glow, group, seed, *, bright=0., even=.55, hatch=1., details=1., sat=1.3, bare=False):
    """c: linear light times opacity, a: opacity, N: which way each point faces, glow: what shines by itself. bright lifts the shadows; even: how much dark and light parts are brought together."""
    n = len(a); k = n / 640; a = a.astype(np.float32); N = N.astype(np.float32); y, x = np.mgrid[0:n, 0:n] / (n - 1.)
    hot = glow * (c.max(-1) > .3); shine = c / np.maximum(c.max(-1, keepdims=True), 1e-3)                    # what shines by itself stays flat and pale
    c = film(c * 1.7 / np.maximum(a, .02)[..., None]).astype(np.float32) * (a[..., None] > .02); rough = grain(n, seed, ((1.5, .6), (5, 1)))
    form = np.clip(N @ np.array([-.55, .55, .63], np.float32), 0, 1); l = .4 * c.mean(-1) + .6 * c.max(-1)
    L = blur(.55 * l + .55 * form * (.35 + .65 * blur(l, 12 * k)), 1.6 * k) + .012 * rough; lo, hi = np.percentile(L[a > .5], (4, 97)); L = np.clip((L - lo) / max(hi - lo, .05), 0, 1)
    near = blur(L * a, 26 * k) / np.maximum(blur(a, 26 * k), .05); L = np.clip(L + (.47 - near) * even + bright, 0, 1)          # dark metal still shows its form
    col = cv2.bilateralFilter(c, 0, .12, 9 * k); m = col.max(-1, keepdims=True) + 1e-3; hue = col / m; grey = hue.mean(-1, keepdims=True); hue = np.clip(grey + (hue - grey) * (1 + (sat - 1) * 1.6 - 1.0 * (hue.max(-1, keepdims=True) - hue.min(-1, keepdims=True))), 0, 1.2)       # dull colours gain a little, loud ones lose
    base = hue * (.42 + .42 * step(m, .2, .8)); light, mid = np.clip(base * 1.25 + .10, 0, 1), base * .80
    s1, s2 = step(L, .60, .62)[..., None], step(L, .26, .28)[..., None]; f = mid * (1 - s1) + light * s1
    w = (L - .26) / .17; h = step(np.sin((x * .8 + y) * 294 + rough * .5), w * 2 - 1.1, w * 2 - .8) * (L > .26) * (L < .44); f = f * (1 - .9 * hatch * h[..., None])
    f = BLACK + (f - BLACK) * s2
    e = np.sqrt(sum(slope(blur(N[..., i], 1.2 * k)) ** 2 for i in range(3))) * k; inner = step(blur(e, .8 * k), .55, .9)[..., None]; det = step(slope(blur(c.mean(-1), 1.5 * k)) * k, .30, .46)[..., None] * details
    crowd = lambda v: v * (1 - .85 * step(blur(v[..., 0], 7 * k), .30, .52)[..., None]); inner, det = crowd(inner), crowd(det)          # where lines crowd together they would only make a black patch
    f = f * (1 - inner) + BLACK * inner; f = f * (1 - .85 * det) + BLACK * .85 * det
    hot = step(blur(hot, 1.2 * k), .4, .6)[..., None]; f = f * (1 - hot) + (.10 + .74 * shine + .10 * shine.mean(-1, keepdims=True)) * hot
    A, B = map(hexc, BLOT[group]); rim = (step(np.clip(N @ np.array([.80, .15, -.05], np.float32), 0, 1), .62, .66) * (blur(a, 3 * k) > .55))[..., None] * (1 - s2); f = f * (1 - rim) + rim * np.clip(A * 1.45, 0, 1)
    out = nd.distance_transform_edt(a < .5) + rough * .7 * k; line = (1 - step(out, .016 * n - 1, .016 * n + 1))[..., None]; M = step(blur(a, .8 * k), .35, .65)[..., None]
    if bare: return np.dstack([np.clip(BLACK * (1 - M) + f * M, 0, 1), np.clip(line[..., 0] + M[..., 0], 0, 1)])
    spot = step(.40 + .025 * grain(n, seed + 1, ((3, .5), (14, 1), (40, 1))) - np.hypot(x - .5, y - .47), -.004, .004)[..., None]; back = (B + (A - B) * spot) * (1 + .03 * grain(n, 5, ((1, 1), (2, 1)))[..., None])
    drop = step(blur(np.roll(a, (int(.03 * n),) * 2, (0, 1)), 1.5 * k), .4, .6)[..., None]; back = back * (1 - .75 * drop); back = back * (1 - line) + BLACK * line
    return np.clip(back * (1 - M) + f * M, 0, 1)
