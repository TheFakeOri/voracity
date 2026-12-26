"""Writes the .glb files of the game. The skeleton and the moves come out of Halden's file as they are. Started by make.py."""
# Puts the pieces together. A character takes the skeleton and the moves over from another file, untouched.
import json,struct,io,math,sys,os
import numpy as np
from PIL import Image
REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')).replace(os.sep,'/')+'/'; W=os.getcwd(); DST=REPO+'assets/models/phase/'; os.makedirs(DST,exist_ok=True)
def read(p):
  f=open(p,'rb').read(); n=struct.unpack('<I',f[12:16])[0]; return json.loads(f[20:20+n]),f[28+n:]
class G:
  def __init__(s): s.j=dict(asset=dict(version='2.0',generator='voracity'),scene=0,scenes=[],nodes=[],meshes=[],materials=[],textures=[],images=[],samplers=[dict(magFilter=9729,minFilter=9987)],accessors=[],bufferViews=[],buffers=[],skins=[],animations=[]); s.b=bytearray()
  def view(s,data,target=None):
    while len(s.b)%4: s.b.append(0)
    v=dict(buffer=0,byteOffset=len(s.b),byteLength=len(data)); 
    if target: v['target']=target
    s.b+=data; s.j['bufferViews'].append(v); return len(s.j['bufferViews'])-1
  def acc(s,a,typ,target=None,mm=False):
    ct={np.dtype('float32'):5126,np.dtype('uint32'):5125,np.dtype('uint16'):5123,np.dtype('uint8'):5121}[a.dtype]; d=dict(bufferView=s.view(a.tobytes(),target),componentType=ct,count=len(a),type=typ)
    if mm: d['min']=np.atleast_1d(a.min(0)).tolist(); d['max']=np.atleast_1d(a.max(0)).tolist()
    s.j['accessors'].append(d); return len(s.j['accessors'])-1
  def tex(s,path,q=93):
    b=io.BytesIO(); Image.open(path).convert('RGB').save(b,'JPEG',quality=q,subsampling=0); s.j['images'].append(dict(bufferView=s.view(b.getvalue()),mimeType='image/jpeg',name=os.path.basename(path)[:-4])); s.j['textures'].append(dict(source=len(s.j['images'])-1,sampler=0)); return len(s.j['textures'])-1
  def mat(s,name,pre,strength):
    o=s.tex(f'{W}/tex/{pre}_orm.png',90); m=dict(name=name,pbrMetallicRoughness=dict(baseColorTexture=dict(index=s.tex(f'{W}/tex/{pre}_basecolor.png')),metallicRoughnessTexture=dict(index=o)),occlusionTexture=dict(index=o),normalTexture=dict(index=s.tex(f'{W}/tex/{pre}_normal.png',95)))
    if strength: m.update(emissiveTexture=dict(index=s.tex(f'{W}/tex/{pre}_emissive.png')),emissiveFactor=[1,1,1],extensions=dict(KHR_materials_emissive_strength=dict(emissiveStrength=strength))); s.j['extensionsUsed']=['KHR_materials_emissive_strength']
    s.j['materials'].append(m); return len(s.j['materials'])-1
  def mesh(s,name,npz,mat,order=None):
    d=np.load(npz); ax=lambda a:np.stack([a[:,0],a[:,2],-a[:,1]],1).astype(np.float32); uv=d['uv'].astype(np.float32).copy(); uv[:,1]=1-uv[:,1]
    at=dict(POSITION=s.acc(ax(d['pos']),'VEC3',34962,True),NORMAL=s.acc(ax(d['nor']),'VEC3',34962),TEXCOORD_0=s.acc(uv,'VEC2',34962))
    if order is not None:
      m=np.array([order.index(n) for n in d['names']]); at['JOINTS_0']=s.acc(m[d['joints']].astype(np.uint8),'VEC4',34962); at['WEIGHTS_0']=s.acc(d['weights'].astype(np.float32),'VEC4',34962)
    s.j['meshes'].append(dict(name=name,primitives=[dict(attributes=at,indices=s.acc(d['tri'].astype(np.uint32),'SCALAR',34963),material=mat)])); return len(s.j['meshes'])-1
  def save(s,p):
    for k in('skins','animations','materials','textures','images'):
      if not s.j[k]: del s.j[k]
    s.j['buffers']=[dict(byteLength=len(s.b))]; j=json.dumps(s.j,separators=(',',':')).encode(); j+=b' '*(-len(j)%4); b=bytes(s.b)+b'\0'*(-len(s.b)%4)
    open(p,'wb').write(struct.pack('<III',0x46546C67,2,28+len(j)+len(b))+struct.pack('<II',len(j),0x4E4F534A)+j+struct.pack('<II',len(b),0x004E4942)+b); print(p,round((28+len(j)+len(b))/1e6,1),'MB')
def character():
  h,hb=read(REPO+'assets/models/halden/halden.glb'); g=G()
  def copy(i):
    a=dict(h['accessors'][i]); v=h['bufferViews'][a['bufferView']]; o=v.get('byteOffset',0)+a.pop('byteOffset',0); n=dict(SCALAR=1,VEC3=3,VEC4=4,MAT4=16)[a['type']]*4*a['count']; assert a['componentType']==5126 and 'byteStride' not in v; a['bufferView']=g.view(hb[o:o+n]); g.j['accessors'].append(a); return len(g.j['accessors'])-1
  keep=[i for i,n in enumerate(h['nodes']) if 'mesh' not in n]; new={o:k for k,o in enumerate(keep)}
  for i in keep:
    n=dict(h['nodes'][i]); 
    if 'children' in n: n['children']=[new[c] for c in n['children'] if c in new]
    if n['name']=='Halden': n['name']='Phase'; top=new[i]
    g.j['nodes'].append(n)
  sk=h['skins'][0]; order=[h['nodes'][j]['name'] for j in sk['joints']]; g.j['skins']=[dict(joints=[new[j] for j in sk['joints']],inverseBindMatrices=copy(sk['inverseBindMatrices']),name='Phase')]
  for name,ob,pre,st in(('PhaseSuit','PhaseSuit','suit',0),('PhaseArmor','PhaseArmor','armor',float(os.environ.get('GLOW','4')))):
    m=g.mesh(name,f'{W}/tex/{ob}.npz',g.mat('phase_'+pre,pre,st),order); g.j['nodes'].append(dict(name=name,mesh=m,skin=0)); g.j['nodes'][top]['children'].append(len(g.j['nodes'])-1)
  memo={}
  for a in h['animations']:
    if a['name'].startswith(('Sniper','Shotgun_Reload')): continue
    for s in a['samplers']:
      for k in('input','output'):
        if s[k] not in memo: memo[s[k]]=copy(s[k])
    g.j['animations'].append(dict(name=a['name'],samplers=[dict(input=memo[s['input']],output=memo[s['output']],interpolation=s.get('interpolation','LINEAR')) for s in a['samplers']],channels=[dict(sampler=c['sampler'],target=dict(node=new[c['target']['node']],path=c['target']['path'])) for c in a['channels']]))
  g.j['scenes']=[dict(name='Scene',nodes=[top])]; g.save(DST+'phase.glb')
def gun(name,parts,st,anims=()):
  g=G(); mat=g.mat('phase_'+name,name,st)
  for p,piv in parts:
    i=g.mesh(p,f'{W}/tex/{name}_{p}.npz',mat); n=dict(name=p,mesh=i)
    if piv:                                        # turns about its own axis
      a=g.j['accessors'][g.j['meshes'][i]['primitives'][0]['attributes']['POSITION']]; v=g.j['bufferViews'][a['bufferView']]; o=v['byteOffset']; q=np.frombuffer(bytes(g.b[o:o+v['byteLength']]),np.float32).reshape(-1,3)-np.array(piv,np.float32); g.b[o:o+v['byteLength']]=q.astype(np.float32).tobytes(); a['min']=q.min(0).tolist(); a['max']=q.max(0).tolist(); n['translation']=list(piv)
    g.j['nodes'].append(n)
  for an,node,keys in anims:
    t=np.array([k[0] for k in keys],np.float32); q=np.array([[0,0,math.sin(math.radians(k[1])/2),math.cos(math.radians(k[1])/2)] for k in keys],np.float32); idx=[n['name'] for n in g.j['nodes']].index(node)
    a=dict(name=an,samplers=[dict(input=g.acc(t,'SCALAR',mm=True),output=g.acc(q,'VEC4'),interpolation='LINEAR')],channels=[dict(sampler=0,target=dict(node=idx,path='rotation'))])
    if len(keys[0])>2: a['samplers'].append(dict(input=a['samplers'][0]['input'],output=g.acc(np.array([k[2] for k in keys],np.float32),'VEC3'),interpolation='LINEAR')); a['channels'].append(dict(sampler=1,target=dict(node=idx,path='translation')))
    g.j['animations'].append(a)
  g.j['scenes']=[dict(name='Scene',nodes=list(range(len(g.j['nodes']))))]; g.save(DST+name+'.glb')
if __name__=='__main__':
  w=sys.argv[1:] or['phase','fallout','switch','displacer']; z=.088; c=[0,z,0]
  if 'phase' in w: character()
  if 'fallout' in w: gun('fallout',[('Body',None),('Drum',c)],4,[('Fire','Drum',[(0,0),(.04,0),(.10,45),(.16,66),(.22,60)]),('Reload','Drum',[(0,0,c),(.28,0,c),(.42,40,[.0,z-.004,0]),(.60,250,[.0,z-.004,0]),(.80,470,[.0,z,0]),(1.0,640,c),(1.2,730,c),(1.3,720,c),(1.5,720,c)])])
  if 'switch' in w: gun('switch',[('Body',None)],4.5)
  if 'displacer' in w: gun('displacer',[('Body',None)],4.5)
