"""Puts the pictures on the badges of the abilities, and draws the portals and the orb. Started by make.py."""
import numpy as np,sys,os
from PIL import Image,ImageFilter,ImageDraw
REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')).replace(os.sep,'/')+'/'; I=os.getcwd()+'/'; O=REPO+'assets/ui/phase/'; N=1024
y,x=np.mgrid[0:N,0:N]; X=(x-N/2+.5)/(N/2); Y=-(y-N/2+.5)/(N/2); R=np.hypot(X,Y); A=np.arctan2(X,Y)
rng=np.random.default_rng(5)
def ss(a,b,v): t=np.clip((v-a)/(b-a),0,1); return t*t*(3-2*t)
def cloudy(s,seed=0,oct=4):
  r=np.random.default_rng(seed); o=np.zeros((N,N)); w=0
  for k in range(oct): n=int(s*2**k)+2; im=Image.fromarray(r.random((n,n)).astype(np.float32)).resize((N,N),Image.BICUBIC); o+=np.asarray(im)*.5**k; w+=.5**k
  return o/w
V,G,C=np.array([.62,.22,1.]),np.array([.36,1,.10]),np.array([.10,.72,1.])
def ground(c,c2=None):
  c2=c if c2 is None else c2; n=cloudy(5,3); sw=.5+.5*np.sin(A*3+np.log(R+.06)*5+n*4); img=np.array([.020,.022,.032])+c*(.05+.20*np.exp(-R*R*2.2))[...,None]+c2*(.13*sw**3*ss(.05,.4,R))[...,None]
  hexa=np.abs(np.sin(X*34))*np.abs(np.sin((X*.5+Y*.866)*34))*np.abs(np.sin((X*.5-Y*.866)*34)); return img*(1-.35*(hexa<.06))[...,None]
def finish(img,layer,name,glow,accent,front=None):
  """img: ground, layer: RGBA picture on top"""
  img=np.clip(img,0,4)*ss(.875,.865,R)[...,None]
  a=np.zeros((N,N))
  def over(img,L,shadow=True):
    al=L[...,3]; k=Image.fromarray((al*255).astype(np.uint8)); out=np.asarray(k.filter(ImageFilter.MaxFilter(13)).filter(ImageFilter.GaussianBlur(2)),float)/255; soft=np.asarray(k.filter(ImageFilter.GaussianBlur(26)),float)/255
    if shadow: img=img*(1-.55*soft[...,None]); img=img+glow*(soft*.38)[...,None]
    img=img*(1-out[...,None])+np.array([.012,.012,.018])*out[...,None]; return img*(1-al[...,None])+L[...,:3]*al[...,None],np.maximum(out,al)
  # the rim: ceramic, with a light every so often
  r=ss(.868,.876,R)*ss(.985,.975,R); lit=.52+.40*np.clip((-X*.5+Y*.8),-1,1)+.12*np.cos((R-.925)/.055*1.5); rim=np.array([.80,.785,.74])*lit[...,None]*(.86+.22*cloudy(16,8))[...,None]
  seg=np.abs(((A/(2*np.pi)*6+.5)%1)-.5)/6*2*np.pi*.925; clamp=ss(.105,.095,seg); rim=rim*(1-clamp[...,None])+np.array([.10,.105,.125])*(.6+.9*lit)[...,None]*clamp[...,None]; lamp=ss(.060,.050,seg)*ss(.018,.012,np.abs(R-.927)); rim=rim*(1-lamp[...,None])+(accent*1.0+.18)*lamp[...,None]
  edge=np.maximum(ss(.012,.0,np.abs(R-.872)),ss(.012,0,np.abs(R-.981))); rim=rim*(1-.85*edge[...,None]); inner=np.exp(-((R-.858)/.012)**2)*ss(.872,.866,R); img=img+accent*(inner*.9)[...,None]
  img=img*(1-r[...,None])+rim*r[...,None]; al=ss(.992,.980,R)
  img,k=over(img,layer); al=np.maximum(al,k)
  if front is not None: img=img*(1-front[...,3:])+front[...,:3]*front[...,3:]; al=np.maximum(al,front[...,3]*ss(.99,.97,R))
  img=np.clip(img,0,1.0); im=Image.fromarray((np.dstack([img,al])*255).astype(np.uint8),'RGBA').resize((256,256),Image.LANCZOS); im.save(O+name+'.png')
def load(n,scale=1.0,dx=0,dy=0):
  im=Image.open(I+n+'.png'); s=int(N*scale); im=im.resize((s,s),Image.LANCZOS); c=Image.new('RGBA',(N,N)); c.paste(im,((N-s)//2+int(dx*N),(N-s)//2+int(dy*N))); f=np.asarray(c,float)/255; f=f.copy(); f[...,:3]=np.clip((f[...,:3]*1.10)**.92,0,1); return f
none=np.zeros((N,N,4))
def oval(cx,cy,rx,ry,tilt,col,core,seed,inside=None):
  """a doorway: (light to add, cover)"""
  u=(X-cx)*np.cos(tilt)+(Y-cy)*np.sin(tilt); v=-(X-cx)*np.sin(tilt)+(Y-cy)*np.cos(tilt); r=np.hypot(u/rx,v/ry); a=np.arctan2(u/rx,v/ry); n=cloudy(9,seed); rr=r+(n-.5)*.12
  arm=(.5+.5*np.sin(a*3+np.log(r+.04)*5.5+n*5))**2; k=ss(1.0,.95,rr); fill=(col*.05+col*(arm*1.0*ss(0,.5,r))[...,None]+core*(np.exp(-r*r*14)*.9)[...,None]+core*((arm**5)*.5)[...,None])
  d=rr-1; ring=core*(np.exp(-(d/.035)**2)*1.5)[...,None]+col*(np.exp(-np.abs(d)/.13)*.95)[...,None]
  wisps=np.clip(cloudy(14,seed+7)*2.2-.95,0,1)*np.exp(-np.maximum(d,0)*4.5)*(d>0); L=np.zeros((N,N,4)); al=np.clip(np.maximum(k,np.exp(-(d/.09)**2)*1.2),0,1); L[...,:3]=fill*k[...,None]+ring; L[...,3]=al; extra=col*((np.exp(-np.maximum(d,0)/.10)*.55+wisps*.8)*(d>0))[...,None]; return L,extra
w=sys.argv[1:]
g=ground(G); smoke=cloudy(6,21,6); cl=ss(.42,.78,smoke+.28-np.hypot(X-.30,Y-.28)*.55); g=g+(G*.55)[None,None]*(cl*.85)[...,None]+np.array([.7,1,.4])*(cl**4*.5)[...,None]
finish(g,load('fallout',1.12),'fallout',G,G)
g=ground(V); lines=np.zeros((N,N))
for k in range(20):
  a=k/20*2*np.pi+rng.uniform(-.08,.08); d=np.abs(((A-a+np.pi)%(2*np.pi))-np.pi)*R; lines=np.maximum(lines,ss(.018,.004,d)*ss(rng.uniform(.40,.50),.62,R)*ss(.86,.70,R))
for q in(.62,): g=g+V*(np.exp(-((R-q)/.012)**2)*.9)[...,None]
g=g+(V*.7+.35)*lines[...,None]; 
finish(g,load('displacer',.80),'displacement',V,V)
a1,e1=oval(-.26,.13,.31,.50,-.10,V,np.array([1,.80,1]),2); a2,e2=oval(.34,-.20,.25,.42,.12,C,np.array([.80,1,1]),4)
g=ground(V*.7,C*.5)+e1+e2; L=a1.copy(); al=a2[...,3:]; L[...,:3]=L[...,:3]*(1-al)+a2[...,:3]*al; L[...,3]=np.maximum(a1[...,3],a2[...,3]); finish(g,np.clip(L,0,1),'portal',V,V)
def arrow(a0,a1,q,col,h=.050):
  s=(A-a0)%(2*np.pi); span=(a1-a0)%(2*np.pi); body=ss(h*.55,h*.40,np.abs(R-q))*((s<span)); tip=np.zeros((N,N)); at=span; w=.19
  t=(s-at)*q; tip=((t>=0)&(t<w)&(np.abs(R-q)<(w-t)*.62)).astype(float); m=np.maximum(body,tip); f=np.asarray(Image.fromarray((m*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(20)),float)/255; m=np.asarray(Image.fromarray((m*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.5)),float)/255; return col*(f*.8)[...,None]+(col*.75+.28)*m[...,None]
g=ground(C,V); g=g+arrow(-.95,.62,.66,C)+arrow(np.pi-.95,np.pi+.62,.66,V); finish(g,load('switch',.80),'switcharoo',C,V)
d=(Y-X*.52); g=ground(C)+C*(np.exp(-(np.abs(d-.06)/.05)**1.2)*ss(-.1,.5,X)*1.2)[...,None]+(np.exp(-((d-.06)/.014)**2)*ss(-.1,.5,X)*1.3)[...,None]; finish(g,load('switch',1.0,-.02,.02),'switch_pistol',C,C)
f=load('dash',1.0,.05,0); g=ground(V)
for k,(o,s) in enumerate(((-.27,.32),(-.18,.50),(-.09,.75))): b=load('dash',1.0,.05+o,0); g=g*(1-b[...,3:]*s*.5)+(V*1.1)[None,None]*(b[...,3:]*s*(.35+b[...,:3].mean(2,keepdims=True)))
for yy in(.42,.12,-.20,-.50): g=g+(V*.6+.3)*(ss(.010,.004,np.abs(Y-yy-.02*np.sin(X*3)))*ss(-.85,-.6,X)*ss(-.05,-.4,X))[...,None]
finish(g,f,'slipstep',V,V)
g=ground(G,V); n=cloudy(7,31,5); r=R/.44; boil=n; web=np.clip(1-np.abs(cloudy(11,33,3)-.5)*11,0,1)**2; k=ss(1.0,.97,r); nz=np.sqrt(np.clip(1-r*r,0,1)); ball=G*(.10+.75*boil**2)[...,None]+G*((1-nz)**2*1.3)[...,None]+np.array([.85,1,.6])*(web*.95+np.exp(-r*r*5)*.9)[...,None]
g=g+G*(np.exp(-np.maximum(r-1,0)*3.2)*.95*(.6+.8*cloudy(10,40)))[...,None]; rings=np.zeros((N,N,3)); fr=np.zeros((N,N,4)); L=np.zeros((N,N,4)); L[...,:3]=ball; L[...,3]=k
for t,q,fl,col in((.45,.70,.30,V),(-.65,.76,.24,V),(1.6,.66,.34,G)):
  u=X*np.cos(t)+Y*np.sin(t); v=-X*np.sin(t)+Y*np.cos(t); e=np.hypot(u/q,v/(q*fl)); dd=np.abs(e-1)*q*fl/np.maximum(np.hypot(u/q,v/(q*fl)*1/fl)/np.maximum(e,1e-3),.2); m=ss(.017,.007,dd); hide=(v>0)&(r<1); gl=np.exp(-dd/.035)*.5; g=g+col*gl[...,None]; m=np.where(hide,0,m); fr[...,:3]=fr[...,:3]*(1-m[...,None])+(col*.75+.30)*m[...,None]; fr[...,3]=np.maximum(fr[...,3],m)
finish(g,np.clip(L,0,1),'critical_mass',G,V,np.clip(fr,0,1))
