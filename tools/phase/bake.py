"""Paints a model with Cycles: wear, dirt, soft shadows. bake.py OUT.blend [(name, objects, size)] ... Started by make.py."""
import bpy,sys,math,os,struct,json
import numpy as np
A=sys.argv[sys.argv.index('--')+1:]; out=A[0]; jobs=eval(A[1])     # [(name,[objects],size)]
sc=bpy.context.scene; W=os.getcwd(); prefix=A[2]
for a in [o for o in sc.objects if o.type=='ARMATURE']: a.data.pose_position='REST'
sc.render.engine='CYCLES'; pr=bpy.context.preferences.addons['cycles'].preferences
for t in('OPTIX','CUDA'):
  try: pr.compute_device_type=t; pr.get_devices(); break
  except Exception as e: print(e)
for d in pr.devices: d.use=d.type!='CPU'
sc.cycles.device='GPU'; sc.cycles.samples=24; sc.cycles.use_denoising=False
# ---- little language for shader nodes ----
class N:
  def __init__(s,t,o): s.t,s.o=t,o
  def m(s,op,b=None,c=None,clamp=False):
    n=s.t.nodes.new('ShaderNodeMath'); n.operation=op; n.use_clamp=clamp; s.t.links.new(s.o,n.inputs[0])
    for i,x in((1,b),(2,c)):
      if x is None: continue
      if isinstance(x,N): s.t.links.new(x.o,n.inputs[i])
      else: n.inputs[i].default_value=x
    return N(s.t,n.outputs[0])
  def __add__(s,b): return s.m('ADD',b)
  __radd__=__add__
  def __mul__(s,b): return s.m('MULTIPLY',b)
  __rmul__=__mul__
  def __sub__(s,b): return s.m('SUBTRACT',b)
  def __rsub__(s,b): return (s*-1)+b
  def __pow__(s,b): return s.m('POWER',b)
  def abs(s): return s.m('ABSOLUTE')
  def frac(s): return s.m('FRACT')
  def sat(s): return s.m('ADD',0.0,clamp=True)
  def step(s,a,b):
    n=s.t.nodes.new('ShaderNodeMapRange'); n.interpolation_type='SMOOTHSTEP'; s.t.links.new(s.o,n.inputs[0]); n.inputs[1].default_value=a; n.inputs[2].default_value=b; n.inputs[3].default_value=0; n.inputs[4].default_value=1
    if a>b: n.inputs[1].default_value=b; n.inputs[2].default_value=a; n.inputs[3].default_value=1; n.inputs[4].default_value=0
    return N(s.t,n.outputs[0])
def noise(t,scale,det=4,rough=.55,vec=None,dist=0):
  n=t.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=scale; n.inputs['Detail'].default_value=det; n.inputs['Roughness'].default_value=rough; n.inputs['Distortion'].default_value=dist
  t.links.new(vec or t.pos,n.inputs['Vector']); return N(t,n.outputs[0])
def mix(t,f,a,b):
  n=t.nodes.new('ShaderNodeMix'); n.data_type='RGBA'; n.clamp_factor=True
  for sock,x in((n.inputs[0],f),(n.inputs[6],a),(n.inputs[7],b)):
    if isinstance(x,N): t.links.new(x.o,sock)
    elif isinstance(x,tuple): sock.default_value=(*x,1)
    elif isinstance(x,(int,float)): sock.default_value=x
    else: t.links.new(x,sock)
  return N(t,n.outputs[2])
class T:
  def __init__(s,nt): s.nodes,s.links=nt.nodes,nt.links; nt.nodes.clear(); g=s.nodes.new('ShaderNodeNewGeometry'); s.pos=g.outputs['Position']; s.nrm=g.outputs['Normal']; sp=s.nodes.new('ShaderNodeSeparateXYZ'); s.links.new(s.pos,sp.inputs[0]); s.x,s.y,s.z=[N(s,o) for o in sp.outputs]; sn=s.nodes.new('ShaderNodeSeparateXYZ'); s.links.new(s.nrm,sn.inputs[0]); s.up=N(s,sn.outputs[2])
U=float(A[3]) if len(A)>3 else 1.0       # size of details, smaller for guns
def build(mat):
  mat.use_nodes=True; t=T(mat.node_tree); n=mat.name.split('.')[0]
  ao=t.nodes.new('ShaderNodeAmbientOcclusion'); ao.samples=12; ao.inputs['Distance'].default_value=.10*U; AO=N(t,ao.outputs['AO'])
  bv=t.nodes.new('ShaderNodeBevel'); bv.samples=8; bv.inputs['Radius'].default_value=.0055*U
  dt=t.nodes.new('ShaderNodeVectorMath'); dt.operation='DOT_PRODUCT'; t.links.new(bv.outputs[0],dt.inputs[0]); t.links.new(t.nrm,dt.inputs[1]); edge=(1-N(t,dt.outputs['Value'])).step(.004,.09)
  big,mid,fine=noise(t,7/U,5),noise(t,28/U,6,.62),noise(t,160/U,3)
  rust=noise(t,60/U,8,.7); wear=(edge*(rust*1.9-.30)).step(.16,.36); cav=1-AO
  dirt=(cav*1.5+(big-.5)*.9+(1-t.z)*.10*(1 if U==1 else 0)).step(.15,.95)
  scr=noise(t,1,2,.5); 
  mp=t.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(420/U,24/U,60/U); mp.inputs['Rotation'].default_value=(.5,.8,.3); t.links.new(t.pos,mp.inputs[0]); scratch=noise(t,1,2,.5,mp.outputs[0]).step(.665,.71)*noise(t,11/U).step(.48,.62)
  zero=AO*0; E=(0,0,0); em=mix(t,0.0,E,E); height=fine*.10
  def line(v,at,w=.0011): return (v-at).abs().step(w,w*.45)
  if n=='white':
    base=mix(t,mid.step(.3,.7),(.355,.342,.312),(.455,.44,.40)); base=mix(t,dirt*.86,base.o,(.105,.088,.062)); base=mix(t,noise(t,13/U,7,.68).step(.56,.70)*.42,base.o,(.17,.145,.105)); 
    chip=(wear+scratch*.55).sat(); base=mix(t,chip,base.o,(.075,.08,.085)); rough=.40+dirt*.32+(mid-.5)*.25-chip*.08; metal=chip*.75; height=height+chip*-.9+(mid*.25)
    if U==1:
      # joints in the plates: helmet, chest, shins and shoulders
      x=t.x.abs(); g=line(x,.068)*t.z.step(1.64,1.66)*t.y.step(-.09,-.06)+line(t.z,1.735)*x.step(.066,.070)*t.y.step(-.075,-.05)+line(t.z,1.655)*t.y.step(-.02,.0)
      g=g+(line(x+(t.z-1.40)*.55,.085)*t.z.step(1.30,1.31)*t.z.step(1.47,1.46)+line(t.z,1.30)*x.step(.050,.052))*t.y.step(-.07,-.09)*t.z.step(1.5,1.49)*x.step(.2,.19)
      g=g+(line(t.z,.36)+line(t.z,.19)+line(t.z,.80)+line(t.z,.69)); g=g.sat(); base=mix(t,g*.85,base.o,(.025,.025,.027)); height=height+g*-3; rough=rough+g*.2
  elif n in('graphite','ink'):
    c=(.030,.034,.040) if n=='graphite' else (.006,.006,.007); base=mix(t,mid.step(.3,.75),c,tuple(v*1.75 for v in c)); base=mix(t,dirt*.45,base.o,(.085,.075,.06)); chip=(wear+scratch*.6).sat(); base=mix(t,chip,base.o,(.30,.30,.31)); rough=.46+dirt*.25+(mid-.5)*.28-chip*.12; metal=.35+chip*.6; height=height+chip*-.7+mid*.2
  elif n in('metal','brass'):
    c=(.33,.33,.34) if n=='metal' else (.55,.34,.12); base=mix(t,dirt*.8,c,(.05,.042,.035)); base=mix(t,mid.step(.45,.75)*.5,base.o,tuple(v*.45 for v in c)); rough=.30+dirt*.35+(mid-.5)*.3; metal=1-dirt*.5; height=height+mid*.3
  elif n in('yellow','stripe'):
    base=mix(t,mid.step(.3,.7),(.62,.33,.012),(.74,.43,.03))
    if n=='stripe': base=mix(t,((t.x+t.z*.9+t.y*.35)*(21/U)).frac().m('SUBTRACT',.5).abs().step(.235,.265),base.o,(.014,.014,.016))
    base=mix(t,dirt*.7,base.o,(.11,.085,.05)); chip=(wear+scratch*.5).sat(); base=mix(t,chip,base.o,(.10,.10,.10)); rough=.45+dirt*.3; metal=chip*.6; height=height+chip*-.8
  elif n=='fabric':
    v=t.nodes.new('ShaderNodeTexVoronoi'); v.feature='DISTANCE_TO_EDGE'; v.inputs['Scale'].default_value=62; v.inputs['Randomness'].default_value=.12; t.links.new(t.pos,v.inputs['Vector']); hexa=N(t,v.outputs[0]).step(.02,.14)
    folds=noise(t,11,4,.5,dist=1.4); base=mix(t,hexa,(.012,.013,.015),(.042,.045,.052)); base=mix(t,folds.step(.35,.75)*.5,base.o,(.070,.073,.080)); base=mix(t,dirt*.45,base.o,(.10,.085,.065)); rough=.80-hexa*.12; metal=zero; height=hexa*1.5+folds*9+fine*.2
    x=t.x.abs(); 
  elif n=='rubber': base=mix(t,mid,(.014,.014,.016),(.034,.034,.038)); base=mix(t,dirt*.6,base.o,(.10,.085,.065)); base=mix(t,wear*.4,base.o,(.11,.11,.11)); rough=.62+(mid-.5)*.3+dirt*.15; metal=zero; height=mid*.8+fine*.3
  elif n in('green','violet','cyan'):
    c={'green':(.26,1,.045),'violet':(.50,.10,1),'cyan':(.06,.62,1)}[n]; base=mix(t,0.0,tuple(v*.35 for v in c),c); em=mix(t,edge*.6,c,tuple(v*.45 for v in c)); 
    if n=='cyan' and U==1: em=mix(t,((t.z*3+t.x)*95).frac().step(.35,.45)*mid.step(.4,.5),(.03,.30,.50),(.20,.85,1))
    rough=zero+.35; metal=zero
  elif n=='liquid':
    b=noise(t,38,3,.5,dist=2.5).step(.42,.72); base=mix(t,b,(.05,.30,.015),(.16,.75,.04)); em=mix(t,b,(.035,.16,.004),(.20,.72,.03)); rough=zero+.10; metal=zero; height=zero
  elif n=='visor':
    # what looks out of the helmet: a doorway
    hc=(0,-.050,1.705); a16=math.radians(16); vn=(0,-math.cos(a16),math.sin(a16)); q=t.z-hc[2]; y=t.y-hc[1]; u=t.x; v=q*math.cos(a16)+y*math.sin(a16)      # up in the plane of the face
    r=(u*u+v*v)**.5*(1/.094); an=v.m('ARCTAN2',u); turb=noise(t,24,4,.6,dist=.6); lg=(r+.10).m('LOGARITHM',math.e)
    arm=((an*3+lg*6.0+turb*2.6).m('SINE')*.5+.5)**2.6; glow=(arm*r.step(.02,.42)*r.step(1.02,.55)*(turb*1.7-.15)).sat(); heart=r.step(.24,.0)
    em=mix(t,glow,(.008,.002,.022),(.42,.10,1.0)); em=mix(t,(glow*1.4-.65).sat(),em.o,(.75,.62,1)); em=mix(t,heart*.95,em.o,(.40,1,.22)); base=mix(t,0.0,(.010,.006,.02),E); rough=zero+.07; metal=zero; height=zero
  t.base,t.em,t.ao=base,em,AO; t.rough=rough if isinstance(rough,N) else zero+rough; t.metal=metal if isinstance(metal,N) else zero+metal
  cb=t.nodes.new('ShaderNodeCombineColor'); t.links.new(AO.o,cb.inputs[0]); t.links.new(t.rough.sat().o,cb.inputs[1]); t.links.new(t.metal.sat().o,cb.inputs[2]); t.orm=cb.outputs[0]
  bp=t.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value=.55; bp.inputs['Distance'].default_value=.0009*U; t.links.new(height.o,bp.inputs['Height']); t.links.new(bv.outputs[0],bp.inputs['Normal'])
  t.e=t.nodes.new('ShaderNodeEmission'); t.d=t.nodes.new('ShaderNodeBsdfDiffuse'); t.links.new(bp.outputs[0],t.d.inputs['Normal']); t.out=t.nodes.new('ShaderNodeOutputMaterial'); t.img=t.nodes.new('ShaderNodeTexImage'); mat.node_tree.nodes.active=t.img; return t
def select(os_,act):
  bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in os_]; bpy.context.view_layer.objects.active=act
trees={}
for name,objs,size in jobs:
  os_=[bpy.data.objects[o] for o in objs]
  select(os_,os_[0]); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
  for o in os_:
    if not o.data.uv_layers: o.data.uv_layers.new(name='UVMap')
  bpy.ops.uv.smart_project(angle_limit=math.radians(58),island_margin=.0016,area_weight=.4,correct_aspect=False,scale_to_bounds=False); bpy.ops.uv.select_all(action='SELECT'); 
  bpy.ops.uv.pack_islands(margin=.0022,rotate=True,scale=True); bpy.ops.object.mode_set(mode='OBJECT')
  mats=set(m for o in os_ for m in o.data.materials)
  for m in mats:
    if m.name not in trees: trees[m.name]=build(m)
  for kind in('basecolor','orm','normal','emissive'):
    lin=kind in('orm','normal'); im=bpy.data.images.new(f'{name}_{kind}',size,size,alpha=False,float_buffer=False); im.colorspace_settings.name='Non-Color' if lin else 'sRGB'
    for m in mats:
      t=trees[m.name]; t.img.image=im; m.node_tree.nodes.active=t.img
      for l in list(t.out.inputs[0].links): t.links.remove(l)
      if kind=='normal': t.links.new(t.d.outputs[0],t.out.inputs[0])
      else: t.links.new({'basecolor':t.base.o,'orm':t.orm,'emissive':t.em.o}[kind],t.e.inputs[0]); t.links.new(t.e.outputs[0],t.out.inputs[0])
    sc.cycles.samples=16 if kind!='emissive' else 6
    sc.render.bake.margin=6; sc.render.bake.use_clear=True
    bpy.ops.object.bake(type='NORMAL' if kind=='normal' else 'EMIT',margin=6)
    im.filepath_raw=f'{W}/tex/{prefix}{name}_{kind}.png'; im.file_format='PNG'; im.save(); print('BAKED',name,kind)
# ---- geometry for the glb: positions in glTF axes ----
def dump(o):
  me=o.data; me.calc_loop_triangles(); mw=o.matrix_world; n=len(me.loops)
  co=np.array([mw@v.co for v in me.vertices]); vi=np.empty(n,int); me.loops.foreach_get('vertex_index',vi)
  no=np.array([c.vector[:] for c in me.corner_normals]); uv=np.empty(n*2); me.uv_layers.active.data.foreach_get('uv',uv); uv=uv.reshape(-1,2)
  tri=np.array([t.loops[:] for t in me.loop_triangles]).reshape(-1)
  d=dict(pos=co[vi],nor=no,uv=uv,tri=tri)
  if o.vertex_groups:
    names=[g.name for g in o.vertex_groups]; W4=np.zeros((len(me.vertices),4)); J4=np.zeros((len(me.vertices),4),int); used=[]
    for v in me.vertices:
      g=sorted(((x.weight,x.group) for x in v.groups if x.weight>1e-4),reverse=True)[:4]
      if not g: g=[(1,names.index('hand_l' if v.co.x>0 else 'hand_r'))]
      s=sum(w for w,_ in g)
      for k,(w,i) in enumerate(g): W4[v.index,k]=w/s; J4[v.index,k]=i
    d.update(weights=W4[vi],joints=J4[vi],names=np.array(names))
  # weld equal corners
  key=np.round(np.hstack([d['pos']*1e5,d['nor']*1e3,d['uv']*1e5]+([] if 'weights' not in d else [d['weights']*1e3,d['joints']])),0).astype(np.int64)
  _,first,inv=np.unique(key,axis=0,return_index=True,return_inverse=True); inv=inv.reshape(-1)
  r={k:v[first] for k,v in d.items() if k in('pos','nor','uv','weights','joints')}; r['tri']=inv[tri]
  if 'names' in d: r['names']=d['names']
  return r
for name,objs,size in jobs:
  for ob in objs: np.savez(f'{W}/tex/{prefix}{ob if ob.startswith('Phase') else name+'_'+ob}.npz',**dump(bpy.data.objects[ob]))
bpy.ops.wm.save_as_mainfile(filepath=out)
