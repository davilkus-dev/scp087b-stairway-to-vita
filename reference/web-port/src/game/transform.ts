// Column-major affine matrices. Gameplay transforms remain left handed.
import {f32,radians} from './math.ts';
export type Mat=number[];
export const identity=():Mat=>[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1];
export function multiply(a:ArrayLike<number>,b:ArrayLike<number>):Mat{
 const out=new Array(16).fill(0);for(let c=0;c<4;c++)for(let r=0;r<4;r++)for(let k=0;k<4;k++)out[c*4+r]+=a[k*4+r]*b[c*4+k];return out;
}
export function point(m:ArrayLike<number>,p:ArrayLike<number>,w=1){return [0,1,2].map(r=>m[r]*p[0]+m[4+r]*p[1]+m[8+r]*p[2]+m[12+r]*w);}
export function inverse(m:ArrayLike<number>):Mat{
 const a=Array.from({length:4},(_,r)=>[...Array.from({length:4},(_,c)=>m[c*4+r]),...Array.from({length:4},(_,c)=>Number(c===r))]);
 for(let c=0;c<4;c++){let pivot=c;for(let r=c+1;r<4;r++)if(Math.abs(a[r][c])>Math.abs(a[pivot][c]))pivot=r;
  if(Math.abs(a[pivot][c])<1e-15)throw Error('Singular transform');[a[c],a[pivot]]=[a[pivot],a[c]];const d=a[c][c];a[c]=a[c].map(v=>v/d);
  for(let r=0;r<4;r++)if(r!==c){const n=a[r][c];a[r]=a[r].map((v,k)=>v-n*a[c][k]);}}
 return Array.from({length:16},(_,i)=>a[i%4][4+Math.floor(i/4)]);
}
export function trs(t:number[],q:number[],s:number[]):Mat{
 const [x,y,z,w]=q;return [(1-2*y*y-2*z*z)*s[0],(2*x*y+2*z*w)*s[0],(2*x*z-2*y*w)*s[0],0,(2*x*y-2*z*w)*s[1],(1-2*x*x-2*z*z)*s[1],(2*y*z+2*x*w)*s[1],0,(2*x*z+2*y*w)*s[2],(2*y*z-2*x*w)*s[2],(1-2*x*x-2*y*y)*s[2],0,...t,1];
}
export function rotation(pitch=0,yaw=0,roll=0):Mat{
 const p=radians(pitch),y=radians(yaw),r=radians(roll),cp=Math.cos(p),sp=Math.sin(p),cy=Math.cos(y),sy=Math.sin(y),cr=Math.cos(r),sr=Math.sin(r);
 return multiply(multiply([cy,0,sy,0,0,1,0,0,-sy,0,cy,0,0,0,0,1],[1,0,0,0,0,cp,sp,0,0,-sp,cp,0,0,0,0,1]),[cr,sr,0,0,-sr,cr,0,0,0,0,1,0,0,0,0,1]);
}
export class Transform {
 position=[0,0,0];scale=[1,1,1];pitch=0;yaw=0;roll=0;parent:Transform|null=null;
 get matrix():Mat{const m=rotation(this.pitch,this.yaw,this.roll);for(let c=0;c<3;c++)for(let r=0;r<3;r++)m[c*4+r]*=this.scale[c];m.splice(12,3,...this.position);return this.parent?multiply(this.parent.matrix,m):m;}
 get worldPosition(){return point(this.matrix,[0,0,0]);}
 positionAt(p:number[],global=false){this.position=(global&&this.parent?point(inverse(this.parent.matrix),p):p).map(f32);}
 translate(delta:number[],global=false){this.position=this.position.map((v,i)=>f32(v+(global&&this.parent?point(inverse(this.parent.matrix),delta,0):delta)[i]));}
 move(delta:number[]){this.translate(point(rotation(this.pitch,this.yaw,this.roll),delta,0));}
}
export const cubeVertices=[[-1,-1,-1],[1,-1,-1],[1,1,-1],[-1,1,-1],[-1,-1,1],[1,-1,1],[1,1,1],[-1,1,1]];
export const cubeFaces=[[0,1,2,3],[4,7,6,5],[0,4,5,1],[3,2,6,7],[0,3,7,4],[1,5,6,2]];
export function cubeTriangles(matrix:ArrayLike<number>){const pts=cubeVertices.map(v=>point(matrix,v));return cubeFaces.flatMap(([a,b,c,d])=>[[pts[a],pts[c],pts[b]],[pts[a],pts[d],pts[c]]]);}
export const renderMatrix=(m:ArrayLike<number>)=>Array.from(m,(v,i)=>v*((i%4===2?-1:1)*(Math.floor(i/4)===2?-1:1)));
