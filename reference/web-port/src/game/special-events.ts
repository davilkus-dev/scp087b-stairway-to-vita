import type {EventRuntime,EventContext} from './events.ts';
import type {ScriptObject} from './resources.ts';
import {entityDistance} from './visibility.ts';
import {f32} from './math.ts';
const sound=(e:EventRuntime,path:string)=>e.emit({path});
const kill=(c:EventContext)=>{c.player.feel.killTimer=Math.max(c.player.feel.killTimer,1);};
const target=(o:ScriptObject)=>({id:o,position:o.worldPosition,bounds:{min:[-1,-1,-1],max:[1,1,1]},matrix:o.matrix});
export function registerSpecialEvents(e:EventRuntime){
 // T083: global model-view counting precedes current-floor radio/appearance.
 e.register(29,'global',c=>{const {world:w,index:i}=c;if(w.timers[i]>1&&(e.playerFloor===i||e.playerFloor+1===i)&&e.currentEnemy&&e.inView(e.currentEnemy,true)){w.timers[i]++;if(w.timers[i]===10){e.deleteCurrentEnemy();w.timers[i]=3;}}});
 e.register(29,'current',c=>{const {world:w,index:i,coords:p,resources:r}=c;if(w.timers[i]===1){const radio=r.mesh(i,'Radio','GFX/map/radio.x',[0,0,0],[1,1,1]);r.write('Radio',radio);e.emit({path:'SFX/Radio/radioMusic.ogg',position:[...radio.worldPosition],follow:()=>radio.worldPosition},'SoundChannel');radio.positionAt([-1.15,p.y-.5,-18.8]);radio.type=1;radio.yaw=60;radio.commit();w.timers[i]=2;}
  if(w.timers[i]>1){e.enemies.doAnimation=false;const radio=r.read<ScriptObject>('Radio');if(radio){const d=entityDistance(c.player.position,radio.worldPosition);e.channelVolume('SoundChannel',Math.max(0,1-d/8));if(d<f32(1.5)&&w.timers[i]===2){const a=e.createEnemy(i,3,p.y+.8,-18.5,'173');a.fx=8;a.speed=0;w.timers[i]=3;}}}
 });
 // T084: primary held action + distance only, deliberately no frustum/LOS gate.
 e.register(31,'global',c=>{const {world:w,index:i,coords:p,resources:r}=c;if(w.timers[i]===1){e.enemies.doAnimation=true;const door=r.cube(i,'door2',[i%2?8:0,p.y+(i%2?0:1),i%2?2:-19]);door.type=1;r.write('door2',door);const b=r.cube(i,'btn3',[i%2?5.2:-1.95,p.y+(i%2?.3:1),i%2?7.9:-11.8],[.1,.1,.1]);b.texture='GFX/sign.jpg';b.type=1;r.write('btn3',b);w.timers[i]=2;}
  const button=r.read<ScriptObject>('btn3'),door=r.read<ScriptObject>('door2');
  if(w.timers[i]===2&&e.primaryHeld()&&button&&entityDistance(c.player.position,button.worldPosition)<1){w.timers[i]=3;e.emit({path:'SFX/Events/stone.ogg',position:[...button.worldPosition],follow:()=>button.worldPosition});door?.move([0,1.6,0]);e.createEnemy(i,4,p.y+1,-11).speed=.013;sound(e,'SFX/Horror/horror4.ogg');e.haptic=true;}
  if(w.timers[i]>2&&w.timers[i]<60)button?.move([-.001,0,0]);
  if(w.timers[i]>2){e.enemies.doAnimation=true;if(e.currentEnemy&&entityDistance(c.player.position,e.currentEnemy.position)<f32(.8))kill(c);w.timers[i]++;}
  if(w.timers[i]===500){e.deleteCurrentEnemy();w.timers[i]=0;}
 });
 e.register(32,'current',c=>{const {world:w,index:i,coords:p}=c;e.enemies.doAnimation=true;const start=[i%2?-2.5:10.5,p.y-.5,i%2?11.5:-17.5];if(w.timers[i]===1){e.createEnemy(i,...start as [number,number,number]).speed=.02;w.timers[i]=2;}
  if(w.timers[i]===2&&e.currentEnemy&&e.inView(e.currentEnemy)&&entityDistance(c.player.position,e.currentEnemy.position)<3){sound(e,`SFX/Horror/horror${c.atmosphere.random.rand(0,2)+1}.ogg`);w.timers[i]=3;}
  if(entityDistance(c.player.position,start)<1){w.timers[i]=0;e.deleteCurrentEnemy();}
  if(e.currentEnemy&&entityDistance(c.player.position,e.currentEnemy.position)<f32(.8))kill(c);
 });
 e.register(28,'current',c=>{const {world:w,index:i,coords:p}=c;if(w.timers[i]===1){e.enemies.doAnimation=true;const a=e.createEnemy(i,1.55,p.y+.8,-15.45,'eyekiller');a.fx=8;a.speed=0;w.timers[i]=2;}
  const a=e.currentEnemy;if(w.timers[i]===2&&a&&entityDistance(c.player.position,a.position)<5)c.player.feel.blurTimer=270;
  if(a&&!e.channelIsPlaying('SoundChannel'))e.emit({path:'SFX/Monsters/eyekiller.ogg',position:[...a.position],follow:()=>a.position},'SoundChannel');
 });
 e.register(27,'current',c=>{const {world:w,index:i,coords:p,resources:r,atmosphere:a}=c;if(w.timers[i]===1){e.enemies.doAnimation=true;const wall=r.cube(i,'wall',[i%2?4.5:3.5,p.y,i%2?.5:-7.5],[.5,1,.5]);wall.type=1;r.write('wall',wall);w.timers[i]=2;}
  const wall=r.read<ScriptObject>('wall');if(w.timers[i]===2&&wall&&entityDistance(c.player.position,[i%2?p.startX+3.5:4.5,p.y,i%2?2:-9])<1&&!e.queries.entityInView(target(wall),e.camera())){wall.positionAt([i%2?3.7:4.3,p.y,i%2?.5:-7.5]);sound(e,'SFX/Events/stone.ogg');w.timers[i]=3;}
  if(w.timers[i]>=3&&w.timers[i]<=80){a.ambient=Math.max(a.brightness-w.timers[i],30);w.timers[i]++;}
  if(w.timers[i]>80){w.timers[i]++;if(w.timers[i]===100)sound(e,'SFX/Monsters/wait.ogg');if(w.timers[i]===200)e.createEnemy(i,p.startX,p.y-.5,p.z).speed=.05;
   if(w.timers[i]===300){e.enemies.doAnimation=false;if(e.currentEnemy)e.currentEnemy.speed=0;}
   if(w.timers[i]===400){e.enemies.doAnimation=true;a.ambient=255;const enemy=e.currentEnemy;if(enemy){const pos=[i%2?p.startX+3.5:4.5,p.y-.5,i%2?1:-7.5];enemy.position=pos.map(f32);enemy.modelPosition=[...enemy.position];enemy.speed=.01;}wall?.positionAt([0,10,0]);sound(e,'SFX/Horror/horror1.ogg');}
   if(w.timers[i]===470){w.timers[i]=0;a.ambient=a.brightness;e.deleteCurrentEnemy();}
   if(e.currentEnemy&&entityDistance(c.player.position,e.currentEnemy.position)<f32(.8))kill(c);
  }
 });
 // T088: ordered independent IF blocks; zero camera shake still draws Rnd x3.
 e.register(45,'global',c=>{const {world:w,index:i,coords:p,resources:r,atmosphere:a}=c;
  const doors=(y:number)=>{for(const [name,x]of [['door1',6.3],['door2',4.3]] as const){const d=r.cube(i,name,[x,y,-7.2],[.5,1,.1]);d.type=1;d.uvRect=[0,0,.5,1];r.write(name,d);}};
  if(e.playerFloor===i&&w.timers[i]===1){w.timers[i]=2;doors(p.y);}
  if(w.timers[i]===2&&e.playerFloor===i&&entityDistance(c.player.position,[5.4,c.player.position[1],-8.5])<f32(.4)){w.timers[i]=3;sound(e,'SFX/Events/stone.ogg');a.musicOn=false;}
  const door=(name:string)=>r.read<ScriptObject>(name);
  if(w.timers[i]>2&&w.timers[i]<30){door('door1')?.move([-.0185,0,0]);door('door2')?.move([.0185,0,0]);e.musicVolume((30-w.timers[i])/30);w.timers[i]++;a.ambient=f32(a.brightness*f32(Math.min(1,(35-w.timers[i])/25)));}
  if(w.timers[i]>=30){let shake=0;a.ambientTimer=1000;if(w.timers[i]===31){e.stopMusic();sound(e,'SFX/Music/Elevator.ogg');}
   const t=w.timers[i];if(t>90&&t<180)shake=.4;if(t>179&&t<210)shake=1.2;if(t>209&&t<620)shake=.8;if(t>619&&t<1800)shake=.4;
   if(t===1900){c.player.position[1]=f32(-250.8);c.player.resetCollision();c.player.position[1]=f32(c.player.position[1]-.5);doors(-250.9);door('door1')?.move([-.4995,0,0]);door('door2')?.move([.4995,0,0]);e.replaceMusic('SFX/Events/ambient_cave.ogg',true);}
   if(t>1900){if(t===1901)sound(e,'SFX/Events/stone.ogg');if(t<1960){door('door1')?.move([.009,0,0]);door('door2')?.move([-.009,0,0]);}a.ambient=f32(a.brightness*f32(Math.min(1,(t-1860)/100)));if(t===2000)w.timers[i]=0;}
   const rng=a.random;e.cameraTurns.push([rng.rnd(-shake,shake),rng.rnd(-shake,shake),rng.rnd(-shake,shake)]);w.timers[i]++;
  }
 });
 // T089 is a generated room marker (no separate update body in the source).
 // T090/T091 are callable legacy solo bodies, absent from normal generation.
 e.register(9,'global',c=>{const {world:w,index:i,resources:r}=c;if(w.timers[i]>2){e.enemies.doAnimation=true;w.timers[i]++;if(e.currentEnemy&&entityDistance(c.player.position,e.currentEnemy.position)<f32(.8))kill(c);if(w.timers[i]===60){r.free(r.read<ScriptObject>('CurrObject'));sound(e,'SFX/Events/stone.ogg');}else if(w.timers[i]===1000){e.deleteCurrentEnemy();w.timers[i]=0;}}});
 e.register(9,'current',c=>{const {world:w,index:i,coords:p,resources:r}=c;if(w.timers[i]===1){const o=r.cube(i,'CurrObject',[p.endX+(i%2?-.5:.5),p.y,p.z],[.5,1,.5]);o.type=1;r.write('CurrObject',o);w.timers[i]=2;}else if(w.timers[i]===2&&entityDistance(c.player.position,[p.x,p.y,p.z])<1){e.createEnemy(i,p.startX,p.y-.5,p.z).speed=.01;sound(e,`SFX/Horror/horror${c.atmosphere.random.rand(0,2)+1}.ogg`);w.timers[i]=3;}});
 e.register(21,'current',c=>{const {world:w,index:i,coords:p,resources:r,atmosphere:a}=c;if(w.timers[i]===1){if(entityDistance(c.player.position,[p.x,p.y,p.z])<1){for(const x of [p.startX+(i%2?.5:-.5),p.endX+(i%2?-.5:.5)]){const o=r.cube(i,'wall',[x,p.y,p.z],[.5,1,.5]);o.type=1;r.write('wall',o);}const wall=r.read<ScriptObject>('wall')!;e.emit({path:'SFX/Events/stone.ogg',position:[...wall.worldPosition],follow:()=>wall.worldPosition});w.timers[i]=2;}}
  else if(w.timers[i]<600){w.timers[i]++;a.ambient=f32(Math.max(a.brightness-f32(w.timers[i]/600)*a.brightness,10));if(w.timers[i]===600){e.createEnemy(i,p.x,p.y-.5,p.z).speed=.01;sound(e,`SFX/Horror/horror${a.random.rand(0,2)+1}.ogg`);w.timers[i]=601;}}
  else if(e.currentEnemy&&entityDistance(c.player.position,e.currentEnemy.position)<f32(.7))kill(c);
 });
}
