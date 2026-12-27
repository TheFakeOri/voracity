"""The portraits of the menu and the fight display: every fighter in a scene of their own.

    python tools/portraits.py shoot WORK [ID ...]                       takes the fighters and what is around them from the game's models, with Blender (pip install bpy)
    python tools/portraits.py paint WORK assets/ui/portraits [ID ...]   paints sky, light and smoke between and over those layers (needs numpy and opencv)

--quick takes small, grainy pictures to try things out. A new fighter needs an entry in SHOTS and one in PAINTINGS, both at the end of portrait_scenes.py.
The menu shows the middle five sixths of the width with the name over the lowest fifth; a fight shows the whole square, very small. So the face is large and high up."""
import math, pathlib, sys
import numpy as np

ROOT = pathlib.Path(__file__).resolve().parent.parent
MODELS = ROOT / 'assets/models'
SIZE, KEPT = 1024, 512


class Shot:
    """One fighter in front of the camera. Everything is placed as the camera sees it, from the head: to the right, up, away from the camera, in metres."""

    def __init__(self, model, clip, at, head, see, yaw=0, pitch=0, lens=60, where=(.5, .36), roll=0, glow=1, sky=(.5, .6, .8), sky_strength=.25, hide=()):
        import bpy
        from mathutils import Euler, Matrix, Vector
        self.bpy, self.Matrix, self.Vector, self.Euler = bpy, Matrix, Vector, Euler
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.scene = bpy.context.scene
        self.layers = {}
        self.fighter = self.load(model, 'fighter')
        for o in self.fighter:
            if o.name.split('.')[0] in hide: o.hide_render = True
        self.rig = next((o for o in self.fighter if o.type == 'ARMATURE'), None)
        if clip: self.pose(self.rig, clip, at)
        self.shine(self.fighter, glow)
        bone, *off = head
        self.head = (self.rig.matrix_world @ self.rig.pose.bones[bone].matrix).translation + Vector(off) if bone else Vector(off)
        yaw, pitch = math.radians(yaw), math.radians(pitch)
        back = Vector((math.sin(yaw) * math.cos(pitch), -math.cos(yaw) * math.cos(pitch), math.sin(pitch)))      # from the head to the camera
        self.turn = back.to_track_quat('Z', 'Y').to_matrix() @ Matrix.Rotation(math.radians(roll), 3, 'Z')
        self.distance = see * lens / 24
        cam = bpy.data.cameras.new('camera')
        cam.lens, cam.sensor_width, cam.sensor_height = lens, 24, 24
        cam.shift_x, cam.shift_y = .5 - where[0], where[1] - .5
        self.camera = bpy.data.objects.new('camera', cam)
        self.camera.matrix_world = Matrix.Translation(self.head + back * self.distance) @ self.turn.to_4x4()
        self.scene.collection.objects.link(self.camera)
        self.scene.camera = self.camera
        self.world(sky, sky_strength)

    def world(self, sky, strength):
        w = self.bpy.data.worlds.new('sky')
        self.scene.world = w
        w.use_nodes = True
        n, l = w.node_tree.nodes, w.node_tree.links
        env, mix = n.new('ShaderNodeTexEnvironment'), n.new('ShaderNodeVectorMath')
        env.image = self.bpy.data.images.load(str(ROOT / 'assets/env/dusk.hdr'))
        mix.operation = 'MULTIPLY'
        mix.inputs[1].default_value = sky
        l.new(env.outputs[0], mix.inputs[0]); l.new(mix.outputs[0], n['Background'].inputs[0])
        n['Background'].inputs[1].default_value = strength

    def collection(self, layer):
        if layer not in self.layers:
            self.layers[layer] = self.bpy.data.collections.new(layer)
            self.scene.collection.children.link(self.layers[layer])
        return self.layers[layer]

    def load(self, model, layer):
        old = set(self.bpy.data.objects)
        acts = set(self.bpy.data.actions)
        self.bpy.ops.import_scene.gltf(filepath=str(MODELS / f'{model}.glb'))
        new = [o for o in self.bpy.data.objects if o not in old]
        for o in [o for o in new if o.name.startswith('Icosphere') and o.parent is None]:      # what the importer draws bones with
            o.hide_render = True
        self.actions = [a for a in self.bpy.data.actions if a not in acts]
        for o in new:
            for c in list(o.users_collection): c.objects.unlink(o)
            self.collection(layer).objects.link(o)
        return new

    def pose(self, rig, clip, at):
        act = next(a for a in self.actions if a.name == clip or a.name.rsplit('.', 1)[0] == clip or a.name.startswith(clip + '_'))
        data = rig.animation_data or rig.animation_data_create()
        for t in data.nla_tracks: t.mute = True
        data.action = act
        if act.slots: data.action_slot = act.slots[0]
        a, b = act.frame_range
        f = a + (b - a) * at
        self.scene.frame_set(int(f), subframe=f % 1)
        self.bpy.context.view_layer.update()

    def still(self, objects, clip, at):
        """The same for a thing, which may have no bones: its parts stay where the clip has them at that moment."""
        rig = next((o for o in objects if o.type == 'ARMATURE'), None)
        if rig: return self.pose(rig, clip, at)
        parts = []
        for o in objects:
            for t in o.animation_data.nla_tracks if o.animation_data else []:
                if t.name.startswith(clip) or t.strips[0].action.name.startswith(clip):
                    o.animation_data.action, o.animation_data.action_slot = t.strips[0].action, t.strips[0].action_slot
                    a, b = o.animation_data.action.frame_range
                    parts.append(o)
        self.scene.frame_set(int(a + (b - a) * at))
        for o, m in [(o, o.matrix_basis.copy()) for o in parts]:
            o.animation_data_clear()
            o.matrix_basis = m

    def shine(self, objects, by):
        for m in {s.material for o in objects for s in o.material_slots if s.material}:
            for n in m.node_tree.nodes if m.node_tree else []:
                if n.type == 'BSDF_PRINCIPLED': n.inputs['Emission Strength'].default_value *= by

    def move(self, objects, matrix):
        for o in objects:
            if o.parent is None: o.matrix_world = matrix @ o.matrix_world
        self.bpy.context.view_layer.update()

    def held(self, model, bone, offset=(0, 0, 0), turn=(0, 0, 0), scale=1, glow=1, clip=None, at=0):
        """Puts a model where the game does: at a bone, with the bone's own axes (y up, z ahead)."""
        M = self.Matrix
        new = self.load(model, 'fighter')
        self.shine(new, glow)
        if clip: self.still(new, clip, at)
        x, y, z = offset
        a, b, c = (math.radians(v) for v in turn)
        own = M.Translation((x, -z, y)) @ self.Euler((a, -c, b)).to_matrix().to_4x4() @ M.Scale(scale, 4)
        self.move(new, self.rig.matrix_world @ self.rig.pose.bones[bone].matrix @ M.Rotation(math.radians(-90), 4, 'X') @ own)
        return new

    def spot(self, right, up, away):
        return self.head + self.turn @ self.Vector((right, up, -away))

    def put(self, model, right, up, away, scale=1, turn=(0, 0, 0), layer='fighter', glow=1, clip=None, at=0, facing=False):
        """Puts a model anywhere. `turn` in degrees: lean, roll, spin; seen from the camera with `facing`, otherwise standing upright."""
        M = self.Matrix
        new = self.load(model, layer)
        self.shine(new, glow)
        if clip: self.still(new, clip, at)
        r = self.Euler([math.radians(v) for v in turn]).to_matrix().to_4x4()
        if facing: r = self.turn.to_4x4() @ M.Rotation(math.radians(-90), 4, 'X') @ r
        self.move(new, M.Translation(self.spot(right, up, away)) @ r @ M.Scale(scale, 4))
        return new

    def light(self, side, up, color, watts, size=.6, dist=1.6, layer='fighter', to=(0, 0, 0), spot=None):
        """side: 0 from the camera, 90 from the right, 180 from behind, -90 from the left; up: how high; both in degrees."""
        a, b = math.radians(side), math.radians(up)
        d = self.turn @ self.Vector((math.sin(a) * math.cos(b), math.sin(b), math.cos(a) * math.cos(b)))
        L = self.bpy.data.lights.new('light', 'AREA')
        L.energy, L.color, L.size = watts, color, size
        if spot: L.spread = math.radians(spot)
        o = self.bpy.data.objects.new('light', L)
        aim = self.spot(*to)
        o.location = aim + d * dist
        o.rotation_euler = d.to_track_quat('Z', 'Y').to_euler()
        o.visible_camera = False
        self.collection(layer).objects.link(o)

    def bulb(self, right, up, away, color, watts, radius=.05, layer='fighter'):
        L = self.bpy.data.lights.new('bulb', 'POINT')
        L.energy, L.color, L.shadow_soft_size = watts, color, radius
        o = self.bpy.data.objects.new('bulb', L)
        o.location = self.spot(right, up, away)
        o.visible_camera = False
        self.collection(layer).objects.link(o)

    def wire(self, points, thick, color, strength, layer='fighter'):
        """A glowing thread through the points, as the camera sees them."""
        c = self.bpy.data.curves.new('wire', 'CURVE')
        c.dimensions, c.bevel_depth = '3D', thick
        s = c.splines.new('POLY')
        s.points.add(len(points) - 1)
        for p, q in zip(s.points, points): p.co = (*(self.spot(*q)), 1)
        m = self.bpy.data.materials.new('wire')
        m.use_nodes = True
        b = m.node_tree.nodes['Principled BSDF']
        b.inputs['Base Color'].default_value = (0, 0, 0, 1)
        b.inputs['Emission Color'].default_value, b.inputs['Emission Strength'].default_value = (*color, 1), strength
        o = self.bpy.data.objects.new('wire', c)
        c.materials.append(m)
        self.collection(layer).objects.link(o)

    def take(self, name, work, size, samples):
        s = self.scene
        s.render.engine = 'CYCLES'
        s.cycles.samples, s.cycles.use_denoising, s.cycles.max_bounces, s.cycles.transparent_max_bounces = samples, True, 4, 24
        s.cycles.use_adaptive_sampling, s.cycles.adaptive_threshold, s.cycles.sample_clamp_indirect = True, .03, 4
        s.render.resolution_x = s.render.resolution_y = size
        s.render.film_transparent = True
        s.render.image_settings.file_format, s.render.image_settings.color_depth = 'OPEN_EXR', '16'
        s.render.image_settings.color_mode = 'RGBA'
        for layer in self.layers:
            for n, c in self.layers.items(): c.hide_render = n != layer
            s.cycles.samples = samples if layer == 'fighter' else max(12, samples // 2)
            s.render.filepath = str(work / f'{name}.{layer}.exr')
            self.bpy.ops.render.render(write_still=True)
            i = self.bpy.data.images.load(s.render.filepath)
            i.alpha_mode = 'PREMUL'
            px = np.empty(size * size * 4, np.float32)
            i.pixels.foreach_get(px)
            np.save(work / f'{name}.{layer}.npy', px.reshape(size, size, 4)[::-1].astype(np.float16))
            pathlib.Path(s.render.filepath).unlink()


class Painting:
    """The picture, from back to front. Light adds up here as it does in the world (linear), places are 0 to 1 from the top left."""

    def __init__(self, work, name, size, seed=1):
        import cv2
        self.cv, self.work, self.name, self.n = cv2, work, name, size
        self.rng = np.random.default_rng(seed)
        self.y, self.x = (np.mgrid[0:size, 0:size].astype(np.float32) + .5) / size
        self.im = np.zeros((size, size, 3), np.float32)
        self.fighter = self.layer('fighter')
        self.shape = self.fighter[..., 3]

    def layer(self, name):
        a = np.load(self.work / f'{self.name}.{name}.npy').astype(np.float32)
        return a if len(a) == self.n else self.cv.resize(a, (self.n, self.n), interpolation=self.cv.INTER_AREA)

    def blur(self, a, r):
        """r as a part of the picture's width. Wide ones are done small."""
        px = r * self.n
        k = max(1, int(px / 6))
        small = self.cv.resize(a, (self.n // k, self.n // k), interpolation=self.cv.INTER_AREA) if k > 1 else a
        small = self.cv.GaussianBlur(small, (0, 0), max(px / k, .3))
        return self.cv.resize(small, (self.n, self.n), interpolation=self.cv.INTER_CUBIC) if k > 1 else small

    def noise(self, scale=3, octaves=5, stretch=(1, 1), warp=0, rough=.5):
        """Clouds from 0 to 1."""
        out, weight = np.zeros((self.n, self.n), np.float32), 0
        for o in range(octaves):
            f = scale * 2 ** o
            w, h = max(2, int(f / stretch[0]) + 3), max(2, int(f / stretch[1]) + 3)
            if max(w, h) > self.n: break
            g = self.cv.resize(self.rng.random((h, w), np.float32), (self.n, self.n), interpolation=self.cv.INTER_CUBIC)
            out += g * rough ** o; weight += rough ** o
        out /= weight
        if warp:
            a, b = (self.noise(scale, 3) - .5) * warp * self.n, (self.noise(scale, 3) - .5) * warp * self.n
            out = self.cv.remap(out, self.x * self.n + a, self.y * self.n + b, self.cv.INTER_LINEAR, borderMode=self.cv.BORDER_REFLECT)
        return np.clip((out - .5) * 1.7 + .5, 0, 1)

    @staticmethod
    def step(a, b, v):
        t = np.clip((v - a) / (b - a), 0, 1)
        return t * t * (3 - 2 * t)

    def sky(self, *stops):
        """Colours from top to bottom: (height, colour)."""
        hs = [h for h, _ in stops]
        self.im = np.stack([np.interp(self.y, hs, [c[i] for _, c in stops]) for i in range(3)], -1).astype(np.float32)

    def add(self, mask, color):
        self.im += mask[..., None] * np.float32(color)

    def cover(self, mask, color):
        m = np.clip(mask, 0, 1)[..., None]
        self.im = self.im * (1 - m) + np.float32(color) * m

    def dim(self, mask, by):
        self.im *= 1 - np.clip(mask, 0, 1)[..., None] * by

    def glow(self, x, y, r, color, squash=1, power=2):
        d = np.hypot(self.x - x, (self.y - y) * squash) / r
        self.add(np.exp(-d ** power * 1.5), color)

    def disc(self, x, y, r, color, dark=None, soft=.004, spots=.35):
        """A moon or a sun, with spots on it."""
        d = np.hypot(self.x - x, self.y - y)
        n = self.noise(5, 5, warp=.05)
        c = np.float32(color) * (1 - spots * self.step(.4, .75, n)[..., None])
        if dark is not None: c = c + (np.float32(dark) - c) * self.step(-.2, 1.1, (self.y - y) / r)[..., None]
        m = 1 - self.step(r - soft, r + soft, d)
        self.im = self.im * (1 - m[..., None]) + c * m[..., None]

    def rays(self, x, y, color, count=40, reach=.8, sharp=2.5, inner=0):
        a = np.arctan2(self.y - y, self.x - x) / (2 * np.pi) + .5
        d = np.hypot(self.x - x, self.y - y)
        v = np.zeros_like(a)
        for k in (1, 2.3):
            t = self.rng.random(max(4, int(count * k)), np.float32)
            p = a * len(t); i = p.astype(int) % len(t); f = p % 1; f = f * f * (3 - 2 * f)
            v += t[i] * (1 - f) + t[(i + 1) % len(t)] * f
        self.add((v / 2) ** sharp * np.exp(-(d / reach) ** 2 * 1.5) * self.step(inner, inner + .1, d), color)

    def beam(self, x, y, angle, width, color, reach=1.2, soft=.6):
        """A cone of light; the angle in degrees, 0 to the right, 90 down."""
        dx, dy = self.x - x, self.y - y
        d = np.hypot(dx, dy)
        a = np.abs((np.degrees(np.arctan2(dy, dx)) - angle + 180) % 360 - 180)
        self.add((1 - self.step(width * (1 - soft), width, a)) * np.exp(-d / reach * 1.6) * (.75 + .5 * self.noise(4, 4)), color)

    def smoke(self, color, amount=.8, scale=2.5, where=None, stretch=(1.6, 1), low=.35, high=.8, warp=.25, light=False):
        m = self.step(low, high, self.noise(scale, 6, stretch, warp)) * amount
        if where is not None: m = m * where
        (self.add if light else self.cover)(m, color)

    def ridge(self, height, rough, color, detail=6, seed_scale=3):
        """Hills or treetops against the sky."""
        line = np.zeros(self.n, np.float32)
        for o in range(detail):
            g = self.rng.random(int(seed_scale * 2 ** o) + 3).astype(np.float32)
            line += (np.interp(np.linspace(0, len(g) - 1, self.n), range(len(g)), g) - .5) * rough * .55 ** o
        self.cover(self.step(-.0015, .0015, self.y - (height + line)[None, :]), color)

    def town(self, height, rough, color, count=14):
        """Broken house fronts against the sky."""
        edge = np.sort(self.rng.uniform(0, 1, count))
        tall = height + self.rng.uniform(-.5, .5, count + 1) * rough
        line = tall[np.searchsorted(edge, self.x[0])] + (self.noise(30, 3)[0] - .5) * .03 + np.maximum(self.noise(7, 3)[0] - .6, 0) * rough
        self.cover(self.step(-.0015, .0015, self.y - line[None, :].astype(np.float32)), color)

    def sparks(self, count, color, size=(.0008, .003), where=(0, 1, 0, 1), streak=(0, 0), bright=(.4, 1.6), soft=0, keep=None):
        """Embers, dust, rain. `streak`: how far each one is drawn out, as a part of the width."""
        m = self.n
        a = np.zeros((m, m), np.float32)
        for _ in range(count):
            x, y = self.rng.uniform(*where[:2]) * m, self.rng.uniform(*where[2:]) * m
            r = (self.rng.uniform(0, 1) ** 2.5 * (size[1] - size[0]) + size[0]) * m
            v, l = self.rng.uniform(*bright), self.rng.uniform(.4, 1.2) * m
            if streak == (0, 0):                                                                        # a small soft dot
                k = int(r * 3) + 2
                x0, y0 = int(x) - k, int(y) - k
                if x0 < 0 or y0 < 0 or x0 + 2 * k >= m or y0 + 2 * k >= m: continue
                gy, gx = np.mgrid[y0:y0 + 2 * k + 1, x0:x0 + 2 * k + 1]
                d = np.hypot(gx - x, gy - y) / r
                a[y0:y0 + 2 * k + 1, x0:x0 + 2 * k + 1] += v * np.exp(-d ** 2)
            else: self.cv.line(a, (int(x * 16), int(y * 16)), (int((x + streak[0] * l) * 16), int((y + streak[1] * l) * 16)), v, max(1, round(r)), self.cv.LINE_AA, 4)
        if streak != (0, 0): a = self.blur(a, .0007)
        if soft: a = self.blur(a, soft)
        self.add(np.maximum(a, 0) * (1 if keep is None else keep), color)

    def put(self, name='fighter', bright=1, tint=(1, 1, 1), blur=0, haze=None, haze_by=0):
        """Lays a layer that Blender took over the picture."""
        a = (self.fighter if name == 'fighter' else self.layer(name)).copy()
        if blur: a = self.blur(a, blur)
        c, m = a[..., :3] * np.float32(tint) * bright, np.clip(a[..., 3:], 0, 1)
        if haze is not None: c = c * (1 - haze_by) + np.float32(haze) * m * haze_by
        self.im = self.im * (1 - m) + c

    def finish(self, exposure=1, bloom=.12, contrast=1.08, saturation=1.12, vignette=.35, foot=.35, tint=(1, 1, 1)):
        im = np.maximum(self.im, 0) * exposure * np.float32(tint)
        hot = np.minimum(np.maximum(im - .75, 0), 6)
        im = im + bloom * (self.blur(hot, .008) * 1.2 + self.blur(hot, .03) + self.blur(hot, .09) * .8)
        d = np.hypot(self.x - .5, (self.y - .45) * .9)
        im *= (1 - vignette * self.step(.35, .85, d))[..., None]
        im *= (1 - foot * self.step(.68, 1, self.y))[..., None]                                       # the name stands there
        a = im * .8
        im = np.clip((a * (2.51 * a + .03)) / (a * (2.43 * a + .59) + .14), 0, 1)                     # a film's soft shoulder
        grey = (im @ np.float32([.2126, .7152, .0722]))[..., None]
        im = np.clip(grey + (im - grey) * saturation, 0, 1)
        im = np.where(im <= .0031308, im * 12.92, 1.055 * im ** (1 / 2.4) - .055)
        im = np.clip((im - .45) * contrast + .45, 0, 1)
        if KEPT < self.n: im = self.cv.resize(im, (KEPT * 2, KEPT * 2), interpolation=self.cv.INTER_AREA) if self.n != KEPT * 2 else im
        im = im + .35 * (im - self.cv.GaussianBlur(im, (0, 0), len(im) / 700))
        return (np.clip(im, 0, 1) * 255 + self.rng.random(im.shape)).clip(0, 255).astype(np.uint8)


def main():
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    import portrait_scenes as scenes
    quick = '--quick' in sys.argv
    args = [a for a in sys.argv[1:] if a != '--quick']
    if len(args) < 2 or args[0] not in ('shoot', 'paint'): sys.exit(__doc__)
    work = pathlib.Path(args[1])
    work.mkdir(parents=True, exist_ok=True)
    if args[0] == 'shoot':
        for name in args[2:] or scenes.SHOTS:
            scenes.SHOTS[name](Shot).take(name, work, 420 if quick else SIZE, 20 if quick else 72)
        return
    import cv2
    to = pathlib.Path(args[2])
    for name in args[3:] or scenes.PAINTINGS:
        size = len(np.load(work / f'{name}.fighter.npy', mmap_mode='r'))
        im = scenes.PAINTINGS[name](Painting(work, name, size))[..., ::-1]
        if not quick: cv2.imwrite(str(work / f'{name}.large.png'), im)
        cv2.imwrite(str(to / f'{name}.png'), im if quick else cv2.resize(im, (KEPT, KEPT), interpolation=cv2.INTER_AREA))


if __name__ == '__main__': main()
