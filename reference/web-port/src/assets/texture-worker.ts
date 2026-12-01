import {loadBasis,transcodeKTX2} from './basis.ts';
let basis:Promise<any>|null=null;
self.onmessage=async(e:MessageEvent)=>{
  const m=e.data;
  if(m.type==='init'){basis=loadBasis(m.wasm);basis.then(()=>postMessage({type:'ready'}),error=>postMessage({type:'failed',error:String(error)}));return;}
  try{
    const result=transcodeKTX2(await basis!,new Uint8Array(m.bytes),m.caps);
    (self as unknown as Worker).postMessage({id:m.id,ok:true,result},result.levels.map(l=>l.data.buffer as ArrayBuffer));
  }catch(error){postMessage({id:m.id,ok:false,error:String(error)});}
};
