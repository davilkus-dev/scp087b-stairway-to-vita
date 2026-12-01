import type {Player} from './player.ts';
import type {Atmosphere} from './atmosphere.ts';
import type {CameraPose} from './camera-frame.ts';
import {point,rotation} from './transform.ts';
import type {SoundCue} from './player-feel.ts';
import {f32} from './math.ts';
export class DeathSequence {
 camera:CameraPose|null=null;rgb:number[]|null=null;channelGain:number|null=null;sounds:SoundCue[]=[];retryReady=false;blink=0;private blinkDown=false;private blinkElapsed=0;
 checkFall(player:Player){if(!player.feel.solo&&!player.feel.classD)return;if(f32(player.dropSpeed)<f32(-.18)){player.feel.killTimer=Math.max(1,player.feel.killTimer);player.dropSpeed=0;}if(player.grounded&&f32(player.dropSpeed)<f32(-.11))player.feel.killTimer=Math.max(1,player.feel.killTimer);}
 update(player:Player,atmosphere:Atmosphere,previousCamera:CameraPose){
  this.sounds=[];const f=player.feel;if(f.killTimer<=0)return;
  if(f.killTimer===1)this.sounds.push({path:'SFX/death.ogg'});
  f.killTimer++;const timer=f.killTimer;this.rgb=[255-timer,100-timer,100-timer];
  if(timer<90){const offset=point(rotation(previousCamera.pitch,previousCamera.yaw,previousCamera.roll),[f.side,f.up,0],0);
   this.camera={eye:player.position.map((v,i)=>v+offset[i]+(i===1?.85-timer/100:0)),yaw:previousCamera.yaw,pitch:-timer,roll:-timer/2};this.channelGain=1-(timer+1)/90;atmosphere.musicGain=this.channelGain;
  }
  if(timer>90){this.rgb=[150-timer,0,0];if(timer>150){this.rgb=[0,0,0];if(timer>240)this.retryReady=true;}}
 }
 advancePrompt(milliseconds:number){if(!this.retryReady)return;this.blinkElapsed+=milliseconds;
  while(this.blinkElapsed>=20){this.blinkElapsed-=20;if(this.blink>200)this.blinkDown=true;else if(this.blink<100)this.blinkDown=false;this.blink+=this.blinkDown?-1:1;}}
 reset(){this.camera=null;this.rgb=null;this.channelGain=null;this.sounds=[];this.retryReady=false;this.blink=0;this.blinkDown=false;this.blinkElapsed=0;}
}
