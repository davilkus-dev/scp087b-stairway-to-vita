import type {Player} from './player.ts';import type {Atmosphere} from './atmosphere.ts';
import {generateWorld,type GeneratedWorld} from './generation.ts';import type {ForcedEvent} from './events.ts';
// Literal RestartGame reset list. Stamina, overload, match/ambient timers, zoom,
// pitch, camera bob and MapString are deliberately retained where Basic retains them.
export function restartRun(player:Player,atmosphere:Atmosphere,previous:GeneratedWorld,forced?:ForcedEvent){
 const f=player.feel;player.dropSpeed=0;player.contacts=[];player.grounded=false;
 f.stepTimer=0;f.breathTimer=0;f.crouchTimer=0;f.isCrouched=false;f.killTimer=0;f.blurTimer=350;f.introTimer=150;
 atmosphere.fogNear=1;atmosphere.fogFar=6.3;atmosphere.gameStarted=false;atmosphere.musicTimer=100;atmosphere.musicGain=0;atmosphere.introTimer=150;atmosphere.deepMusic=false;atmosphere.ambient=atmosphere.brightness+34;
 const chapter=previous.sourceMode.area==='The Second'?'second':previous.sourceMode.sector==='Lower'?'lower':'upper';
 const world=generateWorld(atmosphere.random,chapter,previous.mapString,forced);
 // Area selection does not overwrite the hidden First-area sector preference.
 world.sourceMode.sector=previous.sourceMode.sector;
 const eligible=!forced&&previous.competitiveEligible&&previous.progress.eligible;
 world.competitiveEligible=eligible;world.progress.eligible=eligible;
 player.position=chapter==='upper'?[-2.5,-1.2,-.5]:chapter==='lower'?[7.7,-98.4,-13]:[.5,-280.4,-.5];player.yaw=-90;player.resetLook();
 if(chapter!=='upper'){atmosphere.gameStarted=true;atmosphere.deepMusic=true;}
 if(chapter==='second'){atmosphere.musicOn=true;atmosphere.musicTimer=0;atmosphere.ambient=atmosphere.brightness;}
 return world;
}
