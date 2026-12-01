/** Scheduler integration route, not a physical navigation or executable replay.
 * Uses normal generation and one shared RNG/runtime to credits; poses/LOS are
 * supplied waypoint fixtures. It never writes event arrays/timers or forces ACTs.
 */
import assert from 'node:assert/strict';import fs from 'node:fs';import {createHash} from 'node:crypto';
import {Player} from '../src/game/player.ts';import {Atmosphere} from '../src/game/atmosphere.ts';import {BlitzRandom} from '../src/game/random.ts';import {EventRuntime} from '../src/game/events.ts';import {startRun} from '../src/game/start-run.ts';import {entityDistance} from '../src/game/visibility.ts';
const manifest=JSON.parse(fs.readFileSync(new URL('../public/assets/manifest.json',import.meta.url)));
export function replayRoute(seed,chapter,locale){
 const random=new BlitzRandom(seed),player=new Player(random),a=new Atmosphere(random,player.feel,true),world=startRun(player,a,seed,chapter,undefined,true),e=new EventRuntime(world,player,a);
 const originalActions=[...world.actions],audio=[],milestones=[],visited=new Set();let held=false,steps=0,whiteLoops=0;
 e.channelPlaying=()=>true;e.inView=()=>true;e.visible=()=>false;e.primaryHeld=()=>held;
 e.interact=(target,threshold)=>held&&entityDistance(player.position,target.position)<threshold;
 function cues(){for(const command of e.audioCommands)if(command.kind==='sound'||command.kind==='music-replace'){const path=command.kind==='sound'?command.cue.path:command.path,id=manifest.aliases[path]?.[locale];assert.ok(manifest.audio[id],path+' '+locale);audio.push([steps,path,id]);}}
 function step(pos){if(pos)player.position=[...pos];a.preTick();player.feel.before({});e.update(player.floor);steps++;visited.add(player.floor);cues();assert.equal(player.feel.killTimer,0,`${seed}/${chapter} death at ${steps} floor ${player.floor}`);
  if(e.finale.phase==='white'){e.advancePresentation(620);whiteLoops++;cues();}
  a.postTick();assert.ok(steps<25000,'route stalled');
 }
 function until(predicate,limit=8000){for(let n=0;!predicate();n++){assert.ok(n<limit,`route timeout ${seed}/${chapter} t127=${world.timers[127]} t163=${world.timers[163]}`);step();}}
 function button(name){const o=e.resources.read(name);assert.ok(o,name);held=true;step([o.worldPosition[0],o.worldPosition[1]+.1,o.worldPosition[2]+.2]);held=false;}
 function corridor(from,to){for(let floor=from;floor<=to;floor++){step([100,.7-2*floor,100]);}}
 if(chapter!=='second'){
  if(chapter==='upper'){
   corridor(0,6);step([4,-13.3,-.5]);until(()=>world.timers[7]===0);assert.ok(a.gameStarted);milestones.push('LOCK');
   corridor(8,49);step([4,-99.3,-10]);assert.equal(world.timers[50],400);button('btn');until(()=>world.timers[50]===0);assert.equal(world.sourceMode.sector,'Lower');assert.ok(a.deepMusic);milestones.push('TRANSITION');
  }
  const big=world.actions.indexOf(31);step([100,.7-2*big,100]);button('btn3');step([100,.7-2*big,100]);until(()=>world.timers[big]===0);milestones.push('BIGSTAIRSROOM');
  corridor(51,91);step([5.4,-183.3,-8.5]);until(()=>world.timers[92]===1&&player.position[1]<-250);assert.equal(world.actions[126],46);milestones.push('ELEVATOR_START','ELEVATOR_END');
  step([2,-253.3,-.25]);until(()=>world.timers[127]===201);button('btn1');until(()=>world.timers[127]===300);button('btn2');until(()=>world.timers[127]===400);button('btn3');until(()=>world.timers[127]===500);button('btn4');until(()=>world.timers[127]>=600);
  // Source platform down/up cycle runs unskipped, including 1799→1801.
  step([7.5,-252,15.5]);until(()=>world.timers[127]===500);button('btn5');until(()=>world.sourceMode.area==='The Second');assert.equal(world.timers[127],0);assert.equal(e.checkpointIntent.area,'The Second');assert.equal(player.floor,140);milestones.push('ENDING','SECOND_AREA');
 }
 corridor(140,162);step([100,-325.3,100]);until(()=>world.timers[163]===100);button('btn1');until(()=>world.timers[163]===200);button('btn2');until(()=>world.timers[163]===300);step([0,-329,14]);assert.equal(world.timers[163],1001);until(()=>e.finale.phase==='credits');assert.equal(player.floor,200);assert.ok(player.feel.ending);milestones.push('ENDING_2','FINAL_SCENE');
 const rngBefore=random.snapshot();for(let n=0;e.finale.phase==='credits';n++){assert.ok(n<4000);e.advancePresentation(16);cues();}assert.deepEqual(random.snapshot(),rngBefore);assert.equal(world.timers[163],9261);assert.equal(e.completionIntent.completed,true);assert.equal(e.completionIntent.eligible,false);milestones.push('CREDITS','COMPLETED');
 assert.deepEqual(world.actions,originalActions,'route must not rewrite normal generation');
 const hash=value=>createHash('sha256').update(JSON.stringify(value)).digest('hex');
 return {seed,chapter,locale,schedulerUpdates:steps,whiteLoops,milestones,visitedFloorIndices:[...visited],rng:random.snapshot(),actionsHash:hash(world.actions),timersHash:hash(world.timers),audioCommands:audio.length,audioPathsHash:hash(audio.map(c=>c.slice(0,2))),localizedIntroAndEndingIds:['SFX/intro1.ogg','SFX/intro2.ogg','SFX/Radio/radioEnding.ogg'].map(path=>manifest.aliases[path][locale]),completionEligible:false};
}
if(process.argv[1]?.endsWith('singleplayer-route.mjs')){const rows=[];for(const seed of [42,1337,2026])for(const chapter of ['upper','lower','second'])for(const locale of ['en','ru']){const row=replayRoute(seed,chapter,locale);rows.push(row);console.log(JSON.stringify({seed,chapter,locale,steps:row.schedulerUpdates,rng:row.rng}));}fs.writeFileSync(new URL('../reports/block10-routes.json',import.meta.url),JSON.stringify({scope:'Continuous generated-world scheduler/waypoint integration, with explicit pose/LOS fixtures. Not a collision/input/native-executable full playthrough.',forcedEvents:false,timerWrites:false,rows},null,2)+'\n');}
