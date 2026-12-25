"""The evening sky over Knellwater, for reflections and shade: sky.py OUT.hdr"""
import sys
import numpy as np
from scipy import ndimage

W, H = 768, 384
SUN = np.array([-.55, .62, -.46])                                    # towards the sun, as in the arena's look


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(p, seed, octaves=5):
    """Cloudy noise at points in space."""
    g = np.random.default_rng(seed); n = 48
    v = ndimage.gaussian_filter(g.standard_normal((n, n, n)), .8, mode="wrap"); v /= v.std()
    s, a, t = 0, 1.0, 0
    for _ in range(octaves):
        s = s + a * ndimage.map_coordinates(v, [(p[..., i] * 6) % n for i in range(3)], order=1, mode="grid-wrap"); t += a * a
        p = p * 2.03 + 3.1; a *= .55
    return .5 + .20 * s / np.sqrt(t)


def main(out):
    th = np.pi * (np.arange(H) + .5) / H; ph = 2 * np.pi * ((np.arange(W) + .5) / W - .5)
    ph, th = np.meshgrid(ph, th)
    d = np.stack([np.sin(th) * np.cos(ph), np.cos(th), np.sin(th) * np.sin(ph)], -1)
    sun = SUN / np.linalg.norm(SUN)
    c = d @ sun; y = d[..., 1]
    near = np.clip(c, 0, 1)[..., None]
    low = np.exp(-np.clip(y, 0, 1) * 3.2)[..., None]
    sky = np.array([.075, .150, .290]) * (1 - low) + low * (np.array([.36, .30, .36]) + near ** 2 * np.array([1.05, .52, .16]))
    sky = sky + near ** 6 * [.75, .42, .18] + near ** 60 * [4.0, 2.5, 1.2]
    q = d / np.maximum(np.abs(y), .12)[..., None]                    # clouds lie in a sheet
    n = noise(np.stack([q[..., 0] * .55, q[..., 2] * 1.1, np.zeros_like(y)], -1), 3)
    m = noise(np.stack([q[..., 0] * .55 + sun[0] * .12, q[..., 2] * 1.1 + sun[2] * .12, np.zeros_like(y)], -1), 3)
    cover = smooth(.50, .72, n)[..., None] * smooth(.02, .16, y)[..., None]
    lit = np.clip(.5 + (n - m) * 7, 0, 1)[..., None]
    cloud = np.array([.17, .18, .25]) + lit * (np.array([.50, .36, .32]) + near ** 2 * np.array([1.9, 1.05, .52]))
    sky = sky * (1 - cover * .85) + cloud * cover * .85
    ground = np.array([.30, .235, .175]) + np.clip(d[..., :1] * -.5 + .5, 0, 1) ** 2 * np.array([.12, .080, .040])   # sunlit paving throws light back up
    t = smooth(-.10, .02, y)[..., None]
    px = np.clip(ground * (1 - t) + sky * t, 0, 50)
    e = np.ceil(np.log2(np.maximum(px.max(-1), 1e-9))); k = 256 / 2.0 ** e
    rgbe = np.concatenate([np.clip(px * k[..., None], 0, 255), (e + 128)[..., None]], -1).astype(np.uint8)
    with open(out, "wb") as f:
        f.write(f"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y {H} +X {W}\n".encode()); f.write(rgbe.tobytes())


if __name__ == "__main__": main(sys.argv[1])
