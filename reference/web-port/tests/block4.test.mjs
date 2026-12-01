import {test} from 'node:test';import assert from 'node:assert/strict';import fs from 'node:fs';
import {BlitzRandom} from '../src/game/random.ts';import {Player} from '../src/game/player.ts';import {Atmosphere} from '../src/game/atmosphere.ts';import {generateWorld,ACT} from '../src/game/generation.ts';
import {Visibility,heldInteraction,entityDistance,trianglePick} from '../src/game/visibility.ts';import {Transform,point,inverse,multiply,identity,cubeTriangles,renderMatrix} from '../src/game/transform.ts';
import {EventResources} from '../src/game/resources.ts';import {EventRuntime,selectEvent,floorCoordinates} from '../src/game/events.ts';import {eventRegistry} from '../src/game/event-registry.ts';
import {animate2,sourceFrame,MentalRig} from '../src/game/rig.ts';import {parseGLB} from '../src/assets/glb.ts';import {Enemies,enemySkins} from '../src/game/enemies.ts';import {Glimpses} from '../src/game/glimpses.ts';
import {DeathSequence} from '../src/game/death.ts';import {restartRun} from '../src/game/restart.ts';import {CollisionWorld} from '../src/game/collision.ts';
const read=p=>JSON.parse(fs.readFileSync(new URL(p,import.meta.url)));const oracle=read('./fixtures/block4-reference.json');
const close=(a,b,e=2e-4)=>assert.ok(Math.abs(a-b)<=e,`${a} != ${b}`);const vec=(a,b,e=2e-4)=>a.forEach((v,i)=>close(v,b[i],e));
const camera={eye:[0,0,0],yaw:0,pitch:0,zoom:1,aspect:2};
const wall=[[[-3,-3,1],[3,3,1],[3,-3,1]],[[-3,-3,1],[-3,3,1],[3,3,1]]];
const setup=()=>{const r=new BlitzRandom(42),p=new Player(r),a=new Atmosphere(r,p.feel),w=generateWorld(r);return {r,p,a,w};};
test('T037 native one-sided LOS and line picks remain independent of view, fog, collisions and pick obscurers',()=>{
 const targets=[{id:'wall',triangles:wall,pickMode:2}],q=new Visibility(()=>targets),src={id:'camera',position:[0,0,0]},target={id:'target',position:[0,0,2]};
 const hit=q.linePick([0,0,0],[0,0,4]);assert.equal(hit.id,'wall');close(hit.time,.25);vec(hit.position,[0,0,1]);assert.equal(q.linePick([0,0,2],[0,0,-4]),null);
 assert.equal(q.entityVisible(src,target),false);assert.equal(q.entityInView(target,{...camera,yaw:180}),false);
 targets[0].obscurer=false;assert.equal(q.entityVisible(src,target),true);assert.ok(q.linePick([0,0,0],[0,0,4]));
 targets[0].hidden=true;assert.equal(q.linePick([0,0,0],[0,0,4]),null);targets[0].hidden=false;targets[0].obscurer=true;target.id='wall';assert.equal(q.entityVisible(src,target),true);
 targets[0].pickMode=0;assert.equal(q.entityVisible(src,{position:[0,0,2]}),true);assert.equal(trianglePick([0,0,0],[0,0,.5],wall[0]),null);
});
test('T037 frustum uses original aspect/zoom, eight transformed mesh bind-box corners and point pivots/sprites',()=>{
 const q=new Visibility(()=>[]);for(const [p,expected]of [[[0,0,2],true],[[0,0,-2],false],[[0,1.01,2],false],[[0,.99,2],true],[[2.01,0,2],false],[[1.99,0,2],true],[[0,0,10.01],false],[[0,0,.0005],false]])assert.equal(q.entityInView({position:p},camera),expected);
 const mesh={position:[3,0,2],bounds:{min:[-2,-.2,-.2],max:[2,.2,.2]}};assert.ok(q.entityInView(mesh,camera));assert.ok(!q.entityInView({position:mesh.position},camera));
 const t=new Transform();t.position=[3,0,2];t.scale=[.1,.1,.1];mesh.matrix=t.matrix;assert.ok(!q.entityInView(mesh,camera));assert.equal(entityDistance([0,0,0],[0,3,4]),5);
});
test('T038 held action repeats with strict .6/1 thresholds and view requirement, without an invented LOS gate',()=>{
 const q=new Visibility(()=>[{id:'wall',triangles:wall,pickMode:2}]),p=[0,0,1.5],target={position:[0,0,2]};
 assert.ok(!q.entityVisible({position:[0,0,0]},target));for(let i=0;i<5;i++)assert.ok(heldInteraction(true,p,target,camera,q,.6));
 assert.ok(!heldInteraction(false,p,target,camera,q,.6));assert.ok(!heldInteraction(true,[0,0,1],target,camera,q,1));assert.ok(heldInteraction(true,[0,0,1.001],target,camera,q,1));assert.ok(!heldInteraction(true,p,target,{...camera,yaw:180},q,.6));
});
test('T039 every source ACT constant, pass membership, coverage owner and reachability is recorded',()=>{
 const src=fs.readFileSync(new URL('../reference/source/game.bb',import.meta.url),'utf8'),part=src.slice(src.indexOf('Function UpdateFloors()'),src.indexOf('Function Distance2')),split=part.indexOf('If FloorTimer(PlayerFloor)>0 Then'),passes=[part.slice(0,split),part.slice(split)];
 assert.equal(eventRegistry.length,53);assert.equal(new Set(eventRegistry.map(e=>e.id)).size,53);
 for(const [name,id]of Object.entries(ACT)){const entry=eventRegistry.find(e=>e.id===id);assert.equal(entry.name,name);assert.ok(entry.owner.startsWith('T'));assert.ok(entry.reachability);assert.deepEqual(entry.passes,['global','current'].filter((_,i)=>new RegExp('Case ACT_'+name+'(?:\\s|$)').test(passes[i])));}
 assert.equal(eventRegistry.find(e=>e.name==='KALLE').reachability,'inactive-legacy');assert.equal(eventRegistry.find(e=>e.name==='ELEVATOR_END').passes.length,0);
});
test('T039 forcing selects before prefabs, isolates all 53 IDs, cannot score, and leaves ordinary seed generation unchanged',()=>{
 assert.throws(()=>selectEvent(new URLSearchParams('event=nope')));assert.throws(()=>selectEvent(new URLSearchParams('event=LIGHT&eventFloor=-1')));
 for(const entry of eventRegistry){const f=selectEvent(new URLSearchParams(`event=ACT_${entry.name}&eventFloor=10`)),w=generateWorld(new BlitzRandom(42),'upper','',f);assert.equal(f.id,entry.id);assert.equal(w.competitiveEligible,false);assert.equal(w.progress.eligible,false);assert.equal(w.actions[10],entry.id);assert.equal(w.actions.filter(Boolean).length,f.id===45&&f.floor!==126?2:[25,42].includes(f.id)?3:1);}
 const a=new BlitzRandom(42),b=new BlitzRandom(42);assert.deepEqual(generateWorld(a),generateWorld(b,'upper','',undefined));assert.deepEqual(a.snapshot(),b.snapshot());
});
test('T040 ascending global pass, fresh same-tick current handler, off-floor progression and no automatic timer changes',()=>{
 const {p,a,w}=setup();w.actions.fill(0);w.timers.fill(0);const e=new EventRuntime(w,p,a),seen=[];e.tracing=true;
 for(const [floor,id]of [[3,1],[7,2],[10,3]]){w.actions[floor]=id;w.timers[floor]=1;}
 e.register(1,'global',c=>{seen.push(['g',3,c.world.timers[3]++]);c.world.actions[7]=3;});
 e.register(3,'global',c=>{seen.push(['g',c.index,c.world.timers[c.index]++]);if(c.index===7)c.world.timers[7]=5;});e.register(3,'current',c=>seen.push(['c',c.index,c.world.timers[c.index]++]));
 e.update(7);assert.deepEqual(seen,[['g',3,1],['g',7,1],['g',10,1],['c',7,5]]);assert.equal(w.timers[7],6);e.update(8);assert.equal(w.timers[7],5);e.update(7);assert.equal(w.timers[7],6);
 w.timers[10]=0;e.update(10);assert.equal(w.timers[10],0);assert.equal(w.timers[0],0);assert.deepEqual(floorCoordinates(10,'global'),{x:4,y:-19,z:-6.75,startX:8,endX:0});assert.equal(floorCoordinates(11,'current').z,-.5);
});
test('T040 isolated real ACT_LIGHT replay matches source trigger, off-floor progress, cue ticks and completion on both parities',()=>{
 for(const floor of [10,11]){const {p,a,w}=setup();w.actions.fill(0);w.timers.fill(0);w.actions[floor]=26;w.timers[floor]=1;const e=new EventRuntime(w,p,a),c=floorCoordinates(floor,'global');p.position=[c.x,c.y,c.z];const sounds=[];
 for(let tick=0;tick<338;tick++){e.update(tick<5?floor:floor+4);for(const cue of e.sounds)sounds.push([tick,cue.path]);}assert.equal(w.timers[floor],0);assert.deepEqual(sounds,[[97,'SFX/Events/fireout.ogg'],[287,'SFX/Events/match.ogg']]);assert.equal(a.ambient,a.brightness);}
});
test('T041 event cleanup is idempotent, releases actors/sounds and never resurrects superseded shared overrides',()=>{
 const r=new EventResources(),a=r.cube(1,'door'),b=r.cube(2,'wall');let stopped=0;const stop=r.own(1,()=>stopped++);r.write('CurrEnemy','first');r.write('CurrEnemy','second');r.write('AmbientLight',40);stop();stop();assert.equal(stopped,1);r.release(1);assert.equal(a.alive,false);assert.equal(b.alive,true);assert.equal(r.read('CurrEnemy'),'second');r.reset();r.reset();assert.equal(r.count,0);assert.equal(r.objects.length,0);assert.equal(r.shared.size,0);
});
test('T042 full local/world/parent transforms, scale-independent movement and explicit source platform carrying',()=>{
 const parent=new Transform();parent.position=[8,-20,-7];parent.yaw=180;parent.scale=[2,2,2];const r=new EventResources(),cube=r.cube(1,'door',[0,0,0],[.5,1,.1]);cube.parent=parent;cube.yaw=90;cube.move([0,0,1]);vec(cube.position,[-1,0,0]);vec(cube.worldPosition,[10,-20,-7]);cube.translate([1,0,0],true);vec(cube.worldPosition,[11,-20,-7]);
 cube.positionAt([4,-19,0],true);vec(cube.worldPosition,[4,-19,0]);const m=cube.matrix;vec(point(inverse(m),point(m,[.3,.4,.5])),[.3,.4,.5]);vec(multiply(m,inverse(m)),identity());
 const p={position:[4,0,0]};cube.placePlayerAbove(p,3.1);close(p.position[1],-15.9);cube.move([0,-.00174,0]);cube.placePlayerAbove(p,3.1);close(p.position[1],cube.worldPosition[1]+3.1);
 const v=[1,2,3],rh=point(renderMatrix(m),[v[0],v[1],-v[2]]),lh=point(m,v);vec(rh,[lh[0],lh[1],-lh[2]]);
});
test('T042 dynamic blockers use previous transforms until commit, with independent collision groups and pick modes',()=>{
 const r=new EventResources(),o=r.cube(1,'wall',[1,0,0],[.1,2,2]),w=new CollisionWorld([]);o.type=1;o.commit();o.translate([4,0,0]);w.setDynamic(o.collisionTriangles,o.collisionTriangles.map(()=>o.type));close(w.move([0,0,0],[10,0,0]).position[0],.7);assert.equal(o.pickMode,0);
 o.commit();w.setDynamic(o.collisionTriangles);close(w.move([0,0,0],[10,0,0]).position[0],4.7);o.type=0;w.setDynamic(o.collisionTriangles,o.collisionTriangles.map(()=>o.type));close(w.move([0,0,0],[10,0,0]).position[0],10);
});
const manifest=read('../public/assets/manifest.json'),bytes=fs.readFileSync(new URL('../public/'+manifest.models[manifest.aliases['GFX/npc/mental.b3d'].en].url,import.meta.url)),rig=new MentalRig(parseGLB(bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength)));
test('T043 shared 20-joint mental rig resolves all five skins and preserves runtime scale/offset and collider size',()=>{
 assert.equal(rig.skin.joints.length,20);assert.equal(rig.frameCount,305);assert.equal(rig.sourceFPS,1);assert.equal(rig.positions.length,16236*3);
 for(const skin of enemySkins)for(const lang of ['en','ru'])assert.ok(manifest.textures[manifest.aliases[`GFX/npc/${skin}.jpg`][lang]]);
 const e=new Enemies(new BlitzRandom(1)).create(1,2,-3,4,'173');vec(e.position,[2,-2.8,4]);vec(e.modelPosition,[2,-2.85,4]);assert.equal(e.skin,'173');assert.deepEqual(Enemies.collisionWorld([]).radii,[.2,.5,.2]);
});
test('T043/T044 repaired GLB matches independent raw-B3D skinning at 15 poses × 60 vertices',()=>{
 const fixture=read('./fixtures/block4-pose.json');assert.equal(fixture.sourceSha256,rig.scene.doc.extras.sourceSha256);assert.equal(fixture.sampleVertices,60);
 for(const row of fixture.poses){const p=rig.skinPositions(row.frame);for(const [i,...expected]of row.vertices)vec(Array.from(p.slice(i*3,i*3+3)),expected,3e-5);assert.ok(Array.from(p).every(Number.isFinite));}
 assert.ok(rig.channels.some(c=>c.times.length>100));assert.ok(rig.channels.some(c=>c.times[0]===1));assert.notDeepEqual(rig.skinPositions(7),rig.skinPositions(38.25));
});
test('T044 Animate2 strict endpoints, 305-frame modulus and later multiplayer poses',()=>{
 assert.equal(animate2(14,0,14,.1),0);assert.equal(animate2(13.9,0,14,.1),14);assert.equal(animate2(0,205,299,.08),299);assert.equal(animate2(299,205,299,.08),205);assert.equal(animate2(0,32,44,.2),44);assert.equal(sourceFrame(305),0);assert.equal(sourceFrame(-1),304);assert.equal(animate2(301,166,173,.1),166);assert.equal(rig.pose(166).palette.length,20);
});
test('T045 independent 240-tick C++ UpdateEnemies oracle: steering/lag/gravity/frame/sound/LOS memory',()=>{
 const r=new BlitzRandom(42),p=new Player(r),enemies=new Enemies(r),e=enemies.create(1,.5,Math.fround(-1.3),-.5);let visible=true;const q={entityVisible:()=>visible},fakeWorld={move:(start,d)=>({position:start.map((v,i)=>v+d[i]),contacts:[]})};
 for(const row of oracle.enemies){const t=row[0];p.position=[Math.fround(Math.fround(4.45)+Math.fround(Math.fround(t%20)*Math.fround(.01))),Math.fround(-1.28),Math.fround(-.5+(t<100?0:1))];visible=!(t>=30&&t<60)&&!(t>=130&&t<145);
 e.speed=Math.fround(t<80?.035:t<120?0:t<160?.013:t<200?.15:-.01);e.doRotation=t%45<30;e.contacts=t<60||t>=70?[{normal:[0,1,0],point:[0,0,0]}]:[];enemies.doAnimation=t<220;p.feel.ending=t>=180&&t<190;p.feel.killTimer=t>=230?1:0;
 enemies.update(p,{eye:[p.position[0],Math.fround(p.position[1]+Math.fround(.58)),p.position[2]]},q,fakeWorld);enemies.resolve(fakeWorld);
 const actual=[...e.position,e.yaw,...e.modelPosition,e.modelYaw,e.frame,e.stepTimer,e.ySpeed,p.feel.blurTimer,p.feel.zoomTimer,Number(e.playerLastSeen),e.playerLastX,e.playerLastZ,e.oldX,e.oldZ,enemies.sounds.length?Number(enemies.sounds[0].path.match(/step(\d)/)[1])-1:-1,r.state,r.calls];actual.forEach((v,i)=>close(v,row[i+1],i===19?0:3e-4));}
});
test('T045 source monster ellipsoid lands; player/actor sphere contacts retain their collision category',()=>{
 const r=new BlitzRandom(1),p=new Player(r),enemies=new Enemies(r),e=enemies.create(1,0,1,0),q=new Visibility(()=>[]),world=Enemies.collisionWorld([[[-10,0,-10],[10,0,-10],[10,0,10]],[[-10,0,-10],[10,0,10],[-10,0,10]]]);
 let landed=false;for(let i=0;i<80;i++){enemies.update(p,{...camera,eye:[4,1,0]},q,world);enemies.resolve(world);landed ||= e.contacts.length>0;}close(e.position[1],.5,1e-4);assert.ok(landed);assert.ok(Math.abs(e.ySpeed)<=.00401);
 const w=new CollisionWorld([]);w.setSpheres([{position:[1,0,0],radius:.2,id:'enemy'}]);const hit=w.move([0,0,0],[5,0,0]);close(hit.position[0],.6);assert.equal(hit.contacts[0].type,6);close(w.move([0,0,0],[5,0,0],6,'enemy').position[0],5);
});
test('T046 independent glimpse oracle: RNG, approach, occlusion, look-away, passed floor and NoSFX',()=>{
 for(const [seed,mode,ticks,alive,count,state,calls]of oracle.glimpses){const r=new BlitzRandom(seed),g=new Glimpses([{floor:10,position:[0,-19,0],skin:0}],r);let sounds=0,n=0;const distance=mode===0?3:mode===1?2.62:2.3,visible=mode!==3,inView=mode!==4,floor=mode===5?11:mode===6?6:8,q={entityVisible:()=>visible,entityInView:()=>inView};
 for(;n<100&&g.items[0].alive;n++){g.update(floor,[distance,-19,0],camera,q);sounds+=g.sounds.length;}assert.equal(n,ticks);assert.equal(Number(g.items[0].alive),alive);assert.equal(sounds,count);assert.equal(r.state,state);assert.equal(r.calls,calls);}
});
test('T047 strict falling/landing death thresholds and non-Class-D exemption',()=>{
 const d=new DeathSequence(),p=new Player();p.dropSpeed=-.18;d.checkFall(p);assert.equal(p.feel.killTimer,0);p.dropSpeed=-.18001;d.checkFall(p);assert.equal(p.feel.killTimer,1);assert.equal(p.dropSpeed,0);
 p.feel.killTimer=0;p.grounded=true;p.dropSpeed=-.11;d.checkFall(p);assert.equal(p.feel.killTimer,0);p.dropSpeed=-.11001;d.checkFall(p);assert.equal(p.feel.killTimer,1);p.feel.killTimer=0;p.feel.solo=false;p.feel.classD=false;p.dropSpeed=-1;d.checkFall(p);assert.equal(p.feel.killTimer,0);
});
test('T047 independent 240-tick Kill oracle: death sound, RGB, frozen collapse, fade and delayed retry',()=>{
 const {p,a}=setup(),d=new DeathSequence();p.position=[0,-1.28,0];p.feel.killTimer=1;let previous={eye:[0,0,0],yaw:20,pitch:0,roll:0};
 for(const [timer,sound,r,g,b,y,pitch,roll,gain,retry]of oracle.death){d.update(p,a,previous);assert.equal(p.feel.killTimer,timer);assert.equal(d.sounds.length,sound);assert.deepEqual(d.rgb,[r,g,b]);close(d.camera.eye[1],y,1e-6);close(d.camera.pitch,pitch);close(d.camera.roll,roll);close(d.channelGain,gain);assert.equal(Number(d.retryReady),retry);previous=d.camera;}
 d.advancePrompt(4000);assert.ok(d.blink>=100&&d.blink<=201);d.reset();assert.equal(d.camera,null);assert.equal(d.retryReady,false);
});
test('T048 exact original restart reset/preservation list, ongoing RNG and MapString append in all chapters',()=>{
 for(const chapter of ['upper','lower','second']){const r=new BlitzRandom(42),p=new Player(r),a=new Atmosphere(r,p.feel),w=generateWorld(r,chapter);p.feel.stamina=14;p.feel.overload=72;p.feel.staminaTimer=40;p.feel.killTimer=241;p.feel.crouchTimer=30;p.feel.isCrouched=true;p.dropSpeed=-.2;p.pitch=25;p.feel.zoomTimer=170;const match=a.matchTimer,ambient=a.ambientTimer,saved=r.snapshot(),reference=new BlitzRandom(1);reference.restore(saved);const expected=generateWorld(reference,chapter,w.mapString),next=restartRun(p,a,w);
 assert.deepEqual(next,expected);assert.deepEqual(r.snapshot(),reference.snapshot());for(const [actual,value]of [[p.feel.stamina,14],[p.feel.overload,72],[p.feel.staminaTimer,40],[p.pitch,25],[p.feel.zoomTimer,170],[a.matchTimer,match],[a.ambientTimer,ambient],[p.feel.killTimer,0],[p.feel.blurTimer,350],[p.feel.crouchTimer,0],[p.dropSpeed,0],[a.introTimer,150],[p.yaw,-90]])assert.equal(actual,value);assert.equal(p.feel.isCrouched,false);assert.deepEqual([a.fogNear,a.fogFar],[1,6.3]);
 vec(p.position,chapter==='upper'?[-2.5,-1.2,-.5]:chapter==='lower'?[7.7,-98.4,-13]:[.5,-280.4,-.5]);if(chapter==='second'){assert.equal(a.musicTimer,0);assert.equal(a.ambient,a.brightness);}}
});
test('T048 100 repeated actor/object/channel cleanup cycles remain bounded and idempotent',()=>{
 const {p,a,w,r}=setup(),e=new EventRuntime(w,p,a),enemies=new Enemies(r);for(let i=0;i<100;i++){e.resources.cube(1,'door');const actor=enemies.create(1,0,0,0);e.resources.own(1,()=>enemies.remove(actor));let stops=0;e.resources.own(1,()=>stops++);e.reset(w);assert.equal(stops,1);assert.equal(enemies.items.length,0);assert.equal(e.resources.objects.length,0);assert.equal(e.resources.count,0);}
});
