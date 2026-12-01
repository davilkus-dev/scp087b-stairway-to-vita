// Official archive integration: /sdk.js. No custom-domain SDK URL is bundled.
export function detectMobile(sdk, nav = navigator, doc = document) {
  try { if (sdk?.deviceInfo?.isMobile?.() || sdk?.deviceInfo?.isTablet?.()) return true; } catch {}
  try {
    const ua=nav?.userAgent||'',mac=/Mac/i.test(ua)||nav?.platform==='MacIntel';
    return Boolean((mac&&(nav.maxTouchPoints>1||(nav.maxTouchPoints===undefined&&doc&&'ontouchend'in doc)))||/\b(Android|webOS|iPhone|iPad|iPod|BlackBerry|IEMobile|Opera Mini|Windows Phone)\b/i.test(ua));
  } catch { return false; }
}
export const withTimeout=(promise,ms=10000)=>new Promise((resolve,reject)=>{const timer=setTimeout(()=>reject(Error('Platform request timed out')),ms);Promise.resolve(promise).then(v=>{clearTimeout(timer);resolve(v);},e=>{clearTimeout(timer);reject(e);});});
export function createPlatform(sdk,local=false,language='en',mobile=false){
  const listeners=new Map(),subscriptions=[];let paused=false,ready=false,playing=false;
  const emit=(event,detail)=>{for(const cb of listeners.get(event)??[])cb(detail);};
  for(const name of ['game_api_pause','game_api_resume','ACCOUNT_SELECTION_DIALOG_OPENED','ACCOUNT_SELECTION_DIALOG_CLOSED','HISTORY_BACK']){
    const cb=detail=>{if(name==='game_api_pause')paused=true;if(name==='game_api_resume')paused=false;emit(name,detail);};
    sdk?.on?.(sdk.EVENTS?.[name]??name,cb);subscriptions.push([sdk?.EVENTS?.[name]??name,cb]);
  }
  const on=(event,cb)=>{if(!listeners.has(event))listeners.set(event,new Set());listeners.get(event).add(cb);return()=>listeners.get(event)?.delete(cb);};
  return {
    sdk,local,language:language==='ru'?'ru':'en',mobile,get paused(){return paused;},
    environment:sdk?.environment??{app:{id:'local'},i18n:{lang:language}},
    device:{type:sdk?.deviceInfo?.type??(mobile?'mobile':'desktop'),mobile,tablet:Boolean(sdk?.deviceInfo?.isTablet?.()),desktop:Boolean(sdk?.deviceInfo?.isDesktop?.()),tv:sdk?.deviceInfo?.type==='tv'||Boolean(sdk?.deviceInfo?.isTV?.())},
    on,onPause(cb){const off=on('game_api_pause',cb);if(paused)cb();return off;},onResume:cb=>on('game_api_resume',cb),
    ready(){if(ready)return;ready=true;sdk?.features?.LoadingAPI?.ready?.();},
    gameplay(active){active=Boolean(active)&&!paused;if(active===playing)return;playing=active;sdk?.features?.GameplayAPI?.[active?'start':'stop']?.();},
    async available(method){if(!sdk)return false;return sdk.isAvailableMethod?Boolean(await withTimeout(sdk.isAvailableMethod(method))):false;},
    async storage(){try{if(sdk?.getStorage)return await withTimeout(sdk.getStorage());}catch{}try{return globalThis.localStorage??null;}catch{return null;}},
    now(){try{const n=sdk?.serverTime?.();if(Number.isFinite(n))return n;}catch{}return Date.now();},
    async copyRoomCode(code){if(!sdk?.clipboard?.writeText)throw Error('Platform clipboard unavailable');await sdk.clipboard.writeText(code);},
    get fullscreen(){return sdk?.screen?.fullscreen?.status==='on';},
    async toggleFullscreen(){const f=sdk?.screen?.fullscreen;if(!f)throw Error('Fullscreen unavailable');await(f.status==='on'?f.exit():f.request());},
    async exit(){if(!sdk?.dispatchEvent)throw Error('Platform exit unavailable');return sdk.dispatchEvent(sdk.EVENTS?.EXIT??'EXIT');},
    dispose(){for(const [name,cb]of subscriptions)sdk?.off?.(name,cb);listeners.clear();}
  };
}
let initialization;
export function initializePlatform(){return initialization??=connect();}
async function connect(){
  const local=import.meta.env.DEV||new URLSearchParams(location.search).get('platform')==='local';let sdk,error;
  if(!local)try{
    await withTimeout(new Promise((resolve,reject)=>{const script=document.createElement('script');script.src='/sdk.js';script.onload=resolve;script.onerror=()=>reject(Error('Yandex SDK failed to load'));document.head.append(script);}));
    sdk=await withTimeout(window.YaGames.init());
  }catch(e){error=e;console.warn('Platform unavailable; solo remains available',e);}
  const platform=createPlatform(sdk,local,local?new URLSearchParams(location.search).get('lang'):sdk?.environment?.i18n?.lang,detectMobile(sdk));
  return Object.assign(platform,{error});
}
