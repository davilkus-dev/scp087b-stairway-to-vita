import {f32} from './math.ts';
import {BlitzRandom} from './random.ts';
import type {PlayerFeel,SoundCue} from './player-feel.ts';
export class Atmosphere {
 fogColor=[0,0,0];cameraFar=10;
 brightness=80;ambient=114;fogNear=1;fogFar=6.3;introTimer=150;gameStarted=false;deepMusic=false;musicOn=true;musicTimer=100;musicGain=0;
 ambientTimer:number;matchTimer:number;feedbackPower=.4;nextFeedbackPower=.4;sounds:SoundCue[]=[];
 soundEmitter=[0,0,0];
 private feel:PlayerFeel;
 readonly random:BlitzRandom;
 constructor(random:BlitzRandom,feel:PlayerFeel,deferMatch=false){this.random=random;this.feel=feel;this.ambientTimer=random.rand(500,2000);this.matchTimer=deferMatch?0:random.rand(15600,30000);feel.afterSprint=()=>this.matchTick();}
 initializeMatch(){this.matchTimer=this.random.rand(15600,30000);}
 preTick(){
  this.sounds=[];
  if(this.introTimer>0){if(this.introTimer===100)this.sounds.push({path:'SFX/Events/match.ogg'});
   if(this.introTimer<=80){const t=(81-this.introTimer)/80;this.ambient=t*this.brightness+Math.max(0,t*24);this.fogNear=t;this.fogFar=t*(this.gameStarted?2.8:6);}
   else{this.ambient=0;this.fogNear=.1;this.fogFar=.1;}
   this.introTimer--;
  }
  this.feel.introTimer=this.introTimer;
  if(this.musicTimer>0){this.musicTimer=Math.max(this.musicTimer-1,0);this.musicGain=1-this.musicTimer/100;}
  if(this.feel.fogTimer>0){this.feel.fogTimer=f32(this.feel.fogTimer-.4);this.fogNear=1;this.fogFar=2.8+this.feel.fogTimer/100;}
  this.feedbackPower=this.nextFeedbackPower;
 }
 matchTick(){
  this.matchTimer--;
  if(this.matchTimer<=0){this.feedbackPower=.95;
   if(this.matchTimer===-100){this.ambient=0;this.sounds.push({path:'SFX/Events/fireout.ogg'});this.feel.blurTimer=200;}
   if(this.matchTimer===-290)this.sounds.push({path:'SFX/Events/match.ogg'});
   if(this.matchTimer===-340){this.ambient=this.brightness;this.matchTimer=this.random.rand(26000,60000);}
  }
 }
 ambientTick(position:number[]){
  if(this.gameStarted&&this.ambientTimer===0){
   this.ambientTimer=this.random.rand(400,1000);
   const emitter=[position[0]+this.random.rand(-1,1),position[1]+this.random.rand(-1,-5),position[2]+this.random.rand(-1,1)];
   this.soundEmitter=emitter;
   this.sounds.push({path:`SFX/Ambients/ambient${this.random.rand(1,30)+1}.ogg`,position:emitter,scale:.1});
  }
  if(this.gameStarted)this.ambientTimer=Math.max(this.ambientTimer-1,0);
 }
 postTick(){
  const f=this.feel;
  if(f.killTimer>0)this.nextFeedbackPower=.93+f.killTimer/5000;
  else if(!this.gameStarted){this.nextFeedbackPower=f.blurTimer===0?.4:.7+f.blurTimer/1000;f.blurTimer=Math.max(f.blurTimer-1,0);}
  else{f.blurTimer=Math.max(f.blurTimer-1,0);this.nextFeedbackPower=f.blurTimer>0?.7+f.blurTimer/1000:.4;}
 }
 get musicPath(){return !this.gameStarted?'SFX/Music/The Beginning.ogg':!this.deepMusic?'SFX/Music/Gathering Darkness.ogg':'SFX/Music/Deep Hell.ogg';}
 musicForFloor(floor:number){return this.gameStarted&&this.deepMusic&&floor>139?'SFX/Music/Ice Demon.ogg':this.musicPath;}
}
