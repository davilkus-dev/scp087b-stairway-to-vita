// Source's nested Delay loops use active wall time, independently of the 60 Hz game.
export class FinaleClock {
 phase:'play'|'white'|'credits'|'complete'='play';floor=-1;elapsed=0;creditTick=5500;view:'world'|'white'|'black'|'logo'|'credit'='world';text='';alpha=0;
 private resume:(()=>void)|null=null;private cue:((path:string)=>void)|null=null;private finish:(()=>void)|null=null;
 get blocking(){return this.phase!=='play';}
 white(floor:number,resume:()=>void){this.phase='white';this.floor=floor;this.elapsed=0;this.view='world';this.resume=resume;}
 credits(floor:number,cue:(path:string)=>void,finish:()=>void){this.phase='credits';this.floor=floor;this.elapsed=0;this.creditTick=5500;this.cue=cue;this.finish=finish;this.creditFrame();}
 private creditFrame(){const t=this.creditTick;
  const cues:Record<number,string>={5500:'SFX/Events/bellEnding.ogg',5620:'SFX/Events/lightsOn.ogg',5650:'SFX/Music/Ending.ogg',5720:'SFX/Radio/radioEnding.ogg'};if(cues[t])this.cue?.(cues[t]);
  if(t<5620)this.view='world';if([5620,5640,5650,8225,8247].includes(t))this.view='logo';if([5625,5647,8220,8240,8250].includes(t))this.view='black';
  if(t>8400&&t<8800){this.view='credit';this.text='Created by JackFastGame';this.alpha=(t<8600?t-8400:8800-t)/255;}
  if(t>8800&&t<9200){this.view='credit';this.text='Thank you for playing';this.alpha=(t<9000?t-8800:9200-t)/255;}
 }
 advance(milliseconds:number){if(!Number.isFinite(milliseconds)||milliseconds<0)throw Error('Invalid presentation time');this.elapsed+=milliseconds;
  if(this.phase==='white'&&this.elapsed>=620){this.elapsed=0;this.phase='play';this.view='world';const resume=this.resume;this.resume=null;resume?.();}
  else if(this.phase==='credits')while(this.elapsed>=16&&this.phase==='credits'){this.elapsed-=16;if(this.creditTick===9260){this.creditTick++;this.phase='complete';this.view='black';this.finish?.();break;}this.creditTick++;this.creditFrame();}
 }
 reset(){this.phase='play';this.floor=-1;this.elapsed=0;this.creditTick=5500;this.view='world';this.text='';this.alpha=0;this.resume=null;this.cue=null;this.finish=null;}
}
