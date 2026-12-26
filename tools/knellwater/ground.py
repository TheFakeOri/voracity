"""Paving, earth and water of Knellwater, and the map of what has settled on them."""
import numpy as np
from scipy import ndimage
from scipy.spatial import Voronoi
from shapely import affinity
from shapely.geometry import LineString, Point, Polygon, box as rect
from shapely.ops import split, unary_union
from shapely import STRtree, contains_xy, prepare
from mesh import Mesh, stone_tint, unit

HALF = (66.0, 46.0)
EDGE = (66.9, 46.9)            # where the land ends and the lake begins
ABBEY = (31.75, 22.7)          # the old abbey in the middle, up to its moat
MOAT = (34.55, 25.5)           # and the other side of the moat
LAKE = -.35


def field(seed, scale, size=(180, 180)):
    """Smooth random numbers over the map, mean 0 and spread 1. `scale` is the size of a blob in metres."""
    g = np.random.default_rng(seed)
    n = int(np.ceil(size[0] / scale * 3)) + 8
    a = ndimage.gaussian_filter(g.normal(0, 1, (n, n)), 1.5, mode="wrap")
    a = (a - a.mean()) / a.std()
    def at(x, z):
        x, z = np.atleast_1d(x).astype(float), np.atleast_1d(z).astype(float)
        v = ndimage.map_coordinates(a, [z / scale * 3 + n / 2, x / scale * 3 + n / 2], order=1, mode="wrap")
        return v
    return at


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def ring_of(p): return np.asarray(p.exterior.coords)[:-1]


def parts(p):
    if p.is_empty: return []
    return [q for q in (p.geoms if hasattr(p, "geoms") else [p]) if q.geom_type == "Polygon"]


def voronoi(area, spacing, g, jitter=.30):
    """Irregular flagstones that fill `area`."""
    x0, z0, x1, z1 = area.bounds
    s = spacing
    pts = []
    for j, z in enumerate(np.arange(z0 - 2 * s, z1 + 2 * s, s * .87)):
        for x in np.arange(x0 - 2 * s, x1 + 2 * s, s): pts.append([x + (s / 2 if j % 2 else 0), z])
    pts = np.array(pts) + g.normal(0, jitter * s, (len(pts), 2))
    v = Voronoi(pts)
    for r in v.point_region:
        reg = v.regions[r]
        if reg and -1 not in reg: yield Polygon(v.vertices[reg])


def courses(area, deep, wide, g, angle=0.0):
    """Rows of cut slabs, `deep` and `wide` give the smallest and largest size."""
    c = area.centroid
    a = affinity.rotate(area, -angle, origin=c)
    x0, z0, x1, z1 = a.bounds
    z = z0 - .05
    while z < z1:
        d = g.uniform(*deep); x = x0 - g.uniform(0, wide[1])
        while x < x1:
            w = g.uniform(*wide)
            yield affinity.rotate(rect(x, z, x + w, z + d), angle, origin=c); x += w
        z += d


def rings(r0, widths, stones, g, centre=(0, 0)):
    """Wedge-shaped slabs in circles."""
    r = r0
    for w, n in zip(widths, stones):
        off = g.uniform(0, 6.28)
        cuts = off + np.cumsum(g.uniform(.75, 1.25, n)); cuts = off + (cuts - off) * 2 * np.pi / (cuts[-1] - off)
        for i in range(n):
            a = np.linspace(cuts[i - 1] - (2 * np.pi if i == 0 else 0), cuts[i], 5)
            yield Polygon([(centre[0] + k * np.sin(t), centre[1] + k * np.cos(t)) for k, ts in ((r, a), (r + w, a[::-1])) for t in ts])
        r += w


def slab(m, poly, g, y=0.0, joint=.008, bevel=.016, thick=.10, tint=1.0, tilt=.35, worn=.008, mat="flag", warm=.025, spread=.09, turn=None):
    """One paving stone with worn, rounded edges."""
    for p in parts(poly.buffer(-joint, join_style="mitre")):
        if p.area < .012: continue
        q = ring_of(p.simplify(.012))
        if len(q) < 3: continue
        if Polygon(q).exterior.is_ccw: q = q[::-1]                  # clockwise seen from above: faces up in x, z
        out = []
        for i in range(len(q)):                                     # edges chipped by feet and frost
            a, b = q[i], q[(i + 1) % len(q)]
            l = np.linalg.norm(b - a); out.append(a)
            for k in range(1, int(l / .30)): out.append(a + (b - a) * (k + g.uniform(-.2, .2)) / int(l / .30) + np.array([b[1] - a[1], a[0] - b[0]]) / l * g.normal(0, worn * 1.4))
        q = np.array(out)
        c = q.mean(0); n = len(q)
        inner = q + unit(c - q) * bevel * g.uniform(.7, 1.6, (n, 1))
        slope = np.radians(g.normal(0, tilt, 2)); h = y + g.normal(0, .0045)
        def lift(v, d): return np.stack([v[:, 0], h + (v[:, 0] - c[0]) * slope[0] + (v[:, 1] - c[1]) * slope[1] - d, v[:, 1]], -1)
        top, rim, low = lift(inner, 0), lift(q, bevel * .8), lift(q, thick)
        side = unit(np.stack([q[:, 0] - c[0], np.zeros(n), q[:, 1] - c[1]], -1))
        up = np.array([slope[0] * -1, 1, slope[1] * -1])
        a = np.radians(g.integers(4) * 90 if turn is None else turn) + g.normal(0, .06); co, si = np.cos(a), np.sin(a)
        def uv(v): return ((v[:, [0, 2]] - c) @ np.array([[co, -si], [si, co]])) / 2.5 + g0
        g0 = g.random(2)
        t = stone_tint(g, spread, warm) * tint
        pos = np.concatenate([top, rim, rim, low])
        nor = np.concatenate([np.tile(unit(up), (n, 1)), unit(up * .8 + side * .8), unit(side + up * .25), side])
        base = np.concatenate([uv(top), uv(rim), uv(rim), uv(rim) + [0, thick / 2.5]])
        shade = np.repeat([1.0, .90, .78, .42], n)[:, None]
        i = np.arange(n); j = (i + 1) % n
        tri = [[0, k, k + 1] for k in range(1, n - 1)]
        tri = np.concatenate([tri, np.stack([i, i + n, j + n], -1), np.stack([i, j + n, j], -1), np.stack([i + 2 * n, i + 3 * n, j + 3 * n], -1), np.stack([i + 2 * n, j + 3 * n, j + 2 * n], -1)])
        m.add(mat, pos, nor, base, tri, np.concatenate([np.tile(t, (4 * n, 1)) * shade, np.ones((4 * n, 1))], 1))


def cracked(p, g):
    """Breaks a slab in two or three."""
    c = np.array(p.centroid.coords[0]) + g.normal(0, .08, 2)
    out = [p]
    for _ in range(g.integers(1, 3)):
        a = g.uniform(0, np.pi); d = np.array([np.cos(a), np.sin(a)]) * 4; e = np.array([-d[1], d[0]]) / 4
        line = LineString([c - d, *[c + d * t + e * g.normal(0, .035) for t in (-.12, -.05, .04, .11)], c + d])
        out = [q for o in out for q in parts(split(o, line))]
    return out


class Chunks:
    """Ground split into tiles, so that only the ones in view are drawn."""
    def __init__(self, nx=11, nz=9): self.n = (nx, nz); self.m = [[Mesh() for _ in range(nx)] for _ in range(nz)]
    def at(self, x, z):
        i = [int(np.clip((v + e) / (2 * e) * k, 0, k - 1)) for v, e, k in zip((x, z), EDGE, self.n)]
        return self.m[i[1]][i[0]]
    def all(self): return [m for r in self.m for m in r if m.parts]


def earth(chunks, height, colour, lines_x, lines_z, step=.42):
    """The ground between and below the stones, as a height field whose grid keeps to the edges of the water."""
    def lines(e, extra):
        v = np.sort(np.concatenate([np.linspace(-e, e, int(2 * e / step)), extra]))
        keep = [v[0]]
        for a in v[1:]:
            if a - keep[-1] > .09: keep.append(a)
            elif any(abs(a - q) < 1e-9 for q in extra): keep[-1] = a
        return np.array(keep)
    x, z = lines(EDGE[0], lines_x), lines(EDGE[1], lines_z)
    X, Z = np.meshgrid(x, z)
    g = np.random.default_rng(5)
    Y = height(X, Z)
    dzy, dxy = np.gradient(Y, z, x)
    N = unit(np.stack([-dxy, np.ones_like(Y), -dzy], -1))
    C = colour(X, Z, Y)
    P = np.stack([X, Y, Z], -1)
    nx, nz = chunks.n
    bx = np.searchsorted(x, np.linspace(-EDGE[0], EDGE[0], nx + 1)[1:-1]); bz = np.searchsorted(z, np.linspace(-EDGE[1], EDGE[1], nz + 1)[1:-1])
    for j, (z0, z1) in enumerate(zip([0, *bz], [*bz, len(z) - 1])):
        for i, (x0, x1) in enumerate(zip([0, *bx], [*bx, len(x) - 1])):
            s = np.s_[z0:z1 + 1, x0:x1 + 1]; w = x1 - x0 + 1; h = z1 - z0 + 1
            k = np.arange((h - 1) * w).reshape(h - 1, w)[:, :-1].ravel()
            tri = np.stack([k, k + w, k + 1, k + 1, k + w, k + w + 1], -1).reshape(-1, 3)
            chunks.m[j][i].add("earth", P[s].reshape(-1, 3), N[s].reshape(-1, 3), P[s][..., [0, 2]].reshape(-1, 2) / 3, tri, C[s].reshape(-1, 4))


def sheet(m, poly, y, step, mat="water"):
    """A level sheet over a polygon with a hole, as a grid."""
    from shapely import constrained_delaunay_triangles
    for t in parts(constrained_delaunay_triangles(poly)):
        q = ring_of(t)
        m.add(mat, [[a, y, b] for a, b in q], [[0, 1, 0]] * 3, q / 4, [[0, 1, 2]], (1, 1, 1, 1))
    return m
