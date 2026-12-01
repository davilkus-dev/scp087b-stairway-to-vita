import type {EventRuntime,EventContext} from './events.ts';import type {Enemy} from './enemies.ts';import type {ScriptObject} from './resources.ts';import {entityDistance} from './visibility.ts';import {f32} from './math.ts';
export function firstFinale(e:EventRuntime,c:EventContext,resuming=false){const {world:w,index:i,coords:p,resources:r,atmosphere:a,player:player}=c;
 const obj=(name:string)=>r.read<ScriptObject>(name),enemy=(name:string)=>r.read<Enemy>(name),mental=()=>enemy('EnemyMental'),red=()=>enemy('EnemyRedmist');
 const emit=(path:string,o?:ScriptObject)=>e.emit({path,...(o?{position:[...o.worldPosition],follow:()=>o.worldPosition}:{})});
 const click=(name:string)=>{const o=obj(name);return !!o&&c.interact({id:o,position:o.worldPosition,bounds:{min:[-1,-1,-1],max:[1,1,1]},matrix:o.matrix},1);};
 const make=(name:string,pos:number[],scale:number[],texture='GFX/sign.jpg')=>{const o=r.cube(i,name,pos,scale);o.texture=texture;o.type=1;r.write(name,o);};
 e.gameEnd=true;if(!resuming&&!(entityDistance(player.position,[p.startX+2,p.y,p.z])<3||w.timers[i]>1))return;
 if(!resuming){
 if(w.timers[i]<201)w.timers[i]++;
 if(w.timers[i]===2){a.ambientTimer=1000000;make('platform1',[-7.7,p.y-2,12],[1,.2,1],'GFX/white.jpg');make('platform2',[7.5,p.y-2.9,15.5],[.5,2.2,.5],'GFX/white.jpg');for(const [name,x,y,z]of [['btn1',12,-2.4,7.5],['btn2',-5.9,-1,10],['btn3',-2.8,-2,12.8],['btn4',-5.95,-.75,15.5],['btn5',7.5,.3,2.1]] as const)make(name,[x,p.y+y,z],[.1,.1,.1]);}
 if(w.timers[i]<=200){a.fogNear=1;a.fogFar=2.8+w.timers[i]/100;a.musicOn=false;}
 if(w.timers[i]===201&&click('btn1')){emit('SFX/Events/stone.ogg',obj('btn1'));w.timers[i]=202;}
 if(w.timers[i]>201&&w.timers[i]<260){obj('btn1')?.move([0,-.002,0]);w.timers[i]++;}
 if(w.timers[i]===260){e.enemies.doAnimation=true;e.createEnemy(i,13,p.y-2.3,8.5,'mental','EnemyMental').speed=.008;const redmist=e.createEnemy(i,.5,p.y-1.5,9.5,'173','EnemyRedmist');redmist.speed=0;redmist.fx=8;emit('SFX/Horror/horror4.ogg');w.timers[i]=299;}
 if(w.timers[i]===299){if(red()&&e.inView(red()!))w.timers[i]=300;e.stopMusic();}
 if(w.timers[i]===300&&click('btn2')){emit('SFX/Events/stone.ogg',obj('btn2'));emit('SFX/Events/stone.ogg',obj('btn3'));w.timers[i]=301;}
 if(w.timers[i]>=301&&w.timers[i]<360){obj('btn2')?.move([-.002,0,0]);obj('btn3')?.move([-.004,0,0]);w.timers[i]++;}if(w.timers[i]===360)w.timers[i]=400;
 if(w.timers[i]===400&&click('btn3')){emit('SFX/Events/stone.ogg',obj('btn3'));w.timers[i]=401;}
 if(w.timers[i]>=401&&w.timers[i]<460){obj('btn3')?.move([.002,0,0]);w.timers[i]++;}if(w.timers[i]===460){emit('SFX/Events/stone.ogg',obj('platform1'));obj('platform1')?.positionAt([-5.7,p.y-2,12]);w.timers[i]=500;}
 if(w.timers[i]===500&&click('btn4')){emit('SFX/Events/stone.ogg',obj('btn4'));w.timers[i]=501;}
 if(w.timers[i]>=501&&w.timers[i]<560){obj('btn4')?.move([-.002,0,0]);w.timers[i]++;}if(w.timers[i]===560){emit('SFX/Events/columnmove.ogg',obj('platform2'));obj('platform1')?.positionAt([-5.7,p.y-2,12]);w.timers[i]=600;}
 const carry=()=>{const platform=obj('platform2');if(platform&&player.position[0]>7&&player.position[2]>15){player.position[1]=f32(platform.position[1]+3.1);player.dropSpeed=0;}};
 if(w.timers[i]>=600&&w.timers[i]<1800){obj('platform2')?.move([0,-.00174,0]);w.timers[i]++;carry();}if(w.timers[i]===1800)emit('SFX/Events/columnmove.ogg',obj('platform2'));
 if(w.timers[i]>=1800&&w.timers[i]<3000){obj('platform2')?.move([0,.00174,0]);carry();w.timers[i]++;}if(w.timers[i]===3000){obj('btn4')?.positionAt([-5.9,p.y-.65,15.5]);w.timers[i]=500;}
 if(w.timers[i]<3500&&click('btn5')){if(mental())mental()!.speed=0;a.ambientTimer=2000;w.timers[i]=3500;e.channelVolume('SoundChannel',0);emit('SFX/Events/light.ogg');}
 if(w.timers[i]>=3500){if(red())red()!.fx=1;a.cameraFar=20;a.fogNear=0;a.fogFar=4.8-(w.timers[i]-3500)/63;a.fogColor=new Array(3).fill((w.timers[i]-3500)/1.3);for(const channel of ['ChaseChannel','SoundChannel','SoundChannel2'])e.channelVolume(channel,1-(w.timers[i]-3500)/300);e.cameraTurns.push([a.random.rand(-1,1),a.random.rand(-1,1),a.random.rand(-1,1)]);w.timers[i]++;}
 if(w.timers[i]===3800){a.fogColor=[255,255,255];e.suspendUpdate(()=>firstFinale(e,c,true));e.finale.white(i,()=>{w.timers[i]=4000;e.resumeUpdate();});return;}
 }
 if(w.timers[i]>=4000){const t=w.timers[i];a.fogNear=0;a.fogFar=(t-4000)/63;a.fogColor=new Array(3).fill(Math.max(0,255-(t-4000)));player.feel.blurTimer=200;e.cameraTurns.push([a.random.rnd(-1.5,1.5),a.random.rnd(-1.5,1.5),a.random.rnd(-1.5,1.5)]);
 if(t===4000)emit('SFX/Events/crush1.ogg');if(t===4120)emit('SFX/Events/crush2.ogg');if(t===4240){emit('SFX/Events/fireout.ogg');a.ambient=0;player.feel.canMove=false;}
 if(t===4980){player.position=[.5,-280.5,-.5].map(f32);player.resetCollision();emit('SFX/Events/match.ogg');e.gameEnd=false;}
 if(t===5020){w.sourceMode.area='The Second';e.checkpointIntent={area:'The Second',sector:w.sourceMode.sector as 'Upper'|'Lower',eligible:w.competitiveEligible&&w.progress.eligible};e.checkpointRevision++;e.deleteEnemy(mental());e.deleteEnemy(red());player.feel.canMove=true;player.feel.blurTimer=200;a.fogNear=1;a.fogFar=2.8;a.ambient=a.brightness;e.replaceMusic('SFX/Music/Ice Demon.ogg',true);a.musicTimer=150;e.musicVolume(0);w.timers[i]=0;}
 }
 if(w.timers[i]>=300&&w.timers[i]<3800){for(const [channel,path]of [['ChaseChannel','SFX/Events/chase.ogg'],['SoundChannel','SFX/Monsters/dontlook_reverb.ogg']])if(!e.channelIsPlaying(channel))e.emit({path},channel);for(const actor of [mental(),red()])if(actor&&entityDistance(player.position,actor.position)<f32(.8))player.feel.killTimer=Math.max(player.feel.killTimer,1);const actor=red();if(actor&&(entityDistance(player.position,actor.position)<3||(!e.inView(actor)&&actor.position[1]+.3>player.position[1]&&player.position[0]<8)))actor.speed=.1;}
}
