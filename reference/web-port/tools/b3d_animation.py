"""Merge ALL original B3D KEYS chunks: Assimp keeps only the final chunk.
Preserves geometry, bind transforms and skin weights imported by Assimp.
"""
import struct

def preserve_b3d_animation(data,document,binary):
    def chunks(a,end):
        while a<end:
            size=struct.unpack_from('<I',data,a+4)[0]
            yield data[a:a+4],a+8,a+8+size
            a+=8+size
    keys={};frames=0;fps=0
    def node(a,end):
        nonlocal frames,fps
        p=data.index(b'\0',a);name=data[a:p].decode('cp1252');channels=keys.setdefault(name,{})
        for tag,a,c in chunks(p+41,end):
            if tag==b'NODE':node(a,c)
            elif tag==b'ANIM':_,frames,fps=struct.unpack_from('<iif',data,a)
            elif tag==b'KEYS':
                flags=struct.unpack_from('<i',data,a)[0];a+=4
                while a<c:
                    frame=struct.unpack_from('<i',data,a)[0];a+=4
                    for mask,path,width in [(1,'translation',3),(2,'scale',3),(4,'rotation',4)]:
                        if not flags&mask:continue
                        values=list(struct.unpack_from('<'+'f'*width,data,a));a+=width*4
                        if path=='translation':values[2]=-values[2]
                        elif path=='rotation':w,x,y,z=values;values=[-x,-y,z,w]
                        channels.setdefault(path,{})[frame]=values
    for tag,a,c in chunks(12,len(data)):
        if tag==b'NODE':node(a,c)
    if not frames or not fps:return document,binary
    result=bytearray(binary)
    def accessor(values,width):
        while len(result)%4:result.append(0)
        offset=len(result);result.extend(struct.pack('<'+'f'*len(values),*values));view=len(document['bufferViews'])
        document['bufferViews'].append({'buffer':0,'byteOffset':offset,'byteLength':len(result)-offset})
        item={'bufferView':view,'componentType':5126,'count':len(values)//width,'type':{1:'SCALAR',3:'VEC3',4:'VEC4'}[width]}
        if width==1:item.update(min=[min(values)],max=[max(values)])
        index=len(document['accessors']);document['accessors'].append(item);return index
    animation={'name':'source-all-KEYS','samplers':[],'channels':[]}
    for index,n in enumerate(document['nodes']):
        for path,values in keys.get(n.get('name'),{}).items():
            times=sorted(values);sampler=len(animation['samplers']);width=4 if path=='rotation' else 3
            animation['samplers'].append({'input':accessor([t/fps for t in times],1),'output':accessor([v for t in times for v in values[t]],width),'interpolation':'LINEAR'})
            animation['channels'].append({'sampler':sampler,'target':{'node':index,'path':path}})
    document['animations']=[animation]
    document.setdefault('extras',{})['animationRepair']='Merged all original B3D KEYS chunks; no importer chunk overwrite'
    # Remove superseded animation accessors before the normal buffer compaction.
    refs=[]
    for mesh in document.get('meshes',[]):
        for p in mesh['primitives']:
            refs.extend((p['attributes'],k) for k in p['attributes'])
            if 'indices'in p:refs.append((p,'indices'))
    for skin in document.get('skins',[]):
        if 'inverseBindMatrices'in skin:refs.append((skin,'inverseBindMatrices'))
    for a in document['animations']:
        for s in a['samplers']:refs.extend([(s,'input'),(s,'output')])
    used=sorted({obj[k] for obj,k in refs});remap={old:new for new,old in enumerate(used)}
    document['accessors']=[document['accessors'][i] for i in used]
    for obj,key in refs:obj[key]=remap[obj[key]]
    document['buffers'][0]['byteLength']=len(result)
    return document,bytes(result)
