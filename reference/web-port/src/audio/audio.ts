import {listenerPose} from './spatial.ts';
import {toRender} from '../game/math.ts';
import {createDecoder,decodeAll,nativeOpus,join,type Decoder,type PCM} from './opus.ts';
import type {AudioEntry,Priority} from '../assets/assets.ts';
export type AudioOptions={volume?:number;position?:number[];loop?:boolean;follow?:()=>number[];bus?:'music'|'effects'};
export type AudioSource={meta(url:string):AudioEntry|undefined;fetch(url:string,priority:Priority):Promise<ArrayBuffer>};
const RATE=48000,LEAD=3,CHUNK=24*1024;
type Block={start:number;buffer:AudioBuffer};
/** Web Audio transport only: no HTML audio element, so no OS media notification. Long files are
 * decoded block by block while they play; short files are decoded whole and cached. */
export class StreamChannel {
 assetPath='';readonly gain:GainNode;readonly panner?:PannerNode;readonly follow?:()=>number[];
 stopped=false;failed=false;private ended=false;private generation=0;private buffer:AudioBuffer|null=null;private node:AudioBufferSourceNode|null=null;private offset=0;private began=0;private loading:Promise<void>;
 private meta?:AudioEntry;private bytes:ArrayBuffer|null=null;private decoder:Decoder|null=null;private feed=0;private decoded=0;private loops=0;private blocks:Block[]=[];private nodes:{node:AudioBufferSourceNode;end:number}[]=[];
 private anchorTime=0;private anchorSample=0;private running=false;private skip=0;private busy=false;private drained=false;
 readonly media:EventTarget&{src:string;loop:boolean;readyState:number;readonly currentTime:number;readonly paused:boolean;readonly duration:number};
 constructor(private owner:AudioSystem,url:string,options:AudioOptions){
  this.follow=options.follow;this.gain=owner.context.createGain();this.gain.gain.value=options.volume??1;
  if(options.position){this.panner=owner.panner(options.position);this.panner.connect(this.gain);}this.gain.connect(options.bus==='music'?owner.music:owner.effects);
  const self=this;this.media=Object.assign(new EventTarget(),{src:new URL(url,location.href).href,loop:options.loop??false,readyState:0})as typeof this.media;
  Object.defineProperties(this.media,{currentTime:{get:()=>self.time()},paused:{get:()=>!self.active},duration:{get:()=>self.meta?self.meta.samples/RATE:self.buffer?.duration??0}});
  this.loading=this.load(url);void this.loading.catch(()=>{});
 }
 private get streaming(){return Boolean(this.meta?.stream);}
 private get active(){return this.streaming?this.nodes.length>0:Boolean(this.node);}
 private get length(){return this.meta?.samples??Math.round((this.buffer?.duration??0)*RATE);}
 private position(){return this.active?this.anchorSample+(this.owner.context.currentTime-this.anchorTime)*RATE:this.offset*RATE;}
 private time(){
  if(!this.streaming){const t=this.offset+(this.node?this.owner.context.currentTime-this.began:0);return this.media.loop&&this.buffer?t%this.buffer.duration:t;}
  const p=Math.max(0,this.position()),n=this.length||1;return (this.media.loop?p%n:Math.min(p,n))/RATE;
 }
 private async load(url:string){
  const generation=++this.generation;this.meta=this.owner.source?.meta(url);
  try{
   if(this.streaming){
    this.bytes=await this.owner.source!.fetch(url,0);if(this.stopped||generation!==this.generation)return;
    this.decoder=await createDecoder();if(this.stopped||generation!==this.generation){this.decoder.free();this.decoder=null;return;}
    this.media.readyState=4;this.media.dispatchEvent(new Event('loadedmetadata'));this.owner.streaming.add(this);await this.pump();this.resume();return;
   }
   const buffer=await this.owner.load(url);if(this.stopped||generation!==this.generation)return;
   this.buffer=buffer;this.media.readyState=4;this.media.dispatchEvent(new Event('loadedmetadata'));this.resume();
  }catch(error){if(!this.stopped&&generation===this.generation){this.failed=true;this.media.dispatchEvent(new Event('error'));}throw error;}
 }
 get playing(){return !this.stopped&&!this.ended&&!this.failed;}
 async replaceUrl(url:string){const at=this.time();this.pause();this.reset();this.ended=false;this.failed=false;this.media.src=new URL(url,location.href).href;this.skip=Math.round(at*RATE);this.loading=this.load(url);await this.loading;if(this.stopped||this.streaming)return;this.seek(Math.min(at,Math.max(0,(this.buffer?.duration??0)-.01)));}
 setVolume(value:number){this.gain.gain.setValueAtTime(Math.max(0,Math.min(1,value)),this.owner.context.currentTime);}
 seek(time:number){
  if(this.streaming){this.pause();void this.restartAt(Math.max(0,time));this.media.dispatchEvent(new Event('seeked'));return;}
  const active=Boolean(this.node);this.pause();this.offset=Math.max(0,time);if(active||this.owner.canPlay)this.resume();this.media.dispatchEvent(new Event('seeked'));
 }
 pause(){
  if(this.streaming){
   this.running=false;
   if(this.nodes.length){const p=this.position();this.offset=p/RATE;for(const {node}of this.nodes){node.onended=null;try{node.stop();}catch{}node.disconnect();}this.nodes=[];this.blocks=this.blocks.filter(b=>b.start+b.buffer.length>p);}
   return;
  }
  this.offset=this.time();const node=this.node;this.node=null;if(node){node.onended=null;try{node.stop();}catch{}node.disconnect();}
 }
 resume(){
  if(!this.playing||!this.owner.canPlay)return;
  if(this.streaming){if(this.nodes.length||!this.blocks.length)return;this.running=true;this.anchorTime=this.owner.context.currentTime+.03;this.anchorSample=Math.max(this.offset*RATE,this.blocks[0].start);for(const b of this.blocks)this.schedule(b);return;}
  if(!this.buffer||this.node)return;const node=this.owner.context.createBufferSource();node.buffer=this.buffer;node.loop=this.media.loop;node.connect(this.panner??this.gain);this.node=node;this.began=this.owner.context.currentTime;
  node.onended=()=>{if(this.node!==node)return;this.node=null;node.disconnect();this.ended=true;this.media.dispatchEvent(new Event('ended'));};
  node.start(0,this.media.loop?this.offset%this.buffer.duration:Math.min(this.offset,this.buffer.duration));
 }
 private schedule(b:Block){
  const ctx=this.owner.context,end=b.start+b.buffer.length;
  if(end<=this.anchorSample)return;
  // Blocks sit back to back on the context clock; the block holding the anchor starts part-way in.
  let when=this.anchorTime+(b.start-this.anchorSample)/RATE,offset=0;
  if(when<this.anchorTime){offset=this.anchorTime-when;when=this.anchorTime;}
  if(when<ctx.currentTime){offset+=ctx.currentTime-when;when=ctx.currentTime;}
  const node=ctx.createBufferSource();node.buffer=b.buffer;node.connect(this.panner??this.gain);
  node.start(when,offset);const entry={node,end};this.nodes.push(entry);
  node.onended=()=>{const i=this.nodes.indexOf(entry);if(i<0)return;this.nodes.splice(i,1);node.disconnect();const k=this.blocks.indexOf(b);if(k>=0)this.blocks.splice(k,1);
   if(!this.nodes.length&&this.drained&&!this.blocks.length){this.ended=true;this.owner.streaming.delete(this);this.media.dispatchEvent(new Event('ended'));}};
 }
 private reset(){this.decoder?.free();this.decoder=null;this.bytes=null;this.blocks=[];this.feed=0;this.decoded=0;this.loops=0;this.drained=false;this.offset=0;this.skip=0;}
 private async restartAt(time:number){
  const generation=++this.generation;while(this.busy)await new Promise(r=>setTimeout(r,10));if(generation!==this.generation||!this.decoder)return;
  await this.decoder.reset();this.blocks=[];this.feed=0;this.decoded=0;this.loops=0;this.drained=false;this.offset=time;this.skip=Math.round(time*RATE);await this.pump();this.resume();
 }
 private ahead(){const last=this.blocks[this.blocks.length-1];return last?last.start+last.buffer.length-Math.max(this.position(),this.blocks[0].start):0;}
 /** Decode ahead of the play head; called on load and from the system timer. */
 async pump(){
  if(this.busy||!this.decoder||!this.bytes||this.stopped||this.drained)return;this.busy=true;
  try{
   const total=this.length;
   // Measured from the play head, so the next block is ready well before the current one ends.
   while(!this.drained&&this.ahead()<LEAD*RATE){
    let pcm:PCM;const atEnd=this.feed>=this.bytes.byteLength;
    if(atEnd)pcm=await this.decoder.flush();else{pcm=await this.decoder.decode(new Uint8Array(this.bytes,this.feed,Math.min(CHUNK,this.bytes.byteLength-this.feed)));this.feed+=CHUNK;}
    if(this.stopped||!this.decoder)return;
    let n=Math.min(pcm.samplesDecoded,total-this.decoded),from=0;
    if(atEnd&&this.decoded+n<total){const pad=total-this.decoded-n;pcm=join([pcm,{channelData:pcm.channelData.length?pcm.channelData.map(()=>new Float32Array(pad)):Array.from({length:this.meta!.channels},()=>new Float32Array(pad)),samplesDecoded:pad}]);n+=pad;}
    if(this.skip>0){from=Math.min(n,this.skip);this.skip-=from;}
    if(n-from>0){const ch=pcm.channelData.length||this.meta!.channels,buffer=this.owner.context.createBuffer(ch,n-from,RATE);
     for(let c=0;c<ch;c++)buffer.copyToChannel(pcm.channelData[c].subarray(from,n) as Float32Array<ArrayBuffer>,c);
     const b={start:this.loops*total+this.decoded+from,buffer};this.blocks.push(b);
     if(this.running){if(!this.nodes.length){this.anchorTime=this.owner.context.currentTime+.03;this.anchorSample=b.start;}this.schedule(b);}}
    this.decoded+=n;
    if(this.decoded>=total){if(this.media.loop){await this.decoder.reset();this.feed=0;this.decoded=0;this.loops++;}else this.drained=true;}
   }
  }catch(error){this.failed=true;this.media.dispatchEvent(new Event('error'));throw error;}
  finally{this.busy=false;}
 }
 stop(){if(this.stopped)return;this.pause();this.stopped=true;this.generation++;this.buffer=null;this.reset();this.owner.streaming.delete(this);this.panner?.disconnect();this.gain.disconnect();this.owner.streams.delete(this);}
}
function createContext(){
 try{return new AudioContext({sampleRate:RATE,latencyHint:'interactive'});}catch{return new AudioContext();}
}
export class AudioSystem {
 readonly context=createContext();readonly master=this.context.createGain();readonly music=this.context.createGain();readonly effects=this.context.createGain();readonly streams=new Set<StreamChannel>();readonly streaming=new Set<StreamChannel>();
 private cache=new Map<string,AudioBuffer>();private touched=new Map<string,number>();private pending=new Map<string,Promise<AudioBuffer>>();private decodedBytes=0;
 readonly decodedBudget:number;private unlocked=false;private paused=false;private voices=new Set<AudioBufferSourceNode>();private emitters=new Set<{node:PannerNode,follow:()=>number[]}>();
 private native:Promise<boolean>;
 constructor(public source?:AudioSource,mobile=false){
  this.decodedBudget=(mobile?24:64)*1024*1024;this.native=new URLSearchParams(location.search).get('opus')==='wasm'?Promise.resolve(false):nativeOpus(this.context);
  this.music.connect(this.master);this.effects.connect(this.master);this.master.connect(this.context.destination);
  this.context.addEventListener('statechange',()=>{if(this.context.state==='running'&&!this.paused)for(const c of this.streams)c.resume();});
  const unlock=()=>{void this.unlock().catch(console.warn);};for(const type of ['pointerdown','touchend','click','keydown'])window.addEventListener(type,unlock,{capture:true});
  setInterval(()=>{for(const c of this.streaming)void c.pump().catch(()=>{});},150);
  // Decoded sounds not played for 90 s are dropped; their compressed bytes stay cached for a quick re-decode.
  setInterval(()=>{const now=performance.now();for(const [url,b]of this.cache)if(now-(this.touched.get(url)??0)>90000){this.cache.delete(url);this.touched.delete(url);this.decodedBytes-=b.length*b.numberOfChannels*4;}},10000);
 }
 get canPlay(){return this.unlocked&&!this.paused&&this.context.state==='running';}
 get memoryBytes(){return this.decodedBytes;}
 get decoder(){return this.native.then(n=>n?'native':'wasm');}
 async unlock(){if(this.paused)return;await this.context.resume();this.unlocked=this.context.state==='running';for(const channel of this.streams)channel.resume();}
 async setPaused(value:boolean){this.paused=value;if(value){for(const c of this.streams)c.pause();await this.context.suspend();}else if(this.unlocked){await this.context.resume();for(const c of this.streams)c.resume();}}
 private async decode(url:string,bytes:ArrayBuffer):Promise<AudioBuffer>{
  const meta=this.source?.meta(url);
  if(await this.native)try{const b=await this.context.decodeAudioData(bytes.slice(0));return b;}catch{}
  const pcm=await decodeAll(bytes),n=meta?Math.min(meta.samples,pcm.samplesDecoded):pcm.samplesDecoded,buffer=this.context.createBuffer(pcm.channelData.length,Math.max(1,n),RATE);
  for(let c=0;c<pcm.channelData.length;c++)buffer.copyToChannel(pcm.channelData[c].subarray(0,n) as Float32Array<ArrayBuffer>,c);return buffer;
 }
 load(url:string,priority:Priority=0):Promise<AudioBuffer>{
  const old=this.cache.get(url);if(old){this.cache.delete(url);this.cache.set(url,old);this.touched.set(url,performance.now());return Promise.resolve(old);}
  const previous=this.pending.get(url);if(previous)return previous;
  const task=(async()=>{try{
   const bytes=this.source?await this.source.fetch(url,priority):await fetch(url).then(r=>{if(!r.ok)throw Error(`Audio ${r.status}: ${url}`);return r.arrayBuffer();});
   const buffer=await this.decode(url,bytes),size=buffer.length*buffer.numberOfChannels*4;
   while(this.decodedBytes+size>this.decodedBudget&&this.cache.size){const [key,value]=this.cache.entries().next().value!;this.cache.delete(key);this.decodedBytes-=value.length*value.numberOfChannels*4;}
   if(size<=this.decodedBudget){this.cache.set(url,buffer);this.decodedBytes+=size;this.touched.set(url,performance.now());}return buffer;
  }finally{this.pending.delete(url);}})();this.pending.set(url,task);return task;
 }
 cached(url:string){const b=this.cache.get(url);if(b)this.touched.set(url,performance.now());return b;}
 panner(position:number[]){const node=this.context.createPanner();node.panningModel='equalpower';node.distanceModel='inverse';node.refDistance=1;node.maxDistance=1e9;node.rolloffFactor=1;this.position(node,position);return node;}
 position(node:PannerNode,position:number[]){const p=toRender(position);if(node.positionX){node.positionX.value=p[0];node.positionY.value=p[1];node.positionZ.value=p[2];}else node.setPosition(p[0],p[1],p[2]);}
 listener(position:number[],yaw:number,pitch:number){for(const e of this.emitters)this.position(e.node,e.follow());for(const c of this.streams)if(c.panner&&c.follow)this.position(c.panner,c.follow());const p=listenerPose(position,yaw,pitch),l=this.context.listener;l.setPosition(...p.position as [number,number,number]);l.setOrientation(...[...p.forward,...p.up] as [number,number,number,number,number,number]);}
 play(buffer:AudioBuffer,options:AudioOptions={}){
  if(!this.canPlay)return null;
  const source=this.context.createBufferSource(),gain=this.context.createGain();source.buffer=buffer;source.loop=options.loop??false;gain.gain.value=options.volume??1;
  const panner=options.position?this.panner(options.position):null;
  const emitter=panner&&options.follow?{node:panner,follow:options.follow}:null;if(emitter)this.emitters.add(emitter);
  if(panner){source.connect(panner);panner.connect(gain);}else source.connect(gain);gain.connect(options.bus==='music'?this.music:this.effects);
  if(this.voices.size>=32){const oldest=this.voices.values().next().value!;oldest.stop();}
  this.voices.add(source);source.onended=()=>{this.voices.delete(source);if(emitter)this.emitters.delete(emitter);source.disconnect();panner?.disconnect();gain.disconnect();};source.start();return source;
 }
 stream(url:string,options:AudioOptions={}){const c=new StreamChannel(this,url,options);this.streams.add(c);return c;}
 stopAll(){for(const c of [...this.streams])c.stop();for(const voice of this.voices){try{voice.stop();}catch{}}this.voices.clear();this.emitters.clear();}
}
