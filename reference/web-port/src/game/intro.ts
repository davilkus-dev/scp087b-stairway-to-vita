import type {Chapter} from './generation.ts';
export type IntroPhase='ready'|'ready-delay'|'black-before'|'reverse'|'voice1'|'forward'|'black-after'|'voice2'|'play';
/** Literal game.bb 747–798 Delay clocks. No gameplay/RNG runs in these loops. */
export class IntroSequence {
 phase:IntroPhase='ready';image=0;private elapsed=0;private index=0;
 private playVoice:(path:string)=>void=()=>{};private skip=false;
 get blocking(){return this.phase!=='play';}
 confirm(chapter:Chapter,skip:boolean,playVoice:(path:string)=>void){
  if(this.phase!=='ready')return false;
  this.playVoice=playVoice;this.elapsed=0;this.index=0;this.image=0;
  this.skip=chapter!=='upper'||skip;this.phase='ready-delay';return true;
 }
 advance(milliseconds:number,voicePlaying:()=>boolean){
  if(!Number.isFinite(milliseconds)||milliseconds<0)throw Error('Invalid intro time');
  if(this.phase==='ready'||this.phase==='play')return;
  this.elapsed+=milliseconds;
  while(true){
   const phase:IntroPhase=this.phase;
   const delay=phase==='black-before'?1500:phase==='reverse'?70:phase==='forward'?80:phase==='black-after'?200:30;
   if(this.elapsed+1e-7<delay)return;
   this.elapsed-=delay;
   if(phase==='ready-delay'){this.phase=this.skip?'play':'black-before';}
   else if(phase==='black-before'){this.phase='reverse';this.index=0;this.image=5;}
   else if(phase==='reverse'){
    if(++this.index<5)this.image=5-this.index;
    else{this.phase='voice1';this.playVoice('SFX/intro1.ogg');}
   }else if(phase==='voice1'){
    if(voicePlaying()){this.elapsed%=30;return;}
    this.phase='forward';this.index=0;this.image=1;
   }else if(phase==='forward'){
    if(++this.index<5)this.image=this.index+1;
    else{this.phase='black-after';this.image=0;}
   }else if(phase==='black-after'){this.phase='voice2';this.playVoice('SFX/intro2.ogg');this.elapsed=0;return;}
   else if(phase==='voice2'){
    if(voicePlaying()){this.elapsed%=30;return;}
    this.phase='play';this.elapsed=0;return;
   }
   // Every DrawImage/Flip precedes its own Delay in Basic. A slow browser frame
   // must not catch up through unseen images or spend time before PlaySound.
   this.elapsed=0;return;
  }
 }
 /** Web addition: ends the intro exactly where its natural end would leave it. */
 skipNow(){if(this.phase==='ready'||this.phase==='play')return false;this.phase='play';this.image=0;this.elapsed=0;this.index=0;return true;}
 reset(){this.phase='ready';this.image=0;this.elapsed=0;this.index=0;}
}
