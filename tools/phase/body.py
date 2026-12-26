"""Phase's body on Halden's skeleton: body.py HALDEN.glb OUT.blend Started by make.py."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy,math
import lib; from lib import *
A=sys.argv[sys.argv.index('--')+1:]; HAL,OUT=A[0],A[1]
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene
bpy.ops.import_scene.gltf(filepath=HAL)
arm=next(o for o in sc.objects if o.type=='ARMATURE'); arm.name='Phase'; arm.data.pose_position='REST'
for o in list(sc.objects):
  if o.type=='MESH': bpy.data.objects.remove(o,do_unlink=True)
lib.COL=bpy.data.collections.new('parts'); sc.collection.children.link(lib.COL)
B={b.name:(arm.matrix_world@b.head_local,arm.matrix_world@b.tail_local) for b in arm.data.bones}
J=lambda n:B[n][0]
X,FR,UP=V((1,0,0)),V((0,-1,0)),V((0,0,1))
body=[]   # goes into the undersuit
# ---------- undersuit ----------
def H(z,y,rx,ry,n=2.2): return (V((0,y,z)),FR,X,rx,ry,n)
body.append(loft('torso',[H(.84,.012,.05,.05),H(.875,.012,.125,.10),H(.93,.014,.166,.122),H(.99,.014,.163,.118),H(1.06,.014,.146,.106),H(1.12,.014,.142,.104),H(1.20,.014,.152,.113),H(1.30,.014,.168,.124),H(1.38,.016,.172,.122),H(1.44,.018,.150,.105),H(1.49,.012,.098,.082),H(1.53,-.004,.074,.074),H(1.60,-.03,.068,.070)],'fabric','spine_02',m=32))
sh,el,wr=J('upperarm_l'),J('lowerarm_l'),J('hand_l')
F1,S1=frame(el-sh,(0,-1,0.0)); F2,S2=frame(wr-el,(0.0,-.3,1))
arml=[loft('uarm_l',[(sh-(el-sh).normalized()*.035,F1,S1,.050,.052)]+[(sh.lerp(el,t),F1,S1,r,r) for t,r in((.0,.066),(.25,.062),(.55,.057),(.85,.051),(1,.050))],'fabric','upperarm_l'),
 loft('larm_l',[(el.lerp(wr,t),F2,S2,r,r) for t,r in((-.12,.040),(0,.050),(.2,.054),(.5,.048),(.8,.038),(1.02,.033))],'fabric','lowerarm_l')]
hip,kn,an,ba=J('thigh_l'),J('calf_l'),J('foot_l'),J('ball_l')
F3,S3=frame(kn-hip,(0,-1,0)); F4,S4=frame(an-kn,(0,-1,0))
legl=[loft('thigh_l',[(hip.lerp(kn,t),F3,S3,a,b) for t,a,b in((-.06,.070,.085),(.05,.092,.104),(.25,.092,.104),(.5,.083,.092),(.8,.068,.074),(1,.062,.066))],'fabric','thigh_l'),
 loft('calf_l',[(kn.lerp(an,t)+V((0,o,0)),F4,S4,a,b) for t,a,b,o in((-.08,.054,.056,0),(0,.062,.066,.0),(.22,.066,.072,.016),(.45,.060,.066,.014),(.75,.048,.052,.004),(1.0,.046,.052,.004))],'fabric','calf_l')]
body+=arml+legl+mirror(arml+legl)
# joins: voxel remesh of everything soft
def merge(objs,name):
  dg=bpy.context.evaluated_depsgraph_get(); bm=bmesh.new()
  for o in objs:
    me=o.evaluated_get(dg).to_mesh(); me.transform(o.matrix_world); bm.from_mesh(me); o.evaluated_get(dg).to_mesh_clear()
  me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
  for o in objs: bpy.data.objects.remove(o,do_unlink=True)
  o=link(me,name); o['bone']='auto'; return o
def soften(o,vox,it,tris):
  bpy.context.view_layer.objects.active=o; o.select_set(True)
  m=o.modifiers.new('r','REMESH'); m.mode='VOXEL'; m.voxel_size=vox; m.use_smooth_shade=True
  m=o.modifiers.new('sm','SMOOTH'); m.factor=.5; m.iterations=it
  m=o.modifiers.new('d','DECIMATE'); m.ratio=.1
  dg=bpy.context.evaluated_depsgraph_get(); m.ratio=1; n=len(o.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.polygons)*2; m.ratio=min(1,tris/n)
  for md in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=md.name)
  o.select_set(False)
link_=link
suit=merge(body,'Suit'); soften(suit,.008,10,11000); suit['mat']='fabric'; suit['auto']=1
# ---------- gloves ----------
def glove():
  h0=J('hand_l'); mid=J('middle_01_l'); ax=(mid-h0); parts=[]
  idx,pin=J('index_01_l'),J('pinky_01_l'); side=(pin-idx).normalized(); nrm=ax.normalized().cross(side).normalized()
  FF,SS=nrm,(ax.normalized().cross(nrm)).normalized(); w=(pin-idx).length/2+.014
  parts.append(loft('palm',[(h0-ax.normalized()*.03,FF,SS,.034,.032),(h0,FF,SS,.034,.027,2.4),(h0+ax*.45,FF,SS,w*.95,.021,2.8),(h0+ax*.95+(idx+pin-2*mid)*.25,FF,SS,w,.017,2.8),(h0+ax*1.12+(idx+pin-2*mid)*.25,FF,SS,w*.86,.012,2.6)],'rubber','hand_l'))
  for f,r in(('thumb',.0135),('index',.0118),('middle',.0122),('ring',.0116),('pinky',.0102)):
    ps=[J(f'{f}_0{i}_l') for i in(1,2,3)]; end=ps[2]+(ps[2]-ps[1]).normalized()*max(.02,(ps[2]-ps[1]).length*.86); ps.append(end)
    if f=='thumb': ps.insert(0,h0+ax*.12)
    rs=[]; 
    for i,p in enumerate(ps):
      a=(ps[min(i+1,len(ps)-1)]-ps[max(i-1,0)]); fF,fS=frame(a,nrm); rs.append((p,fF,fS,r*(1.1 if i<len(ps)-1 else .8),r*(1.1 if i<len(ps)-1 else .8)))
    a=(ps[-1]-ps[-2]).normalized(); fF,fS=frame(a,nrm); rs.append((ps[-1]+a*r*.7,fF,fS,r*.45,r*.45))
    parts.append(loft(f,rs,'rubber','hand_l',m=10))
  g=merge(parts,'Glove_l'); soften(g,.0030,5,3000); g['mat']='rubber'; g['auto']=1
  plates=[]
  c=h0+ax*.55-nrm*0; out=nrm if nrm.z>0 else -nrm
  R=M((SS,ax.normalized(),out)).transposed()
  plates.append(box('knuckle_l',h0+ax*.62+out*.022,(w*1.55,ax.length*.72,.012),'white','hand_l',rot=R,bevel=.005))
  plates.append(box('knucklelight_l',h0+ax*.62+out*.0285,(w*.9,.006,.004),'green','hand_l',rot=R,bevel=.001,seg=1))
  for f in('index','middle','ring','pinky'):
    p,q=J(f+'_01_l'),J(f+'_02_l'); a=(q-p).normalized(); o2=(out-a*out.dot(a)).normalized(); plates.append(box(f+'plate_l',p.lerp(q,.5)+o2*.0125,(.016,(q-p).length*.7,.006),'graphite',f+'_01_l',rot=M((a.cross(o2),a,o2)).transposed(),bevel=.002,seg=1))
  return [g]+plates
gl=glove()
# ---------- helmet ----------
hc=V((0,-.050,1.705)); vn=V((0,-math.cos(math.radians(16)),math.sin(math.radians(16)))); HB='head'
def helm():
  o=dome('helmet',hc,(0,0.18,1),(0,-1,0),(.120,.138,.128),146,.010,'white',HB,m=48,R=18,bevel=0)
  cut=cyl('cut',hc+vn*.04,hc+vn*.30,.098,.112,'white',HB,m=48,bevel=0)
  bo=o.modifiers.new('bo','BOOLEAN'); bo.object=cut; bo.operation='DIFFERENCE'; bo.solver='EXACT'
  bpy.context.view_layer.objects.active=o; bpy.ops.object.modifier_apply(modifier='bo'); bpy.data.objects.remove(cut,do_unlink=True)
  m=o.modifiers.new('b','BEVEL'); m.width=.003; m.segments=2; m.limit_method='ANGLE'; m.angle_limit=math.radians(45)
  fc=hc+vn*.106
  dome('visor',hc+vn*.020,vn,(0,0,1),(.094,.094,.112),74,.004,'visor',HB,m=40,R=10,bevel=0)
  torus('bezel',fc-vn*.012,vn,.096,.0125,'graphite',HB,M1=56,m=10,rz=.018,n=3.2)
  torus('bezelglow',fc+vn*.006,vn,.0905,.0042,'violet',HB,M1=56,m=8)
  for a in range(0,360,45):
    d=X*math.sin(math.radians(a+22.5))+vn.cross(X).normalized()*math.cos(math.radians(a+22.5)); p=fc+d*.099+vn*.002; cyl(f'bolt{a}',p,p+vn*.006,.0055,.0048,'metal',HB,m=8,bevel=.001,seg=1)
  # crest and jaw
  plate('crest',[(hc+V((x,0,0)),UP,FR,.139,.129,a,b,2.05) for x,a,b in((-.021,-118,30),(-.013,-124,36),(.013,-124,36),(.021,-118,30))],.013,'graphite',HB,m=22,bevel=.004)
  for i,a in enumerate((-8,-34,-60,-86)):
    r=math.radians(a); p=hc+UP*math.cos(r)*.143+FR*math.sin(r)*.153; nn=(UP*math.cos(r)/.143+FR*math.sin(r)/.153).normalized(); box(f'crestlight{i}',p,(.012,.030,.006),'violet' if i<3 else 'green',HB,rot=M((X,nn.cross(X),nn)).transposed(),bevel=.0015,seg=1)
  for s in(1,-1):
    e=hc+V((s*.118,.012,-.012)); cyl(f'ear{s}',e,e+V((s*.030,0,0)),.050,.042,'graphite',HB,m=28,rings=[(0,.052),(.55,.052),(.75,.044),(1,.042)],bevel=.002)
    torus(f'earglow{s}',e+V((s*.0305,0,0)),(s,0,0),.029,.0035,'green',HB,M1=28,m=6); cyl(f'earcap{s}',e+V((s*.028,0,0)),e+V((s*.036,0,0)),.021,.017,'metal',HB,m=16)
    box(f'cheek{s}',hc+V((s*.094,-.066,-.082)),(.034,.070,.050),'white',HB,rot=M.Rotation(s*-.55,3,'Z')@M.Rotation(.25,3,'X'),bevel=.009)
    hose(f'mouthhose{s}',[hc+V((s*.045,-.112,-.098)),hc+V((s*.095,-.098,-.128)),hc+V((s*.132,-.03,-.125)),hc+V((s*.128,.012,-.060))],.0105,'rubber',HB,n=8,m=8,ribs=.16)
  cyl('filter',hc+V((0,-.100,-.092)),hc+V((0,-.150,-.122)),.038,.034,'metal',HB,m=24,rings=[(0,.040),(.5,.040),(.55,.034),(.7,.034),(.75,.039),(1,.036)]); cyl('filtergrill',hc+V((0,-.150,-.122)),hc+V((0,-.153,-.124)),.027,.027,'rubber',HB,m=20,bevel=.001)
  cyl('ant',hc+V((-.128,.045,.02)),hc+V((-.142,.085,.205)),.0035,.0018,'metal',HB,m=6,bevel=0); cyl('antbase',hc+V((-.127,.042,.0)),hc+V((-.130,.052,.045)),.009,.007,'graphite',HB,m=10); dome('anttip',hc+V((-.1422,.0855,.207)),(0,0,1),(0,-1,0),(.005,.005,.005),175,.0008,'violet',HB,m=8,R=6,bevel=0)
helm()
NK=[('spine_03',.75),('neck_01',.25)]
loft('collarring',[(V((0,.004,1.488)),V((0,-1,.12)).normalized(),X,.128,.118,2.2),(V((0,-.004,1.515)),V((0,-1,.12)).normalized(),X,.126,.116,2.2),(V((0,-.010,1.545)),V((0,-1,.12)).normalized(),X,.112,.106,2.2),(V((0,-.010,1.548)),V((0,-1,.12)).normalized(),X,.090,.088,2.2),(V((0,-.004,1.50)),V((0,-1,.12)).normalized(),X,.088,.086,2.2)],'graphite',NK,m=40,cap=False,bevel=.003)
torus('collarglow',(0,-.0075,1.5325),(0,.12,1),.1205,.0032,'violet',NK,M1=48,m=6)
# ---------- torso armour ----------
S3B='spine_03'
def T(z,rx,ry,a,y=.014,n=2.4): return (V((0,y,z)),FR,X,rx,ry,-a,a,n)
plate('chest',[T(1.215,.150,.118,30),T(1.235,.158,.124,46),T(1.29,.170,.134,58),T(1.36,.176,.136,60),T(1.415,.168,.126,56),T(1.458,.142,.108,46),T(1.478,.124,.098,34)],.017,'white',S3B,m=26,bevel=.006,seg=3)
def side_p(s): return plate(f'rib_l' if s>0 else 'rib_r',[(V((0,.014,z)),FR,X,rx,ry,s*a0,s*a1,2.4) for z,rx,ry,a0,a1 in((1.20,.156,.118,58,112),(1.26,.166,.126,66,120),(1.33,.174,.130,70,122))],.010,'graphite',S3B,m=12)
side_p(1); side_p(-1)
for i,(z,h,rx,ry,a,b) in enumerate(((1.165,.040,.150,.112,40,'spine_02'),(1.115,.040,.144,.107,38,'spine_01'),(1.067,.040,.148,.108,34,'spine_01'))):
  plate(f'abs{i}',[T(z-h/2,rx,ry,a-5),T(z-h/2+.008,rx+.004,ry+.004,a),T(z+h/2-.008,rx+.004,ry+.004,a+2),T(z+h/2,rx,ry,a-3)],.010,'white' if i==0 else 'graphite',b,m=16)
# the core in the chest
cc=V((0,-.146,1.345)); cn=V((0,-1,.10)).normalized()
cyl('corebase',cc,cc+cn*.022,.056,.050,'graphite',S3B,m=32,rings=[(0,.060),(.6,.060),(1,.052)]); torus('coreglow',cc+cn*.0225,cn,.041,.0055,'green',S3B,M1=36,m=8); cyl('corecap',cc+cn*.016,cc+cn*.028,.030,.024,'metal',S3B,m=6,bevel=.003)
for a in(0,120,240):
  d=(UP*math.cos(math.radians(a))+X*math.sin(math.radians(a))); box(f'coreclaw{a}',cc+cn*.024+d*.045,(.014,.012,.030),'white',S3B,rot=M((d.cross(cn),-cn,d)).transposed(),bevel=.003)
for s in(1,-1):
  box(f'chestlight{s}',(s*.098,-.139,1.408),(.050,.010,.009),'violet',S3B,rot=M.Rotation(s*.50,3,'Z')@M.Rotation(.30,3,'X')@M.Rotation(-s*.22,3,'Y'),bevel=.002)
  box(f'vent{s}',(s*.103,-.1375,1.275),(.052,.012,.052),'graphite',S3B,rot=M.Rotation(s*.55,3,'Z'),bevel=.004)
  for k in range(3): box(f'ventslat{s}{k}',(s*.1045,-.1425,1.260+k*.015),(.040,.010,.006),'metal',S3B,rot=M.Rotation(s*.55,3,'Z')@M.Rotation(.5,3,'X'),bevel=.0015,seg=1)
  # straps over the shoulders to the drive on the back
  hose(f'strap{s}',[V((s*.105,-.128,1.44)),V((s*.112,-.085,1.492)),V((s*.112,.02,1.515)),V((s*.105,.115,1.478))],.017,'rubber',S3B,n=6,m=8)
plate('back',[(V((0,.014,z)),-FR,X,rx,ry,-a,a,2.5) for z,rx,ry,a in((1.16,.150,.112,46),(1.20,.156,.118,56),(1.32,.172,.130,64),(1.42,.160,.122,58),(1.462,.130,.104,44))],.012,'graphite',S3B,m=20)
# ---------- the drive on the back ----------
bp=V((0,.215,1.315))
box('pack',bp,(.270,.120,.330),'graphite',S3B,bevel=.022,seg=3); box('packcover',bp+V((0,.052,.030)),(.200,.050,.215),'white',S3B,bevel=.014,seg=3); box('packtop',bp+V((0,.0,.172)),(.190,.090,.030),'white',S3B,bevel=.009)
box('packlow',bp+V((0,.030,-.140)),(.215,.085,.060),'stripe',S3B,bevel=.008)
trefoil('mark',bp+V((0,.0775,.030)),(0,1,0),(0,0,1),.058,S3B)
for k in range(4): box(f'packfin{k}',bp+V((-.054+.036*k,.0,.196)),(.012,.074,.026),'metal',S3B,bevel=.002,seg=1)
rn=V((0,1,.34)).normalized(); rc=bp+V((0,.055,.165)); RR=.262
torus('ring',rc,rn,RR,.021,'white',S3B,M1=72,m=12,rz=.024,n=3.4)
torus('ringin',rc,rn,RR-.0235,.0075,'graphite',S3B,M1=72,m=8,rz=.017,n=3)
torus('ringglow',rc,rn,RR-.0325,.0052,'violet',S3B,M1=72,m=8,rz=.008)
rf,rs=frame(rn,(0,0,1))
for a in range(0,360,60):
  d=rf*math.cos(math.radians(a+30))+rs*math.sin(math.radians(a+30)); box(f'clamp{a}',rc+d*(RR+.001),(.044,.062,.058),'graphite',S3B,rot=M((d.cross(rn),rn,d)).transposed(),bevel=.007); box(f'clamplight{a}',rc+d*(RR+.031),(.020,.026,.006),'green' if a%120 else 'violet',S3B,rot=M((d.cross(rn),rn,d)).transposed(),bevel=.0015,seg=1)
for a in(118,-118,180): d=rf*math.cos(math.radians(a))+rs*math.sin(math.radians(a)); hose(f'spoke{a}',[rc+d*(RR-.02),rc+d*.17,bp+V((d.x*.10,.03,.02+d.z*.02))],.012,'metal',S3B,n=5,m=8)
for s in(1,-1):
  a=bp+V((s*.172,.004,-.150)); b=bp+V((s*.190,-.004,.095)); d=(b-a).normalized()
  cyl(f'tank{s}',a,b,.042,.042,'liquid',S3B,m=24,bevel=0,cap=False); cyl(f'tanklow{s}',a-d*.030,a+d*.028,.046,.049,'metal',S3B,m=24,rings=[(0,.034),(.25,.049),(1,.049)]); cyl(f'tanktop{s}',b-d*.022,b+d*.040,.049,.046,'metal',S3B,m=24,rings=[(0,.049),(.7,.049),(1,.032)]); cyl(f'tankvalve{s}',b+d*.038,b+d*.062,.014,.011,'brass',S3B,m=10)
  torus(f'tankband{s}',a.lerp(b,.5),d,.0445,.0045,'graphite',S3B,M1=24,m=6,rz=.009)
  for k in range(3): 
    q=2*math.pi*k/3+.5; f,sd=frame(d,(0,1,0)); e=f*math.cos(q)+sd*math.sin(q); cyl(f'tankbar{s}{k}',a+e*.047,b+e*.047,.0042,.0042,'graphite',S3B,m=6,bevel=0)
  box(f'tankarm{s}',a.lerp(b,.35)+V((-s*.052,.0,0)),(.050,.045,.030),'graphite',S3B,bevel=.005); box(f'tankarm2{s}',a.lerp(b,.85)+V((-s*.052,.0,0)),(.050,.045,.030),'graphite',S3B,bevel=.005)
  hose(f'airhose{s}',[b+d*.055,b+V((s*.006,-.035,.120)),V((s*.150,.070,1.565)),V((s*.112,.028,1.545))],.0105,'rubber',S3B,n=9,m=8,ribs=.16)
# ---------- arms ----------
P=[]; ua=(el-sh).normalized(); outA=V((.72,0,.69))
UA='upperarm_l'; PB=[('upperarm_l',.7),('clavicle_l',.3)]
F1o,S1o=frame(ua,(.8,0,.6))   # "front" = the outside of the arm
P.append(plate('lame1_l',[(sh.lerp(el,t),F1o,S1o,.069,.069,-a,a,2.2) for t,a in((.40,78),(.44,86),(.56,84),(.60,72))],.009,'white',UA,m=16)); P.append(plate('lame2_l',[(sh.lerp(el,t),F1o,S1o,.064,.064,-a,a,2.2) for t,a in((.60,66),(.64,76),(.73,70),(.77,56))],.009,'graphite',UA,m=16))
fa=(wr-el).normalized(); F2o,S2o=frame(fa,(.75,.0,.66)); LA='lowerarm_l'
P.append(plate('gaunt_l',[(el.lerp(wr,t),F2o,S2o,r,r,-a,a,2.5) for t,r,a in((.16,.055,60),(.24,.060,96),(.55,.056,112),(.86,.046,112),(.95,.043,90))],.011,'white',LA,m=20,bevel=.005)); P.append(plate('gauntin_l',[(el.lerp(wr,t),-F2o,S2o,r,r,-a,a,2.5) for t,r,a in((.28,.057,58),(.55,.053,60),(.84,.044,58))],.007,'graphite',LA,m=12))
P.append(loft('cuff_l',[(wr.lerp(el,.10),F2o,S2o,.044,.044),(wr.lerp(el,.08),F2o,S2o,.050,.050),(wr.lerp(el,-.02),F2o,S2o,.049,.049),(wr.lerp(el,-.05),F2o,S2o,.042,.042)],'rubber',LA,m=20,bevel=.003))
P.append(dome('elbow_l',el+V((.004,.012,-.0)),(.25,.93,-.05),(0,0,1),(.042,.046,.056),72,.009,'white',[('upperarm_l',.5),('lowerarm_l',.5)],m=20,R=6))
L=[]
arm_common=P[:]
right=mirror(arm_common)
# left forearm: a control panel; left shoulder: the big plate with the sign of the doorway
q=el.lerp(wr,.52)+F2o*.069; Rm=M((S2o,fa,F2o)).transposed()
box('panel_l',q,(.058,.090,.014),'graphite',LA,rot=Rm,bevel=.004); box('screen_l',q+F2o*.007,(.042,.060,.005),'cyan',LA,rot=Rm,bevel=.0015,seg=1)
for k in range(3): box(f'key{k}_l',q+F2o*.008+fa*.038+S2o*(.016*(k-1)),(.010,.008,.006),'yellow' if k==1 else 'metal',LA,rot=Rm,bevel=.001,seg=1)
ps=sh+V((.020,.0,.012)); pa=V((.66,-.02,.75))
dome('pauld1_l',ps,pa,(0,-1,0),(.098,.110,.092),84,.013,'white',PB,m=40,R=10,bevel=.005,seg=3); dome('pauld2_l',ps-pa*.012,pa,(0,-1,0),(.103,.115,.080),101,.008,'graphite',PB,m=40,R=5,a0=76,bevel=.003)
pt=ps+pa.normalized()*.1035; torus('paulglow_l',pt+pa.normalized()*(-.0065),pa,.037,.0045,'violet',PB,M1=36,m=8); cyl('pauldisc_l',pt-pa.normalized()*.010,pt+pa.normalized()*.003,.032,.028,'graphite',PB,m=28)
torus('pauldash_l',pt+pa.normalized()*(-.034),pa,.071,.004,'metal',PB,M1=40,m=6)
# right shoulder: smaller, striped, with a spare canister
psr=V((-sh.x-.016,sh.y,sh.z+.008)); par=V((-.70,-.02,.71)); PR=[('upperarm_r',.7),('clavicle_r',.3)]
dome('pauld1_r',psr,par,(0,-1,0),(.086,.096,.082),80,.012,'white',PR,m=36,R=9,bevel=.005,seg=3); dome('pauldstripe_r',psr-par*.004,par,(0,-1,0),(.0905,.1005,.079),93,.0085,'stripe',PR,m=36,R=4,a0=70,bevel=.0025)
box('paulbolt_r',psr+par.normalized()*.095,(.052,.036,.014),'graphite',PR,rot=M((V((0,-1,0)),par.normalized().cross(V((0,-1,0))),par.normalized())).transposed(),bevel=.004)
# ---------- hips and legs ----------
PV='pelvis'
loft('belt',[(V((0,.014,z)),FR,X,rx,ry,2.5) for z,rx,ry in((.975,.176,.130),(.980,.182,.136),(1.022,.170,.127),(1.027,.164,.121))],'rubber',PV,m=40,bevel=.003)
box('buckle',(0,-.128,1.0),(.070,.022,.052),'metal',PV,bevel=.006); box('bucklelight',(0,-.1405,1.0),(.034,.004,.010),'green',PV,bevel=.001,seg=1)
for i,(a,w,h) in enumerate(((52,.052,.070),(100,.060,.085),(-100,.060,.085),(148,.066,.060),(-148,.066,.060))):
  r=math.radians(a); d=FR*math.cos(r)+X*math.sin(r); p=V((0,.014,.985))+FR*math.cos(r)*.152+X*math.sin(r)*.196; R=M((UP.cross(d)*-1,d,UP)).transposed()
  box(f'pouch{i}',p,(w,.040,h),'fabric',PV,rot=R,bevel=.008); box(f'flap{i}',p+d*.004+UP*(h*.32),(w*1.06,.042,h*.40),'rubber',PV,rot=R,bevel=.006); box(f'clip{i}',p+d*.0265+UP*(h*.14),(.014,.006,.016),'metal',PV,rot=R,bevel=.0015,seg=1)
# canisters on the right of the front, like the ones that are shot
for k,a in enumerate((-40,-58,-74)):
  r=math.radians(a); d=FR*math.cos(r)+X*math.sin(r); p=V((0,.014,.945))+FR*math.cos(r)*.150+X*math.sin(r)*.194
  cyl(f'can{k}',p,p+UP*.075,.0175,.0175,'metal',PV,m=14,rings=[(0,.012),(.08,.0175),(.30,.0175),(.32,.0155),(.68,.0155),(.70,.0175),(.92,.0175),(1,.011)],bevel=.0012,seg=1); cyl(f'canlight{k}',p+UP*.025,p+UP*.050,.0163,.0163,'green',PV,m=14,bevel=0)
LG=[]
TH='thigh_l'; F3o,S3o=frame(kn-hip,(.75,-.66,0)); 
LG.append(plate('thighplate_l',[(hip.lerp(kn,t),F3o,S3o,a+.004,b+.004,-w,w,2.4) for t,a,b,w in((.16,.096,.100,34),(.22,.099,.103,52),(.45,.092,.097,56),(.68,.081,.085,50),(.74,.076,.080,34))],.012,'white',TH,m=18,bevel=.005))
LG.append(plate('thighinset_l',[(hip.lerp(kn,t),F3o,S3o,a+.016,b+.016,-w,w,2.4) for t,a,b,w in((.30,.0965,.1005,13),(.34,.0955,.0995,16),(.56,.0885,.0925,16),(.60,.087,.091,12))],.004,'graphite',TH,m=8,bevel=.002))
LG.append(plate('thighstrap_l',[(hip.lerp(kn,t),F3,S3,a,b,-180,180,2.2) for t,a,b in((.38,.0935,.101),(.44,.0915,.098))],.004,'rubber',TH,m=40,bevel=.001))
k0=kn+V((0,-.012,.0)); LG.append(dome('knee_l',k0+V((0,-.006,.004)),(0.05,-1,.10),(0,0,1),(.060,.074,.076),76,.012,'white',[('thigh_l',.4),('calf_l',.6)],m=28,R=8,bevel=.005)); LG.append(torus('kneering_l',k0+V((.004,-.0865,.012)),(0.05,-1,.10),.024,.0045,'metal','calf_l',M1=24,m=6)) ; LG[-1]['bone']='thigh_l:0.4|calf_l:0.6'
CA='calf_l'
LG.append(plate('shin_l',[(kn.lerp(an,t)+V((0,o,0)),F4,S4,a+.004,b+.006,-w,w,2.5) for t,a,b,o,w in((.13,.066,.068,.006,40),(.18,.068,.072,.010,64),(.40,.064,.068,.012,78),(.66,.053,.058,.007,82),(.80,.050,.054,.004,74),(.84,.049,.053,.004,48))],.012,'white',CA,m=20,bevel=.005))
LG.append(plate('calfplate_l',[(kn.lerp(an,t)+V((0,o,0)),-F4,S4,a+.004,b+.004,-w,w,2.4) for t,a,b,o,w in((.18,.068,.072,.012,40),(.24,.068,.073,.016,58),(.50,.060,.065,.013,58),(.62,.055,.060,.008,44))],.008,'graphite',CA,m=14))
LG.append(box('shinlight_l',kn.lerp(an,.42)+V((.002,-.0805,0)),(.010,.006,.085),'green',CA,rot=M((X,-F4,-(an-kn).normalized())).transposed(),bevel=.0015,seg=1))
# boots
FO='foot_l'; f0=V((an.x,.052,0)); toe=V((ba.x-.004,-.262,0)); fd=(toe-f0).normalized(); fs=fd.cross(UP).normalized()
def bt(t,w,h,z0=.0): return (f0.lerp(toe,t)+UP*(z0+h/2),UP,fs,w,h/2)
def fb(t): return 'foot_l'
rs=[bt(t,w,h,.018)+(2.7,) for t,w,h in((-.06,.022,.050),(.0,.040,.085),(.12,.047,.112),(.32,.047,.105),(.5,.049,.082),(.68,.052,.066),(.86,.050,.054),(.97,.038,.042),(1.03,.018,.026))]
LG.append(loft('boot_l',rs,'rubber','foot_l:FOOT',m=20)); LG.append(loft('bootshaft_l',[(V((an.x,an.y+.004,z)),FR,X,a,b,2.2) for z,a,b in((.070,.052,.060),(.10,.056,.064),(.155,.056,.062),(.165,.050,.056))],'rubber',CA,m=22,bevel=.003))
sole=[(f0.lerp(toe,t),w) for t,w in((-.09,.018),(-.05,.036),(.04,.047),(.2,.049),(.38,.046),(.58,.053),(.76,.057),(.90,.051),(1.0,.035),(1.05,.015))]
vs=[]; 
for z in(.002,.027): 
  for p,w in sole: vs.append(p+fs*w+UP*z)
  for p,w in reversed(sole): vs.append(p-fs*w+UP*z)
n=len(vs)//2; LG.append(make('sole_l',vs,[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]+[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)],'graphite','foot_l:FOOT',bevel=.005))
LG.append(plate('toecap_l',[(f0.lerp(toe,t)+UP*(.018+h/2),UP,fs,w,h/2,-a,a,2.7) for t,w,h,a in((.62,.053,.074,72),(.74,.054,.066,82),(.90,.049,.054,84),(1.0,.034,.044,74))],.007,'white','foot_l:FOOT',m=16)); LG.append(plate('instep_l',[(f0.lerp(toe,t)+UP*(.018+h/2),UP,fs,w,h/2,-a,a,2.7) for t,w,h,a in((.30,.048,.112,50),(.36,.049,.106,62),(.54,.051,.086,62),(.58,.051,.082,52))],.007,'graphite',FO,m=12))
LG.append(box('heel_l',f0+UP*.055+V((0,.012,0)),(.060,.028,.060),'white',FO,bevel=.007))
mirror(LG)
# coat tails: heavy cloth from the belt, open in front
def tail(s):
  rows=[(.985,.186,.142),(.93,.196,.154),(.86,.202,.168),(.77,.204,.180),(.67,.202,.190),(.57,.198,.196),(.50,.194,.198),(.488,.192,.196)]
  lo=(92,94,98,104,111,118,124,130); hi=(177.5,177,175.5,173,170,166,162,157)
  o=plate('tail_l' if s>0 else 'tail_r',[(V((0,.016,z)),FR,X,rx+.004*math.sin(j*1.7),ry,s*a0,s*a1,2.2) for j,((z,rx,ry),a0,a1) in enumerate(zip(rows,lo,hi))],.006,'fabric','TAIL',m=30,bevel=.002)
  plate('hem_l' if s>0 else 'hem_r',[(V((0,.016,z)),FR,X,rx,ry,s*a0,s*a1,2.2) for z,rx,ry,a0,a1 in((.545,.1970,.1975,121,164),(.525,.1960,.1980,122.5,163))],.0075,'yellow','TAIL',m=30,bevel=.001)
tail(1); tail(-1)
# ---------- apply everything, give weights, join ----------
dg=bpy.context.evaluated_depsgraph_get()
mirror(gl[:1]); mirror(gl[1:])
for b in arm.data.bones: b.use_deform = b.name not in('weapon','item','Root')
def select(os,act):
  bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in os]; bpy.context.view_layer.objects.active=act
bpy.context.view_layer.update()
auto=[o for o in lib.COL.objects if o.get('auto')]
for o in auto:
  select([o,arm],arm); bpy.ops.object.parent_set(type='ARMATURE_AUTO')
  un=sum(1 for v in o.data.vertices if not v.groups); print('AUTO',o.name,len(o.data.vertices),len(o.data.polygons),'unweighted',un)
for o in list(lib.COL.objects):
  if o.type!='MESH': continue
  if not o.get('auto'):
    select([o],o)
    for md in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=md.name)
    bone=o['bone']; g={}
    def add(i,b,w):
      if w>.001: (g.get(b) or g.setdefault(b,o.vertex_groups.new(name=b))).add([i],w,'REPLACE')
    for v in o.data.vertices:
      c=v.co
      if bone=='TAIL':
        s='l' if c.x>0 else 'r'; down=min(1,max(0,(.96-c.z)/.34)); mid=min(1,abs(c.x)/.09); w=.72*down*(.5+.5*mid)
        add(v.index,'pelvis',1-w); add(v.index,'thigh_'+s,w*(.5+.5*mid)); add(v.index,'thigh_'+('r' if s=='l' else 'l'),w*(.5-.5*mid))
      elif bone.endswith(':FOOT'):
        s=bone[5]; k=min(1,max(0,(-c.y-.10)/.075)); add(v.index,'foot_'+s,1-k); add(v.index,'ball_'+s,k)
      elif '|' in bone or ':' in bone:
        for part in bone.split('|'): b,w=part.split(':'); add(v.index,b,float(w))
      else: add(v.index,bone,1)
  me=o.data; me.materials.clear()
  m=bpy.data.materials.get(o['mat']) or bpy.data.materials.new(o['mat']); me.materials.append(m)
  for p in me.polygons: p.material_index=0
  if o.get('smooth') or o.get('auto'):
    select([o],o); bpy.ops.object.shade_smooth_by_angle(angle=math.radians(38))
    for md in list(o.modifiers):
      if md.type!='ARMATURE': bpy.ops.object.modifier_apply(modifier=md.name)
soft=[o for o in lib.COL.objects if o['mat'] in('fabric','rubber')]; hard=[o for o in lib.COL.objects if o['mat'] not in('fabric','rubber')]
for name,os in(('PhaseSuit',soft),('PhaseArmor',hard)):
  for o in os:
    if o.parent: mw=o.matrix_world.copy(); o.parent=None; o.matrix_world=mw
    for md in list(o.modifiers): o.modifiers.remove(md)
  select(os,os[0]); bpy.ops.object.join(); o=bpy.context.view_layer.objects.active; o.name=o.data.name=name
  o.data.calc_loop_triangles(); print('JOINED',name,len(o.data.vertices),len(o.data.loop_triangles),[m.name for m in o.data.materials])
  o.parent=arm; o.matrix_parent_inverse=arm.matrix_world.inverted(); md=o.modifiers.new('arm','ARMATURE'); md.object=arm
bpy.ops.wm.save_as_mainfile(filepath=OUT)
