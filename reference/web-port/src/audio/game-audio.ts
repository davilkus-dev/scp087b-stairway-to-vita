import {AudioSystem,type StreamChannel} from './audio';import type {Assets} from '../assets/assets';import type {SoundCue} from '../game/player-feel.ts';
export class GameAudio {
 private effects=new Map<string,AudioBuffer>();private music:StreamChannel|null=null;private musicPath='';private lastError='';
 readonly channels=new Map<string,StreamChannel>();
 constructor(readonly audio:AudioSystem,private assets:Assets,private locale:'en'|'ru',private playerPosition?:()=>number[]){}
 url(path:string){return this.assets.url(this.assets.manifest.audio[this.assets.resolve(path,this.locale)].url);}
 async setLocale(locale:'en'|'ru'){if(locale===this.locale)return;this.locale=locale;const replacements:Promise<void>[]=[];for(const c of this.audio.streams)if(c.assetPath){const url=this.url(c.assetPath);if(c.media.src!==new URL(url,location.href).href)replacements.push(c.replaceUrl(url));}this.effects.clear();await Promise.all([this.prepare(),...replacements]);}
 private track(c:StreamChannel,path:string){c.assetPath=path;return c;}
 async prepare(){
  const paths=['SFX/Events/match.ogg','SFX/Events/fireout.ogg',...Array.from({length:8},(_,i)=>`SFX/Player/step${i+1}.ogg`),...Array.from({length:8},(_,i)=>`SFX/Player/run${i+1}.ogg`),...Array.from({length:4},(_,i)=>`SFX/Player/breath${i}.ogg`)];
  await Promise.all(paths.map(async path=>{this.effects.set(path,await this.audio.load(this.url(path),1));}));
 }
 /** Decode ahead so an event's first sound starts without delay. */
 warm(paths:string[]){for(const path of paths)try{void this.audio.load(this.url(path),1).catch(()=>{});}catch{}}
 fetchNow(paths:string[]){for(const path of paths)try{void this.assets.fetch(this.url(path),0,true).catch(()=>{});}catch{}}
 prefetch(paths:string[]){for(const path of paths)try{this.assets.prefetch(this.url(path),3);}catch{}}
 emit(cue:SoundCue,channel?:string){if(cue.follow)cue={...cue,position:[...cue.follow()]};let buffer=this.effects.get(cue.path);if(!buffer&&!channel)try{buffer=this.audio.cached(this.url(cue.path));}catch{}if(buffer&&!channel)return this.audio.play(buffer,{...cue,follow:cue.follow??(cue.position&&cue.path.startsWith('SFX/Player/')?this.playerPosition:undefined)});else{const c=this.track(this.audio.stream(this.url(cue.path),{...cue,bus:cue.path.startsWith('SFX/Music/')?'music':'effects'}),cue.path);if(channel){this.channels.set(channel,c);}c.media.addEventListener('ended',()=>{c.stop();if(channel&&this.channels.get(channel)===c)this.channels.delete(channel);},{once:true});c.media.addEventListener('error',()=>c.stop(),{once:true});return c;}}
 stopMusic(){this.music?.stop();}
 replaceMusic(path:string,loop=false){const old=this.music;if(old){if(!old.playing)old.stop();else{old.media.addEventListener('ended',()=>old.stop(),{once:true});old.media.addEventListener('error',()=>old.stop(),{once:true});}}this.musicPath=path;this.lastError='';this.music=this.track(this.audio.stream(this.url(path),{volume:1,loop,bus:'music'}),path);return this.music;}
 updateMusic(path:string,gain:number,loop:boolean,enabled:boolean){
  let created=false;
  if(this.music?.playing){this.music.setVolume(gain);return false;}
  if(path!==this.musicPath){this.music?.stop();this.music=null;this.musicPath=path;this.lastError='';}
  if(this.music?.failed){if(this.lastError!==path){this.lastError=path;console.warn('Music unavailable',path);}return false;}
  if(!enabled)return false;
  if(!this.music||!this.music.playing){this.music?.stop();this.music=this.track(this.audio.stream(this.url(path),{loop,volume:gain,bus:'music'}),path);created=true;}
  this.music.setVolume(gain);return created;
 }
 get musicChannel(){return this.music;}
 deathGain(value:number){this.music?.setVolume(value);this.channels.get('SoundChannel')?.setVolume(value);this.channels.get('SoundChannel2')?.setVolume(value);}
 resetRun(){this.audio.stopAll();this.music=null;this.musicPath='';this.lastError='';this.channels.clear();}
}
