import type {EventRuntime,EventContext} from './events.ts';
import type {Enemy} from './enemies.ts';
import type {ScriptObject} from './resources.ts';
import {entityDistance} from './visibility.ts';
import {bbInt,f32,localMove} from './math.ts';
import {animate2} from './rig.ts';
const sound=(e:EventRuntime,path:string)=>e.emit({path});
const kill=(c:EventContext)=>{c.player.feel.killTimer=Math.max(c.player.feel.killTimer,1);};
const distance=(c:EventContext,a:Enemy)=>entityDistance(c.player.position,a.position);
const remember=(c:EventContext,a:Enemy)=>{a.playerLastX=bbInt(c.player.position[0]);a.playerLastZ=bbInt(c.player.position[2]);};
function rememberedTurn(c:EventContext,a:Enemy,threshold:number){a.doRotation=false;a.yaw=f32(Math.atan2(-(a.playerLastX-a.position[0]),a.playerLastZ-a.position[2])*180/Math.PI);const dx=f32(a.playerLastX-a.position[0]),dz=f32(a.playerLastZ-a.position[2]);if(f32(Math.sqrt(f32(dx*dx+dz*dz)))<f32(threshold))remember(c,a);}
function disturbance(e:EventRuntime,c:EventContext){const r=c.atmosphere.random;c.player.position=c.player.position.map(v=>f32(v+r.rnd(-.005,.005)));e.cameraTurns.push([r.rnd(-1,1),r.rnd(-1,1),r.rnd(-1,1)]);}
export function registerSectorEvents(e:EventRuntime){
 // T069: the global floor-50 script creates a button; its door is room geometry.
 e.register(43,'global',c=>{const {world:w,index:i,coords:p,resources:r}=c;
  if(w.timers[i]===1&&entityDistance([4,p.y,-10],c.player.position)<2){e.enemies.doAnimation=false;w.timers[i]++;sound(e,'SFX/Events/roar.ogg');const a=e.createEnemy(i,4.5,p.y-.3,-12);a.speed=0;a.doRotation=false;a.playerLastSeen=true;}
  if(w.timers[i]>1&&w.timers[i]<300){w.timers[i]++;const shake=f32((300-w.timers[i])/300),rng=c.atmosphere.random;e.cameraTurns.push([rng.rnd(-shake,shake),rng.rnd(-shake,shake),rng.rnd(-shake,shake)]);const a=e.currentEnemy;if(a){a.frame=animate2(a.frame,88,94,.018);if(!e.visible(a,true))w.timers[i]=300;}}
  if(w.timers[i]===300){if(e.currentEnemy){e.currentEnemy.speed=.02;e.currentEnemy.doRotation=true;}e.enemies.doAnimation=true;w.timers[i]=400;const b=r.cube(i,'btn',[9,p.y+.1,-12.9],[.1,.1,.1]);b.texture='GFX/sign.jpg';b.type=1;r.write('btn',b);}
  const button=r.read<ScriptObject>('btn');
  if(w.timers[i]===400&&button&&c.interact({id:button,position:button.worldPosition,bounds:{min:[-1,-1,-1],max:[1,1,1]},matrix:button.matrix},.6)){w.timers[i]=401;sound(e,'SFX/Events/stone.ogg');sound(e,'SFX/Events/transition.ogg');e.deleteCurrentEnemy();}
  if(w.timers[i]>400&&w.timers[i]<460){w.timers[i]++;button?.move([0,-.003,0]);e.musicVolume(Math.trunc((460-w.timers[i])/60));}
  if(w.timers[i]===460){c.atmosphere.deepMusic=true;w.sourceMode.sector='Lower';e.checkpointIntent={area:w.sourceMode.area,sector:'Lower',eligible:w.competitiveEligible&&w.progress.eligible};e.checkpointRevision++;w.timers[i]=0;}
  const a=e.currentEnemy;if(w.timers[i]>1&&a){if(distance(c,a)<f32(.7))kill(c);if(e.visible(a))a.doRotation=true;else rememberedTurn(c,a,.1);}
 });
 // T070/T071 remain separate: visibility tests the model, not collider pivot.
 e.register(44,'global',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1&&e.playerFloor===i){const a=e.createEnemy(i,p.endX,p.y-.5,p.z);a.speed=.013;remember(c,a);a.doRotation=false;w.timers[i]=2;}
  if(w.timers[i]>1){if(e.playerFloor>i){e.deleteCurrentEnemy();w.timers[i]=0;}const a=e.currentEnemy;if(a){if(distance(c,a)<f32(.7))kill(c);if(e.visible(a,true))a.doRotation=true;else rememberedTurn(c,a,.2);}}
 });
 e.register(50,'global',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1&&e.playerFloor===i){const a=e.createEnemy(i,i%2?7.3:.5,p.y-.5,i%2?2.7:-10);a.speed=0;remember(c,a);a.doRotation=false;w.timers[i]=2;}
  if(w.timers[i]>1){e.enemies.doAnimation=true;if(e.playerFloor>i){e.deleteCurrentEnemy();w.timers[i]=0;}const a=e.currentEnemy;if(a){if(distance(c,a)<f32(.7))kill(c);if(e.visible(a,true)){a.doRotation=true;a.speed=.02;
    // Native comparisons associate left: (distance < Distance2(...)) < 1.5
    // is true for either integer boolean result. Do not replace with a range.
    if(w.timers[i]===2)sound(e,`SFX/Horror/horror${c.atmosphere.random.rand(0,2)+1}.ogg`);w.timers[i]=3;
   }else rememberedTurn(c,a,.2);}}
 });
 // T072: contact is a disappearance/scare, without KillTimer.
 e.register(49,'current',c=>{const {world:w,index:i,coords:p,player}=c;if(w.timers[i]===2){e.enemies.doAnimation=true;const a=e.currentEnemy;if(a&&distance(c,a)<f32(.8)){e.deleteCurrentEnemy();w.timers[i]=0;sound(e,`SFX/Horror/horror${c.atmosphere.random.rand(0,2)+1}.ogg`);e.haptic=true;}}
  else{const [x,,z]=player.position;if(i%2?x<f32(2.8)&&x>f32(2.2)&&z>f32(2.6)&&z<f32(2.9):x<f32(5.7)&&x>5&&z>f32(-10.2)&&z<f32(-9.6)){const a=e.createEnemy(i,i%2?5.5:2,p.y-.5,i%2?4.4:-11.5,'173');a.speed=.05;a.fx=8;w.timers[i]=2;}}
 });
 // T073: every ELSE tick consumes Rand(300), even when not aligned (eager And).
 e.register(12,'current',c=>{const {world:w,index:i,coords:p}=c;e.enemies.doAnimation=false;
  if(w.timers[i]===1){const a=e.createEnemy(i,p.startX+(i%2?4.5:-4.5),p.y-.5,p.z+(i%2?-3.2:3.2),'173');a.fx=8;a.speed=0;w.timers[i]=2;}
  else{w.timers[i]++;const a=e.currentEnemy;if(a){const aligned=Math.abs(e.camera().eye[0]-a.position[0])<f32(.05),roll=c.atmosphere.random.rand(300);if(aligned&&roll===1){if(w.timers[i]>3000){e.enemies.doAnimation=true;e.enemies.scriptMove(a,.75);a.speed=.02;kill(c);}else{if(a.speed===0)sound(e,'SFX/Horror/horror3.ogg');a.frame=0;e.enemies.scriptMove(a,1.75);w.timers[i]=3000;}}}
   if(w.timers[i]%610===5){c.atmosphere.soundEmitter=[p.startX+(i%2?4.5:-4.5),p.y-.5,p.z+(i%2?-3.2:3.2)];e.emit({path:'SFX/Events/breath.ogg',position:[...c.atmosphere.soundEmitter],follow:()=>c.atmosphere.soundEmitter});}}
 });
 // T074: the alternative has neither the second lunge nor a scripted kill.
 e.register(48,'current',c=>{const {world:w,index:i,coords:p}=c;e.enemies.doAnimation=false;
  if(w.timers[i]===1){const a=e.createEnemy(i,i%2?3:5,p.y-.5,i%2?3.5:-10.5,'173');a.fx=8;a.speed=0;w.timers[i]=2;}
  else{w.timers[i]++;const a=e.currentEnemy;if(a){const aligned=Math.abs(e.camera().eye[0]-a.position[0])<f32(.05),roll=c.atmosphere.random.rand(300);if(aligned&&roll===1&&w.timers[i]<3000){if(a.speed===0)sound(e,'SFX/Horror/horror3.ogg');a.frame=0;e.enemies.scriptMove(a,1.25);w.timers[i]=3000;}}
   if(w.timers[i]%610===5){c.atmosphere.soundEmitter=[p.startX+(i%2?4.5:-4.5),p.y-.5,p.z+(i%2?-3.2:3.2)];e.emit({path:'SFX/Events/breath.ogg',position:[...c.atmosphere.soundEmitter],follow:()=>c.atmosphere.soundEmitter});}}
 });
 // T075/T076: independent narrow triggers and paths; no animation flag write.
 e.register(18,'current',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1){const x=p.startX+(i%2?1.5:-1.5),z=p.z+(i%2?5:-5);if(entityDistance([x,p.y-.5,z],c.player.position)<f32(.25)){const a=e.createEnemy(i,x,p.y-.5,p.z+(i%2?2:-2),'173');a.speed=.01;a.fx=8;w.timers[i]=2;sound(e,'SFX/Horror/horror3.ogg');}}
  else if(e.currentEnemy&&distance(c,e.currentEnemy)<f32(.8))kill(c);
 });
 e.register(19,'current',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1){const x=p.startX+(i%2?-.5:.5),z=p.z+(i%2?5:-5);if(entityDistance([x,p.y-.5,z],c.player.position)<f32(.25)){const a=e.createEnemy(i,x,p.y-.5,p.z+(i%2?2:-2),'173');a.speed=.01;a.fx=8;w.timers[i]=2;sound(e,'SFX/Horror/horror3.ogg');}}
  else if(e.currentEnemy&&distance(c,e.currentEnemy)<f32(.8))kill(c);
 });
 e.register(20,'current',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1){if(entityDistance([p.endX,p.y,p.z],c.player.position)<6){c.atmosphere.soundEmitter=[p.x,p.y-3,p.z];e.emit({path:'SFX/Events/roar.ogg',position:[...c.atmosphere.soundEmitter],follow:()=>c.atmosphere.soundEmitter});w.timers[i]=51;}}
  else{w.timers[i]++;if(w.timers[i]<370)disturbance(e,c);else w.timers[i]=0;}
 });
 e.register(52,'current',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1&&entityDistance([5,p.y,-13],c.player.position)<1){w.timers[i]=2;const a=e.createEnemy(i,-.5,p.y-.5,-11.5,'unknown');a.speed=.15;a.doRotation=false;a.yaw=180;a.fx=8;sound(e,'SFX/Horror/horror6.ogg');}
  if(w.timers[i]>1){e.enemies.doAnimation=true;w.timers[i]++;if(w.timers[i]>60){w.timers[i]=0;e.deleteCurrentEnemy();}}
 });
 e.register(51,'current',c=>{const {world:w,index:i,coords:p}=c;const offset=i%2?1:-1;if(w.timers[i]===1&&entityDistance([p.x+offset,p.y,p.z],c.player.position)<f32(1.5)){c.player.yaw=f32(c.player.yaw+180);c.player.position=c.player.position.map((v,k)=>f32(v+(k===0?offset*.2:k===2?2*(p.z-v):0)));w.timers[i]=0;}});
 e.register(53,'current',c=>{const {world:w,index:i,coords:p,resources:r}=c;if(w.timers[i]===1&&entityDistance([p.endX,p.y,p.z],c.player.position)<f32(4.5)){const spider=r.mesh(i,'spider','GFX/map/spider.x',[p.endX,p.y-.95,p.z],[.001,.001,.001]);spider.yaw=270;r.write('spider',spider);w.timers[i]=2;sound(e,'SFX/Other/spider.ogg');}
  if(w.timers[i]===2)r.read<ScriptObject>('spider')?.translate([.1,0,0]);
 });
 e.register(56,'current',c=>{const {world:w,index:i}=c;if(w.timers[i]===180){const rng=c.atmosphere.random;if(rng.rand(0,4)===1)sound(e,'SFX/PDExplosion.ogg');else if(rng.rand(0,4)===1){sound(e,'SFX/Events/metal.ogg');w.timers[i]=1000;}else if(rng.rand(0,4)===1)sound(e,'SFX/Monsters/youarebrave.ogg');else{sound(e,'SFX/Monsters/behind.ogg');c.player.feel.blurTimer=200;}}
  if(w.timers[i]>=1000){disturbance(e,c);if(w.timers[i]===1080)w.timers[i]=-1;}else if(w.timers[i]===180)w.timers[i]=-1;w.timers[i]++;
 });
 e.register(55,'current',c=>{const {world:w,index:i,coords:p}=c;e.enemies.doAnimation=true;
  const pair=()=>{e.createEnemy(i,6.5,p.y-.5,-12.5,'173','EnemyRedmist').speed=.015;e.createEnemy(i,7.5,p.y,-3.5).speed=.015;};
  if([90,600,1100].includes(w.timers[i]))sound(e,['SFX/Monsters/dontgoleft.ogg','SFX/Monsters/goright.ogg','SFX/Monsters/youwillstayforever.ogg'][[90,600,1100].indexOf(w.timers[i])]);
  if(entityDistance([6.4,c.player.position[1],-11.5],c.player.position)<2&&w.timers[i]<2000){pair();sound(e,'SFX/Horror/horror1.ogg');w.timers[i]=4000;}
  if(w.timers[i]===2000){pair();sound(e,'SFX/Horror/horror2.ogg');}
  if(w.timers[i]===2400){e.deleteCurrentEnemy();e.deleteEnemy(e.resources.read<Enemy>('EnemyRedmist'));w.timers[i]=-1;}
  const red=e.resources.read<Enemy>('EnemyRedmist');if(w.timers[i]>=2000&&w.timers[i]<4000&&red&&distance(c,red)<f32(.9))e.deleteEnemy(red);
  for(const a of [e.currentEnemy,e.resources.read<Enemy>('EnemyRedmist')])if(a?.alive&&distance(c,a)<f32(.8))kill(c);
  w.timers[i]++;
 });
}
