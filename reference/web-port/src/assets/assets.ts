export type TextureEntry={url:string;bytes:number;width:number;height:number;alpha:boolean;avg:number[];mode:'etc1s'|'uastc'|'luminance'};
export type AudioEntry={url:string;bytes:number;channels:number;samples:number;duration:number;stream:boolean};
export interface Manifest {
  version:number;
  aliases: Record<string, Partial<Record<'en'|'ru', string>>>;
  textures: Record<string, TextureEntry>;
  images: Record<string, {url:string;bytes:number;width:number;height:number}>;
  models: Record<string, {url:string;bytes:number;bounds?:{min:number[];max:number[]}}>;
  audio: Record<string, AudioEntry>;
  fonts: Record<string, {url:string}>;
}
/** 0 = needed now, 1 = next floors, 2 = this chapter, 3 = idle. Lower runs first. */
export type Priority=0|1|2|3;
type Job={url:string;priority:Priority;order:number;resolve:(b:ArrayBuffer)=>void;reject:(e:unknown)=>void;promise:Promise<ArrayBuffer>};
export class FetchQueue {
  private waiting:Job[]=[];private jobs=new Map<string,Job>();private active=0;private serial=0;
  constructor(public concurrency=4){}
  get(url:string,priority:Priority=2){
    const old=this.jobs.get(url);if(old){if(priority<old.priority)old.priority=priority;this.pump();return old.promise;}
    let resolve!:(b:ArrayBuffer)=>void,reject!:(e:unknown)=>void;const promise=new Promise<ArrayBuffer>((a,b)=>{resolve=a;reject=b;});
    const job={url,priority,order:this.serial++,resolve,reject,promise};this.jobs.set(url,job);this.waiting.push(job);this.pump();return promise;
  }
  get pending(){return this.waiting.length+this.active;}
  private pump(){
    while(this.active<this.concurrency&&this.waiting.length){
      let best=0;for(let i=1;i<this.waiting.length;i++){const a=this.waiting[i],b=this.waiting[best];if(a.priority<b.priority||(a.priority===b.priority&&a.order<b.order))best=i;}
      // Idle work never occupies the last slot, so an urgent request always starts at once.
      if(this.waiting[best].priority===3&&this.active>=this.concurrency-1)return;
      const job=this.waiting.splice(best,1)[0];this.active++;
      fetch(job.url).then(r=>{if(!r.ok)throw Error(`${r.status}: ${job.url}`);return r.arrayBuffer();}).then(job.resolve,job.reject).finally(()=>{this.active--;this.jobs.delete(job.url);this.pump();});
    }
  }
}
/** Compressed bytes kept for re-decoding; least recently used are dropped beyond the budget. */
export class ByteCache {
  private map=new Map<string,ArrayBuffer>();private size=0;
  constructor(public budget:number){}
  get(url:string){const b=this.map.get(url);if(b){this.map.delete(url);this.map.set(url,b);}return b;}
  set(url:string,b:ArrayBuffer){if(this.map.has(url))return;this.map.set(url,b);this.size+=b.byteLength;
    for(const [k,v]of this.map){if(this.size<=this.budget)break;if(k===url)continue;this.map.delete(k);this.size-=v.byteLength;}}
  get bytes(){return this.size;}
}
export class Assets {
  readonly queue:FetchQueue;readonly bytes:ByteCache;private byUrl=new Map<string,AudioEntry>();
  constructor(readonly manifest: Manifest,mobile=false) {
    this.queue=new FetchQueue();this.bytes=new ByteCache(0);this.configure(mobile);
    for(const a of Object.values(manifest.audio))this.byUrl.set(this.url(a.url),a);
  }
  configure(mobile:boolean){this.queue.concurrency=mobile?4:6;this.bytes.budget=(mobile?12:32)*1024*1024;}
  static async initialize(mobile=false) {
    const response = await fetch(`${import.meta.env.BASE_URL}assets/manifest.json`);
    if (!response.ok) throw new Error(`Manifest: ${response.status}`);
    return new Assets(await response.json(),mobile);
  }
  resolve(path: string, locale: 'en'|'ru') {
    const id=this.manifest.aliases[path]?.[locale] ?? this.manifest.aliases[path]?.en;
    if (!id) throw new Error(`Unknown asset: ${path}`);
    return id;
  }
  url(path: string) { return `${import.meta.env.BASE_URL}${path}`; }
  image(path:string,locale:'en'|'ru'){return this.url(this.manifest.images[this.resolve(path,locale)].url);}
  audioEntry(url:string){return this.byUrl.get(url);}
  /** Cached compressed audio/model bytes; the network queue dedupes concurrent requests. */
  async fetch(url:string,priority:Priority=2,keep=false){const hit=this.bytes.get(url);if(hit)return hit;const b=await this.queue.get(url,priority);if(keep)this.bytes.set(url,b);return b;}
  prefetch(url:string,priority:Priority=3){if(!this.bytes.get(url))void this.fetch(url,priority,true).catch(()=>{});}
}
