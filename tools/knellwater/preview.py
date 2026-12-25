"""Contact sheet of kit pieces, rendered with Blender. For checking only: preview.py OUT.png PIECE..."""
import sys, math, pathlib, time
import numpy as np
import kit
from mesh import write_glb
import mesh


def render(pieces, out, tex, size=(1600, 1000), top=False):
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    tmp = pathlib.Path(out).parent / "glb" / "x"; tmp.mkdir(parents=True, exist_ok=True)
    link = tmp.parent / "tex"
    if not link.exists(): link.symlink_to(pathlib.Path(tex).resolve())
    x = 0; row = 0; far = 0
    for name, m in pieces:
        lo, hi = m.bounds()
        write_glb(tmp / f"{name}.glb", m)
        bpy.ops.import_scene.gltf(filepath=str(tmp / f"{name}.glb"))
        for o in bpy.context.selected_objects:
            if o.parent is None: o.location.x += x - lo[0]
        x += hi[0] - lo[0] + .5; far = max(far, hi[1])
    for mat in bpy.data.materials:                                  # the baked shade
        nt = mat.node_tree; b = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if not b: continue
        inp = b.inputs["Base Color"]
        vc = nt.nodes.new("ShaderNodeVertexColor"); vc.layer_name = "Color"
        mul = nt.nodes.new("ShaderNodeMixRGB"); mul.blend_type = "MULTIPLY"; mul.inputs[0].default_value = 1
        if inp.links: nt.links.new(inp.links[0].from_socket, mul.inputs[1])
        else: mul.inputs[1].default_value = inp.default_value
        nt.links.new(vc.outputs[0], mul.inputs[2]); nt.links.new(mul.outputs[0], inp)
    s = bpy.context.scene
    sun = bpy.data.objects.new("s", bpy.data.lights.new("s", "SUN")); sun.data.energy = 4; sun.data.color = (1, .82, .62); sun.data.angle = .03
    sun.rotation_euler = (math.radians(50), 0, math.radians(-50)); s.collection.objects.link(sun)
    w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (.35, .45, .62, 1); w.node_tree.nodes["Background"].inputs[1].default_value = .8
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.0 if not top else -1.2)); p = bpy.context.object
    pm = bpy.data.materials.new("p"); pm.use_nodes = True; pm.node_tree.nodes["Principled BSDF"].inputs[0].default_value = (.10, .10, .095, 1); p.data.materials.append(pm)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); s.collection.objects.link(cam); s.camera = cam
    cam.data.lens = 60
    mid = x / 2; d = max(x * 1.75, far * 3.4, 4)
    pitch = math.radians(55 if top else 38)
    cam.location = (mid, -d * math.cos(pitch), far * .4 + d * math.sin(pitch)); cam.rotation_euler = (math.radians(90) - pitch, 0, 0)
    s.render.engine = "CYCLES"; s.cycles.samples = 24; s.cycles.use_denoising = False
    s.render.resolution_x, s.render.resolution_y = size; s.render.filepath = str(out); s.view_settings.view_transform = "AgX"; s.view_settings.exposure = .8
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    out, tex, *names = sys.argv[1:]
    done = []
    for n in names:
        t = time.time(); f, *a = n.split(":")
        m = getattr(kit, f)(*[eval(v) for v in a] or [1])
        print(n, m.triangles(), "triangles", round(time.time() - t, 1), "s"); done.append((n.replace(":", "_"), m))
    render(done, out, tex)
