import type {EventRuntime,EventContext} from './events.ts';
import type {Enemy} from './enemies.ts';
import type {ScriptObject} from './resources.ts';
import {entityDistance} from './visibility.ts';
import {animate2} from './rig.ts';
import {bbInt,f32} from './math.ts';
const sound=(e:EventRuntime,path:string,follow?:()=>number[])=>e.emit({path,...(follow?{position:[...follow()],follow}:{})});
const kill=(c:EventContext)=>{c.player.feel.killTimer=Math.max(c.player.feel.killTimer,1);};
const distance=(c:EventContext,enemy:Enemy)=>entityDistance(enemy.position,c.player.position);
function chaseLight(c:EventContext){const t=c.world.timers[c.index],a=c.atmosphere;if([130,260,380].includes(t)){a.fogNear=1;a.fogFar=15;a.ambient=a.brightness;}else if(t===170||t===300){a.fogNear=1;a.fogFar=2.8;a.ambient=Math.max(a.brightness-50,10);}else if(t===450){a.fogNear=1;a.fogFar=2.8;a.ambient=a.brightness;}}
function observeAudio(e:EventRuntime,c:EventContext,actor:Enemy){const d=distance(c,actor);if(d<13&&e.playerFloor<c.index+1){
 const follow=()=>actor.position,model=()=>actor.modelPosition;
 if(!e.channelIsPlaying('SoundChannel'))e.emit({path:'SFX/Monsters/dontlook.ogg',position:[...follow()],follow},'SoundChannel');
 if(!e.channelIsPlaying('SoundChannelReverb'))e.emit({path:'SFX/Monsters/dontlook_reverb.ogg',position:[...model()],follow:model},'SoundChannelReverb');
 e.channelVolume('SoundChannel',Math.max(0,25/(d*d)));e.channelVolume('SoundChannelReverb',Math.max(.2,.01*(d*d)));if(d>8)e.channelVolume('SoundChannelReverb',Math.max(0,.01*(d*d)-(d/8-1)));
}}
export function registerEncounterEvents(e:EventRuntime){
 // T059 — RUN has its own kill/rotation/volume behavior.
 e.register(34,'global',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]>1){e.enemies.doAnimation=true;w.timers[i]++;e.musicVolume(.5);let actor=e.currentEnemy;
  if(w.timers[i]>100&&actor){if(distance(c,actor)<f32(1.4))actor.doRotation=true;if(distance(c,actor)<f32(.8)){w.timers[i]=451;kill(c);actor.speed=0;}}
  if(w.timers[i]===314&&actor)actor.doRotation=true;if(w.timers[i]===130)sound(e,'SFX/Horror/horror1.ogg');
  if(w.timers[i]===100){actor=e.createEnemy(i,p.endX,p.y-.5,p.z);actor.speed=.035;actor.doRotation=false;actor.yaw=i%2?90:-90;if(distance(c,actor)<2)actor.doRotation=true;}
  else{chaseLight(c);if(w.timers[i]===450){e.musicVolume(1);e.deleteCurrentEnemy();w.timers[i]=0;}}
 }});
 // T060 — RUN_2 turns at 240/330 and cleans up immediately on a kill.
 e.register(35,'global',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]>1){e.enemies.doAnimation=true;w.timers[i]++;let actor=e.currentEnemy;
  if(w.timers[i]>100&&actor&&distance(c,actor)<f32(.8)){w.timers[i]=451;kill(c);w.timers[i]--;}
  if(actor){if(w.timers[i]===380)actor.doRotation=true;if(w.timers[i]===240)actor.yaw=i%2?-90:90;if(w.timers[i]===330)actor.yaw=i%2?-180:0;}
  if(w.timers[i]===130)sound(e,'SFX/Horror/horror1.ogg');
  if(w.timers[i]===100){actor=e.createEnemy(i,p.startX+(i%2?.2:-.2),p.y-.5,p.z);actor.speed=.035;actor.doRotation=false;actor.yaw=i%2?0:178;if(distance(c,actor)<2)actor.doRotation=true;}
  else{chaseLight(c);if(w.timers[i]===450){e.deleteCurrentEnemy();w.timers[i]=0;}}
 }});
 // T061 — RUN_3 uses different coordinates, angles and turn ticks.
 e.register(36,'global',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]>1){e.enemies.doAnimation=true;w.timers[i]++;let actor=e.currentEnemy;
  if(w.timers[i]>100&&actor&&distance(c,actor)<f32(.8)){w.timers[i]=451;kill(c);w.timers[i]--;}
  if(actor){if(w.timers[i]===300)actor.doRotation=true;if(w.timers[i]===190)actor.yaw=i%2?90:-90;if(w.timers[i]===260)actor.yaw=i%2?-180:0;}
  if(w.timers[i]===130)sound(e,'SFX/Horror/horror1.ogg');
  if(w.timers[i]===100){actor=e.createEnemy(i,p.startX+(i%2?3.2:-3.2),p.y-.8,p.z+(i%2?2:-2));actor.speed=.035;actor.doRotation=false;actor.yaw=i%2?0:180;if(distance(c,actor)<2)actor.doRotation=true;}
  else{chaseLight(c);if(w.timers[i]===450){e.deleteCurrentEnemy();w.timers[i]=0;}}
 }});
 // T062 — RUN_4 is the elevated/stair approach, without RUN's music writes.
 e.register(37,'global',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]>1){e.enemies.doAnimation=true;w.timers[i]++;let actor=e.currentEnemy;
  if(w.timers[i]>100&&actor){if(distance(c,actor)<f32(1.4))actor.doRotation=true;if(distance(c,actor)<f32(.8)){w.timers[i]=451;kill(c);actor.speed=0;}}
  if(w.timers[i]===254&&actor)actor.doRotation=true;if(w.timers[i]===130)sound(e,'SFX/Horror/horror1.ogg');
  if(w.timers[i]===100){actor=e.createEnemy(i,p.startX+(i%2?.3:-.3),p.y+1.2,p.z+(i%2?-6:6));actor.speed=.035;actor.doRotation=false;actor.yaw=i%2?0:180;if(distance(c,actor)<2)actor.doRotation=true;}
  else{chaseLight(c);if(w.timers[i]===450){e.deleteCurrentEnemy();w.timers[i]=0;}}
 }});
 for(const id of [34,37])e.register(id,'current',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1&&entityDistance([p.x-1,p.y,p.z],c.player.position)<1){sound(e,'SFX/Horror/horror2.ogg');sound(e,'SFX/Events/fireout.ogg');w.timers[i]=2;c.atmosphere.ambient=Math.max(c.atmosphere.brightness-50,10);e.haptic=true;}});
 for(const id of [35,36])e.register(id,'current',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1&&(entityDistance([p.startX,p.y,p.z-5],c.player.position)<1||entityDistance([p.startX,p.y,p.z+5],c.player.position)<1)){sound(e,'SFX/Horror/horror2.ogg');sound(e,'SFX/Events/fireout.ogg');w.timers[i]=2;c.atmosphere.ambient=Math.max(c.atmosphere.brightness-50,10);e.haptic=true;}});
 // T063 — independent Redmist handle; close-range acceleration overrides looking.
 e.register(11,'global',c=>{const {world:w,index:i}=c;if(w.timers[i]>1){e.enemies.doAnimation=true;w.timers[i]++;const actor=e.resources.read<Enemy>('EnemyRedmist');if(!actor?.alive)return;
  if(e.visible(actor)&&w.timers[i]>150){if(e.inView(actor)){actor.speed=0;if(w.timers[i]<10000){sound(e,'SFX/Horror/horror3.ogg');w.timers[i]=10001;}}else actor.speed=.05;
   if(distance(c,actor)<f32(.8)){kill(c);w.timers[i]=0;}if(distance(c,actor)<f32(2.3))actor.speed=.1;
  }else actor.speed=0;
  observeAudio(e,c,actor);if(e.playerFloor>i){e.deleteEnemy(actor);w.timers[i]=0;}
 }});
 e.register(11,'current',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1){const actor=e.createEnemy(i,p.startX+(i%2?1.8:-1.8),p.y-.5,p.z+(i%2?6:-6),'173','EnemyRedmist');actor.fx=8;actor.speed=0;w.timers[i]=2;}});
 // T064 — distinct observation timing, frame range and held button sequence.
 e.register(30,'global',c=>{const {world:w,index:i}=c;if(w.timers[i]>1){e.enemies.doAnimation=true;const actor=e.resources.read<Enemy>('EnemyRedmist');if(!actor?.alive)return;
  if(e.visible(actor)){if(e.inView(actor)){actor.speed=0;actor.frame=animate2(actor.frame,206,250,.05);if(w.timers[i]===2){sound(e,'SFX/Horror/horror3.ogg');w.timers[i]=3;}}else actor.speed=.05;
   if(distance(c,actor)<f32(.8)){kill(c);w.timers[i]=0;}if(distance(c,actor)<f32(1.9))actor.speed=.1;
  }else actor.speed=0;
  observeAudio(e,c,actor);if(e.playerFloor>i){e.deleteEnemy(actor);w.timers[i]=0;}
 }});
 e.register(30,'current',c=>{const {world:w,index:i,coords:p,resources:r}=c;if(w.timers[i]===1){const actor=e.createEnemy(i,i%2?5.5:2.5,p.y-.5,i%2?5.55:-12.5,'173','EnemyRedmist');actor.fx=8;
  const door=r.cube(i,'door',[i%2?8:0,p.y,i%2?2:-9]);door.type=1;r.write('door',door);
  const button=r.cube(i,'btn1',[i%2?5.2:2.5,p.y+.3,i%2?7.9:-14.9],[.1,.1,.1]);button.texture='GFX/sign.jpg';button.type=1;r.write('btn1',button);w.timers[i]=2;
 }
 const button=r.read<ScriptObject>('btn1'),door=r.read<ScriptObject>('door');
 if(w.timers[i]===3&&button&&c.interact({id:button,position:button.worldPosition,bounds:{min:[-1,-1,-1],max:[1,1,1]},matrix:button.matrix},1.6)){sound(e,'SFX/Events/stone.ogg',()=>button.worldPosition);w.timers[i]=4;}
 if(w.timers[i]>3&&w.timers[i]<62){button?.move([0,0,i%2?.002:-.002]);w.timers[i]++;}
 if(w.timers[i]===62){if(door){sound(e,'SFX/Ambients/ambient2.ogg',()=>door.worldPosition);sound(e,'SFX/Ambients/ambient10.ogg',()=>door.worldPosition);}w.timers[i]=100;}
 if(w.timers[i]>=100&&w.timers[i]<=200){door?.move([0,.016,0]);w.timers[i]++;}
 });
 // T065 — preserves FloorTimer(PlayerFloor) writes inside the global i loop.
 e.register(22,'global',c=>{const {world:w,index:i,player:p}=c;let actor=e.currentEnemy;if(w.timers[i]>1&&actor){if(distance(c,actor)<f32(.7))kill(c);if(e.visible(actor))actor.doRotation=true;
  else{actor.doRotation=false;actor.yaw=f32(Math.atan2(-(actor.playerLastX-actor.position[0]),actor.playerLastZ-actor.position[2])*180/Math.PI);const dx=f32(actor.playerLastX-actor.position[0]),dz=f32(actor.playerLastZ-actor.position[2]);if(f32(Math.sqrt(f32(dx*dx+dz*dz)))<f32(.1)){actor.playerLastX=bbInt(p.position[0]);actor.playerLastZ=bbInt(p.position[2]);}}
 }
 if(w.timers[i]>0&&e.playerFloor>i){e.deleteCurrentEnemy();w.timers[i]=0;}
 actor=e.currentEnemy;if(w.timers[i]===2&&actor&&distance(c,actor)<2)w.timers[e.playerFloor]++;
 if(w.timers[i]===3){sound(e,'SFX/Horror/horror4.ogg');sound(e,'SFX/Events/stone.ogg');}
 if(w.timers[i]>2&&w.timers[i]<399)w.timers[e.playerFloor]++;
 });
 e.register(22,'current',c=>{const {world:w,index:i,coords:p,resources:r}=c;e.enemies.doAnimation=true;if(w.timers[i]>2&&w.timers[i]<70)r.read<ScriptObject>('CurrObject')?.move([0,-.015,0]);
 if(w.timers[i]===1){const x=p.startX+(i%2?.5:-.5),object=r.cube(i,'CurrObject',[x,p.y-.5,p.z+(i%2?1.6:-1.6)],[.5,.5,.1]);object.type=1;object.uvRect=[0,0,.4,.5];r.write('CurrObject',object);e.createEnemy(i,x,p.y-.5,p.z+(i%2?2:-2)).speed=0;w.timers[i]=2;}
 else if(w.timers[i]===70&&e.currentEnemy)e.currentEnemy.speed=.022;
 });
 // T066 — seeing it can start the charge; losing sight does not reset its speed.
 e.register(23,'current',c=>{const {world:w,index:i,coords:p}=c;e.enemies.doAnimation=true;if(w.timers[i]===1&&(entityDistance([p.startX-6,p.y-.5,p.z-2],c.player.position)<2||entityDistance([p.startX+6,p.y-.5,p.z+2],c.player.position)<2)){const actor=e.createEnemy(i,p.startX+(i%2?2.5:-2.5),p.y-.5,p.z+(i%2?3:-3),'173');actor.fx=8;sound(e,'SFX/Monsters/behind.ogg');w.timers[i]=50;e.haptic=true;}
 if(w.timers[i]>1){w.timers[i]++;c.player.feel.blurTimer=Math.min(220,w.timers[i]);const actor=e.currentEnemy;if(actor){if(distance(c,actor)<f32(.8))kill(c);if(e.inView(actor)&&e.visible(actor))actor.speed=.3;}}
 if(w.timers[i]===600){w.timers[i]=0;e.deleteCurrentEnemy();}
 });
 // T067 — source terminal contact deletes the actor; it does not kill the player.
 e.register(24,'current',c=>{const {world:w,index:i,coords:p}=c;e.enemies.doAnimation=true;if(w.timers[i]===1&&entityDistance([p.x,p.y,p.z],c.player.position)<2){const actor=e.createEnemy(i,p.endX,p.y-.5,p.z,'173');actor.speed=.1;actor.fx=8;sound(e,`SFX/Horror/horror${c.atmosphere.random.rand(0,2)+1}.ogg`);w.timers[i]=2;e.haptic=true;}
 if(w.timers[i]===2&&e.currentEnemy&&distance(c,e.currentEnemy)<f32(.8)){e.deleteCurrentEnemy();w.timers[i]=0;}
 });
 // T068 — current-floor-gated global sequence, with no scripted kill branch.
 e.register(54,'global',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]>0&&e.playerFloor===i){w.timers[i]++;if(w.timers[i]===180){const actor=e.createEnemy(i,i%2?.5:7.5,p.y-1,i%2?3.5:-10.5);actor.speed=.013;sound(e,'SFX/Horror/horror2.ogg');if(distance(c,actor)>3)actor.speed=.02;e.haptic=true;}if(w.timers[i]===350){w.timers[i]=0;e.deleteCurrentEnemy();}}});
}
