import {eventRegistry,eventByName,type EventPass} from './event-registry.ts';
import type {GeneratedWorld} from './generation.ts';
import type {Player} from './player.ts';
import type {Atmosphere} from './atmosphere.ts';
import type {SoundCue} from './player-feel.ts';
import {entityDistance,Visibility,type QueryTarget,type QueryCamera} from './visibility.ts';
import {EventResources} from './resources.ts';
import {Enemies,type Enemy,type EnemySkin} from './enemies.ts';
import {turnCameraPose} from './camera-frame.ts';
import {FinaleClock} from './finale-clock.ts';
import {registerAreaEvents} from './area-events.ts';
import {firstFinale} from './first-finale.ts';
import {secondFinale} from './second-finale.ts';
import {registerOpeningEvents} from './opening-events.ts';
import {registerSpecialEvents} from './special-events.ts';
import {registerSectorEvents} from './sector-events.ts';
import {registerEncounterEvents} from './encounter-events.ts';
export type EventAudioCommand={kind:'sound';cue:SoundCue;channel?:string}|{kind:'music-volume';value:number}|{kind:'music-replace';path:string;loop?:boolean}|{kind:'music-stop'}|{kind:'channel-volume';channel:string;value:number};
export type ForcedEvent={id:number;floor:number;timer:number};
export function selectEvent(options:URLSearchParams):ForcedEvent|undefined{
 const value=options.get('event');if(value===null)return;const entry=eventByName(value);if(!entry)throw Error('Unknown ACT selector');
 const floor=Number(options.get('eventFloor')??10),timer=Number(options.get('eventTimer')??1);
 if(!Number.isInteger(floor)||floor<1||floor>209||!Number.isInteger(timer)||timer<1)throw Error('Invalid forced event floor/timer');return {id:entry.id,floor,timer};
}
export function floorCoordinates(floor:number,pass:EventPass){const even=floor%2===0;return {x:4,y:1-2*floor,z:pass==='global'?(even?-6.75:-.25):(even?-6.5:-.5),startX:even?8:0,endX:even?0:8};}
export type EventContext={index:number;pass:EventPass;coords:ReturnType<typeof floorCoordinates>;world:GeneratedWorld;player:Player;atmosphere:Atmosphere;resources:EventResources;sounds:SoundCue[];interact:(target:QueryTarget,threshold:number)=>boolean};
export type EventHandler=(ctx:EventContext)=>void;
export class EventRuntime {
 readonly resources=new EventResources();readonly handlers=new Map<number,Partial<Record<EventPass,EventHandler>>>();sounds:SoundCue[]=[];
 audioCommands:EventAudioCommand[]=[];cameraTurns:number[][]=[];haptic=false;readonly enemies:Enemies;private actorDisposers=new Map<Enemy,()=>void>();
 readonly finale=new FinaleClock();gameEnd=false;endingFogLight=0;endingFogRange=2;completionIntent:{completed:true;eligible:boolean}|null=null;
 onObservation:(id:number,killed:boolean,skin?:string,floor?:number)=>void=()=>{};
 private continuation:(()=>void)|null=null;private suspended:{index:number;playerFloor:number}|null=null;
 suspendUpdate(resume:()=>void){this.continuation=resume;}
 private clearFrame(){this.sounds=[];this.audioCommands=[];this.cameraTurns=[];this.haptic=false;this.pendingChannels.clear();}
 advancePresentation(ms:number){this.clearFrame();this.finale.advance(ms);if(this.finale.phase==='credits')this.world.timers[this.finale.floor]=this.finale.creditTick;}
 resumeUpdate(){const saved=this.suspended,resume=this.continuation;this.suspended=null;this.continuation=null;resume?.();if(saved)this.passes(saved.playerFloor,saved.index+1);}
 checkpointIntent:{area:string;sector:'Upper'|'Lower';eligible:boolean}|null=null;checkpointRevision=0;
 playerFloor=0;queries=new Visibility(()=>[]);camera:()=>QueryCamera=()=>({eye:this.player.eye,yaw:this.player.viewYaw,pitch:this.player.viewPitch,roll:this.player.viewRoll,zoom:this.player.feel.zoom,aspect:4/3,far:this.atmosphere.cameraFar});
 channelPlaying:(name:string)=>boolean=()=>false;private pendingChannels=new Set<string>();
 channelIsPlaying(name:string){return this.pendingChannels.has(name)||this.channelPlaying(name);}
 channelVolume(channel:string,value:number){this.audioCommands.push({kind:'channel-volume',channel,value:Math.fround(value)});}
 visible(enemy:Enemy,model=false){return this.queries.entityVisible(enemy.query(model),{position:this.camera().eye,id:'camera'});}
 viewCamera(){const camera=this.camera();return this.cameraTurns.length?{...camera,...turnCameraPose({eye:camera.eye,yaw:camera.yaw,pitch:camera.pitch,roll:camera.roll??0},this.cameraTurns)}:camera;}
 inView(enemy:Enemy,model=false){return this.queries.entityInView(enemy.query(model),this.viewCamera());}
 get currentEnemy(){const e=this.resources.read<Enemy>('CurrEnemy');return e?.alive?e:undefined;}
 createEnemy(owner:number,x:number,y:number,z:number,skin:EnemySkin='mental',handle='CurrEnemy'){const enemy=this.enemies.create(owner,x,y,z,skin);const dispose=this.resources.own(owner,()=>{this.enemies.remove(enemy);this.actorDisposers.delete(enemy);for(const [key,value]of this.resources.shared)if(value===enemy)this.resources.write(key,null);});this.actorDisposers.set(enemy,dispose);this.resources.write(handle,enemy);return enemy;}
 deleteEnemy(enemy:Enemy|undefined){if(enemy)this.actorDisposers.get(enemy)?.();}
 deleteCurrentEnemy(){this.deleteEnemy(this.currentEnemy);}
 emit(cue:SoundCue,channel?:string){this.sounds.push(cue);this.audioCommands.push({kind:'sound',cue,...(channel?{channel}:{})});if(channel)this.pendingChannels.add(channel);}
 primaryHeld:()=>boolean=()=>false;
 stopMusic(){this.audioCommands.push({kind:'music-stop'});}
 musicVolume(value:number){this.atmosphere.musicGain=Math.fround(value);this.audioCommands.push({kind:'music-volume',value:this.atmosphere.musicGain});}
 replaceMusic(path:string,loop?:boolean){this.atmosphere.musicGain=1;this.audioCommands.push({kind:'music-replace',path,...(loop===undefined?{}:{loop})});}
 interact:(target:QueryTarget,threshold:number)=>boolean=()=>false;
 trace:{tick:number;pass:EventPass;floor:number;id:number;before:number;after:number}[]=[];tracing=false;tickNumber=0;
 world:GeneratedWorld;readonly player:Player;readonly atmosphere:Atmosphere;
 constructor(world:GeneratedWorld,player:Player,atmosphere:Atmosphere,enemies=new Enemies(atmosphere.random)){this.world=world;this.player=player;this.atmosphere=atmosphere;this.enemies=enemies;
  // LIGHT was installed for the foundation replay in Block 4. The other
  // opening handlers are registered below; later families belong to Blocks 9–10.
  this.register(26,'global',ctx=>{
   const {index:i,coords:c,world:w,player:p,atmosphere:a}=ctx;
   if(entityDistance([c.x,c.y,c.z],p.position)<3&&w.timers[i]===1)w.timers[i]=2;
   if(w.timers[i]>1){w.timers[i]++;a.feedbackPower=.95;
    if(w.timers[i]===100){a.ambient=0;this.emit({path:'SFX/Events/fireout.ogg'});p.feel.blurTimer=200;}
    if(w.timers[i]===290)this.emit({path:'SFX/Events/match.ogg'});
    if(w.timers[i]===340){a.ambient=a.brightness;w.timers[i]=0;}
   }
  });
  registerOpeningEvents(this);
  registerEncounterEvents(this);
  registerSectorEvents(this);
  registerSpecialEvents(this);
  registerAreaEvents(this);
  this.register(25,'global',c=>firstFinale(this,c));
  this.register(42,'global',c=>secondFinale(this,c));
 }
 register(id:number,pass:EventPass,handler:EventHandler){if(!eventRegistry.some(e=>e.id===id))throw Error('Unknown event ID');const entry=this.handlers.get(id)??{};entry[pass]=handler;this.handlers.set(id,entry);}
 update(playerFloor=this.player.floor){
  if(this.finale.blocking)return;this.clearFrame();this.playerFloor=playerFloor;this.tickNumber++;this.passes(playerFloor);
 }
 private passes(playerFloor:number,start=0){
  const dispatch=(index:number,pass:EventPass)=>{if(!(this.world.timers[index]>0))return;const id=this.world.actions[index],before=this.world.timers[index];
   const wasAlive=this.player.feel.killTimer===0;
   this.handlers.get(id)?.[pass]?.({index,pass,coords:floorCoordinates(index,pass),world:this.world,player:this.player,atmosphere:this.atmosphere,resources:this.resources,sounds:this.sounds,interact:this.interact});
   const killed=wasAlive&&this.player.feel.killTimer>0;const near=killed?this.enemies.items.find(e=>e.alive&&entityDistance(this.player.position,e.position)<Math.fround(.8)):undefined;
   if(this.world.timers[index]!==before||killed)this.onObservation(id,killed,near?.skin,index);
   if(this.tracing){this.trace.push({tick:this.tickNumber,pass,floor:index,id,before,after:this.world.timers[index]});if(this.trace.length>4096)this.trace.shift();}
  };
  for(let i=start;i<this.world.loopFloorCount;i++){dispatch(i,'global');if(this.finale.blocking){this.suspended={index:i,playerFloor};return;}}
  // Read action/timer again: a global handler can replace/disable/activate it this tick.
  const current=this.playerFloor;if(current>=0&&current<this.world.timers.length)dispatch(current,'current');
 }
 reset(world:GeneratedWorld){this.finale.reset();this.gameEnd=false;this.completionIntent=null;this.continuation=null;this.suspended=null;this.resources.reset();this.world=world;this.sounds=[];this.audioCommands=[];this.cameraTurns=[];this.haptic=false;this.actorDisposers.clear();this.pendingChannels.clear();this.trace=[];this.tickNumber=0;}
}
