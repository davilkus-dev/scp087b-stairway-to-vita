import type {Assets,Priority,TextureEntry} from './assets.ts';
import {loadBasis,transcodeKTX2,type Caps,type Transcoded} from './basis.ts';
export function textureCaps(gl:WebGLRenderingContext):Caps{
  const has=(...names:string[])=>names.some(n=>gl.getExtension(n));
  return {astc:has('WEBGL_compressed_texture_astc'),bptc:has('EXT_texture_compression_bptc'),s3tc:has('WEBGL_compressed_texture_s3tc','WEBKIT_WEBGL_compressed_texture_s3tc'),
    etc:has('WEBGL_compressed_texture_etc'),etc1:has('WEBGL_compressed_texture_etc1'),pvrtc:has('WEBGL_compressed_texture_pvrtc','WEBKIT_WEBGL_compressed_texture_pvrtc')};
}
/** Draws read `color` every frame: a 1x1 average colour until the real texture is uploaded. */
export class TextureHandle {
  color:WebGLTexture|null=null;readonly alpha=null;ready=false;failed=false;refs=0;used=0;bytes=0;loading=false;
  constructor(readonly id:string,readonly entry:TextureEntry){}
}
type Pending={handle:TextureHandle;result?:Transcoded;image?:ImageBitmap|HTMLImageElement};
export class TextureLoader {
  readonly handles=new Map<string,TextureHandle>();
  private workers:{worker:Worker;busy:number}[]=[];private jobs=new Map<number,(r:{ok:boolean;result?:Transcoded;error?:string})=>void>();
  private serial=0;private mainBasis:Promise<any>|null=null;private started:Promise<void>|null=null;
  private uploads:Pending[]=[];private used=0;private swept=0;readonly budget:number;readonly caps:Caps;
  workerMode:'pending'|'workers'|'main'='pending';
  constructor(private gl:WebGLRenderingContext,private assets:Assets,private mobile:boolean,private wasm=assets.url('vendor/basis/basis_transcoder.wasm')){
    this.caps=textureCaps(gl);this.budget=(mobile?48:128)*1024*1024;
  }
  get(id:string,priority:Priority=1){
    let h=this.handles.get(id);
    if(!h){const entry=this.assets.manifest.textures[id];if(!entry)throw Error(`Unknown texture: ${id}`);h=new TextureHandle(id,entry);this.handles.set(id,h);}
    if(!h.color)h.color=this.placeholder(h.entry.avg);
    h.used=performance.now();
    if(!h.ready&&!h.loading&&!h.failed){h.loading=true;void this.load(h,priority).catch(error=>{h!.failed=true;h!.loading=false;console.warn('Texture unavailable',id,error);});}
    else if(h.loading)this.assets.queue.get(this.assets.url(h.entry.url),priority).catch(()=>{});
    return h;
  }
  acquire(id:string,priority:Priority=1){const h=this.get(id,priority);h.refs++;return h;}
  release(h:TextureHandle|undefined){if(h&&h.refs>0)h.refs--;}
  /** Resolves once uploaded (or failed); gameplay never waits on it. */
  ready(id:string){const h=this.handles.get(id);return new Promise<void>(resolve=>{const check=()=>(!h||h.ready||h.failed)?resolve():setTimeout(check,30);check();});}
  get pendingCount(){let n=0;for(const h of this.handles.values())if(h.loading)n++;return n+this.uploads.length;}
  get memoryBytes(){return this.used;}
  private placeholder(avg:number[]){
    const gl=this.gl,t=gl.createTexture()!;gl.bindTexture(gl.TEXTURE_2D,t);
    gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array(avg));
    gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);return t;
  }
  private async load(h:TextureHandle,priority:Priority){
    const bytes=await this.assets.queue.get(this.assets.url(h.entry.url),priority);
    if(h.entry.mode==='luminance'){
      const blob=new Blob([bytes],{type:'image/png'});let image:ImageBitmap|HTMLImageElement;
      try{image=await createImageBitmap(blob);}catch{image=new Image();const url=URL.createObjectURL(blob);image.src=url;await image.decode();URL.revokeObjectURL(url);}
      this.uploads.push({handle:h,image});return;
    }
    this.uploads.push({handle:h,result:await this.transcode(bytes,()=>this.assets.queue.get(this.assets.url(h.entry.url),0))});
  }
  private transcode(bytes:ArrayBuffer,again:()=>Promise<ArrayBuffer>):Promise<Transcoded>{
    return this.start().then(()=>{
      if(this.workerMode==='main')return this.mainTranscode(bytes);
      const id=++this.serial,slot=this.workers.reduce((a,b)=>b.busy<a.busy?b:a);slot.busy++;
      return new Promise<Transcoded>((resolve,reject)=>{
        // Bytes were transferred to the worker; a failed job re-reads them from the HTTP cache.
        this.jobs.set(id,r=>{slot.busy--;if(r.ok)resolve(r.result!);else again().then(b=>this.mainTranscode(b)).then(resolve,reject);});
        slot.worker.postMessage({id,bytes,caps:this.caps},[bytes]);
      });
    });
  }
  private async mainTranscode(bytes:ArrayBuffer){
    this.mainBasis??=loadBasis(this.wasm);const basis=await this.mainBasis;
    // Main-thread fallback runs one file per macrotask so input and frames keep flowing.
    await new Promise(r=>setTimeout(r,0));return transcodeKTX2(basis,new Uint8Array(bytes),this.caps);
  }
  /** Workers if the browser allows them, otherwise the same transcoder on the main thread. */
  private start(){
    return this.started??=(async()=>{
      const count=Math.max(1,Math.min(this.mobile?2:4,(navigator.hardwareConcurrency||2)-1));
      try{
        if(new URLSearchParams(location.search).get('fallback')==='main')throw Error('Main-thread transcoding requested');
        const workers=Array.from({length:count},()=>new Worker(new URL('./texture-worker.ts',import.meta.url),{type:'module'}));
        this.workers=workers.map(worker=>({worker,busy:0}));
        await Promise.all(workers.map(worker=>new Promise<void>((resolve,reject)=>{
          const timer=setTimeout(()=>reject(Error('Texture worker timeout')),10000);
          worker.onerror=e=>{clearTimeout(timer);reject(e);};
          worker.onmessage=e=>{if(e.data.type==='ready'){clearTimeout(timer);worker.onerror=null;resolve();}else if(e.data.type==='failed'){clearTimeout(timer);reject(Error(e.data.error));}};
          worker.postMessage({type:'init',wasm:new URL(this.wasm,location.href).href});
        })));
        for(const w of workers)w.onmessage=e=>{const done=this.jobs.get(e.data.id);this.jobs.delete(e.data.id);done?.(e.data);};
        this.workerMode='workers';
      }catch(error){console.warn('Texture workers unavailable; transcoding on the main thread',error);this.workerMode='main';for(const w of this.workers)w.worker.terminate();this.workers=[];}
    })();
  }
  /** Upload finished textures within a frame budget and evict unreferenced ones beyond the GPU budget. */
  pump(budgetMs=4){
    const gl=this.gl,until=performance.now()+budgetMs;
    for(let first=true;this.uploads.length&&(first||performance.now()<until);first=false){
      const {handle:h,result,image}=this.uploads.shift()!;
      const t=gl.createTexture()!;gl.bindTexture(gl.TEXTURE_2D,t);let bytes=0;
      if(image){gl.texImage2D(gl.TEXTURE_2D,0,gl.LUMINANCE,gl.LUMINANCE,gl.UNSIGNED_BYTE,image);bytes=h.entry.width*h.entry.height;if('close'in image)image.close();
        gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);}
      else{
        result!.levels.forEach((l,i)=>{bytes+=l.data.byteLength;
          if(result!.compressed)gl.compressedTexImage2D(gl.TEXTURE_2D,i,result!.glFormat,l.width,l.height,0,l.data);
          else gl.texImage2D(gl.TEXTURE_2D,i,result!.glFormat,l.width,l.height,0,result!.glFormat,result!.glType,l.data);});
        gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,result!.levels.length>1?gl.LINEAR_MIPMAP_LINEAR:gl.LINEAR);
      }
      gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.REPEAT);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.REPEAT);
      if(gl.getError()!==gl.NO_ERROR){gl.deleteTexture(t);h.failed=true;h.loading=false;continue;}
      if(h.color)gl.deleteTexture(h.color);
      h.color=t;h.bytes=bytes;h.ready=true;h.loading=false;this.used+=bytes;
    }
    const now=performance.now();
    if(now-this.swept>2000){this.swept=now;for(const h of this.handles.values())if(h.ready&&h.refs===0&&now-h.used>30000)this.evict(h);}
    if(this.used>this.budget){
      const idle=[...this.handles.values()].filter(h=>h.ready&&h.refs===0).sort((a,b)=>a.used-b.used);
      for(const h of idle){if(this.used<=this.budget*.85)break;this.evict(h);}
    }
  }
  evict(h:TextureHandle){if(!h.ready)return;this.gl.deleteTexture(h.color);this.used-=h.bytes;h.bytes=0;h.ready=false;h.color=this.placeholder(h.entry.avg);}
  /** Unreferenced textures are dropped at once, e.g. after leaving a chapter. */
  trim(){for(const h of this.handles.values())if(h.refs===0)this.evict(h);}
  dispose(){for(const h of this.handles.values())if(h.color)this.gl.deleteTexture(h.color);this.handles.clear();this.uploads=[];this.used=0;for(const w of this.workers)w.worker.terminate();this.workers=[];this.started=null;this.workerMode='pending';}
}
