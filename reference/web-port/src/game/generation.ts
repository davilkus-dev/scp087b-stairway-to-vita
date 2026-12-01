import {BlitzRandom} from './random.ts';
import {bbInt,roomPoint} from './math.ts';
export type Chapter='upper'|'lower'|'second';
export const GENERATOR_VERSION='extended-4.1-source-v1';
export type RoomRecord={index:number;path:string;code:string;eventIndex:number|null;position:number[];yaw:number;sign:string|null;signPosition:number[]|null};
export type GlimpseRecord={floor:number;position:number[];skin:number};
export const ACT={STEPS:1,LIGHTS:2,FLASH:3,WALK:4,KALLE:6,BREATH:7,PROCEED:8,TRAP:9,173:11,CELL:12,LOCK:13,RADIO2:15,RADIO3:16,RADIO4:17,TRICK1:18,TRICK2:19,ROAR:20,DARKNESS:21,WAIT:22,BEHIND:23,CHARGE173:24,ENDING:25,LIGHT:26,ELEVATOR:27,BLUR:28,BROKENROOM:29,'173_2':30,BIGSTAIRSROOM:31,MAZE:32,NOTHING:33,RUN:34,RUN_2:35,RUN_3:36,RUN_4:37,ILLUSIONS:38,ILLUSIONS_2:39,HALLWAYTRAP:40,TRICK3:41,ENDING_2:42,TRANSITION:43,ATTENTION:44,ELEVATOR_START:45,ELEVATOR_END:46,FLASH_2:47,CELL_2:48,CORNER_TRAP:49,MENTAL_TRAP:50,TURNAROUND:51,UNKNOWN:52,SPIDER:53,SUDDEN_ATTACK:54,GORIGHT:55,RANDOM_SOUND:56} as const;
export const even=(n:number)=>n%2===0?n:n+1;
export function signText(index:number,rng:BlitzRandom){
 if(index===0||index===140)return null;
 rng.scope=`sign:${index}`;
 let text=String(index+1);
 if(index>40){const choice=rng.rand(700);switch(choice){case 1:text='!';break;case 2:text=String(rng.rand(1200,2400));break;case 3:text='662';break;case 4:text='LEFT';break;case 5:text='D AT ';break;case 6:text='stop';break;case 7:text='CA T ON';break;case 8:text='pro l m';break;case 9:text='b hin  y  ';break;case 10:text=' ';break;case 11:text='ifrfk';break;}}
 // Basic boolean operators are eager. Both calls occur even on early floors.
 const r6=rng.rand(6),r3=rng.rand(3);
 if((index>70&&r6===1)||(index>100&&r3===1)){
  text='';for(let n=1;n<=rng.rand(4);n++)text+=String.fromCharCode(rng.rand(33,122));
 }
 return text;
}
export function generateWorld(rng:BlitzRandom,chapter:Chapter='upper',mapStringPrefix='',forced?:{id:number;floor:number;timer:number}){
 if(!['upper','lower','second'].includes(chapter))throw Error('Invalid chapter');
 // DIM FloorActions(210) is inclusive: 211 entries, with 210 as a sentinel.
 const actions:number[]=new Array(211).fill(0),timers:number[]=new Array(211).fill(0),rooms:RoomRecord[]=[],glimpses:GlimpseRecord[]=[];
 let mapString=mapStringPrefix,temp=0;
 const assign=(i:number,act:number,timer=1)=>{actions[i]=act;timers[i]=timer;};
 rng.scope='events:upper';
 assign(1,8);temp=rng.rand(3,4);assign(temp,15,rng.rand(150));temp=rng.rand(5,6);assign(temp,16,rng.rand(150));assign(7,13);
 if(rng.rand(6)===1){temp=rng.rand(8,9);assign(temp,17,rng.rand(150));}
 if(rng.rand(5)===1)assign(rng.rand(10,11),7);
 if(rng.rand(5)===1)assign(rng.rand(12,13),1);
 assign(rng.rand(15,50),26);
 if(rng.rand(10)<10){temp=rng.rand(8,14);assign(temp,3,rng.rand(1,3));}
 assign(rng.rand(14,19),2);
 switch(rng.rand(4)){case 1:assign(rng.rand(20,23),18);break;case 2:assign(rng.rand(20,23),19);break;}
 if(rng.rand(5)===1)assign(rng.rand(20,24),12);
 if(rng.rand(7)<7){temp=rng.rand(25,30);assign(temp,34+rng.rand(0,3));}
 assign(rng.rand(31,35),11);assign(rng.rand(37,42),22);
 if(rng.rand(3)===1)assign(rng.rand(46,52),3);else assign(rng.rand(46,52),23);
 temp=rng.rand(43,47);assign(temp,34+rng.rand(0,3));
 rng.scope='events:lower';
 if(rng.rand(0,100)<30)assign(rng.rand(26,45)*2,53);
 if(rng.rand(0,100)<30)assign(rng.rand(26,45)*2,52);
 if(rng.rand(0,100)<50)assign(rng.rand(40,90),49);
 if(rng.rand(0,100)<50)assign(rng.rand(40,90),50);
 if(rng.rand(0,100)<40)assign(rng.rand(40,90),48);
 if(rng.rand(0,100)<30)assign(rng.rand(52,90),44);
 if(rng.rand(0,100)<15)assign(rng.rand(52,90),51);
 assign(rng.rand(52,90),56);assign(rng.rand(52,90),24);temp=rng.rand(52,90);assign(temp,34+rng.rand(0,3));assign(rng.rand(52,90),20);assign(rng.rand(52,90),3);
 if(rng.rand(0,100)<40)assign(rng.rand(26,45)*2,29);
 if(rng.rand(0,100)<50)assign(rng.rand(26,45)*2,55);
 if(rng.rand(0,100)<70)assign(rng.rand(52,90),54);
 if(rng.rand(0,100)<90)assign(rng.rand(52,90),32);
 if(rng.rand(0,100)<80)assign(rng.rand(52,90),27);
 if(rng.rand(0,100)<90)assign(rng.rand(52,90),30);
 if(rng.rand(0,100)<80){temp=0;while(temp===0||temp%2===1)temp=rng.rand(52,80);assign(temp,28);}
 rng.scope='events:milestones';
 assign(50,43);assign(92,45);assign(126,46);temp=127;assign(temp,25);assign(temp+1,33,2);assign(temp+2,33,2);
 temp=51;while(temp===0||temp%2===1||actions[temp-2]===28)temp=rng.rand(52,80);assign(temp,31);
 rng.scope='events:second';
 temp=even(rng.rand(142,146));assign(temp,40);
 temp=even(rng.rand(147,150))+1;assign(temp,38+rng.rand(0,1));
 temp=even(rng.rand(151,154))+1;assign(temp,41);
 temp=even(rng.rand(155,159))+1;assign(temp,38+rng.rand(0,1));
 temp=even(162)+1;assign(temp,42);assign(temp+1,33,2);assign(temp+2,33,2);timers[200]=2;timers[199]=2;
 const firstFloor=chapter==='second'?140:chapter==='lower'?49:0;
 if(chapter==='lower')timers[50]=0;
 if(firstFloor>0)for(let i=0;i<=firstFloor;i++){actions[i]=0;timers[i]=0;}
 if(forced){actions.fill(0);timers.fill(0);assign(forced.floor,forced.id,forced.timer);
  // The long elevator has a fixed landing room, not a second timed handler.
  if(forced.id===45&&forced.floor!==126)assign(126,46,1);
  if(forced.id===25||forced.id===42)for(let n=1;n<=2;n++)if(forced.floor+n<211)assign(forced.floor+n,33,2);
 }
 const add=(name:string,index:number,code='')=>{
  const path=`GFX/${name}`,position=roomPoint([0,0,0],index),sign=signText(index,rng);
  rooms.push({index,path,code,eventIndex:index===200?null:index+1,position,yaw:index%2?180:0,sign,signPosition:sign===null?null:index%2?[8.24,-index*2-.6,-6.5]:[-.24,-index*2-.6,-.5]});mapString+=code;
 };
 for(let i=firstFloor;i<=135;i++){
  rng.scope=`room:${i}`;
  if(i===0){add('map0.x',i,'00');continue;}if(i<7){add('map.x',i,'99');continue;}
  const act=actions[i+1];
  if(act===26){if(rng.rand(0,2)===0)add('map2.x',i,'02');else if(rng.rand(0,2)===0)add('map4.x',i,'04');else add('map13.x',i,'13');continue;}
  const special:Record<number,[string,string]>={55:['map4.x','04'],54:['map3.x','03'],11:['map2.x','02'],30:['map22.x','22'],12:['map1.x','01'],48:['map14.x','14'],49:['map2.x','02'],18:['map5.x','05'],19:['map4.x','04'],34:['map.x','99'],37:['map.x','99'],4:['map.x','99'],2:['map.x','99'],9:['map.x','99'],13:['map.x','99'],24:['map.x','99'],22:['map11.x','11'],23:['map13.x','13'],27:['elevator.x','80'],28:['map17.x','17'],29:['map20.x','20'],31:['map16.x','16'],50:['map28.x','28'],32:['act_maze.x','81'],25:['mapending.x','82'],33:['mapnothing.x','83'],35:['map26.x','26'],36:['map26.x','26'],43:['map_a1_transition.x','84'],44:['map12.x','12'],52:['map23.x','23'],45:['map_elevator.x','80'],46:['map_elevator_end.x','85']};
  if(special[act]){const [name,code]=special[act];add(name,i,code);continue;}
  if(act===0||act===3){
   const choice=rng.rand(0,30);let name='map.x',code='99';
   const defaults:Record<number,[string,string]>={1:['map.x','99'],2:['map.x','99'],3:['map2.x','02'],4:['map2.x','02'],5:['map3.x','03'],6:['map3.x','03'],7:['map4.x','04'],8:['map5.x','05'],9:['map6.x','06'],10:['map7.x','07'],11:['map7.x','07'],16:['map12.x','12'],17:['map14.x','14'],19:['map18.x','18']};
   if(defaults[choice])[name,code]=defaults[choice];
   else if(choice===12&&i>50){name='map8.x';code='08';}
   else if(choice===18&&i<50){name='map15.x';code='15';}
   else if(choice>=20&&choice<=23&&i>50){[name,code]=({20:['map19.x','19'],21:['map21.x','21'],22:['map26.x','26'],23:['map27.x','27']} as Record<number,[string,string]>)[choice];}
   add(name,i,code);
  }else add('map.x',i,'99');
 }
 for(let i=140;i<=170;i++){
  rng.scope=`room:${i}`;if(i===140){add('map0_a2.x',i);continue;}
  const act=actions[i+1],special:Record<number,string>={38:'map3_a2.x',39:'map4_a2.x',40:'map_a2.x',41:'map2_a2.x',42:'mapending_a2.x',33:'mapnothing.x'};
  if(special[act])add(special[act],i);else if(act===0){const choice=rng.rand(0,8);add(({1:'map_a2.x',2:'map1_a2.x',3:'map5_a2.x',4:'map6_a2.x'} as Record<number,string>)[choice]??'map_a2.x',i);}
 }
 add('endingScene.b3d',200);
 const afterRooms=rng.snapshot();
 if(chapter!=='second')for(let i=8;i<=100;i++)if(actions[i]===0){
  rng.scope=`glimpse:${i}`;
  // Untagged StartX/EndX are INTEGER locals; Rand arguments cast floats too.
  const start=bbInt(i%2?.5:7.5),end=bbInt(i%2?7.5:.5),z=i%2?-.25:-6.75;
  const x=Math.floor(rng.rand(start,end))+.5,y=-(i-1)*2-1,zp=Math.floor(rng.rand(z,z+5))+.5,skin=rng.rand(0,3);
  glimpses.push({floor:i,position:[x,y,zp],skin});
 }
 rng.scope='runtime';
 return {version:GENERATOR_VERSION,chapter,firstFloor,loopFloorCount:210,sourceMode:{area:chapter==='second'?'The Second':'The First',sector:chapter==='lower'?'Lower':'Upper',playState:'solo'},progress:{eligible:chapter==='upper'&&!forced,ordinal:null as number|null},actions,timers,rooms,glimpses,mapString,afterRooms,afterGeneration:rng.snapshot(),competitiveEligible:chapter==='upper'&&!forced,spawn:chapter==='second'?[.5,-280.4,-.5]:chapter==='lower'?[7.7,-98.5,-13]:[-2.5,-1,-.5],spawnYaw:-90};
}
export type GeneratedWorld=ReturnType<typeof generateWorld>;
