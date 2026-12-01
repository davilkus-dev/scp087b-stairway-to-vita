type Vec=number[];type Triangle=Vec[];type Hit={time:number,normal:Vec,point:Vec,targetType?:number};
import {add,sub,mul,dot,cross,length,unit,collisionRule} from './math.ts';
const EPS=1e-5;
function inside(p:Vec,a:Vec,b:Vec,c:Vec){const v0=sub(c,a),v1=sub(b,a),v2=sub(p,a);const aa=dot(v0,v0),bb=dot(v0,v1),cc=dot(v1,v1),dd=dot(v2,v0),ee=dot(v2,v1),den=aa*cc-bb*bb;if(Math.abs(den)<1e-15)return false;const u=(cc*dd-bb*ee)/den,v=(aa*ee-bb*dd)/den;return u>=-EPS&&v>=-EPS&&u+v<=1+EPS;}
function root(a:number,b:number,c:number,max:number){if(Math.abs(a)<1e-15)return null;const d=b*b-4*a*c;if(d<0)return null;const s=Math.sqrt(d);for(const t of [(-b-s)/(2*a),(-b+s)/(2*a)])if(t>=-EPS&&t<=max)return Math.max(0,t);return null;}
function hitTriangle(p:Vec,v:Vec,tri:Triangle):Hit|null{
 const [a,b,c]=tri;let n=unit(cross(sub(b,a),sub(c,a)));if(length(n)<.5)return null;
 let dist=dot(sub(p,a),n),nv=dot(v,n);
 // Two-sided sweep, including sphere/triangle face, vertices and edge capsules.
 if(dist<0){n=mul(n,-1);dist=-dist;nv=-nv;}
 let best:Hit|null=null,max=1;
 const accept=(t:number,q:Vec)=>{const normal=unit(sub(add(p,mul(v,t)),q));if(dot(v,normal)>=-1e-10)return;max=t;best={time:t,normal,point:q};};
 if(nv< -1e-12){const t=(1-dist)/nv;if(t>=-EPS&&t<=1){const q=sub(add(p,mul(v,Math.max(0,t))),n);if(inside(q,a,b,c))accept(Math.max(0,t),q);}}
 for(const q of tri){const w=sub(p,q),t=root(dot(v,v),2*dot(v,w),dot(w,w)-1,max);if(t!==null)accept(t,q);}
 for(const [a,b]of [[tri[0],tri[1]],[tri[1],tri[2]],[tri[2],tri[0]]]){
  const e=sub(b,a),w=sub(p,a),ee=dot(e,e);if(ee<1e-15)continue;
  const ev=dot(e,v),ew=dot(e,w);
  const t=root(dot(v,v)-ev*ev/ee,2*(dot(v,w)-ev*ew/ee),dot(w,w)-ew*ew/ee-1,max);
  if(t===null)continue;const u=(ew+t*ev)/ee;if(u>=0&&u<=1)accept(t,add(a,mul(e,u)));
 }
 return best;
}
export class CollisionWorld {
 private dynamic:CollisionWorld|null=null;private spheres:{position:Vec;radius:number;id:unknown}[]=[];
 setDynamic(triangles:Triangle[],types:number[]=[]){this.dynamic=triangles.length?new CollisionWorld(triangles,this.radii,types):null;}
 setSpheres(spheres:{position:Vec;radius:number;id:unknown}[]){this.spheres=spheres;}
 private cells=new Map<string,number[]>();private large:number[]=[];private cellSize=16;
 radii:Vec;types:number[];triangles:Triangle[];bounds:{min:Vec,max:Vec}[];min=[Infinity,Infinity,Infinity];max=[-Infinity,-Infinity,-Infinity];
 /** Resident floors in ascending original order; searched instead of this world's own triangles. */
 parts:CollisionWorld[]|null=null;
 constructor(triangles:Triangle[],radii:Vec=[.2,.72,.2],types:number[]=[]){
  this.types=types;
  this.radii=radii;
  this.triangles=triangles.map(t=>t.map(p=>[p[0]/radii[0],p[1]/radii[1],p[2]/radii[2]]));
  this.bounds=this.triangles.map(([a,b,c])=>({min:[Math.min(a[0],b[0],c[0]),Math.min(a[1],b[1],c[1]),Math.min(a[2],b[2],c[2])],max:[Math.max(a[0],b[0],c[0]),Math.max(a[1],b[1],c[1]),Math.max(a[2],b[2],c[2])]}));
  for(const b of this.bounds)for(let i=0;i<3;i++){this.min[i]=Math.min(this.min[i],b.min[i]);this.max[i]=Math.max(this.max[i],b.max[i]);}
  this.bounds.forEach((b,index)=>{const lo=b.min.map(v=>Math.floor(v/this.cellSize)),hi=b.max.map(v=>Math.floor(v/this.cellSize));
   if((hi[0]-lo[0]+1)*(hi[1]-lo[1]+1)*(hi[2]-lo[2]+1)>256){this.large.push(index);return;}
   for(let x=lo[0];x<=hi[0];x++)for(let y=lo[1];y<=hi[1];y++)for(let z=lo[2];z<=hi[2];z++){const key=`${x},${y},${z}`;let list=this.cells.get(key);if(!list){list=[];this.cells.set(key,list);}list.push(index);}
  });
 }
 overlaps(p:Vec,v:Vec){for(let j=0;j<3;j++)if(this.min[j]>Math.max(p[j],p[j]+v[j])+1+EPS||this.max[j]<Math.min(p[j],p[j]+v[j])-1-EPS)return false;return true;}
 sweep(p:Vec,v:Vec,sourceType:number,best:Hit|null){
  const lo=p.map((n,i)=>Math.floor((Math.min(n,n+v[i])-1-EPS)/this.cellSize)),hi=p.map((n,i)=>Math.floor((Math.max(n,n+v[i])+1+EPS)/this.cellSize));
  const found=new Set(this.large);const volume=(hi[0]-lo[0]+1)*(hi[1]-lo[1]+1)*(hi[2]-lo[2]+1);
  if(volume>4096)for(let i=0;i<this.triangles.length;i++)found.add(i);
  else for(let x=lo[0];x<=hi[0];x++)for(let y=lo[1];y<=hi[1];y++)for(let z=lo[2];z<=hi[2];z++)for(const i of this.cells.get(`${x},${y},${z}`)??[])found.add(i);
  for(const i of [...found].sort((a,b)=>a-b)){
   if(!collisionRule(sourceType,this.types[i]??1))continue;
   const b=this.bounds[i];if(b.min.some((n,j)=>n>Math.max(p[j],p[j]+v[j])+1+EPS)||b.max.some((n,j)=>n<Math.min(p[j],p[j]+v[j])-1-EPS))continue;
   const hit=hitTriangle(p,v,this.triangles[i]);if(hit&&(!best||hit.time<best.time))best={...hit,targetType:this.types[i]??1};
  }
  return best;
 }
 move(position:Vec,delta:Vec,sourceType=6,sourceId?:unknown){
  let p=position.map((v,i)=>v/this.radii[i]),v=delta.map((n,i)=>n/this.radii[i]);const contacts:{normal:Vec,point:Vec,type:number}[]=[];
  for(let iteration=0;iteration<8&&length(v)>1e-9;iteration++){
   let best:Hit|null=null;
   if(this.parts){for(const part of this.parts)if(part.overlaps(p,v))best=part.sweep(p,v,sourceType,best);}
   else best=this.sweep(p,v,sourceType,best);
   if(this.dynamic)for(let i=0;i<this.dynamic.triangles.length;i++){if(!collisionRule(sourceType,this.dynamic.types[i]??1))continue;const hit=hitTriangle(p,v,this.dynamic.triangles[i]);if(hit&&(!best||hit.time<best.time))best={...hit,targetType:this.dynamic.types[i]??1};}
   if(collisionRule(sourceType,6))for(const sphere of this.spheres){if(sphere.id===sourceId)continue;const q=sphere.position.map((n,i)=>n/this.radii[i]),radius=sphere.radius/this.radii[0],w=sub(p,q),t=root(dot(v,v),2*dot(v,w),dot(w,w)-(1+radius)**2,best?.time??1);
    if(t!==null){const normal=unit(sub(add(p,mul(v,t)),q));if(dot(v,normal)<0)best={time:t,normal,point:add(q,mul(normal,radius)),targetType:6};}}
   if(!best){p=add(p,v);break;}
   const advance=Math.max(0,best.time-EPS/Math.max(length(v),EPS));p=add(p,mul(v,advance));
   const remaining=mul(v,1-advance),inward=dot(remaining,best.normal);
   v=inward<0?sub(remaining,mul(best.normal,inward)):remaining;
   const normal=unit(best.normal.map((n,i)=>n/this.radii[i]));
   contacts.push({normal,point:best.point.map((n,i)=>n*this.radii[i]),type:best.targetType??1});
  }
  return {position:p.map((n,i)=>n*this.radii[i]),contacts};
 }
}
