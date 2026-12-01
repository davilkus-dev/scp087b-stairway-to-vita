import type {AudioSystem,StreamChannel} from './audio';
const LEVEL=.85;
/** Menu theme played through the block-decoding stream (no <audio> element). */
export class MenuMusic{
 private ch:StreamChannel|null=null;private want=false;private timer=0;
 constructor(private audio:AudioSystem,private url:()=>string){}
 set(on:boolean){
  this.want=on;clearTimeout(this.timer);
  if(on){
   if(this.ch&&!this.ch.stopped&&!this.ch.failed){this.ch.setVolume(LEVEL);return;}
   this.ch=null;
   this.timer=window.setTimeout(()=>{if(this.want&&!this.ch)this.ch=this.audio.stream(this.url(),{loop:true,volume:LEVEL,bus:'music'});},1200);
  }else if(this.ch){
   const c=this.ch;this.ch=null;let v=LEVEL;
   const fade=window.setInterval(()=>{v-=.08;if(v<=0){clearInterval(fade);c.stop();}else c.setVolume(v);},40);
  }
 }
}
