import {Player} from './player.ts';
import {Atmosphere} from './atmosphere.ts';
import {BlitzRandom} from './random.ts';
import {generateWorld,type Chapter} from './generation.ts';
import type {ForcedEvent} from './events.ts';
/** New launch, distinct from the deliberately partial native RestartGame reset. */
export function startRun(player:Player,atmosphere:Atmosphere,seed:number,chapter:Chapter,forced?:ForcedEvent,development=false){
 const random=atmosphere.random,initial=new BlitzRandom(seed);
 random.restore(initial.snapshot());random.trace=[];random.traceOverflow=0;random.scope='runtime';
 const hooks={beforeGravity:player.beforeGravity,beforeLanding:player.beforeLanding,afterLanding:player.afterLanding};
 const settings={sensitivity:player.sensitivity,invertY:player.invertY};
 const feel=player.feel;
 // Retain the feel object's identity: Atmosphere and event hooks reference it.
 const fresh=new Player(random);Object.assign(feel,fresh.feel);Object.assign(player,fresh,{feel,...hooks,...settings});
 const brightness=atmosphere.brightness;
 Object.assign(atmosphere,new Atmosphere(random,feel,true),{brightness,ambient:brightness+34});
 feel.afterSprint=()=>atmosphere.matchTick();
 const world=generateWorld(random,chapter,'',forced);
 if(development){world.competitiveEligible=false;world.progress.eligible=false;}
 atmosphere.initializeMatch();player.position=[...world.spawn];player.yaw=world.spawnYaw;player.resetCollision();
 if(chapter!=='upper'){atmosphere.gameStarted=true;atmosphere.deepMusic=true;}
 return world;
}
