#!/usr/bin/env python3
"""Reproducible native-only conversion from the previously audited originals.

python3 tools/convert_assets.py --study ../scp087b-web-port
Requires Python/Pillow, FFmpeg, g++, OpenMP, and native libassimp.
The browser needs none of these tools and receives no WASM.
"""
import argparse
import concurrent.futures
import ctypes as c
import ctypes.util
import hashlib
import io
import json
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import threading

os.environ.setdefault('OMP_NUM_THREADS', '2')
from PIL import Image
from legacy_models import normalize_x, Scene
from static_b3d import convert_static_b3d, compact_indices
from b3d_animation import preserve_b3d_animation

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT/'public/assets'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def save_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2, ensure_ascii=False)+'\n')


def glb_read(data):
    magic, version, size = struct.unpack_from('<III', data)
    assert magic == 0x46546c67 and version == 2 and size == len(data)
    chunks = []
    offset = 12
    while offset < len(data):
        length, kind = struct.unpack_from('<II', data, offset)
        chunks.append((kind, data[offset+8:offset+8+length]))
        offset += 8 + length
    return json.loads(chunks[0][1]), next((b for k,b in chunks if k==0x004e4942), b'')


def glb_write(document, binary=b''):
    text = json.dumps(document, separators=(',', ':'), ensure_ascii=False).encode()
    text += b' '*((-len(text)) % 4)
    body = struct.pack('<II', len(text), 0x4e4f534a)+text
    if binary:
        binary += b'\0'*((-len(binary)) % 4)
        body += struct.pack('<II', len(binary), 0x004e4942)+binary
    return struct.pack('<III', 0x46546c67, 2, 12+len(body))+body


def b3d_brushes(data):
    textures, brushes = [], []
    def string(pos):
        stop = data.index(b'\0', pos)
        return data[pos:stop].decode('cp1252'), stop+1
    pos = 12
    while pos < len(data):
        tag, length = data[pos:pos+4], struct.unpack_from('<I', data, pos+4)[0]
        start, stop = pos+8, pos+8+length
        if tag == b'TEXS':
            q = start
            while q < stop:
                name, q = string(q)
                flags, blend = struct.unpack_from('<ii', data, q)
                scale_position = struct.unpack_from('<5f', data, q+8)
                textures.append({'name':name,'flags':flags,'blend':blend,
                                 'uvTransform':list(scale_position)})
                q += 28
        elif tag == b'BRUS':
            slots = struct.unpack_from('<i', data, start)[0]
            q = start+4
            while q < stop:
                name, q = string(q)
                rgba_shine = struct.unpack_from('<5f', data, q)
                blend, fx = struct.unpack_from('<ii', data, q+20)
                ids = struct.unpack_from('<'+'i'*slots, data, q+28)
                brushes.append({'name':name,'rgba':list(rgba_shine[:4]),
                    'shininess':rgba_shine[4],'blend':blend,'fx':fx,'textureIndices':list(ids)})
                q += 28+slots*4
        pos = stop
    return {'textures':textures,'brushes':brushes}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--study', type=Path, default=ROOT.parent/'scp087b-web-port')
    parser.add_argument('--skip-images', action='store_true')
    parser.add_argument('--skip-audio', action='store_true')
    parser.add_argument('--skip-models', action='store_true')
    args = parser.parse_args()
    study = args.study.resolve()
    inventory = json.loads((study/'audit/inventory.json').read_text())
    original_manifest = json.loads((study/'audit/manifest.json').read_text())
    ASSETS.mkdir(parents=True, exist_ok=True)
    reports = ROOT/'reports'
    reports.mkdir(exist_ok=True)
    runtime = {'schemaVersion':1,'audioProfile':{'codec':'mp3','bitrate':128000,
        'sampleRate':44100,'channels':'source-aware mono or stereo','mode':'CBR','encoder':'libmp3lame','compressionLevel':0},
        'textures':{},'audio':{},'models':{},'aliases':{},'fonts':{},
        'texturePolicy':{'desktop':'BC1 opaque / BC3 alpha in DDS',
            'etc':'ETC1 RGB mip blocks; valid with ETC1 or ETC2 RGB upload tokens',
            'alpha':'separate ETC1 grayscale plane','selection':'GPU extension capabilities',
            'fallbacks':False}}
    previous = json.loads((ASSETS/'manifest.json').read_text()) if (ASSETS/'manifest.json').exists() else None
    source_to_id = {}
    def kind(row):
        ext = Path(row['stored']).suffix.lower()
        return 'textures' if ext in {'.png','.jpg','.ico'} else 'audio' if ext=='.ogg' else 'models' if ext in {'.x','.b3d','.3ds'} else None
    for row in inventory:
        category = kind(row)
        if category:
            stem = re.sub('[^a-z0-9_-]+','_',Path(row['aliases'][0]['path']).stem.lower()).strip('_')
            ident = f'{stem}-{row["sha256"][:12]}'
            row['runtimeId'] = ident
            source_to_id[row['stored']] = ident
    for path, locales in original_manifest['files'].items():
        aliases = {locale:source_to_id[stored] for locale,stored in locales.items() if stored in source_to_id}
        if aliases: runtime['aliases'][path] = aliases
    for category in ['textures','audio','models']:
        if getattr(args, 'skip_'+('images' if category=='textures' else category)) and previous:
            runtime[category] = previous[category]

    texture_rows = [r for r in inventory if kind(r)=='textures']
    if not args.skip_images:
        native_dir = ROOT/'tools/.native'
        native_dir.mkdir(exist_ok=True)
        library_path = native_dir/'libtextureenc.so'
        subprocess.run(['g++','-std=c++11','-O3','-fPIC','-shared','-fopenmp',
            str(ROOT/'tools/texture_encoder.cpp'),str(ROOT/'tools/vendor/rg_etc1.cpp'),
            '-o',str(library_path)],check=True)
        encoder = c.CDLL(str(library_path))
        encoder.initialize_encoders()
        encoder.encode_blocks.argtypes = [c.c_char_p,c.c_int,c.c_int,c.c_int,c.c_void_p]
        encoder.verify_etc_blocks.argtypes = [c.c_char_p,c.c_int]
        encoder.verify_etc_blocks.restype = c.c_int
        def blocks(im, fmt):
            size = ((im.width+3)//4)*((im.height+3)//4)*(16 if fmt==3 else 8)
            output = c.create_string_buffer(size)
            encoder.encode_blocks(im.tobytes(), im.width, im.height, fmt, output)
            data = output.raw
            if fmt==10: assert encoder.verify_etc_blocks(data,len(data)//8)==0
            return data
        def convert_image(row):
            ident = row['runtimeId']
            image = Image.open(study/row['stored']).convert('RGBA')
            has_alpha = image.getextrema()[3][0] < 255
            image_ext = '.png'
            image_path = ASSETS/'images'/(ident+image_ext)
            image_path.parent.mkdir(exist_ok=True)
            image.save(image_path, optimize=True)
            width, height = [max(4, 2**round(math.log2(n))) for n in image.size]
            folder = ASSETS/'textures'
            bc_path = folder/(ident+'.dds')
            etc_path = folder/(ident+'.etc1.bin')
            alpha_path = folder/(ident+'.alpha.etc1.bin')
            if bc_path.exists() and etc_path.exists() and (not has_alpha or alpha_path.exists()):
                levels=[];w,h=width,height;bc_offset=128;etc_offset=0
                while True:
                    count=((w+3)//4)*((h+3)//4)
                    levels.append({'width':w,'height':h,'bcOffset':bc_offset,
                        'bcLength':count*(16 if has_alpha else 8),
                        'etcOffset':etc_offset,'etcLength':count*8})
                    bc_offset+=levels[-1]['bcLength'];etc_offset+=count*8
                    if (w,h)==(1,1):break
                    w,h=max(1,w//2),max(1,h//2)
                assert bc_path.stat().st_size==bc_offset and etc_path.stat().st_size==etc_offset
                assert encoder.verify_etc_blocks(etc_path.read_bytes(),etc_offset//8)==0
                if has_alpha:
                    assert alpha_path.stat().st_size==etc_offset
                    assert encoder.verify_etc_blocks(alpha_path.read_bytes(),etc_offset//8)==0
                return ident,{'sourceSha256':row['sha256'],'sourcePaths':row['aliases'],
                    'image':image_path.relative_to(ROOT/'public').as_posix(),
                    'sourceWidth':image.width,'sourceHeight':image.height,
                    'width':width,'height':height,'hasAlpha':has_alpha,
                    'bc':bc_path.relative_to(ROOT/'public').as_posix(),
                    'bcFormat':'bc3' if has_alpha else 'bc1',
                    'etc':etc_path.relative_to(ROOT/'public').as_posix(),
                    'etcAlpha':alpha_path.relative_to(ROOT/'public').as_posix() if has_alpha else None,
                    'mips':levels}
            current = image.resize((width,height),Image.Resampling.LANCZOS)
            bc, etc, alpha, levels = [], [], [], []
            while True:
                bc_data = blocks(current,3 if has_alpha else 1)
                etc_data = blocks(current,10)
                levels.append({'width':current.width,'height':current.height,
                    'bcOffset':sum(map(len,bc))+128,'bcLength':len(bc_data),
                    'etcOffset':sum(map(len,etc)),'etcLength':len(etc_data)})
                bc.append(bc_data);etc.append(etc_data)
                if has_alpha:
                    a = current.getchannel('A')
                    alpha.append(blocks(Image.merge('RGBA',(a,a,a,Image.new('L',a.size,255))),10))
                if current.size==(1,1):break
                current = current.resize((max(1,current.width//2),max(1,current.height//2)),Image.Resampling.LANCZOS)
            folder = ASSETS/'textures';folder.mkdir(exist_ok=True)
            fourcc = int.from_bytes(b'DXT5' if has_alpha else b'DXT1','little')
            header = [124,0xA1007,height,width,len(bc[0]),0,len(levels)]+[0]*11+[32,4,fourcc,0,0,0,0,0]+[0x401008,0,0,0,0]
            assert len(header)==31
            bc_path = folder/(ident+'.dds')
            bc_path.write_bytes(b'DDS '+struct.pack('<31I',*header)+b''.join(bc))
            etc_path = folder/(ident+'.etc1.bin');etc_path.write_bytes(b''.join(etc))
            alpha_path = folder/(ident+'.alpha.etc1.bin')
            if has_alpha:alpha_path.write_bytes(b''.join(alpha))
            return ident,{'sourceSha256':row['sha256'],'sourcePaths':row['aliases'],
                'image':image_path.relative_to(ROOT/'public').as_posix(),
                'sourceWidth':image.width,'sourceHeight':image.height,
                'width':width,'height':height,'hasAlpha':has_alpha,
                'bc':bc_path.relative_to(ROOT/'public').as_posix(),
                'bcFormat':'bc3' if has_alpha else 'bc1',
                'etc':etc_path.relative_to(ROOT/'public').as_posix(),
                'etcAlpha':alpha_path.relative_to(ROOT/'public').as_posix() if has_alpha else None,
                'mips':levels}
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            for n,(ident,record) in enumerate(pool.map(convert_image,texture_rows),1):
                runtime['textures'][ident]=record
                print(f'images {n}/{len(texture_rows)} {ident}',flush=True)

    if not args.skip_audio:
        rows = [r for r in inventory if kind(r)=='audio']
        def convert_audio(row):
            output = ASSETS/'audio'/(row['runtimeId']+'.mp3')
            output.parent.mkdir(exist_ok=True)
            import numpy as np
            source_channels = int(row['audio']['streams'][0]['channels'])
            pcm = subprocess.check_output(['ffmpeg','-v','error','-i',str(study/row['stored']),'-map','0:a:0','-f','f32le','-'])
            samples = np.frombuffer(pcm,dtype='<f4').reshape(-1,source_channels)
            identical = source_channels == 2 and np.array_equal(samples[:,0],samples[:,1])
            assert source_channels in (1,2)
            channels = 1 if source_channels == 1 or identical else 2
            subprocess.run(['ffmpeg','-v','error','-y','-threads','1','-i',str(study/row['stored']),
                '-map','0:a:0','-map_metadata','0','-c:a','libmp3lame','-b:a','128k',
                '-compression_level','0','-ar','44100','-ac',str(channels),'-id3v2_version','3',str(output)],check=True)
            subprocess.run(['ffmpeg','-v','error','-threads','1','-i',str(output),'-f','null','-'],check=True)
            probe = json.loads(subprocess.check_output(['ffprobe','-v','error','-show_entries',
                'stream=codec_name,sample_rate,channels,bit_rate:format=duration','-of','json',str(output)]))
            stream=probe['streams'][0]
            assert (stream['codec_name'],stream['sample_rate'],stream['channels'],int(stream['bit_rate']))==('mp3','44100',channels,128000)
            return row['runtimeId'],{'url':output.relative_to(ROOT/'public').as_posix(),
                'bytes':output.stat().st_size,'sourceSha256':row['sha256'],'channels':channels,'sourceChannels':source_channels,'identicalSourceChannels':identical,
                'duration':float(probe['format']['duration']),
                'sourceDuration':float(row['audio']['format']['duration']),
                'sourcePaths':row['aliases'],'decodeVerified':True}
        with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
            for n,(ident,record) in enumerate(pool.map(convert_audio,rows),1):
                runtime['audio'][ident]=record
                if n%10==0 or n==len(rows): print(f'audio {n}/{len(rows)}',flush=True)

    repairs=[]
    if not args.skip_models:
        lib = c.CDLL(ctypes.util.find_library('assimp'))
        lib.aiImportFileFromMemory.argtypes=[c.c_char_p,c.c_uint,c.c_uint,c.c_char_p]
        lib.aiImportFileFromMemory.restype=c.POINTER(Scene)
        lib.aiReleaseImport.argtypes=[c.POINTER(Scene)]
        lib.aiGetErrorString.restype=c.c_char_p
        class Blob(c.Structure):_fields_=[('size',c.c_size_t),('data',c.c_void_p)]
        lib.aiExportSceneToBlob.argtypes=[c.POINTER(Scene),c.c_char_p,c.c_uint]
        lib.aiExportSceneToBlob.restype=c.POINTER(Blob)
        lib.aiReleaseExportBlob.argtypes=[c.POINTER(Blob)]
        texture_paths={}
        for path,langs in runtime['aliases'].items():
            ident=langs.get('en') or langs.get('ru')
            if ident in runtime['textures']:texture_paths[path.lower()]=ident
        def resolve_texture(uri, model_path):
            normalized=uri.replace('\\','/')
            base=normalized.rsplit('/',1)[-1]
            candidates=[str(Path(model_path).parent/base), 'GFX/'+base]
            for candidate in candidates:
                if candidate.lower() in texture_paths:return texture_paths[candidate.lower()]
            known={'mental.png':'GFX/npc/mental.jpg','mat_1.jpg':'GFX/brickwall.jpg',
                'new scene_lightmap0.bmp':'GFX/white.jpg'}
            cleaned=re.sub(r' \(\d+\)(?=\.)','',base)
            if base.lower() in known:
                destination=known[base.lower()]
            else:
                hits=[p for p in texture_paths if Path(p).name==cleaned.lower()]
                if len(hits)!=1:raise ValueError(f'Unresolved model texture {model_path}: {uri}')
                destination=hits[0]
            repairs.append({'model':model_path,'original':uri,'resolved':destination,
                'reason':'runtime texture override' if base.lower()=='mental.png' else 'legacy missing/editor texture mapping'})
            return texture_paths[destination.lower()]
        rows=[r for r in inventory if kind(r)=='models']
        for n,row in enumerate(rows,1):
            if row['aliases'][0]['path'].lower()in {'gfx/map25.x','gfx/test.x'}:
                for alias in row['aliases']: runtime['aliases'].pop(alias['path'],None)
                continue
            source_path=row['aliases'][0]['path'];data=(study/row['stored']).read_bytes()
            empty=not data or row.get('model',{}).get('vertices')==0
            if empty:
                doc={'asset':{'version':'2.0','generator':'SCP087 empty prefab record'},
                    'scene':0,'scenes':[{'nodes':[]}],'extras':{'emptyPrefab':True}}
                binary=b''
            elif source_path.lower().endswith('.b3d') and not row.get('model',{}).get('animations'):
                doc,binary=convert_static_b3d(data,b3d_brushes(data))
            else:
                normalized=normalize_x(data) if source_path.lower().endswith('.x') else data
                # Triangulate + safely join identical complete vertices.
                scene=lib.aiImportFileFromMemory(normalized,len(normalized),8|2,Path(source_path).suffix[1:].encode())
                if not scene:raise ValueError(lib.aiGetErrorString().decode()[:200])
                try:
                    blob=lib.aiExportSceneToBlob(scene,b'glb2',0)
                    if not blob:raise ValueError(lib.aiGetErrorString().decode()[:200])
                    try:doc,binary=glb_read(c.string_at(blob.contents.data,blob.contents.size))
                    finally:lib.aiReleaseExportBlob(blob)
                finally:lib.aiReleaseImport(scene)
            if source_path.lower().endswith('.b3d') and doc.get('animations'):
                doc,binary=preserve_b3d_animation(data,doc,binary)
            doc,binary=compact_indices(doc,binary)
            if empty:
                for key in ['bufferViews','buffers','accessors','meshes','nodes']:
                    if key in doc and not doc[key]:del doc[key]
                for scene_record in doc.get('scenes',[]):
                    if scene_record.get('nodes')==[]:del scene_record['nodes']
            for image in doc.get('images',[]):
                if 'uri' in image:
                    tid=resolve_texture(image['uri'],source_path)
                    image['uri']='../images/'+Path(runtime['textures'][tid]['image']).name
                    image.setdefault('extras',{})['assetId']=tid
            extras=doc.setdefault('extras',{})
            extras.update({'sourcePath':source_path,'sourceSha256':row['sha256'],
                'emptyPrefab':empty,'sourceFrameClock':'manual frame indices; do not infer gameplay speed from clip fps'})
            if source_path.lower().endswith('.b3d'):
                blitz=b3d_brushes(data)
                for tex in blitz['textures']:tex['assetId']=resolve_texture(tex['name'],source_path)
                extras['blitz3d']=blitz
                extras['sourceAnimation']=row.get('model',{}).get('animations',[])
                for material in doc.get('materials',[]):
                    lightmap=material.get('extras',{}).get('lightmap')
                    if lightmap:
                        texture=doc['textures'][lightmap['texture']]
                        lightmap['assetId']=doc['images'][texture['source']]['extras']['assetId']
            output=ASSETS/'models'/(row['runtimeId']+'.glb');output.parent.mkdir(exist_ok=True)
            output.write_bytes(glb_write(doc,binary))
            # Structural check: all buffers fit and no missing external image URIs.
            for view in doc.get('bufferViews',[]):
                assert view.get('buffer',0)==0
                assert view.get('byteOffset',0)+view['byteLength']<=len(binary)
            for im in doc.get('images',[]):
                if 'uri' in im:assert (output.parent/im['uri']).is_file(),im['uri']
            for mesh in doc.get('meshes',[]):
                for primitive in mesh['primitives']:
                    if 'indices'in primitive:
                        assert doc['accessors'][primitive['indices']]['componentType']==5123,source_path
            runtime['models'][row['runtimeId']]={'url':output.relative_to(ROOT/'public').as_posix(),
                'bytes':output.stat().st_size,'sourcePath':source_path,'sourceSha256':row['sha256'],
                'meshes':len(doc.get('meshes',[])),'skins':len(doc.get('skins',[])),
                'animations':len(doc.get('animations',[])),'empty':empty,
                'sourcePaths':row['aliases']}
            print(f'models {n}/{len(rows)} {source_path}',flush=True)
    font_row=next(r for r in inventory if r['stored'].lower().endswith('.ttf'))
    from fontTools.ttLib import TTFont
    font=TTFont(study/font_row['stored']);font.flavor='woff2'
    font_path=ASSETS/'fonts/pretext.woff2';font_path.parent.mkdir(exist_ok=True);font.save(font_path)
    runtime['fonts']['pretext']={'url':font_path.relative_to(ROOT/'public').as_posix(),
        'sourceSha256':font_row['sha256'],'note':'Latin title/sign font; use system monospace for Cyrillic UI'}
    # Remove obsolete codec variants and excluded model files on repeated runs.
    referenced = {'manifest.json'}
    for category in ['textures','audio','models','fonts']:
        for item in runtime[category].values():
            for key in ['url','image','bc','etc','etcAlpha']:
                if item.get(key): referenced.add(item[key].removeprefix('assets/'))
    for file in ASSETS.rglob('*'):
        if file.is_file() and file.relative_to(ASSETS).as_posix() not in referenced: file.unlink()
    save_json(ASSETS/'manifest.json',runtime)
    if not args.skip_models:save_json(reports/'model-texture-mappings.json',repairs)
    save_json(reports/'conversion-summary.json',{'textures':len(runtime['textures']),
        'audio':len(runtime['audio']),'models':len(runtime['models']),
        'emptyModels':[m['sourcePath'] for m in runtime['models'].values() if m['empty']],
        'audioProfile':runtime['audioProfile'],
        'inputArchives':original_manifest['archives'],
        'files':[{ 'path':p.relative_to(ROOT).as_posix(),'bytes':p.stat().st_size,
                   'sha256':digest(p.read_bytes())} for p in sorted(ASSETS.rglob('*')) if p.is_file()]})
    print('Conversion completed.',flush=True)


if __name__=='__main__':main()
