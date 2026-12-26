"""How the plan of the map is written down: walls, props and lights."""
import numpy as np
import kit

MODELS = "models/knellwater"
g = np.random.default_rng(1207)
walls, props, lights, pieces = [], [], [], {}


# ---- how the plan is written down ----
def wall(x, z, hx, hz=None, angle=0, low=False, height=2.0, core=None):
    """Collision, always together with its twin on the other side of the bell: the fight is fair from both ends."""
    for s in ((1,) if x == z == 0 else (1, -1)):
        w = dict(center=[round(s * x, 3), round(s * z, 3)], half=[hx, hz if hz is not None else hx], angle=angle, circle=hz is None, low=low, height=height)
        if core: w["core"] = core
        walls.append(w)


def put(piece, x, z, yaw=0.0, y=0.0, scale=1.0, **flags):
    """`piece` is a function of kit.py with its arguments, or the path of a model that is already there."""
    if isinstance(piece, str): model = piece
    else:
        f, *a = piece
        name = f.__name__ + "".join("_" + str(v).replace("-", "m").replace(".", "p").replace(" ", "") for v in a)
        pieces[name] = (f, a); model = f"{MODELS}/{name}.glb"
    p = dict(model=model, pos=[round(float(x), 3), round(float(y), 3), round(float(z), 3)], yaw=round(float(yaw), 1) % 360)
    if scale != 1: p["scale"] = round(scale, 3) if np.isscalar(scale) else [round(float(v), 3) for v in scale]
    p.update(flags); props.append(p)


def pair(x, z, one, two, turn=(0, 0), thin=(False, False), **flags):
    """What stands at x, z and what stands on the other side of the bell. Both share a footprint, see wall()."""
    for piece, s, yaw, see in ((one, 1, turn[0], thin[0]), (two, -1, turn[1], thin[1])):
        if piece: put(piece, s * x, s * z, yaw, **(dict(thin=True) if see else {}), **flags)


def lamp(x, z, yaw=0, height=2.75, power=1.0, seed=1, y=0.0):
    put((kit.lamp_post, seed, height), x, z, yaw, y)
    a = np.radians(yaw)
    light(x + .62 * np.cos(a), y + height - .42, z - .62 * np.sin(a), power)


def light(x, y, z, power=1.0, radius=7.0, flicker=False, colour=(6.2, 3.3, 1.35)):
    lights.append(dict(pos=[round(float(x), 3), round(float(y), 3), round(float(z), 3)], color=[round(c * power, 3) for c in colour], radius=radius, flicker=flicker))


def env(name): return f"models/env/{name}.glb"
