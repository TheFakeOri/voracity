"""The launcher, the swap pistol and the displacer: gun.py fallout|switch|displacer OUT.blend Started by make.py."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy,math
import lib; from lib import *
A=sys.argv[sys.argv.index('--')+1:]
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene
lib.COL=bpy.data.collections.new('parts'); sc.collection.children.link(lib.COL)
X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1)); B='Body'
def rx(a): return M.Rotation(math.radians(a),3,'X')
which=A[0]
if which=='fallout':
  z=.088
  # receiver and grip
  box('rec',(0,.060,.080),(.056,.170,.078),'graphite',B,bevel=.009,seg=3); box('recside',(0,.066,.086),(.064,.120,.046),'white',B,bevel=.006); box('recback',(0,.150,.082),(.046,.040,.058),'metal',B,bevel=.006)
  trefoil('mark1',(.0322,.072,.086),(1,0,0),(0,0,1),.019,B,.0008); trefoil('mark2',(-.0322,.072,.086),(-1,0,0),(0,0,1),.019,B,.0008)
  box('grip',(0,.026,-.022),(.032,.046,.112),'rubber',B,rot=rx(17),bevel=.010,seg=3); box('gripcap',(0,.042,-.078),(.034,.050,.012),'metal',B,rot=rx(17),bevel=.004)
  torus('guard',(0,-.034,.024),(1,0,0),.026,.0045,'metal',B,M1=20,m=6); box('trigger',(0,-.024,.024),(.008,.007,.026),'yellow',B,rot=rx(12),bevel=.002,seg=1)
  # stock
  for s in(1,-1): cyl(f'rod{s}',(s*.016,.150,.092),(s*.016,.262,.080),.0075,.0075,'metal',B,m=10)
  cyl('buffer',(0,.160,.070),(0,.235,.062),.013,.013,'liquid',B,m=14); box('butt',(0,.272,.062),(.040,.030,.118),'rubber',B,rot=rx(5),bevel=.009,seg=3); box('buttplate',(0,.256,.066),(.044,.014,.094),'white',B,rot=rx(5),bevel=.004)
  # frame round the drum
  box('bridge',(0,-.085,.158),(.034,.200,.018),'graphite',B,bevel=.005); box('keel',(0,-.085,.016),(.030,.190,.018),'graphite',B,bevel=.005); box('front',(0,-.175,.086),(.058,.030,.150),'graphite',B,bevel=.010,seg=3); box('back',(0,-.022,.086),(.058,.022,.146),'graphite',B,bevel=.010,seg=3)
  # barrel
  cyl('barrel',(0,-.185,z),(0,-.520,z),.034,.034,'metal',B,m=32); cyl('inner',(0,-.36,z),(0,-.585,z),.0245,.0245,'ink',B,m=24)
  for k,y in enumerate((-.235,-.300,-.365,-.430)): torus(f'coil{k}',(0,y,z),(0,1,0),.0345,.0052,'green' if k%2==0 else 'graphite',B,M1=32,m=8,rz=.007)
  plate('shroud',[(V((0,y,z)),Z,X,.037,.037,-a,a,2.8) for y,a in((-.195,40),(-.205,62),(-.40,62),(-.455,44))],.010,'white',B,m=18,bevel=.003); 
  for s in(1,-1): box(f'slot{s}',(s*.018,-.31,z+.0455),(.007,.120,.006),'graphite',B,bevel=.0015,seg=1)
  loft('muzzle',[(V((0,y,z)),Z,X,r,r) for y,r in((-.492,.036),(-.498,.047),(-.530,.050),(-.560,.050),(-.578,.043))],'graphite',B,m=32,bevel=.002); torus('mglow',(0,-.5785,z),(0,1,0),.034,.0045,'green',B,M1=36,m=8); cyl('mhole',(0,-.565,z),(0,-.5805,z),.030,.030,'ink',B,m=28,bevel=0)
  for a in(45,135,225,315): r=math.radians(a); d=X*math.sin(r)+Z*math.cos(r); box(f'claw{a}',V((0,-.556,z))+d*.049,(.018,.060,.012),'white',B,rot=M((d.cross(-Y),-Y,d)).transposed(),bevel=.003)
  box('fore',(0,-.262,.040),(.042,.125,.036),'rubber',B,bevel=.010,seg=3); 
  for k in range(4): box(f'rib{k}',(0,-.218-.028*k,.0235),(.044,.010,.010),'graphite',B,bevel=.002,seg=1)
  box('sight',(0,-.040,.184),(.030,.060,.030),'graphite',B,bevel=.006); box('lens',(0,-.0705,.187),(.020,.003,.017),'violet',B,bevel=.001,seg=1); box('lensback',(0,-.0095,.187),(.020,.003,.017),'violet',B,bevel=.001,seg=1); box('rail',(0,.060,.124),(.022,.120,.010),'metal',B,bevel=.002)
  hose('feed',[(.024,.120,.100),(.050,.105,.135),(.046,.0,.160),(.034,-.09,.170),(.030,-.170,.150),(.026,-.215,.118)],.0075,'rubber',B,n=8,m=8,ribs=.16)
  hose('feed2',[(-.024,.125,.066),(-.050,.080,.030),(-.040,-.02,.004),(-.028,-.110,.006),(-.026,-.190,.040),(-.022,-.215,.066)],.006,'yellow',B,n=8,m=8)
  D='Drum'; c=V((0,0,z))
  for y0,y1,r in((-.036,-.046,.060),(-.152,-.160,.060)): cyl(f'dplate{y0}',(0,y0,z),(0,y1,z),r,r,'metal',D,m=36,bevel=.002)
  cyl('axle',(0,-.036,z),(0,-.160,z),.014,.014,'metal',D,m=12)
  for k in range(6):
    r=math.radians(60*k); o=X*math.sin(r)*.041+Z*math.cos(r)*.041; cyl(f'can{k}',V((0,-.046,z))+o,V((0,-.152,z))+o,.0175,.0175,'metal',D,m=16,rings=[(0,.0175),(.14,.0175),(.16,.0155),(.84,.0155),(.86,.0175),(1,.0175)],bevel=.001,seg=1); cyl(f'glow{k}',V((0,-.066,z))+o,V((0,-.132,z))+o,.0166,.0166,'green',D,m=16,bevel=0); 
    for y in(-.0405,-.1565): cyl(f'nub{k}{y}',V((0,y-.005,z))+o,V((0,y+.005,z))+o,.008,.008,'brass',D,m=8,bevel=.001,seg=1)
elif which=='switch':
  z=.075
  box('grip',(0,.020,-.012),(.028,.044,.110),'rubber',B,rot=rx(15),bevel=.009,seg=3); box('griplight',(0,-.004,-.016),(.012,.004,.060),'cyan',B,rot=rx(15),bevel=.001,seg=1); box('gripcap',(0,.036,-.066),(.031,.048,.012),'white',B,rot=rx(15),bevel=.004)
  torus('guard',(0,-.034,.022),(1,0,0),.024,.004,'metal',B,M1=20,m=6); box('trigger',(0,-.024,.024),(.007,.006,.024),'cyan',B,rot=rx(12),bevel=.0015,seg=1)
  box('rec',(0,.005,z),(.040,.120,.050),'graphite',B,bevel=.008,seg=3); box('shell',(0,.012,z+.012),(.048,.100,.040),'white',B,bevel=.010,seg=3,taper=(.72,.92)); box('tail',(0,.072,z),(.030,.030,.040),'metal',B,bevel=.006)
  cyl('ring',(0,.030,z+.034),(0,.030,z+.046),.020,.016,'graphite',B,m=24); torus('ringglow',(0,.030,z+.0455),(0,0,1),.0125,.0022,'violet',B,M1=24,m=6)
  # two rails with the charge between them
  for s,n in((1,'up'),(-1,'down')):
    box('rail'+n,(0,-.145,z+s*.026),(.026,.190,.014),'graphite',B,bevel=.004); box('railcap'+n,(0,-.135,z+s*.034),(.030,.140,.010),'white',B,bevel=.004,taper=(1,1)); box('tooth'+n,(0,-.238,z+s*.022),(.022,.022,.026),'metal',B,bevel=.004); box('raillight'+n,(0,-.150,z+s*.0185),(.010,.150,.003),'cyan',B,bevel=.0008,seg=1)
  cyl('core',(0,-.055,z),(0,-.200,z),.0075,.0075,'cyan',B,m=14,bevel=.001,seg=1)
  for k in range(4): torus(f'coil{k}',(0,-.078-.032*k,z),(0,1,0),.0125,.0032,'metal',B,M1=20,m=6,rz=.0045)
  dome('tip',(0,-.205,z),(0,-1,0),(0,0,1),(.012,.012,.012),175,.001,'violet',B,m=16,R=8,bevel=0)
  box('sight',(0,-.045,z+.044),(.010,.030,.012),'graphite',B,bevel=.002); box('sidel',(.0232,.012,z+.010),(.003,.050,.006),'cyan',B,rot=M.Rotation(-.2,3,'Y'),bevel=.0006,seg=1); box('sider',(-.0232,.012,z+.010),(.003,.050,.006),'cyan',B,rot=M.Rotation(.2,3,'Y'),bevel=.0006,seg=1)
  hose('wire',[(.016,.075,z-.005),(.030,.050,z-.028),(.026,-.02,z-.030),(.014,-.060,z-.022)],.004,'rubber',B,n=7,m=7)
elif which=='displacer':
  O=V((0,0,0)); dome('ball',O,(0,0,1),(0,-1,0),(.040,.040,.040),179,.002,'graphite',B,m=28,R=16,bevel=0); torus('band',O,(0,0,1),.043,.006,'white',B,M1=36,m=8,n=3); torus('glow',O,(0,0,1),.0475,.003,'violet',B,M1=36,m=6)
  for d in(X,-X,Y,-Y,Z,-Z): cyl(f'port{tuple(d)}',d*.036,d*.046,.014,.011,'metal',B,m=14); cyl(f'eye{tuple(d)}',d*.044,d*.0475,.007,.006,'violet',B,m=12,bevel=0)
def select(os,act):
  bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in os]; bpy.context.view_layer.objects.active=act
groups={}
for o in list(lib.COL.objects):
  select([o],o)
  for md in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=md.name)
  me=o.data; me.materials.clear(); me.materials.append(bpy.data.materials.get(o['mat']) or bpy.data.materials.new(o['mat']))
  if o.get('smooth'):
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(38))
    for md in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=md.name)
  groups.setdefault(o['bone'],[]).append(o)
for n,os in groups.items():
  select(os,os[0]); bpy.ops.object.join(); o=bpy.context.view_layer.objects.active; o.name=o.data.name=n; o.data.calc_loop_triangles(); print('JOINED',n,len(o.data.loop_triangles))
a=bpy.data.objects.new('dummy',bpy.data.armatures.new('dummy')); sc.collection.objects.link(a)
bpy.ops.wm.save_as_mainfile(filepath=A[1])
