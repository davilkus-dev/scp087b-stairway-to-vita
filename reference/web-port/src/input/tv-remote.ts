/** One-button-at-a-time remote: Up cycles stop/walk/sprint; Down stops.
 * Left/Right turn. Hold OK 600ms to enter/leave vertical-look mode; tap OK interacts.
 * In look mode Up/Down aim vertically and locomotion is stopped. */
export class TVRemote {
 speed=0;aim=false;private held=new Set<string>();private okAt:number|null=null;private toggled=false;
 key(code:string,down:boolean,now:number,repeat=false){if(down){if(!repeat&&!this.held.has(code)){if(code==='Enter'){this.okAt=now;this.toggled=false;}if(!this.aim&&code==='ArrowUp')this.speed=(this.speed+1)%3;if(!this.aim&&code==='ArrowDown')this.speed=0;}this.held.add(code);}else{this.held.delete(code);if(code==='Enter')this.okAt=null;}}
 sample(now:number){if(this.okAt!==null&&!this.toggled&&now-this.okAt>=600){this.aim=!this.aim;this.speed=0;this.toggled=true;}return {forward:this.aim?0:Number(this.speed>0),sprint:!this.aim&&this.speed===2,action:this.held.has('Enter')&&!this.toggled,x:Number(this.held.has('ArrowRight'))-Number(this.held.has('ArrowLeft')),y:this.aim?Number(this.held.has('ArrowDown'))-Number(this.held.has('ArrowUp')):0};}
 clear(){this.speed=0;this.held.clear();this.okAt=null;this.toggled=false;}
}
