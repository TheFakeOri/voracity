"""The parts Phase is built from: plates, tubes, rings, screws. Started by make.py."""
import bpy,bmesh,math,random
from mathutils import Vector as V, Matrix as M
COL=None
MATS=['white','graphite','fabric','rubber','metal','brass','yellow','stripe','green','violet','visor','liquid','cyan','ink']
def V3(p): return V(p)
def link(me,name):
  o=bpy.data.objects.new(name,me); COL.objects.link(o); return o
def make(name,vs,fs,mat,bone,bevel=0.0,seg=2,smooth=True,sub=0,ang=35):
  me=bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in vs],[],fs); me.validate(); me.update()
  bm=bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bm.to_mesh(me); bm.free()
  o=link(me,name); o['mat']=mat; o['bone']=bone if isinstance(bone,str) else '|'.join(f'{b}:{w}' for b,w in bone)
  if sub: m=o.modifiers.new('s','SUBSURF'); m.levels=sub; m.render_levels=sub
  if bevel: m=o.modifiers.new('b','BEVEL'); m.width=bevel; m.segments=seg; m.limit_method='ANGLE'; m.angle_limit=math.radians(ang); m.harden_normals=False
  for p in me.polygons: p.use_smooth=smooth
  if smooth: o['smooth']=ang
  return o
def frame(axis,front):
  axis=V(axis).normalized(); f=V(front)
  if abs(axis.dot(f.normalized()))>.999: f=V((0,-1,0)) if abs(axis.y)<.9 else V((1,0,0))
  f=(f-axis*f.dot(axis)).normalized(); return f,f.cross(axis).normalized()    # front, side
def spt(a,n):
  c,s=math.cos(a),math.sin(a); return math.copysign(abs(c)**(2/n),c),math.copysign(abs(s)**(2/n),s)
def ring(p,F,Sd,rx,ry,n,angs): return [V(p)+F*(ry*spt(a,n)[0])+Sd*(rx*spt(a,n)[1]) for a in angs]
def loft(name,rings,mat,bone,m=24,cap=True,**k):
  """rings: (p,F,S,rx,ry[,n])"""
  vs,fs=[],[]
  ang=[2*math.pi*i/m for i in range(m)]
  for r in rings: vs+=ring(r[0],r[1],r[2],r[3],r[4],r[5] if len(r)>5 else 2,ang)
  for j in range(len(rings)-1):
    for i in range(m): a=j*m+i; b=j*m+(i+1)%m; fs.append((a,b,b+m,a+m))
  if cap: fs+= [tuple(range(m-1,-1,-1)),tuple(range((len(rings)-1)*m,len(rings)*m))]
  return make(name,vs,fs,mat,bone,**k)
def plate(name,rings,thick,mat,bone,m=14,**k):
  """rings: (p,F,S,rx,ry,a0,a1[,n]) angles in degrees from the front"""
  outer,inner=[],[]
  for r in rings:
    n=r[7] if len(r)>7 else 2.3
    ang=[math.radians(r[5]+(r[6]-r[5])*i/(m-1)) for i in range(m)]
    outer+=ring(r[0],r[1],r[2],r[3]+thick,r[4]+thick,n,ang); inner+=ring(r[0],r[1],r[2],r[3],r[4],n,ang)
  R=len(rings); N=R*m; fs=[]
  for j in range(R-1):
    for i in range(m-1):
      a=j*m+i; fs.append((a,a+1,a+1+m,a+m)); fs.append((N+a+m,N+a+1+m,N+a+1,N+a))
  for i in range(m-1): fs.append((i+1,i,N+i,N+i+1)); a=(R-1)*m+i; fs.append((a,a+1,N+a+1,N+a))
  for j in range(R-1): a=j*m; fs.append((a,a+m,N+a+m,N+a)); a=j*m+m-1; fs.append((a+m,a,N+a,N+a+m))
  k.setdefault('bevel',.004)
  return make(name,outer+inner,fs,mat,bone,**k)
def dome(name,c,axis,front,r,amax,thick,mat,bone,m=28,R=8,a0=0,**k):
  """a cap: r=(side,front,along)"""
  ax=V(axis).normalized(); F,Sd=frame(ax,front); outer,inner=[],[]
  for j in range(R):
    t=math.radians(a0+(amax-a0)*j/(R-1))
    for i in range(m):
      a=2*math.pi*i/m; am=1.0
      if callable(amax): pass
      for L,g in((outer,thick),(inner,0)): L.append(V(c)+ax*math.cos(t)*(r[2]+g)+(F*math.cos(a)*(r[1]+g)+Sd*math.sin(a)*(r[0]+g))*math.sin(t))
  N=R*m; fs=[]
  for j in range(R-1):
    for i in range(m):
      a=j*m+i;b=j*m+(i+1)%m
      if j==0 and a0==0: 
        fs.append((a+m,b+m,0)); fs.append((N,N+b+m,N+a+m)); continue
      fs.append((a,b,b+m,a+m)); fs.append((N+a+m,N+b+m,N+b,N+a))
  for i in range(m):
    a=(R-1)*m+i;b=(R-1)*m+(i+1)%m; fs.append((a,b,N+b,N+a))
    if a0>0: fs.append((i,N+i,N+(i+1)%m,(i+1)%m))
  k.setdefault('bevel',.004)
  o=make(name,outer+inner,fs,mat,bone,**k)
  bm=bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS'); bm.to_mesh(o.data); bm.free()
  return o
def box(name,c,size,mat,bone,rot=None,bevel=.006,seg=2,taper=(1,1),**k):
  vs=[]
  for z in(-1,1):
    t=1 if z<0 else 0
    for x,y in((-1,-1),(1,-1),(1,1),(-1,1)): vs.append(V((x*size[0]/2*(taper[0] if z>0 else 1),y*size[1]/2*(taper[1] if z>0 else 1),z*size[2]/2)))
  R=rot if rot is not None else M.Identity(3)
  vs=[V(c)+R@v for v in vs]
  return make(name,vs,[(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],mat,bone,bevel=bevel,seg=seg,**k)
def cyl(name,p0,p1,r0,r1,mat,bone,m=20,rings=None,**k):
  p0,p1=V(p0),V(p1); ax=p1-p0; F,Sd=frame(ax,(0,-1,0) if abs(ax.normalized().y)<.9 else (0,0,1))
  prof=rings or [(0,r0),(1,r1)]
  k.setdefault('bevel',.0025)
  return loft(name,[(p0+ax*t,F,Sd,r,r) for t,r in prof],mat,bone,m=m,**k)
def torus(name,c,nrm,R,r,mat,bone,M1=48,m=10,a0=0,a1=360,rz=None,front=(0,0,1),n=2,**k):
  nrm=V(nrm).normalized(); F,Sd=frame(nrm,front); vs,fs=[],[]; full=abs(a1-a0-360)<1e-3; cnt=M1 if full else M1+1
  for j in range(cnt):
    a=math.radians(a0+(a1-a0)*j/M1); d=F*math.cos(a)+Sd*math.sin(a)
    for i in range(m):
      u,w=spt(2*math.pi*(i+.5)/m,n); vs.append(V(c)+d*(R+r*u)+nrm*((rz or r)*w))
  for j in range(M1):
    for i in range(m):
      a=j*m+i;b=j*m+(i+1)%m; x=((j+1)%cnt)*m; fs.append((a,b,x+(i+1)%m,x+i))
  if not full: fs+=[tuple(range(m)),tuple(range((cnt-1)*m,cnt*m))]
  return make(name,vs,fs,mat,bone,**k)
def curve(ps,n):
  ps=[V(p) for p in ps]; q=[ps[0]*2-ps[1]]+ps+[ps[-1]*2-ps[-2]]; out=[]
  for i in range(1,len(q)-2):
    for k in range(n):
      t=k/n; a,b,c,d=q[i-1],q[i],q[i+1],q[i+2]
      out.append(.5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
  return out+[ps[-1]]
def hose(name,ps,r,mat,bone,n=9,m=10,ribs=0,**k):
  c=curve(ps,n); rings=[]
  for i,p in enumerate(c):
    ax=(c[min(i+1,len(c)-1)]-c[max(i-1,0)]); F,Sd=frame(ax,(0.13,-.31,.9)); rings.append((p,F,Sd,r*(1+(ribs if i%2 else 0)),r*(1+(ribs if i%2 else 0))))
  return loft(name,rings,mat,bone,m=m,**k)
def sector(name,c,nrm,up,r0,r1,a0,a1,h,mat,bone,k=8):
  nrm=V(nrm).normalized(); F,Sd=frame(nrm,up); vs=[]
  for z in(0,h):
    for r in(r0,r1):
      for i in range(k+1):
        a=math.radians(a0+(a1-a0)*i/k); vs.append(V(c)+nrm*z+(F*math.cos(a)+Sd*math.sin(a))*r)
  n=k+1; fs=[]
  for i in range(k):
    fs+=[(2*n+i,2*n+i+1,3*n+i+1,3*n+i),(i,i+1,2*n+i+1,2*n+i),(n+i,3*n+i,3*n+i+1,n+i+1)]
  fs+=[(0,2*n,3*n,n),(k,n+k,3*n+k,2*n+k)]
  return make(name,vs,fs,mat,bone,smooth=False)
def trefoil(name,c,nrm,up,R,bone,h=.0015):
  o=[cyl(name+'_disc',V(c),V(c)+V(nrm).normalized()*h,R,R,'yellow',bone,m=28,bevel=0)]
  c2=V(c)+V(nrm).normalized()*h
  for i in range(3): o.append(sector(name+f'_b{i}',c2,nrm,up,R*.30,R*.86,i*120-30,i*120+30,h,'ink',bone))
  o.append(cyl(name+'_dot',c2,c2+V(nrm).normalized()*h,R*.18,R*.18,'ink',bone,m=14,bevel=0)); return o
def mirror(objs):
  out=[]
  for o in objs:
    c=o.copy(); c.data=o.data.copy(); c.name=o.name.replace('_l','_r') if '_l' in o.name else o.name+'_r'; COL.objects.link(c)
    for v in c.data.vertices: v.co.x*=-1
    c.data.flip_normals(); c['bone']=o['bone'].replace('_l','_#').replace('_r','_l').replace('_#','_r'); out.append(c)
  return out
