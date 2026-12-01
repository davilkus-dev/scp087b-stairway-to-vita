"""Offline B3D static-mesh conversion preserving both lightmap UV channels.

Assimp 5.4's B3D path discards UV1. This deliberately handles the three static
B3D files directly; skinned B3D files continue through the native rig importer.
"""
import struct


def convert_static_b3d(data, brush_data):
    document={'asset':{'version':'2.0','generator':'SCP087 static B3D converter'},
        'scene':0,'scenes':[{'nodes':[]}],'nodes':[],'meshes':[],
        'buffers':[{'byteLength':0}],'bufferViews':[],'accessors':[],
        'images':[{'uri':t['name']} for t in brush_data['textures']],
        'textures':[{'source':i} for i in range(len(brush_data['textures']))],
        'materials':[]}
    for brush in brush_data['brushes']:
        material={'name':brush['name'],'pbrMetallicRoughness':{
            'baseColorFactor':brush['rgba'],'metallicFactor':0,'roughnessFactor':1},
            'doubleSided':bool(brush['fx']&16),'extras':{'blitz3d':brush}}
        slots=brush['textureIndices']
        if slots and slots[0]>=0:
            material['pbrMetallicRoughness']['baseColorTexture']={'index':slots[0]}
        if len(slots)>1 and slots[1]>=0:
            material['extras']['lightmap']={'texture':slots[1],'texCoord':1,'operation':'multiply'}
        if brush['rgba'][3]<1:material['alphaMode']='BLEND'
        document['materials'].append(material)
    binary=bytearray()
    def accessor(values, width, kind=5126, bounds=False):
        while len(binary)%4:binary.append(0)
        start=len(binary)
        binary.extend(struct.pack('<'+('f' if kind==5126 else 'H')*len(values),*values))
        view=len(document['bufferViews'])
        document['bufferViews'].append({'buffer':0,'byteOffset':start,'byteLength':len(binary)-start})
        item={'bufferView':view,'componentType':kind,'count':len(values)//width,
              'type':{1:'SCALAR',2:'VEC2',3:'VEC3',4:'VEC4'}[width]}
        if bounds:
            item['min']=[min(values[i::width]) for i in range(width)]
            item['max']=[max(values[i::width]) for i in range(width)]
        document['accessors'].append(item)
        return len(document['accessors'])-1
    def string(pos):
        end=data.index(b'\0',pos)
        return data[pos:end].decode('cp1252'),end+1
    def chunks(start,end):
        while start<end:
            length=struct.unpack_from('<I',data,start+4)[0]
            yield data[start:start+4],start+8,start+8+length
            start+=8+length
    def node(start,end):
        name,pos=string(start)
        x,y,z,sx,sy,sz,qw,qx,qy,qz=struct.unpack_from('<10f',data,pos)
        entry={'name':name,'translation':[x,y,-z],'scale':[sx,sy,sz],
               'rotation':[-qx,-qy,qz,qw],'children':[]}
        index=len(document['nodes']);document['nodes'].append(entry)
        for tag,a,b in chunks(pos+40,end):
            if tag==b'NODE':entry['children'].append(node(a,b))
            elif tag==b'MESH':
                default_brush=struct.unpack_from('<i',data,a)[0]
                attributes={};groups=[]
                for sub,c,d in chunks(a+4,b):
                    if sub==b'VRTS':
                        flags,sets,size=struct.unpack_from('<iii',data,c)
                        floats=3+(3 if flags&1 else 0)+(4 if flags&2 else 0)+sets*size
                        count=(d-c-12)//(floats*4)
                        positions=[];normals=[];colors=[];uvs=[[] for _ in range(sets)]
                        for v in range(count):
                            vals=struct.unpack_from('<'+'f'*floats,data,c+12+v*floats*4)
                            positions.extend([vals[0],vals[1],-vals[2]]);cursor=3
                            if flags&1:
                                normals.extend([vals[cursor],vals[cursor+1],-vals[cursor+2]]);cursor+=3
                            if flags&2:colors.extend(vals[cursor:cursor+4]);cursor+=4
                            for channel in range(sets):
                                # B3D and glTF use the same image-space UV origin.
                                uvs[channel].extend(vals[cursor:cursor+2]);cursor+=size
                        attributes['POSITION']=accessor(positions,3,bounds=True)
                        if normals:attributes['NORMAL']=accessor(normals,3)
                        if colors:attributes['COLOR_0']=accessor(colors,4)
                        for channel,values in enumerate(uvs):
                            attributes['TEXCOORD_'+str(channel)]=accessor(values,2)
                    elif sub==b'TRIS':
                        brush=struct.unpack_from('<i',data,c)[0]
                        values=[]
                        for p in range(c+4,d,12):
                            i,j,k=struct.unpack_from('<III',data,p)
                            values.extend([i,k,j])
                        groups.append({'material':brush if brush>=0 else default_brush,
                                       'indices':accessor(values,1,5123)})
                for group in groups:group['attributes']=dict(attributes)
                entry['mesh']=len(document['meshes'])
                document['meshes'].append({'name':name,'primitives':groups})
        if not entry['children']:del entry['children']
        return index
    for tag,a,b in chunks(12,len(data)):
        if tag==b'NODE':document['scenes'][0]['nodes'].append(node(a,b))
    document['buffers'][0]['byteLength']=len(binary)
    return document,bytes(binary)


def compact_indices(document, source):
    """Make all mesh indices Uint16, then remove abandoned buffer views."""
    binary=bytearray(source)
    for mesh in document.get('meshes',[]):
        for primitive in mesh['primitives']:
            a=document['accessors'][primitive['indices']]
            if a['componentType']!=5125:continue
            v=document['bufferViews'][a['bufferView']]
            offset=v.get('byteOffset',0)+a.get('byteOffset',0)
            stride=v.get('byteStride',4)
            values=[struct.unpack_from('<I',binary,offset+i*stride)[0] for i in range(a['count'])]
            assert max(values,default=0)<65536
            while len(binary)%4:binary.append(0)
            start=len(binary);binary.extend(struct.pack('<'+'H'*len(values),*values))
            a['bufferView']=len(document['bufferViews']);a['byteOffset']=0;a['componentType']=5123
            document['bufferViews'].append({'buffer':0,'byteOffset':start,'byteLength':len(values)*2})
    refs=[a for a in document.get('accessors',[]) if 'bufferView'in a]
    refs += [im for im in document.get('images',[]) if 'bufferView'in im]
    views=sorted({r['bufferView'] for r in refs});mapping={};out=bytearray();new_views=[]
    for old in views:
        while len(out)%4:out.append(0)
        view=dict(document['bufferViews'][old]);start=view.get('byteOffset',0)
        payload=binary[start:start+view['byteLength']]
        view['buffer']=0;view['byteOffset']=len(out);mapping[old]=len(new_views)
        new_views.append(view);out.extend(payload)
    for ref in refs:ref['bufferView']=mapping[ref['bufferView']]
    document['bufferViews']=new_views
    if out:document['buffers']=[{'byteLength':len(out)}]
    return document,bytes(out)
