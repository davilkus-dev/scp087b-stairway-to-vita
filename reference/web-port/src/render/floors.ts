import type {RoomScene,RoomInstance} from './rooms.ts';
import {CollisionWorld} from '../game/collision.ts';
import type {Visibility,PickTarget} from '../game/visibility.ts';
import type {Priority} from '../assets/assets.ts';
type Room={index:number;path:string;sign:string|null;signPosition?:number[]|null};
type Resident={inst:RoomInstance;player:CollisionWorld;enemy:CollisionWorld};
type Job={room:Room;inst?:RoomInstance;player?:CollisionWorld;enemy?:CollisionWorld;picked?:boolean};
// Prefabs span at most 12 units below and 4 above their base (endingScene); rooms are 2 units apart.
const BELOW=12,ABOVE=4;
/** Keeps only the floors around the player (and live enemies) built: draws, collision and picking.
 * Generation is untouched; building a floor reproduces exactly the triangles the full map had,
 * and collision searches resident floors in ascending index order like the original single list. */
export class FloorStreamer {
 readonly collision=new CollisionWorld([],[.2,.72,.2]);readonly enemyCollision=new CollisionWorld([],[.2,.5,.2]);
 readonly resident=new Map<number,Resident>();private rooms:Room[]=[];private locale:'en'|'ru'='en';private extras:Resident|null=null;
 private job:Job|null=null;private targets:PickTarget[]=[];private range=new Map<number,[number,number]>();private failed=new Set<string>();
 down=12;up=10;margin=4;builds=0;
 constructor(private scene:RoomScene,private visibility:{warm(t:number[][][]):void}){}
 reset(rooms:Room[],locale:'en'|'ru'){
  for(const i of [...this.resident.keys()])this.drop(i);if(this.job?.inst)this.scene.discard(this.job.inst);this.job=null;
  this.rooms=rooms;this.locale=locale;this.range.clear();this.extras=null;this.scene.setSigns(rooms);this.refresh();
 }
 setExtras(triangles:number[][][]){
  this.extras=triangles.length?{inst:{index:1e9,path:'',draws:[],triangles,pick:triangles.map(([a,b,c])=>[a,c,b]),minY:0,maxY:0,textures:[]},player:new CollisionWorld(triangles,[.2,.72,.2]),enemy:new CollisionWorld(triangles,[.2,.5,.2])}:null;
  if(this.extras)this.visibility.warm(this.extras.inst.pick);this.refresh();
 }
 private span(room:Room){
  const known=this.range.get(room.index);if(known)return known;
  const base=-2*room.index,local=this.scene.modelSpan(this.scene.modelId(room.path,this.locale));
  return (local?[base+local[0]-.5,base+local[1]+.5]:[base-BELOW,base+ABOVE]) as [number,number];
 }
 /** Which floors should exist for viewers at these heights (source Y). */
 wanted(ys:number[],extra=0){
  // The first height is the camera (full view range); the others are live enemies, which only need collision nearby.
  const out:Room[]=[];
  for(const room of this.rooms){const [lo,hi]=this.span(room);if(ys.some((y,i)=>hi>=y-(i?4:this.down)-extra&&lo<=y+(i?4:this.up)+extra))out.push(room);}
  return out;
 }
 /** After WebGL context loss: the old scene's GPU objects are gone, so forget them and rebuild on demand. */
 rebind(scene:RoomScene){this.resident.clear();this.job=null;this.scene=scene;this.range.clear();this.refresh();}
 isResident(index:number){return this.resident.has(index);}
 /** Floors right around these heights exist (models permitting); used before each simulation tick. */
 ready(ys:number[],reach=3){return this.rooms.every(room=>{const [lo,hi]=this.span(room);return !ys.some(y=>hi>=y-reach&&lo<=y+reach)||this.resident.has(room.index)||this.failed.has(room.path);});}
 /** Build what is needed now synchronously (teleports, restarts); returns false while a model is still downloading. */
 ensure(ys:number[],reach=3){
  let ok=true;
  for(const room of this.rooms){
   const [lo,hi]=this.span(room);if(this.resident.has(room.index)||!ys.some(y=>hi>=y-reach&&lo<=y+reach))continue;
   if(!this.build(room,0,Infinity))ok=false;
  }
  return ok;
 }
 /** A floor is built in four steps (geometry, two collision grids, pick tree), one or more per frame
  * within the time budget, and only becomes resident when complete. */
 private build(room:Room,priority:Priority,until=performance.now()+3){
  const id=this.scene.modelId(room.path,this.locale);
  if(!this.scene.models.has(id)){void this.scene.model(id,priority).catch(e=>{this.failed.add(room.path);console.warn('Floor model unavailable',room.path,e);});return false;}
  if(this.job?.room!==room){if(this.job?.inst)this.scene.discard(this.job.inst);this.job={room};}
  const j=this.job;
  for(let step=0;step<4&&(step===0||performance.now()<until);step++){
   if(!j.inst){j.inst=this.scene.buildInstance(room.path,room.index,this.locale,priority);this.scene.instances.delete(room.index);}
   else if(!j.player)j.player=new CollisionWorld(j.inst.triangles,[.2,.72,.2]);
   else if(!j.enemy)j.enemy=new CollisionWorld(j.inst.triangles,[.2,.5,.2]);
   else if(!j.picked){this.visibility.warm(j.inst.pick);j.picked=true;}
  }
  if(!j.picked)return false;
  const inst=j.inst!;this.job=null;this.scene.instances.set(room.index,inst);
  this.range.set(room.index,[inst.minY===Infinity?-2*room.index:inst.minY,inst.maxY===-Infinity?-2*room.index:inst.maxY]);
  this.resident.set(room.index,{inst,player:j.player!,enemy:j.enemy!});this.builds++;this.refresh();return true;
 }
 private drop(index:number){this.scene.removeInstance(index);this.resident.delete(index);this.refresh();}
 private refresh(){
  const list=[...this.resident.values()].sort((a,b)=>a.inst.index-b.inst.index);if(this.extras)list.push(this.extras);
  this.collision.parts=list.map(r=>r.player);this.enemyCollision.parts=list.map(r=>r.enemy);
  this.targets=list.filter(r=>r.inst.pick.length).map(r=>({id:'rooms',triangles:r.inst.pick,pickMode:2}));
 }
 get pickTargets(){return this.targets;}
 /** Incremental work for one frame: build the nearest missing floor(s), drop far ones, prefetch ahead. */
 update(ys:number[],budgetMs=4){
  const until=performance.now()+budgetMs,center=ys[0]??0;
  const keep=new Set(this.wanted(ys,this.margin).map(r=>r.index));
  for(const index of [...this.resident.keys()])if(!keep.has(index))this.drop(index);
  const want=this.wanted(ys).filter(r=>!this.resident.has(r.index)&&!this.failed.has(r.path)).sort((a,b)=>Math.abs(-2*a.index-center)-Math.abs(-2*b.index-center));
  // Finish the floor in progress first, so a half-built floor never waits behind another.
  if(this.job&&!want.includes(this.job.room)){if(this.job.inst)this.scene.discard(this.job.inst);this.job=null;}
  if(this.job)want.unshift(...want.splice(want.indexOf(this.job.room),1));
  for(const room of want){if(performance.now()>until)break;if(!this.build(room,Math.abs(-2*room.index-center)<6?0:1,until))break;}
  this.scene.signs.update(center,i=>this.resident.has(i));
 }
 /** Models for the next stretch of the descent, nearest first; bytes are tiny next to textures and audio. */
 prefetch(y:number,floors=24){
  const near=this.rooms.filter(r=>Math.abs(-2*r.index-y)<=floors*2).sort((a,b)=>Math.abs(-2*a.index-y)-Math.abs(-2*b.index-y));
  for(const room of near){const id=this.scene.modelId(room.path,this.locale);if(!this.scene.models.has(id))void this.scene.model(id,Math.abs(-2*room.index-y)<8?1:2).catch(()=>{});}
 }
 /** Every distinct model of the run, for idle background loading. */
 models(){return [...new Set(this.rooms.map(r=>this.scene.modelId(r.path,this.locale)))];}
}
