// 60 ms of silent Ogg Opus. If the browser decodes it, the native decoder is used for short sounds.
const PROBE='T2dnUwACAAAAAAAAAAC9nIb2AAAAAPLIEZQBE09wdXNIZWFkAQE4AYC7AAAAAABPZ2dTAAAAAAAAAAAAAL2chvYBAAAAjLC1MwE+T3B1c1RhZ3MNAAAATGF2ZjYwLjE2LjEwMAEAAAAdAAAAZW5jb2Rlcj1MYXZjNjAuMzEuMTAyIGxpYm9wdXNPZ2dTAAR4DAAAAAAAAL2chvYCAAAAqU8nAgQHBgYGCAvmOyOrYAgIrLMOxggIrLMOxggIrLMOxg==';
export type PCM={channelData:Float32Array[];samplesDecoded:number};
export type Decoder={decode(chunk:Uint8Array):Promise<PCM>;flush():Promise<PCM>;reset():Promise<void>;free():void};
export function nativeOpus(context:BaseAudioContext){
  const bytes=Uint8Array.from(atob(PROBE),c=>c.charCodeAt(0));
  return new Promise<boolean>(resolve=>{
    const timer=setTimeout(()=>resolve(false),3000);
    try{context.decodeAudioData(bytes.buffer,b=>{clearTimeout(timer);resolve(b.length>0);},()=>{clearTimeout(timer);resolve(false);})?.catch?.(()=>{});}
    catch{clearTimeout(timer);resolve(false);}
  });
}
let library:Promise<typeof import('ogg-opus-decoder')>|null=null,workerBroken=false;
/** WASM Ogg Opus decoder in a worker, or on the main thread if workers are unavailable. */
export async function createDecoder():Promise<Decoder>{
  library??=import('ogg-opus-decoder');const {OggOpusDecoder,OggOpusDecoderWebWorker}=await library;
  if(!workerBroken)try{const d=new OggOpusDecoderWebWorker();await Promise.race([d.ready,new Promise((_,r)=>setTimeout(()=>r(Error('timeout')),8000))]);return d as unknown as Decoder;}
  catch(error){workerBroken=true;console.warn('Opus worker unavailable; decoding on the main thread',error);}
  const d=new OggOpusDecoder();await d.ready;return d as unknown as Decoder;
}
export async function decodeAll(bytes:ArrayBuffer):Promise<PCM>{
  const d=await createDecoder();
  try{const a=await d.decode(new Uint8Array(bytes)),b=await d.flush();return join([a,b]);}finally{d.free();}
}
export function join(parts:PCM[]):PCM{
  const live=parts.filter(p=>p.samplesDecoded),n=live.reduce((s,p)=>s+p.samplesDecoded,0),channels=live[0]?.channelData.length??1;
  if(live.length===1)return live[0];
  const out=Array.from({length:channels},()=>new Float32Array(n));let at=0;
  for(const p of live){for(let c=0;c<channels;c++)out[c].set(p.channelData[c].subarray(0,p.samplesDecoded),at);at+=p.samplesDecoded;}
  return {channelData:out,samplesDecoded:n};
}
