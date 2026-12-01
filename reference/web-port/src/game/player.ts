import {PlayerFeel,type Actions} from './player-feel.ts';
import {BlitzRandom} from './random.ts';
import type { CollisionWorld } from './collision.ts';
import {f32,localMove,floorIndex} from './math.ts';
export class Player {
 position=[-2.5,-1,-.5];yaw=-90;pitch=0;dropSpeed=0;grounded=false;contacts:{normal:number[],point:number[]}[]=[];sensitivity=.75;invertY=false;
 beforeLanding=()=>{};
 beforeGravity=()=>{};afterLanding=()=>{};
 private collisionStart:number[]|null=null;
 resetCollision(){this.collisionStart=[...this.position];this.contacts=[];}
 feel:PlayerFeel;private loweredEye:number[]|null=null;
 constructor(random=new BlitzRandom(1)){this.feel=new PlayerFeel(random);}
 private endingView:{yaw:number,pitch:number,roll:number}|null=null;
 get viewYaw(){return this.endingView?.yaw??this.yaw;}
 get viewPitch(){return this.endingView?.pitch??this.pitch;}
 get viewRoll(){return this.endingView?.roll??0;}
 xs=[0,0,0,0,0];ys=[0,0,0,0,0];
 look(dx:number,dy:number){
  this.xs.unshift(dx);this.xs.pop();this.ys.unshift(this.invertY?-dy:dy);this.ys.pop();
  if(this.feel.ending){
   this.pitch=Math.max(-50,Math.min(30,this.pitch));this.endingView={pitch:this.pitch+20,yaw:this.yaw,roll:-this.yaw/2};
   this.yaw=f32(Math.max(-50,Math.min(50,this.yaw-this.xs.reduce((a,b)=>a+b,0)/5*.3*this.sensitivity)));this.pitch=f32(this.pitch+this.ys.reduce((a,b)=>a+b,0)/5*.3*this.sensitivity);return;
  }
  this.endingView=null;
  this.yaw=f32(this.yaw-this.xs.reduce((a,b)=>a+b,0)/5*.3*this.sensitivity);
  this.pitch=f32(Math.max(-70,Math.min(70,this.pitch+this.ys.reduce((a,b)=>a+b,0)/5*.3*this.sensitivity)));
 }
 tick(actions:Actions,world:CollisionWorld){
  this.collisionStart=null;this.feel.before(actions);
  this.loweredEye=this.feel.crouchTimer>0?this.cameraOffset(.58-.01*this.feel.crouchTimer):null;
  const start=[...this.position];
  const move=(x:number,y:number,z:number)=>{const d=localMove(this.yaw,x,y,z);this.position=this.position.map((v,i)=>f32(v+d[i]));};
  // Source accumulates MoveEntity calls, reads last UpdateWorld contacts, then
  // resolves collision at UpdateWorld. Forward/back remain separate operations.
  const f=this.feel;
  if(f.movable){
   if(!f.ending){if(actions.back)move(0,0,-.016*actions.back*f.speed);if(actions.forward)move(0,0,.02*actions.forward*f.speed);}
   f.motion(actions,this.dropSpeed,this.position);
   if(!f.ending){if(actions.left)move(-.012*actions.left*f.speed,0,0);if(actions.right)move(.012*actions.right*f.speed,0,0);}
   f.updateZoom();
  }
  // UpdateEnemies is outside the source movement gate (game.bb 1209–1211).
  // Death, exhaustion and scripted CanMove locks do not freeze actor updates.
  this.beforeGravity();
  this.dropSpeed=f32(this.dropSpeed-.004);move(0,this.dropSpeed,0);
  this.grounded=this.contacts.some(c=>c.point[1]<this.position[1]-.1);
  this.beforeLanding();
  this.feel.landing(this.grounded,this.dropSpeed,this.position);
  if(this.grounded)this.dropSpeed=0;
  this.afterLanding();
  const base=this.collisionStart??start;
  const hit=world.move(base,this.position.map((v,i)=>v-base[i]));
  this.position=hit.position.map(f32);this.contacts=hit.contacts;
 }
 get floor(){return floorIndex(this.position[1]);}
 private cameraOffset(height:number){
  const p=this.viewPitch*Math.PI/180,right=localMove(this.viewYaw,this.feel.side,0,0),up=localMove(this.viewYaw,0,this.feel.up*Math.cos(p),this.feel.up*Math.sin(p));
  return this.position.map((v,i)=>v+right[i]+up[i]+(i===1?height:0));
 }
 get loweredCameraEye(){return this.loweredEye;}
 get eye(){return this.loweredEye??this.cameraOffset(.58);}
 resetLook(){this.xs.fill(0);this.ys.fill(0);}
}
