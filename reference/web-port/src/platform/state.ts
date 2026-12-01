import {GENERATOR_VERSION} from '../game/generation.ts';
import {validateSettings,defaults,type Settings} from '../ui/settings.ts';
export const SAVE_KEY='scp087.save.v2',SCHEMA=2;
export const defaultFlags={ads_enabled:'1',banner_enabled:'1',interstitial_enabled:'1',rewarded_enabled:'1',iap_enabled:'1',private_rooms_sales_enabled:'0',leaderboards_enabled:'1',rating_enabled:'1',shortcut_enabled:'1',other_games_enabled:'1',analytics_enabled:'1',multiplayer_enabled:'0',free_multiplayer:'true',interstitial_cooldown_seconds:'180',rewarded_quiet_seconds:'600',carousel_seconds:'7',menu_variant:'archive',hint_seconds:'8'};
export type FlagSet=Record<keyof typeof defaultFlags,string>;
export function parseFlags(raw:unknown):FlagSet {const v=raw&&typeof raw==='object'?raw as Record<string,unknown>:{};const out={...defaultFlags};for(const k of Object.keys(out)as(keyof FlagSet)[])if(typeof v[k]==='string')out[k]=v[k] as string;for(const [k,min,max]of [['interstitial_cooldown_seconds',60,3600],['rewarded_quiet_seconds',60,1800],['carousel_seconds',4,30],['hint_seconds',0,30]]as const){const n=Number(out[k]);out[k]=String(Number.isFinite(n)?Math.min(max,Math.max(min,n)):Number(defaultFlags[k]));}if(!['archive','compact'].includes(out.menu_variant))out.menu_variant='archive';return out;}
export type Checkpoint={chapter:'lower'|'second';seed:number;generator:string;sector:'Upper'|'Lower';eligible:false};
export type Save={schemaVersion:2;owner:string;settings:{at:number;value:Settings};profile:{at:number;nickname:string};progress:{best:number;completed:boolean;section1Completed:boolean;section2:boolean;section3:boolean;checkpoint:Checkpoint|null;at:number};counters:Record<string,Record<string,number>>};
export function emptySave(owner:string,settings=defaults):Save{return {schemaVersion:2,owner,settings:{at:0,value:{...settings}},profile:{at:0,nickname:''},progress:{best:0,completed:false,section1Completed:false,section2:false,section3:false,checkpoint:null,at:0},counters:{}};}
const object=(v:unknown):Record<string,any>=>v&&typeof v==='object'&&!Array.isArray(v)?v as Record<string,any>:{};
const number=(v:unknown,max=Number.MAX_SAFE_INTEGER)=>typeof v==='number'&&Number.isFinite(v)?Math.min(max,Math.max(0,v)):0;
export function nickname(value:unknown){return typeof value==='string'?value.replace(/[\u0000-\u001f\u007f<>]/g,'').trim().slice(0,24):'';}
export function migrateSave(raw:unknown,owner:string):Save {
 const v=object(raw);if(number(v.schemaVersion)>SCHEMA)throw Error('Save is from a newer game version');
 if(v.owner&&v.owner!==owner)throw Error('Save belongs to another account');
 const out=emptySave(owner);const s=object(v.settings);out.settings={at:number(s.at),value:validateSettings(s.value??s.settings??s)};
 const p=object(v.profile);out.profile={at:number(p.at),nickname:nickname(p.nickname)};
 const progress=object(v.progress);out.progress={best:number(progress.best,199),completed:progress.completed===true,section1Completed:progress.section1Completed===true,section2:progress.section2===true,section3:progress.section3===true,checkpoint:null,at:number(progress.at)};
 const c=object(progress.checkpoint);if(['lower','second'].includes(c.chapter)&&Number.isSafeInteger(c.seed)&&c.generator===GENERATOR_VERSION&&['Upper','Lower'].includes(c.sector))out.progress.checkpoint={chapter:c.chapter,seed:c.seed,generator:GENERATOR_VERSION,sector:c.sector,eligible:false};
 for(const [device,values]of Object.entries(object(v.counters)).slice(0,32)){if(!/^[a-zA-Z0-9_-]{1,64}$/.test(device))continue;const counters:Record<string,number>={};for(const [key,n]of Object.entries(object(values)).slice(0,256))if(/^[a-zA-Z0-9_]{1,64}$/.test(key))counters[key]=number(n);out.counters[device]=counters;}
 return out;
}
export function mergeSave(a:Save,b:Save):Save {
 if(a.owner!==b.owner)throw Error('Cannot merge accounts');const out=migrateSave(a,a.owner);
 if(b.settings.at>a.settings.at||(b.settings.at===a.settings.at&&JSON.stringify(b.settings.value)>JSON.stringify(a.settings.value)))out.settings=structuredClone(b.settings);if(b.profile.at>a.profile.at||(b.profile.at===a.profile.at&&b.profile.nickname>a.profile.nickname))out.profile={...b.profile};
 out.progress={...((b.progress.at>a.progress.at||(!a.progress.checkpoint&&b.progress.checkpoint))?b.progress:a.progress),best:Math.max(a.progress.best,b.progress.best),completed:a.progress.completed||b.progress.completed,section1Completed:a.progress.section1Completed||b.progress.section1Completed,section2:a.progress.section2||b.progress.section2,section3:a.progress.section3||b.progress.section3};
 for(const [device,values]of Object.entries(b.counters)){const target=out.counters[device]??={};for(const [key,n]of Object.entries(values))target[key]=Math.max(target[key]??0,n);}
 if(Object.keys(out.counters).length>32)throw Error('Save device capacity reached');return out;
}
export function totals(save:Save){const result:Record<string,number>={};for(const values of Object.values(save.counters))for(const [key,n]of Object.entries(values))result[key]=(result[key]??0)+n;return result;}
// A physical floor index of 200 is an ending sentinel, not 200 floors of progress.
export function progressOrdinal(floor:number,chapter:string){if(!Number.isInteger(floor)||floor<0||floor>=200)return null;if(chapter==='second')return floor>=140&&floor<=181?floor:null;return floor<=139?floor:null;}
export const boards=[
 {id:'scp087depth',en:'Deepest descent',ru:'Самый глубокий спуск',descriptionEn:'Furthest progress reached in a full legitimate expedition.',descriptionRu:'Наибольший прогресс в полной честной экспедиции.',type:'numeric',ascending:false},
 {id:'scp087completions',en:'Completed expeditions',ru:'Завершённые экспедиции',descriptionEn:'Number of full legitimate expeditions completed.',descriptionRu:'Количество полностью завершённых честных экспедиций.',type:'numeric',ascending:false},
 {id:'scp087fastest',en:'Fastest escape',ru:'Быстрейшее прохождение',descriptionEn:'Best full completion time, excluding menus and pauses.',descriptionRu:'Лучшее время полного прохождения без меню и пауз.',type:'time',ascending:true},
 {id:'scp087steps',en:'Steps into the darkness',ru:'Шаги во тьму',descriptionEn:'Total footsteps taken during legitimate expeditions.',descriptionRu:'Всего шагов в честных экспедициях.',type:'numeric',ascending:false},
]as const;

export const publicStatKeys=['sessions','runs','steps','deaths','activeMs','completions','allCompletions','eligibleSteps','deathTimeMs'] as const;
