export type LanguageId=-1|0|1;
export type Locale='en'|'ru';
export const SETTINGS_KEY='scp087.settings.v1';
export const defaults={language:-1 as LanguageId,mouseSensitivity:.75,touchSensitivity:1,controllerSensitivity:1,invertY:false,lookJoystick:false,deadzone:.18,brightness:80,gamma:1,masterVolume:1,musicVolume:1,effectsVolume:1,haptics:true,fpsLimit:60};
export type Settings=typeof defaults;
export function validateSettings(value:unknown):Settings{
 const v=value&&typeof value==='object'?value as Record<string,unknown>:{};const out={...defaults};
 for(const [k,min,max]of [['mouseSensitivity',.1,10],['touchSensitivity',.1,4],['controllerSensitivity',.1,4],['deadzone',.05,.5],['brightness',40,140],['gamma',.6,1.8],['masterVolume',0,1],['musicVolume',0,1],['effectsVolume',0,1]]as const){const n=v[k];if(typeof n==='number'&&Number.isFinite(n))out[k]=Math.min(max,Math.max(min,n));}
 for(const k of ['invertY','haptics','lookJoystick']as const)if(typeof v[k]==='boolean')out[k]=v[k];
 if(v.language===-1||v.language===0||v.language===1)out.language=v.language;
 if([0,30,60,90,120,144].includes(v.fpsLimit as number))out.fpsLimit=v.fpsLimit as number;
 return out;
}
export const effectiveLocale=(id:LanguageId,environment:Locale):Locale=>id===-1?environment:id===0?'ru':'en';
export class SettingsStore {
 value:Settings;revision=0;persisted=true;
 private storage:Pick<Storage,'getItem'|'setItem'>|null;
 constructor(storage:Pick<Storage,'getItem'|'setItem'>|null){this.storage=storage;let saved;try{saved=JSON.parse(storage?.getItem(SETTINGS_KEY)??'null');}catch{}this.value=validateSettings(saved?.settings??saved);this.persisted=Boolean(storage);this.revision=Number.isSafeInteger(saved?.revision)?saved.revision:0;}
 update(patch:Partial<Settings>){this.value=validateSettings({...this.value,...patch});this.revision++;try{this.storage?.setItem(SETTINGS_KEY,JSON.stringify(this.export()));this.persisted=Boolean(this.storage);}catch{this.persisted=false;}return this.value;}
 export(){return {schemaVersion:1,revision:this.revision,settings:{...this.value}};}
 // Durable SDK acknowledgement/conflict resolution is Block 12; never pretend synced.
}
