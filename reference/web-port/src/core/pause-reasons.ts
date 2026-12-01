export type PauseReason='user'|'hidden'|'platform'|'focus'|'pointer-lock'|'context';
/** Each owner releases only its own reason. A platform resume cannot close ESC. */
export class PauseReasons {
 private values=new Set<PauseReason>();
 set(reason:PauseReason,value:boolean){if(value)this.values.add(reason);else this.values.delete(reason);}
 has(reason:PauseReason){return this.values.has(reason);}
 get paused(){return this.values.size>0;}
 get reasons(){return [...this.values];}
}
export function sourcePauseAllowed(killTimer:number,gameStarted:boolean,floorTimer:number,nestedLoop:boolean){
 return killTimer===0&&!nestedLoop&&!(floorTimer>1&&gameStarted);
}
export class PausePrompt {
 timer=0;private down=false;private elapsed=0;
 open(){this.timer=100;this.elapsed=0;}
 deny(){this.timer=150;}
 close(){this.timer=0;this.elapsed=0;}
 advance(ms:number){this.elapsed+=ms;while(this.elapsed>=20){this.elapsed-=20;if(this.timer>200)this.down=true;else if(this.timer<100)this.down=false;this.timer+=this.down?-1:1;}}
 gameplayTick(){this.timer=Math.max(0,this.timer-1);}
}
