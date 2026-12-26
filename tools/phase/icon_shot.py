"""Takes the picture of a model for an icon. Started by make.py."""
import bpy,sys,math,mathutils
a=sys.argv[sys.argv.index('--')+1:]; src,out,d,roll,scale,aim=a[0],a[1],eval(a[2]),float(a[3]),float(a[4]),eval(a[5]); clip=a[6] if len(a)>6 else None; t=float(a[7]) if len(a)>7 else 0
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; bpy.ops.import_scene.gltf(filepath=src)
for o in sc.objects:
  if o.name.startswith('Icosphere'): o.hide_render=True
arm=next((o for o in sc.objects if o.type=='ARMATURE'),None)
if clip:
  act=next(x for x in bpy.data.actions if x.name.startswith(clip))
  for tr in arm.animation_data.nla_tracks: tr.mute=True
  arm.animation_data.action=act
  try: arm.animation_data.action_slot=act.slots[0]
  except Exception: pass
  sc.frame_set(int(act.frame_range[0]+t*(act.frame_range[1]-act.frame_range[0])))
  if len(a)>8:
    old=set(sc.objects); bpy.ops.import_scene.gltf(filepath=a[8]); J=arm.matrix_world@arm.pose.bones['weapon'].matrix@mathutils.Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))
    for o in [o for o in sc.objects if o not in old and o.parent is None]: o.matrix_world=J@o.matrix_world
for m in bpy.data.materials:
  if m.use_nodes:
    for n in m.node_tree.nodes:
      if n.type=='BSDF_PRINCIPLED': n.inputs['Emission Strength'].default_value*=.55
sc.world=bpy.data.worlds.new('w'); sc.world.use_nodes=True; next(x for x in sc.world.node_tree.nodes if x.type=='BACKGROUND').inputs[0].default_value=(.45,.46,.5,1)
D=mathutils.Vector(d).normalized(); q=D.to_track_quat('Z','Y')@mathutils.Quaternion((0,0,1),math.radians(roll))
for e,off,col in((5.5,(-.6,.8,.9),(1,.97,.92)),(4,(.9,.1,.2),(.75,.65,1)),(3,(-.2,.5,-.8),(.8,.9,1))):
  s=bpy.data.objects.new('s',bpy.data.lights.new('s','SUN')); s.data.energy=e; s.data.color=col; s.rotation_euler=(q@mathutils.Vector(off)).to_track_quat('Z','Y').to_euler(); sc.collection.objects.link(s)
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera=cam; cam.data.type='ORTHO'; cam.data.ortho_scale=scale; cam.location=mathutils.Vector(aim)+D*5; cam.rotation_mode='QUATERNION'; cam.rotation_quaternion=q
sc.render.engine='BLENDER_EEVEE'; sc.render.film_transparent=True; sc.render.resolution_x=sc.render.resolution_y=1024; sc.view_settings.view_transform='Standard'; sc.render.image_settings.file_format='PNG'; sc.render.image_settings.color_mode='RGBA'; sc.render.filepath=out; bpy.ops.render.render(write_still=True)
