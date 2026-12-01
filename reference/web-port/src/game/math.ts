export type Vec = number[];
export const add=(a:Vec,b:Vec)=>a.map((v,i)=>v+b[i]);
export const sub=(a:Vec,b:Vec)=>a.map((v,i)=>v-b[i]);
export const mul=(a:Vec,s:number)=>a.map(v=>v*s);
export const dot=(a:Vec,b:Vec)=>a.reduce((s,v,i)=>s+v*b[i],0);
export const cross=(a:Vec,b:Vec)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
export const length=(a:Vec)=>Math.hypot(...a);
export const unit=(a:Vec)=>mul(a,1/(length(a)||1));
export const f32=Math.fround;
export const radians=(d:number)=>d*Math.PI/180;
// x87 default nearest/even conversion; kept separate from floor/truncation.
export function bbInt(v:number){const n=Math.floor(v),r=v-n;return r<.5?n:r>.5?n+1:n%2===0?n:n+1;}
export const floorIndex=(y:number)=>bbInt(f32(f32(f32(-y-.3)/2)+.1));
export function localMove(yaw:number,x:number,y:number,z:number){const a=radians(yaw),c=Math.cos(a),s=Math.sin(a);return [c*x-s*z,y,s*x+c*z];}
// Gameplay stays in original left-handed coordinates. GLB and GL use right-handed Z.
export const toRender=(p:Vec)=>[p[0],p[1],-p[2]];
export function roomPoint(p:Vec,index:number){return index%2? [8-p[0],p[1]-2*index,-7-p[2]]:[p[0],p[1]-2*index,p[2]];}
export const collisionRules=[ [2,1,2,3],[3,1,2,2],[6,6,1,3],[6,1,2,2],[3,2,1,3],[2,3,1,3],[2,1,2,2],[4,1,2,2] ];
const activeCollisionRules=new Map(collisionRules.map(r=>[`${r[0]}:${r[1]}`,r]));
export const collisionRule=(source:number,target:number)=>activeCollisionRules.get(`${source}:${target}`)??null;
