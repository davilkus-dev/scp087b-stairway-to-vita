import type {EventRuntime} from './events.ts';
import type {ScriptObject} from './resources.ts';
import {entityDistance} from './visibility.ts';
import {f32,bbInt} from './math.ts';
const sound=(e:EventRuntime,path:string,follow?:()=>number[],scale?:number)=>e.emit({path,...(follow?{position:[...follow()],follow,scale}:{} )});
export function registerOpeningEvents(e:EventRuntime){
 // T049. Slot 1 is literal in Basic, even when this ACT is forced elsewhere.
 e.register(8,'current',({world:w})=>{if(w.timers[1]>0){w.timers[1]++;e.musicVolume(Math.max(w.timers[1]-50,0)/100);}if(w.timers[1]===200){sound(e,'SFX/Radio/radio1.ogg');w.timers[1]=0;}});
 // T050–T052. This is IF/ELSEIF, not increment-then-test.
 for(const [id,radio]of [[15,2],[16,3],[17,4]])e.register(id,'current',({index:i,world:w})=>{if(w.timers[i]===150){sound(e,`SFX/Radio/radio${radio}.ogg`);w.timers[i]=0;}else if(w.timers[i]>0)w.timers[i]++;});
 // T053. Source door/wall handles are global, not a separate private door per event.
 e.register(13,'current',({index:i,coords:c,world:w,player:p,atmosphere:a,resources:r})=>{
  if(w.timers[i]===1){const door=r.cube(i,'door',[6,c.y,-.5]);door.type=1;r.write('door',door);w.timers[i]=2;}
  if(entityDistance([c.x,c.y,c.z],p.position)<2&&w.timers[i]===2){const wall=r.cube(i,'wall',[c.startX+(i%2?.5:-.5),c.y,c.z],[.5,1,1]);wall.type=1;r.write('wall',wall);a.gameStarted=true;p.feel.blurTimer=200;sound(e,'SFX/Events/roar.ogg',()=>a.soundEmitter,.1);e.musicVolume(0);e.replaceMusic('SFX/Music/Gathering Darkness.ogg');w.timers[i]=3;}
  if(w.timers[i]>2&&w.timers[i]<250){const t=w.timers[i],door=r.read<ScriptObject>('door');if(t<101)e.musicVolume(t/100);door?.move([0,.007,0]);
   if(t===180&&door)sound(e,'SFX/Ambients/ambient2.ogg',()=>door.worldPosition);
   if(t===340&&door)sound(e,'SFX/Ambients/ambient17.ogg',()=>door.worldPosition); // Deliberately unreachable source branch.
   const light=Math.max(10,a.brightness+24-bbInt(t/10));a.ambient=light;
   const range=t<150?1:.5,random=a.random;e.cameraTurns.push([random.rnd(-range,range),random.rnd(-range,range),random.rnd(-range,range)]);
   a.fogNear=1;a.fogFar=2.8+(Math.min(4,250/t)-1);w.timers[i]++;
  }
  // A separate IF: 249 becomes 250 above, then 251 here in the same tick.
  if(w.timers[i]>=250){const t=w.timers[i],door=r.read<ScriptObject>('door');
   if(t===410&&door)sound(e,'SFX/Ambients/ambient19.ogg',()=>door.worldPosition);
   if(t===510)sound(e,'SFX/Ambients/ambient18.ogg');
   if(t===610)sound(e,'SFX/Ambients/ambient3.ogg',()=>a.soundEmitter,.1);
   if(t===720)sound(e,'SFX/Ambients/ambient19.ogg');
   if(t===800||t===840||t===880)sound(e,'SFX/Events/loudstep.ogg');
   w.timers[i]++;if(w.timers[i]===1000)w.timers[i]=0;
  }
 });
 // T054/T055. Both are current-floor-only. Neither has a one-shot cleanup in Basic.
 for(const [id,range]of [[1,6],[7,7]])e.register(id,'current',({index:i,coords:c,world:w,player:p,atmosphere:a})=>{
  if(w.timers[i]===1)w.timers[i]=2;
  else if(w.timers[i]<3000&&entityDistance([c.endX,c.y,c.z],p.position)<range){a.soundEmitter=[f32(c.x+(c.x-c.endX)*1.1),c.y,c.z];w.timers[i]++;
   if(id===1){if(w.timers[i]%150<a.random.rand(50)){sound(e,'SFX/Events/loudstep.ogg',()=>a.soundEmitter,.1);w.timers[i]=51;}}
   else if(w.timers[i]%600<10){sound(e,'SFX/Events/breath.ogg',()=>a.soundEmitter,.1);w.timers[i]=11;}
  }
 });
 // T056 (the real LIGHT handler is already installed by the shared runtime).
 // T057 global pass runs before the trigger's current-floor pass.
 e.register(2,'global',({index:i,coords:c,world:w,player:p,atmosphere:a})=>{
  if(w.timers[i]>1){e.enemies.doAnimation=true;w.timers[i]++;e.musicVolume(.5);
   const enemy=e.currentEnemy;if(w.timers[i]>100&&enemy&&entityDistance(enemy.position,p.position)<f32(.8))p.feel.killTimer=Math.max(p.feel.killTimer,1);
   if(w.timers[i]===100){const actor=e.createEnemy(i,c.endX,c.y-.5,c.z);actor.speed=.013;}
   if(w.timers[i]===210)sound(e,'SFX/Events/match.ogg');if(w.timers[i]===250)a.ambient=a.brightness;if(w.timers[i]===320)sound(e,'SFX/Horror/horror3.ogg');
   if(w.timers[i]===500){e.musicVolume(1);e.deleteCurrentEnemy();w.timers[i]=0;}
  }
 });
 e.register(2,'current',({index:i,coords:c,world:w,player:p,atmosphere:a})=>{if(w.timers[i]===1&&entityDistance([c.x,c.y,c.z],p.position)<1){sound(e,'SFX/Horror/horror2.ogg');sound(e,'SFX/Events/fireout.ogg');w.timers[i]=2;a.ambient=Math.max(a.brightness*.25,0);e.haptic=true;}});
 // T058. No view/LOS trigger, no animation/frame override, no scripted lethal test.
 e.register(3,'current',({index:i,coords:c,world:w,player:p,atmosphere:a})=>{
  e.enemies.doAnimation=false;const timer=w.timers[i];
  if(timer===1||timer===2||timer===3){const x=timer===1?c.endX:timer===2?c.x:c.startX;
   if(entityDistance([x,c.y,c.z],p.position)<1.5){e.createEnemy(i,x,c.y-.5,c.z);sound(e,`SFX/Horror/horror${a.random.rand(0,2)+1}.ogg`);w.timers[i]=5;e.haptic=true;}
  }else{w.timers[i]++;if(w.timers[i]>40){e.deleteCurrentEnemy();w.timers[i]=0;}}
 });
}
