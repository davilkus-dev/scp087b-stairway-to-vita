import {test} from 'node:test';import assert from 'node:assert/strict';import fs from 'node:fs';import {createHash} from 'node:crypto';
import {BlitzRandom} from '../src/game/random.ts';import {generateWorld,signText,even} from '../src/game/generation.ts';
const fixtures=JSON.parse(fs.readFileSync(new URL('./fixtures/block3-golden.json',import.meta.url)));
for(const expected of fixtures)test(`source Basic generator oracle: seed ${expected.seed}, ${expected.chapter}`,()=>{
 const random=new BlitzRandom(expected.seed);random.tracing=true;
 const ambient=random.rand(500,2000);assert.equal(ambient,expected.ambientTimer);assert.deepEqual(random.snapshot(),expected.initial);
 const world=generateWorld(random,expected.chapter);
 assert.deepEqual(world.actions,expected.actions);assert.deepEqual(world.timers,expected.timers);
 assert.deepEqual(world.rooms.map(({index,path,sign})=>({index,path,sign})),expected.rooms);
 assert.deepEqual(world.glimpses,expected.glimpses);assert.equal(world.mapString,expected.mapString);
 assert.deepEqual(world.afterRooms,expected.afterRooms);assert.deepEqual(world.afterGeneration,expected.afterGeneration);
 assert.equal(random.rand(15600,30000),expected.matchTimer);assert.deepEqual(random.snapshot(),expected.afterStartup);
 const trace=random.trace.map(t=>[t.kind,t.from,t.to,t.before,t.state,t.value]);const hash=createHash('sha256').update(JSON.stringify(trace)).digest('hex');assert.equal(hash,expected.traceHash);
});
test('source sign eager calls and loop-bound re-evaluation',()=>{
 const r=new BlitzRandom(1);signText(1,r);assert.equal(r.calls,2);signText(0,r);assert.equal(r.calls,2);
 // Modulus seed enters the actual zero-state edge case; each call yields its lower bound.
 const z=new BlitzRandom(2147483647);assert.equal(signText(101,z),'!');assert.equal(z.calls,6); // choice, r6, r3, for bound, char, exit bound
});
test('inclusive DIM sentinel, scene identities, source parity and chapter starts',()=>{
 assert.equal(even(147),148);assert.equal(even(148),148);
 const w=generateWorld(new BlitzRandom(42));assert.equal(w.actions.length,211);assert.equal(w.rooms.length,168);assert.equal(w.rooms.filter(r=>r.sign!==null).length,166);
 assert.equal(w.actions[50],43);assert.equal(w.actions[92],45);assert.equal(w.actions[126],46);assert.equal(w.actions[127],25);assert.equal(w.actions[163],42);
 assert.equal(w.rooms.find(r=>r.index===126).path,'GFX/mapending.x');assert.equal(w.rooms.at(-1).index,200);assert.equal(w.rooms.at(-1).sign,'201');
 assert.deepEqual(w.rooms[1].position,[8,-2,-7]);assert.equal(w.rooms[1].yaw,180);
 const l=generateWorld(new BlitzRandom(42),'lower');assert.equal(l.firstFloor,49);assert.equal(l.timers[50],0);assert.ok(l.actions.slice(0,50).every(v=>v===0));assert.equal(l.competitiveEligible,false);
 const a=generateWorld(new BlitzRandom(42),'second');assert.equal(a.rooms.length,32);assert.equal(a.glimpses.length,0);assert.equal(a.mapString,'');assert.deepEqual(a.spawn,[.5,-280.4,-.5]);
});
test('RNG save/restore, bounded trace and explicit reseed separation',()=>{
 const a=new BlitzRandom(42);for(let i=0;i<17;i++)a.rand(100);const state=a.snapshot(),b=new BlitzRandom(1);b.restore(state);
 for(let i=0;i<100;i++)assert.equal(a.rand(-6.75,-1.75),b.rand(-6.75,-1.75));
 b.tracing=true;b.traceLimit=2;for(let i=0;i<8;i++)b.rand(700);assert.equal(b.trace.length,2);assert.equal(b.traceOverflow,6);
});
test('many seeds preserve generated connectivity anchors and map-string distinctions',()=>{
 for(let seed=1;seed<=300;seed++){const w=generateWorld(new BlitzRandom(seed));assert.equal(w.rooms.filter(r=>r.index<140).length,136);assert.equal(w.mapString.length,272);assert.ok(!w.rooms.some(r=>r.index>=136&&r.index<140));assert.equal(new Set(w.rooms.map(r=>r.index)).size,168);assert.ok(w.rooms.filter(r=>r.index<7).every((r,i)=>r.path===(i?'GFX/map.x':'GFX/map0.x')));}
 const r=new BlitzRandom(1),w=generateWorld(r,'upper','prefix');assert.ok(w.mapString.startsWith('prefix'));
});
test('all generated model paths and glimpse textures resolve in the prepared locale manifest',()=>{
 const m=JSON.parse(fs.readFileSync(new URL('../public/assets/manifest.json',import.meta.url)));
 for(const c of fixtures){const w=generateWorld(new BlitzRandom(c.seed),c.chapter);for(const room of w.rooms)for(const locale of ['en','ru'])assert.ok(m.models[m.aliases[room.path][locale]]);for(const g of w.glimpses)assert.ok(m.textures[m.aliases[`GFX/npc/glimpse${g.skin+1}.png`].en]);}
});
test('spatial broad phase agrees with full ordered triangle scanning',async()=>{
 const {CollisionWorld}=await import('../src/game/collision.ts');
 const triangles=[];for(let i=0;i<40;i++){const x=i*5;triangles.push([[x,-2,-2],[x,3,-2],[x,3,2]],[[x,-2,-2],[x,3,2],[x,-2,2]]);}
 const fast=new CollisionWorld(triangles),slow=new CollisionWorld(triangles);slow.cells.clear();slow.large=triangles.map((_,i)=>i);
 for(let i=0;i<100;i++){const p=[-2+i*1.7,0,0],d=[3,.1,.2];assert.deepEqual(fast.move(p,d),slow.move(p,d));}
});
test('integer and float RNG sequences match native C++ float bits for four edge seeds',()=>{
 const cases=JSON.parse(fs.readFileSync(new URL('./fixtures/block3-rng.json',import.meta.url))),v=new DataView(new ArrayBuffer(4));
 for(const c of cases){const r=new BlitzRandom(c.seed);for(const [kind,bits,state]of c.values){const n=kind===0?r.next():kind===1?r.rand(-3,7):r.rnd(-5,3);v.setFloat32(0,n,true);assert.equal(v.getUint32(0,true),bits);assert.equal(r.state,state);}}
});
