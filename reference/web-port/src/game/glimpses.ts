import type {GlimpseRecord} from './generation.ts';
import {bbInt,f32} from './math.ts';
import type {BlitzRandom} from './random.ts';
import type {SoundCue} from './player-feel.ts';
import {entityDistance,type QueryCamera,type Visibility} from './visibility.ts';
export type LiveGlimpse=GlimpseRecord&{alive:boolean;id:number};
export class Glimpses {
 items:LiveGlimpse[];sounds:SoundCue[]=[];
 private random:BlitzRandom;
 constructor(records:GlimpseRecord[],random:BlitzRandom){this.random=random;this.items=records.map((g,id)=>({...g,position:[...g.position],alive:true,id}));}
 update(playerFloor:number,playerPosition:number[],camera:QueryCamera,queries:Visibility){
  this.sounds=[];
  for(const g of this.items){if(!g.alive)continue;const floor=bbInt((-g.position[1]-.5)/2);
   if(playerFloor-1>floor){g.alive=false;continue;}
   if(playerFloor+1>=floor){
    const distance=entityDistance([g.position[0],playerPosition[1],g.position[2]],playerPosition),roll=this.random.rand(0,15),target={position:g.position,id:g},dest={position:camera.eye,id:'camera'};
    // Basic AND/OR have equal precedence, left association, and eager operands.
    if((distance<f32(2.4)||(distance<f32(2.65)&&roll===1))&&queries.entityVisible(target,dest)){
     const visible=queries.entityVisible(target,dest),inView=queries.entityInView(target,camera),soundRoll=this.random.rand(0,2);
     if(visible&&inView&&soundRoll===1)this.sounds.push({path:'SFX/Monsters/no.ogg',position:[...g.position]});
     g.alive=false;
    }
   }
  }
 }
 reset(){for(const g of this.items)g.alive=false;this.sounds=[];}
}
