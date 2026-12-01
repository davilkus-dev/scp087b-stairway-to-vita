import {f32,localMove,bbInt} from './math.ts';
import {animate2} from './rig.ts';
import type {BlitzRandom} from './random.ts';
import type {Player} from './player.ts';
import type {SoundCue} from './player-feel.ts';
import {CollisionWorld} from './collision.ts';
import {Transform} from './transform.ts';
import {entityDistance,type QueryCamera,type Visibility} from './visibility.ts';
export const enemySkins=['mental','173','eyekiller','clothwander','unknown'] as const;
export type EnemySkin=typeof enemySkins[number];
export class Enemy {
 position:number[];modelPosition:number[];yaw=0;modelYaw=0;roll=0;modelRoll=0;ySpeed=0;stepTimer=0;frame=0;doRotation=true;playerLastSeen=false;playerLastX=0;playerLastZ=0;oldX=0;oldZ=0;alive=true;contacts:{normal:number[];point:number[]}[]=[];soundPosition:number[];
 private speedValue=0;get speed(){return this.speedValue;}set speed(value:number){this.speedValue=f32(value);}
 readonly id:number;readonly owner:number;skin:EnemySkin;
 fx=0;
 modelBounds:{min:number[];max:number[]}|undefined;
 constructor(id:number,owner:number,x:number,y:number,z:number,skin:EnemySkin){this.id=id;this.owner=owner;this.skin=skin;this.position=[x,f32(y+.2),z];this.modelPosition=[x,f32(y+.2-.05),z];this.soundPosition=[...this.position];}
 query(model=false){const transform=new Transform();transform.position=this.modelPosition;transform.scale=[.15,.15,.15];transform.yaw=this.modelYaw;transform.roll=this.modelRoll;return {id:this,position:model?this.modelPosition:this.position,...(model&&this.modelBounds?{bounds:this.modelBounds,matrix:transform.matrix}:{})};}
}
export class Enemies {
 items:Enemy[]=[];sounds:SoundCue[]=[];doAnimation=true;private serial=0;
 private pending=new Map<Enemy,number[]>();
 modelBounds:{min:number[];max:number[]}|undefined;
 private random:BlitzRandom;
 constructor(random:BlitzRandom){this.random=random;}
 create(owner:number,x:number,y:number,z:number,skin:EnemySkin='mental'){const enemy=new Enemy(++this.serial,owner,x,y,z,skin);enemy.modelBounds=this.modelBounds;this.items.push(enemy);return enemy;}
 remove(e:Enemy){e.alive=false;const i=this.items.indexOf(e);if(i>=0)this.items.splice(i,1);}
 // EntityType resets native collision history on both sides of scripted lunges.
 scriptMove(e:Enemy,z:number){const delta=localMove(e.yaw,0,0,z);e.position=e.position.map((v,i)=>f32(v+delta[i]));e.contacts=[];this.pending.set(e,[...e.position]);}
 reset(preserveAnimation=false){for(const e of [...this.items])this.remove(e);this.sounds=[];if(!preserveAnimation)this.doAnimation=true;this.pending.clear();}
 update(player:Player,camera:QueryCamera,queries:Visibility,world:CollisionWorld){
  this.sounds=[];const feel=player.feel;
  for(const e of this.items){
   e.oldX=bbInt(e.position[0]);e.oldZ=bbInt(e.position[2]);e.stepTimer=f32(e.stepTimer+e.speed);e.soundPosition=[...e.position];
   if(e.stepTimer>=f32(.7)&&feel.killTimer===0){e.stepTimer=f32(e.stepTimer-f32(.7));this.sounds.push({path:`SFX/Monsters/step${this.random.rand(0,3)+1}.ogg`,position:[...e.soundPosition],scale:.6});}
   e.modelPosition=[e.position[0],f32(e.position[1]-.4),e.position[2]];e.modelYaw=e.yaw;e.modelRoll=e.roll;
   // Both collider pivots are lifted by one for the source steering/LOS block.
   const raised=e.position.map((v,i)=>f32(v+(i===1?1:0))),raisedPlayer=player.position.map((v,i)=>f32(v+(i===1?1:0)));
   if(e.doRotation)e.yaw=f32(-Math.atan2(camera.eye[0]-raised[0],camera.eye[2]-raised[2])*180/Math.PI);
   const delta=localMove(e.yaw,0,0,e.speed),moved=raised.map((v,i)=>f32(v+delta[i]));
   if(this.doAnimation){const distance=entityDistance(moved,raisedPlayer);if(distance>f32(.8)){if(e.speed>0)e.frame=animate2(e.frame,0,14,f32(10*e.speed));if(e.speed===0)e.frame=animate2(e.frame,205,299,.08);}else e.frame=animate2(e.frame,32,44,.2);}
   const target={id:e,position:moved},dest={position:camera.eye,id:'camera'};
   if(queries.entityVisible(target,dest)&&feel.blurTimer<160&&!feel.ending){const range=entityDistance(moved,raisedPlayer);feel.blurTimer=f32(Math.min(Math.max(5-range,0)*80,160));feel.zoomTimer=f32(Math.max(feel.zoomTimer+.1+40/Math.max(200,Math.abs(feel.zoomTimer)),-400));}
   const visible=queries.entityVisible(target,dest);
   if(!visible&&e.playerLastSeen){e.playerLastX=bbInt(raisedPlayer[0]);e.playerLastZ=bbInt(raisedPlayer[2]);e.playerLastSeen=false;}else if(visible)e.playerLastSeen=true;
   const end=moved.map((v,i)=>f32(v-(i===1?1:0)));
   if(e.contacts.length)e.ySpeed=0;else{e.ySpeed=f32(e.ySpeed-.004);end[1]=f32(end[1]+e.ySpeed);}
   // The same triangle solver uses the source enemy's 0.2 x 0.5 ellipsoid.
   this.pending.set(e,[...e.position]);e.position=end;
  }
 }
 resolve(world:CollisionWorld,player?:Player){
  const spheres:{id:unknown;position:number[];radius:number}[]=this.items.map(e=>({id:e,position:this.pending.get(e)??e.position,radius:.2}));if(player)spheres.push({id:player,position:player.position,radius:.2});
  for(const e of this.items){const start=this.pending.get(e);if(!start)continue;world.setSpheres?.(spheres);const hit=world.move(start,e.position.map((v,i)=>v-start[i]),6,e);e.position=hit.position.map(f32);e.contacts=hit.contacts.filter(c=>c.type===1);spheres.find(s=>s.id===e)!.position=e.position;}this.pending.clear();
 }
 static collisionWorld(triangles:number[][][]){return new CollisionWorld(triangles,[.2,.5,.2]);}
}
