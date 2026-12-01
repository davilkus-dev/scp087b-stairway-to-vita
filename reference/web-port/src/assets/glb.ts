// CPU parser used by the runtime and logic tests. No runtime model decoder/WASM.
export function parseGLB(buffer:ArrayBuffer){
 const view=new DataView(buffer);if(view.getUint32(0,true)!==0x46546c67||view.getUint32(4,true)!==2||view.getUint32(8,true)!==buffer.byteLength)throw Error('Invalid GLB');
 let doc:any,bin=new ArrayBuffer(0);
 for(let pos=12;pos<buffer.byteLength;){const n=view.getUint32(pos,true),type=view.getUint32(pos+4,true);if(pos+8+n>buffer.byteLength)throw Error('Truncated chunk');const bytes=buffer.slice(pos+8,pos+8+n);if(type===0x4e4f534a)doc=JSON.parse(new TextDecoder().decode(bytes));else if(type===0x004e4942)bin=bytes;pos+=8+n;}
 if(!doc)throw Error('Missing GLB document');return {doc,bin};
}
export function accessor(scene:{doc:any,bin:ArrayBuffer},index:number){
 const a=scene.doc.accessors[index],b=scene.doc.bufferViews[a.bufferView];
 if(a.sparse)throw Error('Sparse accessor not supported in static room loader');
 const widths:Record<string,number>={SCALAR:1,VEC2:2,VEC3:3,VEC4:4,MAT4:16},types:Record<number,[string,number]>={5120:['getInt8',1],5121:['getUint8',1],5122:['getInt16',2],5123:['getUint16',2],5125:['getUint32',4],5126:['getFloat32',4]};
 const width=widths[a.type],[method,size]=types[a.componentType],view=new DataView(scene.bin),data=[];
 for(let i=0;i<a.count;i++)for(let j=0;j<width;j++){
  const off=(b.byteOffset||0)+(a.byteOffset||0)+i*(b.byteStride||width*size)+j*size;
  let n=(view as any)[method](off,true);if(!Number.isFinite(n))throw Error('Invalid accessor value');
  if(a.normalized){const max=({5120:127,5121:255,5122:32767,5123:65535} as Record<number,number>)[a.componentType];n=Math.max(-1,n/max);}
  data.push(n);
 }
 return {data,width,count:a.count};
}
