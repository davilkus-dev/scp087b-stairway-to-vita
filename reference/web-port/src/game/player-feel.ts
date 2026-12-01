import {f32} from './math.ts';
import {BlitzRandom} from './random.ts';
export type Actions=Partial<Record<'forward'|'back'|'left'|'right'|'sprint'|'keyboardW'|'keyboardUp',number>>;
export type SoundCue={path:string;position?:number[];volume?:number;scale?:number;follow?:()=>number[]};
export class PlayerFeel {
 stamina=230;overload=0;staminaTimer=0;crouchTimer=0;blurTimer=0;fogTimer=0;zoomTimer=0;zoom=1;
 speedLimit=1;speed=1;moveShift=false;stepTimer=0;breathTimer=0;
 shake=0;shakeZ=1;shakeDirection=1;shakeX=0;up=0;side=0;
 ending=false;canMove=true;isCrouched=false;chatOpened=false;afk=false;killTimer=0;introTimer=150;
 act=0;visibilityTimer=0;solo=true;classD=true;sounds:SoundCue[]=[];
 afterSprint=()=>{};
 readonly random:BlitzRandom;
 constructor(random=new BlitzRandom(1)){this.random=random;}
 get movable(){return !this.killTimer&&!this.crouchTimer&&!this.isCrouched&&this.canMove&&!this.chatOpened&&!this.afk;}
 before(a:Actions){
  this.sounds=[];this.speed=f32(this.speedLimit);this.moveShift=false;
  const b=Number(Boolean(a.back)),f=Number(Boolean(a.forward)),l=Number(Boolean(a.left)),r=Number(Boolean(a.right));
  // Blitz AND/OR/XOR share precedence and associate left-to-right.
  if(a.sprint&&(((b^f)|l)^r)){
   if(this.staminaTimer===0){this.speed=f32(this.speed*1.7);this.moveShift=true;this.stamina=f32(this.stamina-1);this.crouchTimer=0;}
   if(!this.solo&&this.stamina<0){this.speed=1;this.stamina=0;}
   if(this.visibilityTimer>0){if(this.act===4)this.speed=1;if([11,47,23].includes(this.act))this.speed=3;}
  }
  if(this.solo){
   if(this.stamina<=0&&this.staminaTimer===0){this.overload=f32(this.overload+1);this.blurTimer=f32(this.blurTimer+2);if(!a.sprint||this.overload>=140)this.staminaTimer++;}
   if(this.staminaTimer>0){
    const state=Math.min(this.staminaTimer*.01,1),overload=this.overload*.005;
    this.speed=f32(this.speed-.2*state-overload);this.staminaTimer++;
    if(this.staminaTimer>=370+this.overload){this.staminaTimer=0;this.overload=f32(Math.max(this.overload-50,0));}
    if(this.staminaTimer===0&&this.overload>0)this.staminaTimer=1;
    if(this.staminaTimer===30)this.sounds.push({path:'SFX/Player/breath0.ogg'});
    if(this.speed<.5){this.speed=0;this.blurTimer=f32(this.blurTimer+.5);this.crouchTimer=Math.min(30,this.crouchTimer+1);}
    else if(this.crouchTimer>0)this.crouchTimer--;
   }
  }else if(this.visibilityTimer<0&&!this.classD)this.speed=2;
  if(this.act===21&&this.visibilityTimer>0)this.speed=.5;
  this.afterSprint();
  this.stamina=f32(Math.min(this.stamina+.35,230));this.overload=f32(Math.max(0,this.overload-.15));
 }
 motion(a:Actions,dropSpeed:number,position:number[]){
  const w=a.keyboardW??Number(Boolean(a.forward)),up=a.keyboardUp??0;
  const forwardClause=(Number(Boolean(a.back))^Number(Boolean(up)))|Number(Boolean(w));
  const moving=((forwardClause|(Number(Boolean(a.left))^Number(Boolean(a.right))))!==0&&this.speed>0)||this.ending;
  if(!moving)return;
  if(this.ending)this.speed=.25;
  if(this.staminaTimer===0&&((this.stamina<60&&this.speed>1)||this.stamina<25)){
   const roll=this.random.rand(7); // Basic AND evaluates both operands, even with breathTimer > 0.
   if(this.breathTimer===0&&roll===1){this.sounds.push({path:`SFX/Player/breath${this.random.rand(1,3)}.ogg`});this.breathTimer=53;}
  }
  this.shake=f32(this.shake+this.speed/2);
  if(this.shakeZ>=1)this.shakeDirection=-1;if(this.shakeZ<=-1)this.shakeDirection=1;
  this.shakeZ=f32(this.shakeZ+this.shakeDirection*this.speed/20);
  if(this.shake>=10){this.shake=-10;if(dropSpeed>-.01&&this.stepTimer===0)this.footstep(position);}
  this.up=f32(Math.max(-.005,Math.min(.095,this.up+(this.shake<0?-.005:.005))));
  this.shakeX=f32(this.shakeX+.5);if(this.shakeX===20)this.shakeX=-20;
  this.side=f32(this.side+(this.shakeX<0?-.002:.002)+(this.ending?(this.shakeX<0?.001:-.001):0));
 }
 footstep(position:number[]){this.sounds.push({path:`SFX/Player/${this.speed>1?'run':'step'}${this.random.rand(0,7)+1}.ogg`,position:[...position],volume:.6,scale:1});}
 landing(grounded:boolean,drop:number,position:number[]){
  if(grounded&&drop<-.01&&this.stepTimer===0&&this.introTimer===0){this.footstep(position);this.stepTimer=this.speed>1?15:this.speed<.9?28:24;}
  this.stepTimer=Math.max(0,this.stepTimer-1);this.breathTimer=Math.max(0,this.breathTimer-1);
 }
 updateZoom(){this.zoomTimer=f32(Math.max(this.zoomTimer+.1+40/Math.max(200,Math.abs(this.zoomTimer)),-400));if(this.zoomTimer>=400)this.zoomTimer=-400;this.zoom=1+Math.abs(this.zoomTimer/3000);}
}
