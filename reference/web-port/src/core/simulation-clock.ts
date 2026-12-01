export class SimulationClock {
  step=1000/60; last:number|null=null; accumulator=0; ticks=0; droppedMilliseconds=0;
  reset(){this.last=null;this.accumulator=0;}
  advance(now:number, tick:(index:number)=>void|boolean){
    if(this.last===null){this.last=now;return 0;}
    const elapsed=Math.max(0,now-this.last);this.last=now;
    // A suspended tab never replays minutes of stale input.
    if(elapsed>250){this.droppedMilliseconds+=elapsed;this.accumulator=0;return 0;}
    this.accumulator+=elapsed;let count=0;
    while(this.accumulator+1e-7>=this.step&&count<8){const proceed=tick(this.ticks++);this.accumulator-=this.step;count++;if(proceed===false){this.accumulator=0;break;}}
    if(this.accumulator>=this.step){this.droppedMilliseconds+=this.accumulator;this.accumulator=0;}
    return count;
  }
}
