"""Independent raw-B3D skinning oracle; requires numpy, original mental.b3d.
Run: python3 tests/reference/block4_pose.py /path/to/original/GFX/npc/mental.b3d
No runtime TS or GLB skin/animation data is used to calculate expected poses.
GLB bind vertex coordinates are used only to identify importer-duplicated vertices.
"""
import sys,struct,json,hashlib
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2]
b=Path(sys.argv[1]).read_bytes();nodes=[];vertices=[]
def chunks(a,end):
 while a<end:
  n=struct.unpack_from('<I',b,a+4)[0];yield b[a:a+4],a+8,a+8+n;a+=8+n
def reflect(v):return [v[0],v[1],-v[2]]
def quat(v):return [-v[1],-v[2],v[3],v[0]]
def node(a,end,parent):
 p=b.index(b'\0',a);vals=struct.unpack_from('<10f',b,p+1);idx=len(nodes)
 n={'name':b[a:p].decode('cp1252'),'parent':parent,'t':reflect(vals[:3]),'s':list(vals[3:6]),'q':quat(vals[6:10]),'keys':{x:{} for x in 'tsq'},'weights':[]};nodes.append(n)
 for tag,a,c in chunks(p+41,end):
  if tag==b'NODE':node(a,c,idx)
  elif tag==b'BONE':n['weights']=[struct.unpack_from('<if',b,i) for i in range(a,c,8)]
  elif tag==b'KEYS':
   flags=struct.unpack_from('<i',b,a)[0];a+=4
   while a<c:
    frame=struct.unpack_from('<i',b,a)[0];a+=4
    for mask,key,width,convert in [(1,'t',3,reflect),(2,'s',3,list),(4,'q',4,quat)]:
     if flags&mask:n['keys'][key][frame]=convert(struct.unpack_from('<'+'f'*width,b,a));a+=width*4
  elif tag==b'MESH':
   for sub,a,c in chunks(a+4,c):
    if sub==b'VRTS':
     flags,sets,size=struct.unpack_from('<iii',b,a);stride=(3+(3 if flags&1 else 0)+(4 if flags&2 else 0)+sets*size)*4
     for j in range(a+12,c,stride):vertices.append(reflect(struct.unpack_from('<3f',b,j)))
for tag,a,c in chunks(12,len(b)):
 if tag==b'NODE':node(a,c,-1)
def matrix(t,q,s):
 x,y,z,w=q;m=np.array([[1-2*y*y-2*z*z,2*x*y-2*z*w,2*x*z+2*y*w,0],[2*x*y+2*z*w,1-2*x*x-2*z*z,2*y*z-2*x*w,0],[2*x*z-2*y*w,2*y*z+2*x*w,1-2*x*x-2*y*y,0],[0,0,0,1]],dtype=float);m[:3,:3]*=np.array(s)[None,:];m[:3,3]=t;return m
def slerp(a,b,t):
 a=np.array(a);b=np.array(b);d=np.dot(a,b)
 if d<0:b=-b;d=-d
 if d>.9995:q=a+(b-a)*t;return q/np.linalg.norm(q)
 angle=np.arccos(np.clip(d,-1,1));return (np.sin((1-t)*angle)*a+np.sin(t*angle)*b)/np.sin(angle)
def value(keys,t,default,rotation=False):
 if not keys:return default
 times=sorted(keys);lo=max((v for v in times if v<=t),default=times[0]);hi=min((v for v in times if v>t),default=times[-1]);a=np.array(keys[lo]);bb=np.array(keys[hi]);u=0 if lo==hi else (t-lo)/(hi-lo)
 return slerp(a,bb,u) if rotation else a+(bb-a)*u
def worlds(frame=None):
 out=[]
 for n in nodes:
  if frame is None:m=matrix(n['t'],n['q'],n['s'])
  else:m=matrix(value(n['keys']['t'],frame,n['t']),value(n['keys']['q'],frame,n['q'],True),value(n['keys']['s'],frame,n['s']))
  out.append(m if n['parent']<0 else out[n['parent']]@m)
 return out
bind=worlds();inverse=[np.linalg.inv(m) for m in bind];weights=[[] for _ in vertices]
for i,n in enumerate(nodes):
 for vertex,weight in n['weights']:weights[vertex].append((i,weight))
print('raw vertices',len(vertices),'max influences',max(map(len,weights)))
# Mapping is deliberately based on original unanimated coordinates, not output pose.
manifest=json.loads((ROOT/'public/assets/manifest.json').read_text());model=manifest['models'][manifest['aliases']['GFX/npc/mental.b3d']['en']];glb=(ROOT/'public'/model['url']).read_bytes();size=struct.unpack_from('<I',glb,12)[0];doc=json.loads(glb[20:20+size]);start=20+size+8;a=doc['accessors'][0];view=doc['bufferViews'][a['bufferView']];offset=start+view.get('byteOffset',0)+a.get('byteOffset',0);positions=np.array(struct.unpack_from('<'+'f'*(a['count']*3),glb,offset)).reshape(-1,3)
samples=[]
# Include every joint's first weighted vertex, plus uniform samples across the mesh.
raw_indices=set(range(0,len(vertices),max(1,len(vertices)//40)))
for n in nodes:
 if n['weights']:raw_indices.add(n['weights'][0][0])
for index in sorted(raw_indices):
 dist=np.max(np.abs(positions-np.array(vertices[index])),axis=1);matches=np.flatnonzero(dist<2e-5)
 if len(matches):samples.append((int(matches[0]),index))
frames=[0,1,7,14,32,38.25,44,166,170.5,173,205,250.5,299,301,304];rows=[]
for frame in frames:
 world=worlds(frame);pose=[]
 for glb_index,index in samples:
  v=np.array([*vertices[index],1.]);p=np.zeros(4)
  total=sum(w for _,w in weights[index])
  for joint,weight in weights[index]:p+=(world[joint]@inverse[joint]@v)*(weight/total)
  pose.append([glb_index,*p[:3]])
 rows.append({'frame':frame,'vertices':pose})
output=ROOT/'tests/fixtures/block4-pose.json';output.write_text(json.dumps({'sourceSha256':hashlib.sha256(b).hexdigest(),'sampleVertices':len(samples),'poses':rows},separators=(',',':'))+'\n');print(output,len(rows),'poses',len(samples),'vertices each')
