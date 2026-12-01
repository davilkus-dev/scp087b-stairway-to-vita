import {accessor} from '../assets/glb.ts';
import {f32} from './math.ts';
import {identity,inverse,multiply,point,trs,type Mat} from './transform.ts';
export const sourceFrame=(frame:number,length=305)=>f32(((f32(frame)%length)+length)%length);
export function animate2(current:number,start:number,quit:number,speed:number,length=305){let frame=sourceFrame(f32(current+f32(speed)),length);if(frame>quit)frame=sourceFrame(start,length);if(frame<start)frame=sourceFrame(quit,length);return frame;}
export function slerp(a:number[],b:number[],t:number){let d=a.reduce((sum,v,i)=>sum+v*b[i],0);if(d<0){b=b.map(v=>-v);d=-d;}
 if(d>.9995){const q=a.map((v,i)=>v+(b[i]-v)*t),n=Math.hypot(...q);return q.map(v=>v/n);}
 const angle=Math.acos(Math.max(-1,Math.min(1,d))),s=Math.sin(angle),x=Math.sin((1-t)*angle)/s,y=Math.sin(t*angle)/s;return a.map((v,i)=>v*x+b[i]*y);
}
export class MentalRig {
 readonly primitive:any;readonly positions:number[];readonly joints:number[];readonly weights:number[];readonly uv:number[];readonly indices:number[];readonly inverseBind:Mat[];readonly channels:{node:number;path:string;times:number[];values:number[];width:number;interpolation:string}[];
 readonly meshNode:number;readonly skin:any;readonly frameCount:number;readonly sourceFPS:number;readonly bounds:{min:number[];max:number[]};
 readonly scene:{doc:any;bin:ArrayBuffer};
 constructor(scene:{doc:any;bin:ArrayBuffer}){this.scene=scene;
  const d=scene.doc;this.meshNode=d.nodes.findIndex((n:any)=>n.skin!==undefined);if(this.meshNode<0)throw Error('Mental skin missing');
  const node=d.nodes[this.meshNode];this.skin=d.skins[node.skin];this.primitive=d.meshes[node.mesh].primitives[0];const a=this.primitive.attributes;
  this.positions=accessor(scene,a.POSITION).data;this.joints=accessor(scene,a.JOINTS_0).data;this.weights=accessor(scene,a.WEIGHTS_0).data;this.uv=accessor(scene,a.TEXCOORD_0).data;this.indices=accessor(scene,this.primitive.indices).data;
  const ibm=accessor(scene,this.skin.inverseBindMatrices).data;this.inverseBind=this.skin.joints.map((_:number,i:number)=>ibm.slice(i*16,i*16+16));
  const source=d.extras?.sourceAnimation?.[0];if(!source?.frames||!source?.fps)throw Error('Source frame metadata missing');this.frameCount=source.frames;this.sourceFPS=source.fps;
  this.channels=d.animations[0].channels.map((c:any)=>{const s=d.animations[0].samplers[c.sampler],values=accessor(scene,s.output);if(!['LINEAR','STEP'].includes(s.interpolation??'LINEAR'))throw Error('Unsupported rig interpolation');return {node:c.target.node,path:c.target.path,times:accessor(scene,s.input).data,values:values.data,width:values.width,interpolation:s.interpolation??'LINEAR'};});
  const pos=d.accessors[a.POSITION];this.bounds={min:pos.min,max:pos.max};
 }
 pose(frame:number){
  // GLB channel times are seconds. Source frame indices are converted using original ANIM FPS,
  // never the display delta or a guessed 24/30 FPS playback rate.
  const time=sourceFrame(frame,this.frameCount)/this.sourceFPS;
  const nodes=this.scene.doc.nodes.map((n:any)=>({translation:[...(n.translation??[0,0,0])],rotation:[...(n.rotation??[0,0,0,1])],scale:[...(n.scale??[1,1,1])]}));
  for(const c of this.channels){let lo=0,hi=c.times.length-1;if(time<=c.times[0])hi=lo=0;else if(time>=c.times[hi])lo=hi;else{while(hi-lo>1){const mid=(lo+hi)>>1;if(c.times[mid]<=time)lo=mid;else hi=mid;}}
   const a=c.values.slice(lo*c.width,(lo+1)*c.width),b=c.values.slice(hi*c.width,(hi+1)*c.width),t=hi===lo||c.interpolation==='STEP'?0:(time-c.times[lo])/(c.times[hi]-c.times[lo]);
   nodes[c.node][c.path]=c.path==='rotation'?slerp(a,b,t):a.map((v,i)=>v+(b[i]-v)*t);
  }
  const world:Mat[]=new Array(nodes.length),visit=(i:number,parent:Mat)=>{const n=nodes[i],original=this.scene.doc.nodes[i];world[i]=multiply(parent,original.matrix??trs(n.translation,n.rotation,n.scale));for(const child of original.children??[])visit(child,world[i]);};
  for(const i of this.scene.doc.scenes[this.scene.doc.scene??0].nodes)visit(i,identity());
  const invMesh=inverse(world[this.meshNode]),palette=this.skin.joints.map((joint:number,i:number)=>multiply(multiply(invMesh,world[joint]),this.inverseBind[i]));
  return {world,palette};
 }
 skinPositions(frame:number,out:Float32Array=new Float32Array(this.positions.length)){const {palette}=this.pose(frame);out.fill(0);
  for(let i=0;i<this.positions.length/3;i++){const x=this.positions[i*3],y=this.positions[i*3+1],z=this.positions[i*3+2];for(let k=0;k<4;k++){const weight=this.weights[i*4+k];if(!weight)continue;const m=palette[this.joints[i*4+k]];for(let a=0;a<3;a++)out[i*3+a]+=(m[a]*x+m[4+a]*y+m[8+a]*z+m[12+a])*weight;}}
  return out;
 }
}
