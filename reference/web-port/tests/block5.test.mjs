import {test} from 'node:test';import assert from 'node:assert/strict';import fs from 'node:fs';import {createHash} from 'node:crypto';
import {BlitzRandom} from '../src/game/random.ts';import {Player} from '../src/game/player.ts';import {Atmosphere} from '../src/game/atmosphere.ts';import {generateWorld} from '../src/game/generation.ts';import {EventRuntime,floorCoordinates} from '../src/game/events.ts';import {eventRegistry} from '../src/game/event-registry.ts';import {turnCameraPose} from '../src/game/camera-frame.ts';import {rotation,multiply} from '../src/game/transform.ts';
const json=p=>JSON.parse(fs.readFileSync(new URL(p,import.meta.url))),oracle=json('./fixtures/block5-reference.json');
const close=(a,b,msg,e=2e-4)=>assert.ok(Math.abs(a-b)<=e,`${msg}: ${a} != ${b}`);
const setup=(id,floor,timer=1)=>{const rng=new BlitzRandom(42),p=new Player(rng),a=new Atmosphere(rng,p.feel),w=generateWorld(rng),e=new EventRuntime(w,p,a);w.actions.fill(0);w.timers.fill(0);w.actions[floor]=id;w.timers[floor]=timer;rng.restore({state:42,calls:0});return {rng,p,a,w,e};};
function soundCode(path){let m;if(m=path.match(/Radio\/radio(\d+)\.ogg/))return +m[1];if(m=path.match(/Horror\/horror(\d+)\.ogg/))return 200+ +m[1];if(m=path.match(/Ambients\/ambient(\d+)\.ogg/))return 300+ +m[1];return {'SFX/Events/match.ogg':101,'SFX/Events/fireout.ogg':102,'SFX/Events/roar.ogg':103,'SFX/Events/loudstep.ogg':104,'SFX/Events/breath.ogg':105}[path];}
for(const c of oracle)test(`Basic C++ complete replay: ACT ${c.id}, floor ${c.floor}, timer ${c.initial}, variant ${c.variant}`,()=>{
 const {rng,p,a,w,e}=setup(c.id,c.floor,c.initial);if(c.id===8&&c.variant)w.timers[1]=1;
 let lastActor=[0,0,0,0];
 for(const row of c.rows){const tick=row[0],near=tick>=5,coords=floorCoordinates(c.floor,c.id===26?'global':'current');
  let x=c.id===1||c.id===7?coords.endX:c.id===3?(c.initial===1?coords.endX:c.initial===2?4:coords.startX):4;
  p.position=[near?x:100,coords.y,coords.z];if(c.id===2&&c.variant&&tick>=117&&e.currentEnemy)p.position=[...e.currentEnemy.position];
  e.update(row[1]);const actor=e.currentEnemy;if(actor)lastActor=[...actor.position,actor.speed];const door=e.resources.read('door');
  const actual=[tick,row[1],w.timers[c.floor],w.timers[1],a.musicGain,a.ambient,a.fogNear,a.fogFar,p.feel.blurTimer,p.feel.killTimer,Number(e.enemies.doAnimation),actor?.id??0,e.enemies.items.length,e.resources.objects.length,door?.position[1]??0,rng.state,rng.calls,Number(a.gameStarted),...a.soundEmitter,Number(e.audioCommands.some(c=>c.kind==='music-replace'))];
  actual.forEach((n,i)=>close(n,row[i],`tick ${tick} field ${i}`,i===15||i===16?0:2e-4));assert.deepEqual(e.sounds.map(c=>soundCode(c.path)),row[22]);e.cameraTurns.flat().forEach((n,i)=>close(n,row[23][i],`turn ${tick}/${i}`,1e-7));assert.equal(e.cameraTurns.flat().length,row[23].length);lastActor.forEach((n,i)=>close(n,row[24][i],`actor ${tick}/${i}`));
 }
});
test('Block 5 frozen Basic handlers belong to this exact source and correct pass',()=>{const f=json('./fixtures/block5-basic.json'),s=fs.readFileSync(new URL('../reference/source/game.bb',import.meta.url),'utf8').replace(/\r\n/g,'\n');assert.equal(createHash('sha256').update(s).digest('hex'),f.sourceSha256);assert.equal(f.cases.length,11);for(const row of f.cases)assert.ok(s.includes(row.source),row.event);for(const name of ['PROCEED','RADIO2','RADIO3','RADIO4','LOCK','STEPS','BREATH','LIGHT','LIGHTS','FLASH'])assert.equal(eventRegistry.find(e=>e.name===name).implementation,'solo-ported');});
test('RADIO2/RADIO3/RADIO4 selection retains optional radio and randomized initial timers',()=>{
 const s=fs.readFileSync(new URL('../reference/source/game.bb',import.meta.url),'utf8');assert.match(s,/If Rand\(6\)=1 Then/);let withFourth=0,withoutFourth=0;
 for(let seed=1;seed<=100;seed++){const w=generateWorld(new BlitzRandom(seed));for(const id of [15,16]){const i=w.actions.indexOf(id);assert.ok(i>=0);assert.ok(w.timers[i]>=1&&w.timers[i]<=150);}if(w.actions.includes(17))withFourth++;else withoutFourth++;}assert.ok(withFourth>0&&withoutFourth>0);
 const {e,w}=setup(15,4,149);e.update(4);assert.equal(w.timers[4],150);assert.equal(e.sounds.length,0);e.update(4);assert.equal(w.timers[4],0);assert.equal(e.sounds[0].path,'SFX/Radio/radio2.ogg');
});
test('STEPS/BREATH use shared emitter and repeat; artificial timer cap and strict distance branches remain',()=>{
 for(const [id,range]of [[1,6],[7,7]]){const {e,p,w,a,rng}=setup(id,11,2),c=floorCoordinates(11,'current');p.position=[c.endX+range,c.y,c.z];e.update(11);assert.equal(w.timers[11],2);assert.equal(rng.calls,0);p.position=[c.endX,c.y,c.z];e.update(11);assert.deepEqual(a.soundEmitter,[-.4000000059604645,c.y,c.z]);}
 const {e,p,w}=setup(7,11,599),c=floorCoordinates(11,'current');p.position=[c.endX,c.y,c.z];e.update(11);assert.equal(w.timers[11],11);assert.equal(e.sounds[0].path,'SFX/Events/breath.ogg');const cue=e.sounds[0];e.atmosphere.soundEmitter=[1,2,3];assert.deepEqual(cue.follow(),[1,2,3]);w.timers[11]=599;e.update(11);assert.equal(e.sounds.length,1);
});
test('LOCK retains the literal unreachable 340 branch and separate 249→251 transition',()=>{
 const {e,p,w,a}=setup(13,7),c=floorCoordinates(7,'current');p.position=[c.x,c.y,c.z];e.update(7);assert.equal(w.timers[7],4);assert.equal(e.resources.objects.length,2);const door=e.resources.read('door');assert.deepEqual(door.scale,[1,1,1]);assert.deepEqual(e.resources.read('wall').position,[.5,c.y,c.z]);assert.deepEqual(e.audioCommands.map(c=>c.kind),['sound','music-volume','music-replace','music-volume']);w.timers[7]=249;e.update(7);assert.equal(w.timers[7],251);close(a.ambient,79,'round-to-even integer r');assert.equal(e.cameraTurns.length,1);w.timers[7]=340;e.update(7);assert.equal(e.sounds.length,0);
 w.timers[7]=999;e.update(7);assert.equal(w.timers[7],0);assert.equal(e.resources.objects.length,2);e.reset(w);assert.equal(e.resources.objects.length,0);
});
test('LIGHTS kill gate starts after 100, global continuation off-floor and shared actor handle precedence',()=>{
 const {e,p,w}=setup(2,10,99);p.position=[0,-19.3,-6.75];e.update(9);assert.equal(w.timers[10],100);assert.equal(p.feel.killTimer,0);assert.ok(e.currentEnemy);p.position=[...e.currentEnemy.position];e.update(9);assert.equal(p.feel.killTimer,1);const old=e.currentEnemy,other=e.createEnemy(80,3,2,1);w.timers[10]=499;e.update(9);assert.equal(other.alive,false);assert.equal(old.alive,true);assert.equal(e.currentEnemy,undefined);e.reset(w);assert.equal(e.enemies.items.length,0);
});
test('FLASH has no extra view/kill gate; departing freezes it, frame zero and animation flag persist through source retry',()=>{
 for(const [initial,x]of [[1,8],[2,4],[3,0]]){const {e,p,w}=setup(3,11,initial);p.position=[x,-21,-.5];e.update(11);assert.equal(w.timers[11],5);assert.equal(e.currentEnemy.frame,0);assert.equal(p.feel.killTimer,0);assert.equal(e.enemies.doAnimation,false);e.update(10);assert.equal(w.timers[11],5);e.enemies.reset(true);assert.equal(e.enemies.doAnimation,false);}
});
test('camera TurnEntity composes local matrices; transient scripted turns do not mutate source mouse yaw',()=>{
 const pose={eye:[1,2,3],pitch:25,yaw:-90,roll:1},turns=[[.5,-.75,.2],[-.1,.3,-.8]],p=turnCameraPose(pose,turns);let matrix=rotation(pose.pitch,pose.yaw,pose.roll);for(const t of turns)matrix=multiply(matrix,rotation(...t));const roundtrip=rotation(p.pitch,p.yaw,p.roll);matrix.forEach((v,i)=>close(v,roundtrip[i],`matrix ${i}`,1e-10));assert.equal(pose.yaw,-90);assert.deepEqual(p.eye,pose.eye);
});
test('every opening cue resolves in RU and EN, retaining differing localized payloads',()=>{
 const m=json('../public/assets/manifest.json');for(const p of ['SFX/Radio/radio1.ogg','SFX/Radio/radio2.ogg','SFX/Radio/radio3.ogg','SFX/Radio/radio4.ogg','SFX/Horror/horror1.ogg','SFX/Horror/horror2.ogg','SFX/Horror/horror3.ogg','SFX/Events/roar.ogg','SFX/Events/loudstep.ogg','SFX/Events/breath.ogg',...Array.from({length:19},(_,i)=>`SFX/Ambients/ambient${i+1}.ogg`)])for(const lang of ['en','ru'])assert.ok(m.audio[m.aliases[p][lang]],`${lang} ${p}`);for(const p of [1,2,3])assert.notEqual(m.aliases[`SFX/Radio/radio${p}.ogg`].en,m.aliases[`SFX/Radio/radio${p}.ogg`].ru);assert.equal(m.aliases['SFX/Radio/radio4.ogg'].en,m.aliases['SFX/Radio/radio4.ogg'].ru);
});
test('LIGHT keeps the three source prefab choices and their event-index offset',()=>{
 const found=new Set();for(let seed=1;seed<=100;seed++){const w=generateWorld(new BlitzRandom(seed)),i=w.actions.indexOf(26);if(i<0)continue;const room=w.rooms.find(r=>r.index===i-1);assert.ok(room);assert.equal(room.eventIndex,i);found.add(room.path);}
 assert.deepEqual([...found].sort(),['GFX/map13.x','GFX/map2.x','GFX/map4.x']);
});
