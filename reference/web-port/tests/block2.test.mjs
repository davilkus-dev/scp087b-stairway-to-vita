import {test} from 'node:test';import assert from 'node:assert/strict';import fs from 'node:fs';
import {PlayerFeel} from '../src/game/player-feel.ts';import {BlitzRandom} from '../src/game/random.ts';import {Atmosphere} from '../src/game/atmosphere.ts';import {Player} from '../src/game/player.ts';import {CollisionWorld} from '../src/game/collision.ts';import {distanceGain,listenerPose} from '../src/audio/spatial.ts';
const close=(a,b,e=1e-3)=>assert.ok(Math.abs(a-b)<=e,`${a} != ${b}`);
test('1800-tick native C++ translation of Basic stamina/overload/exhaustion agrees',()=>{
 const rows=fs.readFileSync(new URL('./fixtures/block2-stamina.csv',import.meta.url),'utf8').trim().split('\n').map(l=>l.split(',').map(Number)),f=new PlayerFeel();
 for(const [i,stamina,overload,timer,speed,crouch]of rows){f.before({forward:1,sprint:Number(i<500||(i>=1000&&i<1350))});close(f.stamina,stamina);close(f.overload,overload);assert.equal(f.staminaTimer,timer,`timer at ${i}`);close(f.speed,speed);assert.equal(f.crouchTimer,crouch,`crouch at ${i}`);}
});
test('source left-associative XOR/OR preserves opposing/three-key sprint quirk',()=>{
 for(let mask=0;mask<16;mask++){const a={back:mask&1,forward:(mask>>1)&1,left:(mask>>2)&1,right:(mask>>3)&1,sprint:1},f=new PlayerFeel();f.before(a);assert.equal(f.moveShift,Boolean((((Number(Boolean(a.back))^a.forward)|a.left)^a.right)));}
 const f=new PlayerFeel();f.before({forward:1,left:1,right:1,sprint:1});assert.equal(f.moveShift,false);
});
test('sprint distance multiplier and analog maxima match keyboard',()=>{
 const w=new CollisionWorld([]);for(const analog of [false,true]){const p=new Player();p.position=[0,0,0];for(let i=0;i<60;i++)p.tick({forward:1,sprint:1,...(analog?{keyboardW:1,keyboardUp:0}:{})},w);close(p.position[0],2.04,1e-5);}
 const p=new Player();p.position=[0,0,0];for(let i=0;i<60;i++)p.tick({forward:.5},w);close(p.position[0],.6,1e-5);
});
test('breathing AND consumes a random call while its cooldown is active',()=>{
 const r=new BlitzRandom(1),f=new PlayerFeel(r);f.stamina=20;f.breathTimer=30;f.motion({forward:1},0,[0,0,0]);assert.equal(r.calls,1);assert.equal(f.sounds.length,0);
});
test('walk camera bounds, cycle and exact footstep source indices/gain',()=>{
 const f=new PlayerFeel();for(let i=0;i<400;i++){f.before({forward:1});f.motion({forward:1},0,[0,0,0]);assert.ok(f.up>=-.00501&&f.up<=.09501);assert.ok(Math.abs(f.side)<.1);for(const cue of f.sounds){assert.match(cue.path,/SFX\/Player\/step[1-8]\.ogg/);assert.equal(cue.volume,.6);}}
});
test('source ending bob/look constraints and ordinary roll reset',()=>{
 const p=new Player();p.feel.ending=true;p.yaw=10;p.pitch=80;p.look(10,10);assert.equal(p.viewPitch,50);assert.equal(p.viewRoll,-5);assert.ok(p.yaw<=50&&p.yaw>=-50);p.feel.ending=false;p.look(0,0);assert.equal(p.viewRoll,0);
});
test('intro ramp, zoom, fog timer and music fade use fixed ticks',()=>{
 const r=new BlitzRandom(1),f=new PlayerFeel(r),a=new Atmosphere(r,f);let fire=0;
 for(let i=0;i<150;i++){a.preTick();f.before({});fire+=a.sounds.filter(s=>s.path.endsWith('/match.ogg')).length;a.postTick();}
 assert.equal(fire,1);assert.equal(a.introTimer,0);close(a.ambient,104);close(a.fogFar,6);close(a.musicGain,1);
 f.fogTimer=100;a.preTick();close(a.fogFar,3.796);f.updateZoom();close(f.zoomTimer,.3,1e-6);f.zoomTimer=399.99;f.updateZoom();assert.equal(f.zoomTimer,-400);
});
test('match blackout sound/lighting/reset ticks and temporal feedback branches',()=>{
 const f=new PlayerFeel(),a=new Atmosphere(new BlitzRandom(1),f);a.introTimer=0;a.matchTimer=1;let off=0,on=0;
 for(let i=0;i<341;i++){a.preTick();f.before({});off+=a.sounds.filter(s=>s.path.endsWith('fireout.ogg')).length;on+=a.sounds.filter(s=>s.path.endsWith('match.ogg')).length;if(i===100)assert.equal(a.ambient,0);a.postTick();}
 assert.equal(off,1);assert.equal(on,1);assert.equal(a.ambient,80);assert.ok(a.matchTimer>=26000&&a.matchTimer<=60000);
 a.gameStarted=false;f.blurTimer=10;a.postTick();close(a.nextFeedbackPower,.71);assert.equal(f.blurTimer,9);a.gameStarted=true;a.postTick();close(a.nextFeedbackPower,.708);
});
test('ambient emitter source RNG order, reversed bounds, file index and pre-landing hook',()=>{
 const r=new BlitzRandom(7),f=new PlayerFeel(r),a=new Atmosphere(r,f);a.gameStarted=true;a.ambientTimer=0;const calls=r.calls;a.ambientTick([10,20,30]);assert.equal(r.calls-calls,5);const cue=a.sounds[0];assert.match(cue.path,/ambient(?:[2-9]|[12]\d|3[01])\.ogg/);assert.ok(cue.position[1]>=15&&cue.position[1]<=19);assert.ok(a.ambientTimer>=399&&a.ambientTimer<=999);
});
test('Blitz low-16-bit RNG known native sequence and zero seed',()=>{
 const r=new BlitzRandom(1);assert.equal(r.next(),(48271+.5)/65536);assert.equal(r.state,48271);r.next();assert.equal(r.state,182605794);const z=new BlitzRandom(0);assert.equal(z.state,1);for(let i=0;i<1000;i++){const v=z.rand(-1,-5);assert.ok(v>=-5&&v<=-1);}
});
test('listener handedness/pan orientation and inverse-distance gains',()=>{
 assert.deepEqual(listenerPose([1,2,-3],0,0).position,[1,2,3]);const p=listenerPose([0,0,0],-90,0);close(p.forward[0],1);close(p.forward[2],0);close(distanceGain(.5),1);close(distanceGain(2),.5);close(distanceGain(10),.1);
});

test('render-before-look camera phase preserves previous pose plus current roll',async()=>{
 const {completeCameraPose,drawCameraPose}=await import('../src/game/camera-frame.ts');
 const p=new Player(),previous=completeCameraPose(p);p.tick({forward:1},new CollisionWorld([]));
 const drawn=drawCameraPose(previous,p);p.look(10,0);const next=completeCameraPose(p);
 assert.deepEqual(drawn.eye,previous.eye);assert.equal(drawn.viewYaw,-90);assert.equal(drawn.viewRoll,p.feel.shakeZ);assert.ok(next.yaw < -90);assert.equal(next.roll,0);
});
