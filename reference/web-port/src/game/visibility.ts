import {cross,dot,sub,length,unit,f32} from './math.ts';
import {inverse,point,rotation,cubeVertices} from './transform.ts';
export type PickTarget={id:unknown;triangles?:number[][][];position?:number[];radius?:number;pickMode?:number;obscurer?:boolean;hidden?:boolean};
export type QueryTarget={position:number[];bounds?:{min:number[];max:number[]};matrix?:ArrayLike<number>;id?:unknown};
export type QueryCamera={eye:number[];yaw:number;pitch:number;roll?:number;zoom:number;aspect:number;near?:number;far?:number};
type PickNode={min:number[];max:number[];indices?:number[];left?:PickNode;right?:PickNode};
function pickTree(triangles:number[][][],indices:number[]):PickNode{
 const min=[Infinity,Infinity,Infinity],max=[-Infinity,-Infinity,-Infinity];for(const i of indices)for(const p of triangles[i])for(let a=0;a<3;a++){min[a]=Math.min(min[a],p[a]);max[a]=Math.max(max[a],p[a]);}
 if(indices.length<=12)return {min,max,indices};const axis=[0,1,2].sort((a,b)=>(max[b]-min[b])-(max[a]-min[a]))[0];const key=new Map(indices.map(i=>[i,triangles[i].reduce((s,p)=>s+p[axis],0)]));indices.sort((a,b)=>key.get(a)!-key.get(b)!);const mid=indices.length>>1;return {min,max,left:pickTree(triangles,indices.slice(0,mid)),right:pickTree(triangles,indices.slice(mid))};
}
function rayBounds(origin:number[],delta:number[],node:PickNode){let lo=0,hi=1;for(let i=0;i<3;i++){if(Math.abs(delta[i])<1e-15){if(origin[i]<node.min[i]||origin[i]>node.max[i])return false;}else{const a=(node.min[i]-origin[i])/delta[i],b=(node.max[i]-origin[i])/delta[i];lo=Math.max(lo,Math.min(a,b));hi=Math.min(hi,Math.max(a,b));if(lo>hi)return false;}}return true;}
export const entityDistance=(a:number[],b:number[])=>f32(Math.sqrt(f32(a.reduce((sum,v,i)=>sum+f32(v-b[i])**2,0))));
export function trianglePick(origin:number[],delta:number[],tri:number[][]){
 const e1=sub(tri[1],tri[0]),e2=sub(tri[2],tri[0]),h=cross(delta,e2),det=dot(e1,h);if(det<=1e-10)return null;
 const s=sub(origin,tri[0]),u=dot(s,h)/det;if(u<0||u>1)return null;const q=cross(s,e1),v=dot(delta,q)/det;if(v<0||u+v>1)return null;
 const time=dot(e2,q)/det;if(time<0||time>1)return null;let normal=unit(cross(e1,e2));if(dot(normal,delta)>0)normal=normal.map(v=>-v);
 return {time,position:origin.map((v,i)=>v+delta[i]*time),normal};
}
export class Visibility {
 private trees=new WeakMap<number[][][],PickNode>();
 readonly targets:()=>PickTarget[];
 constructor(targets:()=>PickTarget[]){this.targets=targets;}
 // Pick state is independent of collision groups: CreateObject cubes default to pick mode 0.
 warm(triangles:number[][][]){if(triangles.length&&!this.trees.has(triangles))this.trees.set(triangles,pickTree(triangles,triangles.map((_,i)=>i)));}
 linePick(origin:number[],delta:number[],exclude:unknown[]=[],obscurersOnly=false){
  let best:({time:number;position:number[];normal:number[];id:unknown})|null=null;
  for(const target of this.targets()){
   if(target.hidden||!target.pickMode||exclude.includes(target.id)||(obscurersOnly&&target.obscurer===false))continue;
   if(target.pickMode===1){const center=target.position??[0,0,0],s=sub(origin,center),a=dot(delta,delta),b=dot(s,delta),c=dot(s,s)-(target.radius??1)**2,d=b*b-a*c;
    if(a&&d>=0){const t=(-b-Math.sqrt(d))/a;if(t>=0&&t<=1&&(!best||t<best.time)){const p=origin.map((v,i)=>v+delta[i]*t);best={time:t,position:p,normal:unit(sub(p,center)),id:target.id};}}}
   else {const triangles=target.triangles??[];if(!triangles.length)continue;let tree=this.trees.get(triangles);if(!tree){tree=pickTree(triangles,triangles.map((_,i)=>i));this.trees.set(triangles,tree);}const visit=(node:PickNode)=>{if(!rayBounds(origin,delta,node))return;if(node.indices)for(const i of node.indices){const hit=trianglePick(origin,delta,triangles[i]);if(hit&&(!best||hit.time<best.time))best={...hit,id:target.id};}else{visit(node.left!);visit(node.right!);}};visit(tree);}
  }return best;
 }
 entityVisible(source:QueryTarget,dest:QueryTarget){return !this.linePick(source.position,sub(dest.position,source.position),[source.id,dest.id],true);}
 entityInView(target:QueryTarget,camera:QueryCamera){
  const transform=rotation(camera.pitch,camera.yaw,camera.roll??0);transform.splice(12,3,...camera.eye);const view=inverse(transform);
  const positions=target.bounds?cubeVertices.map(c=>c.map((v,i)=>v<0?target.bounds!.min[i]:target.bounds!.max[i])).map(p=>target.matrix?point(target.matrix,p):p.map((v,i)=>v+target.position[i])):[target.position];
  const pts=positions.map(p=>point(view,p)),h=1/camera.zoom,v=h/camera.aspect,n=camera.near??.001,f=camera.far??10;
  // Native bbEntityInView uses the eight mesh-box corners, but a pivot/sprite is a point.
  return [((p:number[])=>p[2]-n),((p:number[])=>f-p[2]),((p:number[])=>p[2]*h-p[0]),((p:number[])=>p[2]*h+p[0]),((p:number[])=>p[2]*v-p[1]),((p:number[])=>p[2]*v+p[1])].every(plane=>pts.some(p=>plane(p)>=0));
 }
}
export function heldInteraction(held:boolean,playerPosition:number[],target:QueryTarget,camera:QueryCamera,queries:Visibility,threshold:number){
 return held&&entityDistance(playerPosition,target.position)<f32(threshold)&&queries.entityInView(target,camera);
}
