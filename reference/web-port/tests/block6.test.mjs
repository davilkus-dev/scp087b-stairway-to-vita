import {test} from 'node:test';import assert from 'node:assert/strict';import fs from 'node:fs';import {createHash} from 'node:crypto';
import {BlitzRandom} from '../src/game/random.ts';import {Player} from '../src/game/player.ts';import {Atmosphere} from '../src/game/atmosphere.ts';import {generateWorld} from '../src/game/generation.ts';import {EventRuntime,floorCoordinates} from '../src/game/events.ts';import {heldInteraction,Visibility} from '../src/game/visibility.ts';
const json=p=>JSON.parse(fs.readFileSync(new URL(p,import.meta.url))),oracle=json('./fixtures/block6-reference.json');
const setup=(id,floor,t=1)=>{const rng=new BlitzRandom(42),p=new Player(rng),a=new Atmosphere(rng,p.feel),w=generateWorld(rng),e=new EventRuntime(w,p,a);w.actions.fill(0);w.timers.fill(0);w.actions[floor]=id;w.timers[floor]=t;rng.restore({state:42,calls:0});return {rng,p,a,w,e};};
const actor=a=>a?.alive?[a.id,a.skin==='173'?1:0,a.fx,...a.position,a.speed,a.yaw,Number(a.doRotation),a.frame,a.playerLastX,a.playerLastZ]:null;
function compare(a,b,msg){if(Array.isArray(b)){assert.equal(a.length,b.length,msg);a.forEach((v,i)=>compare(v,b[i],msg+':'+i));}else if(b===null)assert.equal(a,null,msg);else assert.ok(Math.abs(a-b)<=Math.max(3e-4,Math.abs(b)*1e-6),`${msg}: ${a} != ${b}`);}
function code(p){let m;if(m=p.match(/horror(\d+)\.ogg/))return 200+ +m[1];if(m=p.match(/ambient(\d+)\.ogg/))return 300+ +m[1];return {'SFX/Events/fireout.ogg':102,'SFX/Events/stone.ogg':600,'SFX/Monsters/behind.ogg':601,'SFX/Monsters/dontlook.ogg':500,'SFX/Monsters/dontlook_reverb.ogg':501}[p];}
for(const c of oracle)test(`Block 6 native replay: ACT ${c.id}, floor ${c.floor}, route ${c.variant}`,()=>{
 const {rng,p,a,w,e}=setup(c.id,c.floor);for(let tick=0;tick<c.rows.length;tick++){const row=c.rows[tick],input=row.input;p.position=input.slice(0,3);e.visible=()=>Boolean(input[4]);e.inView=()=>Boolean(input[5]);e.interact=()=>Boolean(input[6]);e.channelPlaying=name=>Boolean(input[name==='SoundChannel'?7:8]);e.update(input[3]);
 compare([w.timers[c.floor],w.timers[c.floor-1],p.feel.killTimer,a.ambient,a.fogFar,a.musicGain,Number(e.enemies.doAnimation),rng.state,rng.calls],row.state,`state ${tick}`);
 compare(actor(e.currentEnemy),row.current,`curr ${tick}`);compare(actor(e.resources.read('EnemyRedmist')),row.red,`red ${tick}`);compare(e.enemies.items.map(actor),row.actors,`actors ${tick}`);
 const names={door:1,btn1:2,CurrObject:3};compare(e.resources.objects.map(o=>[names[o.name],...o.position,...o.scale]),row.objects,`objects ${tick}`);assert.deepEqual(e.sounds.map(c=>code(c.path)),row.sound,`sounds ${tick}`);
 const channels=[];for(const c of e.audioCommands){if(c.kind==='sound'&&c.channel)channels.push([c.channel==='SoundChannel'?0:1,-1,1]);if(c.kind==='channel-volume')channels.push([c.channel==='SoundChannel'?0:1,0,c.value]);}compare(channels,row.channels,`channels ${tick}`);compare(p.feel.blurTimer,row.blur,`blur ${tick}`);
 }
});
test('Block 6 bodies match the supplied Basic revision and pass ownership',()=>{const f=json('./fixtures/block6-basic.json'),s=fs.readFileSync(new URL('../reference/source/game.bb',import.meta.url),'utf8').replace(/\r\n/g,'\n');assert.equal(createHash('sha256').update(s).digest('hex'),f.sourceSha256);assert.equal(f.cases.length,17);for(const row of f.cases)assert.ok(s.includes(row.source),row.event);});
test('RUN death paths stay distinct: RUN/RUN_4 keep stopped actor; RUN_2/RUN_3 clean up that tick',()=>{
 for(const id of [34,35,36,37]){const {e,p,w}=setup(id,10,100),c=floorCoordinates(10,'global'),a=e.createEnemy(10,2,c.y-.5,c.z);a.speed=.035;p.position=[a.position[0]+.5,a.position[1],a.position[2]];e.update(9);assert.equal(p.feel.killTimer,1);if(id===34||id===37){assert.equal(w.timers[10],451);assert.equal(a.speed,0);assert.equal(a.alive,true);}else{assert.equal(w.timers[10],0);assert.equal(a.alive,false);}}
});
test('Redmist activation gates, close override, independent handle and one-time observation cue',()=>{
 const {e,p,w}=setup(11,10),c=floorCoordinates(10,'current'),other=e.createEnemy(2,100,0,0);e.update(10);const a=e.resources.read('EnemyRedmist');assert.equal(a.skin,'173');assert.equal(a.fx,8);assert.equal(e.currentEnemy,other);p.position=[a.position[0]+4,a.position[1],a.position[2]];e.visible=()=>true;e.inView=()=>true;
 w.timers[10]=149;e.update(9);assert.equal(w.timers[10],150);assert.equal(a.speed,0);assert.ok(!e.sounds.some(c=>c.path.includes('/horror')));e.update(9);assert.equal(w.timers[10],10001);assert.ok(e.sounds.some(c=>c.path.endsWith('horror3.ogg')));e.update(9);assert.ok(!e.sounds.some(c=>c.path.endsWith('horror3.ogg')));
 p.position=[a.position[0]+2.2,a.position[1],a.position[2]];e.update(9);assert.equal(a.speed,Math.fround(.1));e.visible=()=>false;e.update(9);assert.equal(a.speed,0);assert.equal(p.feel.killTimer,0);
});
test('173_2 button uses held distance+view and can cross 3→5 and 61→101 within one tick',()=>{
 const {e,p,w}=setup(30,10);e.update(10);const red=e.resources.read('EnemyRedmist'),button=e.resources.read('btn1'),door=e.resources.read('door');p.position=[red.position[0]+4,red.position[1],red.position[2]];e.visible=()=>false;e.inView=()=>false;e.interact=()=>true;e.update(10);assert.equal(w.timers[10],2);
 e.visible=()=>true;e.inView=()=>true;e.update(10);assert.equal(w.timers[10],5);assert.equal(button.type,1);assert.equal(button.pickMode,0);assert.equal(red.frame,250);const y=door.position[1];w.timers[10]=61;e.update(10);assert.equal(w.timers[10],101);assert.equal(e.sounds.filter(c=>c.path.includes('/Ambients/')).length,2);assert.ok(door.position[1]>y);
 const q=new Visibility(()=>[]),cam={eye:[0,0,0],yaw:0,pitch:0,zoom:1,aspect:1},target={position:[0,0,2]};assert.equal(heldInteraction(true,[0,0,.4],target,cam,q,1.6),false);assert.equal(heldInteraction(false,[0,0,1],target,cam,q,1.6),false);assert.equal(heldInteraction(true,[0,0,1],target,{...cam,yaw:180},q,1.6),false);
});
test('WAIT preserves cross-floor timer writes, repeated source cues, remembered integer coordinates and retained wall',()=>{
 const {e,p,w}=setup(22,10);e.update(10);const a=e.currentEnemy,wall=e.resources.read('CurrObject');assert.deepEqual(wall.uvRect,[0,0,.4,.5]);e.visible=()=>false;p.position=[a.position[0]+1.5,a.position[1],a.position[2]];w.timers[10]=3;e.update(9);assert.equal(w.timers[10],3);assert.equal(w.timers[9],1);assert.equal(e.sounds.length,2);e.update(9);assert.equal(w.timers[9],2);assert.equal(e.sounds.length,2);
 a.playerLastX=0;a.playerLastZ=0;a.position=[0,-19,0];p.position=[1.5,-19,-1.5];e.update(9);assert.equal(a.playerLastX,2);assert.equal(a.playerLastZ,-2);e.update(11);assert.equal(w.timers[10],0);assert.equal(a.alive,false);assert.equal(wall.alive,true);
});
test('BEHIND latches its speed; CHARGE173 and SUDDEN_ATTACK have no invented kill rule',()=>{
 const {e,p,w}=setup(23,10,50),c=floorCoordinates(10,'current'),a=e.createEnemy(10,3,c.y-.5,c.z,'173');p.position=[a.position[0]+4,a.position[1],a.position[2]];e.visible=()=>true;e.inView=()=>true;e.update(10);assert.equal(a.speed,Math.fround(.3));e.visible=()=>false;e.inView=()=>false;e.update(10);assert.equal(a.speed,Math.fround(.3));
 const b=setup(24,10,2),ch=b.e.createEnemy(10,0,-19.5,-6.5,'173');b.p.position=[ch.position[0]+.5,ch.position[1],ch.position[2]];b.e.update(10);assert.equal(b.w.timers[10],0);assert.equal(b.p.feel.killTimer,0);assert.equal(ch.alive,false);
 const d=setup(54,10,179);d.p.position=[7.5,-19.8,-10.5];d.e.update(9);assert.equal(d.w.timers[10],179);d.e.update(10);assert.equal(d.w.timers[10],180);assert.equal(d.e.currentEnemy.speed,Math.fround(.013));assert.equal(d.p.feel.killTimer,0);
});
test('observation channels reuse playing handles, preserve source gain formulas and remain silent beyond 13',()=>{
 const {e,p,w}=setup(11,10);e.update(10);const a=e.resources.read('EnemyRedmist');e.visible=()=>false;e.inView=()=>false;e.channelPlaying=()=>false;p.position=[a.position[0]+9,a.position[1],a.position[2]];e.update(9);assert.equal(e.audioCommands.filter(c=>c.kind==='sound'&&c.channel).length,2);const gains=e.audioCommands.filter(c=>c.kind==='channel-volume');compare(gains.map(c=>c.value),[25/81,.81,.685],'gains');
 e.channelPlaying=()=>true;e.update(9);assert.equal(e.audioCommands.filter(c=>c.kind==='sound'&&c.channel).length,0);p.position=[a.position[0]+13,a.position[1],a.position[2]];e.update(9);assert.equal(e.audioCommands.length,0);
});
test('source arithmetic still selects all four RUN variants and complete matching prefabs',()=>{
 const seen=new Set();for(let seed=1;seed<=100;seed++){const w=generateWorld(new BlitzRandom(seed));for(let i=0;i<w.actions.length;i++){const id=w.actions[i];if(id<34||id>37)continue;seen.add(id);assert.equal(w.rooms.find(r=>r.index===i-1).path,id===35||id===36?'GFX/map26.x':'GFX/map.x');}}assert.deepEqual([...seen].sort(),[34,35,36,37]);
 const m=json('../public/assets/manifest.json');for(const path of ['SFX/Monsters/dontlook.ogg','SFX/Monsters/dontlook_reverb.ogg','SFX/Monsters/behind.ogg','SFX/Events/stone.ogg'])for(const locale of ['en','ru'])assert.ok(m.audio[m.aliases[path][locale]]);
});
