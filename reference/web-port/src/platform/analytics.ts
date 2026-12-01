import {progressOrdinal} from './state.ts';
import type {PlatformServices} from './services.ts';
/** Aggregate counters only: never captures keys, mouse paths, names, account IDs or IPs. */
export class RunAnalytics {
 running=false;eligible=false;dead=false;elapsed=0;lastFloor=-1;visited=new Set<number>();seenEvents=new Set<string>();private position:number[]|null=null;lastMode='';lastCause='unknown';private sample=0;
 constructor(readonly services:PlatformServices){}
 start(eligible:boolean){this.running=true;this.eligible=eligible;this.dead=false;this.elapsed=0;this.lastFloor=-1;this.visited.clear();this.seenEvents.clear();this.lastCause='unknown';this.position=null;this.services.count('runs');if(eligible)this.services.count('eligibleRuns');}
 tick(ms:number,player:any,world:any,mode:string){if(!this.running)return;this.elapsed+=ms;const s=this.services;s.count('activeMs',ms);s.count(`input_${mode}_ms`,ms);if(mode!==this.lastMode){s.count('inputSwitches');this.lastMode=mode;}
  if(this.position){const distance=Math.hypot(...player.position.map((n:number,i:number)=>n-this.position![i]));if(distance<3)s.count('distanceUnitsMilli',distance*1000);else s.count('scriptedRelocations');}this.position=[...player.position];
  if(player.feel.speed>1)s.count('sprintMs',ms);if(player.feel.stamina<30)s.count('lowStaminaMs',ms);if(!player.grounded)s.count('airborneMs',ms);
  const steps=player.feel.sounds.filter((c:any)=>/^SFX\/Player\/(run|step)\d/.test(c.path)).length;s.count('steps',steps);if(this.eligible&&world.competitiveEligible&&world.progress.eligible)s.count('eligibleSteps',steps);
  const floor=player.floor;if(floor!==this.lastFloor){this.lastFloor=floor;s.count('floorChanges');if(floor>=0&&floor<200&&!this.visited.has(floor)){this.visited.add(floor);s.count('uniqueFloorVisits');}const ordinal=progressOrdinal(floor,world.sourceMode.area==='The Second'?'second':world.chapter);if(this.eligible&&world.competitiveEligible&&world.progress.eligible&&ordinal!==null)s.recordProgress(ordinal);}
  if(player.feel.killTimer>0&&!this.dead){this.dead=true;s.count('deaths');s.count('deathTimeMs',this.elapsed);s.count(`death_${this.lastCause}`);const seconds=this.elapsed/1000;s.count(seconds<30?'death_under30s':seconds<120?'death_30to120s':seconds<600?'death_2to10m':'death_over10m');if(floor>=0&&floor<200)s.count(`deathBand_${Math.floor(floor/20)*20}`);void s.flush();void s.submitScores();}
  if(++this.sample>=1500){this.sample=0;void s.flush();void s.syncBanner();}
 }
 event(id:number,killed:boolean,skin?:string,floor=0){const key=`${floor}:${id}`;if(!this.seenEvents.has(key)){this.seenEvents.add(key);this.services.count(`event_${id}`);}if(killed){this.lastCause=`event_${id}`;if(skin)this.services.count(`killerSkin_${skin}`);}}
 finish(completed=false){if(!this.running)return;if(!completed&&!this.dead)this.services.count('abandonedRuns');this.running=false;void this.services.flush();void this.services.submitScores();}
}
