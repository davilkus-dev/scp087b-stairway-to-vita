import {test} from 'node:test';import assert from 'node:assert/strict';import fs from 'node:fs';
import {SimulationClock} from '../src/core/simulation-clock.ts';
import {Player} from '../src/game/player.ts';
import {CollisionWorld} from '../src/game/collision.ts';
import {localMove,roomPoint,bbInt,collisionRule,toRender} from '../src/game/math.ts';
import {parseGLB,accessor} from '../src/assets/glb.ts';
const close=(a,b,e=1e-5)=>assert.ok(Math.abs(a-b)<e,`${a} != ${b}`);
const plane=(a,b,c,d)=>[[a,b,c],[a,c,d]];
const ground=plane([-100,0,-100],[100,0,-100],[100,0,100],[-100,0,100]);
test('60Hz simulation is independent of display, catches up, drops suspension and resets',()=>{
 for(const hz of [30,60,120,144]){const c=new SimulationClock();let ticks=0;for(let i=0;i<=hz*10;i++)c.advance(i*1000/hz,()=>ticks++);assert.equal(ticks,600);c.advance(20000,()=>ticks++);assert.equal(ticks,600);c.reset();c.advance(30000,()=>ticks++);assert.equal(ticks,600);}
});
test('handedness, degree movement, integer boundaries and collision matrix',()=>{
 const d=localMove(-90,0,0,.02);close(d[0],.02);close(d[2],0);assert.deepEqual(roomPoint([1,-2,-.5],1),[7,-4,-6.5]);assert.deepEqual(toRender([1,2,-3]),[1,2,3]);
 assert.equal(bbInt(.5),0);assert.equal(bbInt(1.5),2);assert.equal(bbInt(-1.5),-2);assert.equal(bbInt(-1.6),-2);
 assert.deepEqual(collisionRule(6,1),[6,1,2,2]);assert.deepEqual(collisionRule(2,1),[2,1,2,2]);assert.equal(collisionRule(6,4),null);
});
test('original ordered keyboard movement: 60 ticks, diagonals and opposing keys',()=>{
 const empty=new CollisionWorld([]);
 for(const [actions,dx,dz]of [[{forward:1},1.2,0],[{back:1},-.96,0],[{left:1},0,.72],[{right:1},0,-.72],[{forward:1,left:1},1.2,.72],[{forward:1,back:1},.24,0]]){
  const p=new Player();p.position=[0,0,0];for(let i=0;i<60;i++)p.tick(actions,empty);close(p.position[0],dx);close(p.position[2],dz);
 }
});
test('gravity, ground contacts and ceiling',()=>{
 const w=new CollisionWorld(ground),p=new Player();p.position=[0,2,0];for(let i=0;i<100;i++)p.tick({},w);close(p.position[1],.72,1e-4);assert.ok(p.grounded);assert.equal(p.dropSpeed,0);
 const ceiling=new CollisionWorld(plane([-5,2,-5],[-5,2,5],[5,2,5],[5,2,-5]));const result=ceiling.move([0,0,0],[0,10,0]);close(result.position[1],1.28,1e-4);
});
test('continuous sweep blocks fast walls and preserves wall sliding',()=>{
 const wall=plane([1,-5,-10],[1,5,-10],[1,5,10],[1,-5,10]);const w=new CollisionWorld(wall);
 const hit=w.move([0,0,0],[100,0,2]);close(hit.position[0],.8,1e-4);close(hit.position[2],2,1e-4);assert.ok(hit.contacts.length);
 const corner=new CollisionWorld([...wall,...plane([-5,-5,1],[5,-5,1],[5,5,1],[-5,5,1])]);const r=corner.move([0,0,0],[10,0,10]);assert.ok(r.position[0]<.801&&r.position[2]<.801);
});
test('triangle edges and vertices have continuous collision',()=>{
 const w=new CollisionWorld([[[0,0,0],[0,3,0],[0,0,3]]],[1,1,1]);const r=w.move([-5,-.5,-.5],[10,0,0]);assert.ok(r.contacts.length);assert.ok(Number.isFinite(r.position[0]));
});
test('five-sample source look queue, sensitivity and pitch clamp',()=>{
 const p=new Player();p.look(10,0);close(p.yaw,-90.45);for(let i=0;i<4;i++)p.look(0,0);close(p.yaw,-92.25,2e-5);p.look(0,0);close(p.yaw,-92.25,2e-5);p.look(0,10000);assert.equal(p.pitch,70);p.resetLook();p.invertY=true;p.look(0,10000);assert.equal(p.pitch,-70);
});
const manifest=JSON.parse(fs.readFileSync(new URL('../public/assets/manifest.json',import.meta.url)));
export function roomTriangles(path,index){
 const item=manifest.models[manifest.aliases[path].en],b=fs.readFileSync(new URL('../public/'+item.url,import.meta.url));const s=parseGLB(b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength));const tris=[];
 for(const m of s.doc.meshes)for(const p of m.primitives){const pos=accessor(s,p.attributes.POSITION).data,idx=accessor(s,p.indices).data;for(let i=0;i<idx.length;i+=3)tris.push(idx.slice(i,i+3).map(j=>roomPoint([pos[j*3],pos[j*3+1],-pos[j*3+2]],index)));}
 return tris;
}
test('actual map0 GLB settles at original entry floor and has valid shared adjacent stairs',()=>{
 const tris=[];for(let i=0;i<=6;i++)tris.push(...roomTriangles(i===0?'GFX/map0.x':'GFX/map.x',i));const world=new CollisionWorld(tris),p=new Player();for(let i=0;i<100;i++)p.tick({},world);close(p.position[1],-1.28,1e-4);assert.ok(p.grounded);
 for(let i=0;i<100;i++)p.tick({forward:1},world);close(p.position[0],-.5,1e-4);assert.ok(p.grounded);
});
test('three-flight route crosses original even/odd room seams and stairs',()=>{
 const tris=Array.from({length:7},(_,i)=>roomTriangles(i?'GFX/map.x':'GFX/map0.x',i)).flat();const world=new CollisionWorld(tris),p=new Player();for(let i=0;i<100;i++)p.tick({},world);
 for(const [x,z,y]of [[7.5,-.5,-1.28],[7.5,-6.5,-3.28],[.5,-6.5,-3.28],[.5,-.5,-5.28],[7.5,-.5,-5.28],[7.5,-6.5,-7.28],[7.5,-.5,-5.28],[.5,-.5,-5.28],[.5,-6.5,-3.28],[7.5,-6.5,-3.28],[7.5,-.5,-1.28],[-2.5,-.5,-1.28]]){
  let steps=0;for(;steps<1500;steps++){const dx=x-p.position[0],dz=z-p.position[2],distance=Math.hypot(dx,dz);if(distance<.025)break;p.yaw=-Math.atan2(dx,dz)*180/Math.PI;p.tick({forward:Math.min(1,distance/.02)},world);}
  assert.ok(steps<1500,'Route blocked');close(p.position[1],y,2e-3);
 }
});
test('collision categories respect unregistered groups',()=>{
 const w=new CollisionWorld(ground);const p=w.move([0,2,0],[0,-10,0],0);close(p.position[1],-8);assert.equal(p.contacts.length,0);
});
test('movement + original look ordering is refresh independent with a tick-indexed input trace',()=>{
 const positions=[];for(const hz of [30,60,120,144]){const c=new SimulationClock(),p=new Player(),w=new CollisionWorld([]);p.position=[0,0,0];for(let i=0;i<=hz*3;i++)c.advance(i*1000/hz,t=>{p.tick(t<90?{forward:1,left:1}:{back:1},w);p.look(t===30?20:0,0);});positions.push(p.position);}
 for(const p of positions)assert.deepEqual(p,positions[0]);
});
test('frozen original Basic excerpts anchor the implemented constants and statement order',()=>{
 const source=JSON.parse(fs.readFileSync(new URL('./fixtures/block1-basic.json',import.meta.url)));
 const lines=source.excerpts.flatMap(e=>e.lines).join('\n');
 assert.match(lines,/ColliderXRadius# = 0\.2/);assert.match(lines,/ColliderYRadius# = 0\.72/);
 assert.match(lines,/0\.02\*speedMultiplier/);assert.match(lines,/-0\.016\*speedMultiplier/);assert.match(lines,/-0\.012\*speedMultiplier/);
 assert.ok(lines.indexOf('-0.016*speedMultiplier')<lines.indexOf('0.02*speedMultiplier'));
 assert.match(lines,/dropspeed# = dropspeed-0\.004/);assert.match(lines,/CreateTimer\(60\)/);
 assert.match(lines,/mouse_x_speed_5#/);assert.match(lines,/user_camera_pitch# > 70\.0/);
});
test('source-transliterated movement oracle agrees across a mixed 600-tick trace',()=>{
 // Independent imperative translation of the Basic movement statements, with
 // explicit single precision stores, and original mouse update after movement.
 const p=new Player(),world=new CollisionWorld([]);p.position=[0,0,0];let x=0,y=0,z=0,fall=0;
 for(let i=0;i<600;i++){
  const a={forward:Number(i%5<3),back:Number(i%7<2),left:Number(i%11<4),right:Number(i%13<3)};
  if(a.back)x=Math.fround(x-.016);if(a.forward)x=Math.fround(x+.02);
  if(a.left)z=Math.fround(z+.012);if(a.right)z=Math.fround(z-.012);
  fall=Math.fround(fall-.004);y=Math.fround(y+fall);p.tick(a,world);
  close(p.position[0],x,1e-6);close(p.position[1],y,.001);close(p.position[2],z,1e-6);
 }
});
test('runtime GLB positions match actual original X vertices after Z reflection',()=>{
 const fixture=JSON.parse(fs.readFileSync(new URL('./fixtures/block1-basic.json',import.meta.url)));
 const key=p=>p.map(v=>Math.fround(v).toFixed(5)).join(',');
 for(const [path,item]of Object.entries(fixture.originalMeshVertices)){
  const vertices=new Set();for(let i=0;i<item.positions.length;i+=3)vertices.add(key(item.positions.slice(i,i+3)));
  for(const tri of roomTriangles(path,0))for(const p of tri)assert.ok(vertices.has(key(p)),`${path}: ${p}`);
 }
});
