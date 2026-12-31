"""Takes the pictures for Aldane's icons: icons.py WORK MODELS. Started by make.py."""
import bpy, math, sys
from mathutils import Quaternion as Q, Vector as V
WORK, MODELS = sys.argv[sys.argv.index('--') + 1:][:2]
def take(name, model, d, roll, scale, aim, clip=None, t=0.):
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.fps = 30; bpy.ops.import_scene.gltf(filepath=MODELS + model + '.glb'); arm = next((o for o in sc.objects if o.type == 'ARMATURE'), None)
    for o in sc.objects:
        if o.name.startswith('Icosphere'): o.hide_render = True
    for tr in (arm.animation_data.nla_tracks if arm and arm.animation_data else []): tr.mute = True
    if clip:
        a = next(a for a in bpy.data.actions if a.name == clip or a.name.startswith(clip + '_' + arm.name)); arm.animation_data.action = a; arm.animation_data.action_slot = a.slots[0]; s, e = a.frame_range; sc.frame_set(int(s + (e - s) * t))
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND').inputs[0].default_value = (.20, .20, .22, 1)
    D = V(d).normalized(); q = D.to_track_quat('Z', 'Y') @ Q((0, 0, 1), math.radians(roll))
    for power, off, col in ((5.5, (-.6, .8, .8), (1, .94, .82)), (2.6, (.95, .15, -.15), (.92, .86, .76)), (1.0, (0, -.7, .6), (1, .8, .5))):
        l = bpy.data.objects.new('l', bpy.data.lights.new('l', 'SUN')); l.data.energy, l.data.color = power, col; l.rotation_euler = (q @ V(off)).to_track_quat('Z', 'Y').to_euler(); sc.collection.objects.link(l)
    cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = 'ORTHO'; cam.data.ortho_scale = scale; cam.location = V(aim) + D * 12; cam.rotation_mode = 'QUATERNION'; cam.rotation_quaternion = q
    sc.render.engine = 'BLENDER_EEVEE'; sc.render.film_transparent = True; sc.render.resolution_x = sc.render.resolution_y = 768; sc.view_settings.view_transform = 'Standard'; sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'; sc.render.filepath = f'{WORK}/i_{name}.png'; bpy.ops.render.render(write_still=True)
take('tatters', 'tatter', (.25, -.35, 1), -48, 1.62, (0, .38, .02))
take('mask', 'mask', (.30, -1, .10), -8, 1.62, (0, -.12, 0))
take('curtain', 'curtain', (.55, -1, .28), 0, 4.6, (.9, 0, 1.45), 'arm', .55)
take('exit', 'aldane', (.35, -1, .42), 0, 2.45, (0, -.1, .60), 'exit', .55)
take('hand', 'aldane', (.25, -1, -.05), 0, .86, (-.01, -.35, 1.78), 'idle', .1)
take('towers', 'carcosa', (0, -1, .16), 0, 13.5, (0, 0, 1.6), 'idle', 0)
print('WROTE pictures')
