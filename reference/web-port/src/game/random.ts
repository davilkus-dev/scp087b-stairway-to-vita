import {bbInt} from './math.ts';
export type RandomCall={call:number;kind:string;from:number;to:number;before:number;state:number;value:number;scope:string};
export class BlitzRandom {
 state:number;calls=0;tracing=false;trace:RandomCall[]=[];scope='runtime';traceLimit=20000;traceOverflow=0;
 constructor(seed:number){this.state=(seed&0x7fffffff)||1;}
 private step(){this.state=48271*(this.state%44488)-3399*Math.trunc(this.state/44488);if(this.state<0)this.state+=2147483647;this.calls++;return ((this.state&65535)+.5)/65536;}
 private record(kind:string,from:number,to:number,before:number,value:number){if(this.tracing){if(this.trace.length<this.traceLimit)this.trace.push({call:this.calls,kind,from,to,before,state:this.state,value,scope:this.scope});else this.traceOverflow++;}return value;}
 next(){const before=this.state;return this.record('next',0,1,before,this.step());}
 rand(from:number,to=1){from=bbInt(from);to=bbInt(to);const before=this.state,lo=Math.min(from,to),hi=Math.max(from,to);const value=Math.trunc(Math.fround(this.step()*(hi-lo+1)))+lo;return this.record('rand',from,to,before,value);}
 rnd(from:number,to=0){const before=this.state;return this.record('rnd',from,to,before,Math.fround(Math.fround(this.step()*(to-from))+from));}
 snapshot(){return {state:this.state,calls:this.calls};}
 restore(snapshot:{state:number,calls:number}){if(!Number.isInteger(snapshot.state)||snapshot.state<0||snapshot.state>2147483647||!Number.isSafeInteger(snapshot.calls)||snapshot.calls<0)throw Error('Invalid RNG snapshot');this.state=snapshot.state;this.calls=snapshot.calls;}
}
