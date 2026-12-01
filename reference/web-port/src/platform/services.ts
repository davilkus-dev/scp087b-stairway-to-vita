import {withTimeout} from './yandex-bridge.js';
import {SettingsStore,type Settings} from '../ui/settings.ts';
import {emptySave,migrateSave,mergeSave,totals,nickname,parseFlags,defaultFlags,SAVE_KEY,boards,publicStatKeys,type Save,type Checkpoint} from './state.ts';
import type {initializePlatform} from './yandex-bridge.js';
type Platform=Awaited<ReturnType<typeof initializePlatform>>;
export const PRODUCTS={ads:'disable_ads',private:'private_rooms'} as const;
export class PlatformServices {
 flags=parseFlags({});save:Save=emptySave('guest');player:any=null;payments:any=null;catalog:any[]=[];games:any[]=[];
 owner='guest';authorized=false;name='';photo='';payingStatus='unknown';entitlements=new Set<string>();entitlementsKnown=false;
 sync:'local'|'pending'|'saved'|'error'|'newer'='local';error='';cloudLoaded=false;accountChanging=false;epoch=0;
 multiplayerSession=false;quietUntil=0;lastAd=0;adBusy=false;reviewUsed=false;canReview=false;canShortcut=false;rewardedGranted=false;
 onChange=()=>{};onSettings:(value:Settings)=>void=()=>{};onAccount=()=>{};onOverlay:(active:boolean)=>void=()=>{};
 storage:Pick<Storage,'getItem'|'setItem'>|null=null;device='';private queue=Promise.resolve();private timer:ReturnType<typeof setTimeout>|undefined;private retry:ReturnType<typeof setTimeout>|undefined;private overlays=0;private revision=0;
 constructor(readonly platform:Platform){
  platform.on('ACCOUNT_SELECTION_DIALOG_OPENED',()=>{this.accountChanging=true;this.epoch++;clearTimeout(this.timer);this.onOverlay(true);this.changed();});
  platform.on('ACCOUNT_SELECTION_DIALOG_CLOSED',()=>{void this.switchAccount();});
 }
 get sdk():any{return this.platform.sdk;}
 get stats(){return totals(this.save);}
 get nickname(){return this.save.profile.nickname||this.name||this.guestName;}
 get guestName(){let hash=0;for(const c of this.owner+this.device)hash=(Math.imul(hash,31)+c.charCodeAt(0))>>>0;return `D-${String(1000+hash%9000)}`;}
 enabled(key:keyof typeof defaultFlags){return ['1','true','True'].includes(this.flags[key]);}
 changed(){this.onChange();}
 async initialize(){
  this.storage=await this.platform.storage();try{this.device=this.storage?.getItem('scp087.device')||'';}catch{}
  if(!/^[a-zA-Z0-9_-]{1,64}$/.test(this.device)){this.device=globalThis.crypto?.randomUUID?.()??`d${Math.random().toString(36).slice(2)}`;try{this.storage?.setItem('scp087.device',this.device);}catch{}}
  await Promise.allSettled([this.loadFlags(),this.loadPlayer()]);
  await Promise.allSettled([this.restorePurchases(),this.loadGames(),this.checkPrompts()]);
  this.count('sessions');this.count(`paying_${this.payingStatus}`);this.count(`device_${this.platform.device.type}`);this.count(`language_${this.platform.language}`);
  if(this.enabled('analytics_enabled')&&this.player){try{await withTimeout(this.player.incrementStats?.({launchesObserved:1}));}catch{/* Never retry a non-idempotent increment after an ambiguous response. */}}
  await this.syncBanner();this.changed();this.localSave();this.schedule();
 }
 async loadFlags(){try{if(this.sdk?.getFlags)this.flags=parseFlags(await withTimeout(this.sdk.getFlags({defaultFlags,clientFeatures:[{name:'device',value:this.platform.device.type},{name:'language',value:this.platform.language},{name:'build',value:'block12'}]})));}catch{} }
 private readLocal(owner:string){try{return migrateSave(JSON.parse(this.storage?.getItem(SAVE_KEY+':'+owner)??'null'),owner);}catch(e){if(String(e).includes('newer')){this.sync='newer';throw e;}return emptySave(owner);}}
 async loadPlayer(){
  this.cloudLoaded=false;this.sync=this.sdk?'pending':'local';const epoch=this.epoch;
  try{const player=this.sdk?.getPlayer?await withTimeout(this.sdk.getPlayer()):null;if(epoch!==this.epoch)return;
   this.player=player;this.owner=player?.getUniqueID?.()||'guest';this.authorized=Boolean(player?.isAuthorized?.());this.name=player?.getName?.()||'';this.photo=player?.getPhoto?.('medium')||'';this.payingStatus=player?.getPayingStatus?.()||'unknown';
   this.save=this.readLocal(this.owner);
   // Migrate old device-only settings once, never into a different account.
   if(this.owner==='guest'||!this.storage?.getItem('scp087.settings.migrated')){const old=new SettingsStore(this.storage);if(!this.save.settings.at&&old.revision)this.save.settings={at:1,value:old.value};try{this.storage?.setItem('scp087.settings.migrated','1');}catch{}}
   if(player){const data:any=await withTimeout(player.getData(['scp087']));if(epoch!==this.epoch)return;this.save=mergeSave(this.save,migrateSave(data?.scp087,this.owner));this.cloudLoaded=true;this.sync='saved';}
   this.localSave();this.onSettings(this.save.settings.value);
  }catch(e){if(epoch!==this.epoch)return;this.error=String(e);if(String(this.sync)!=='newer')this.sync='error';this.changed();}
 }
 localPersisted=false;
 private localSave(){if(this.sync==='newer')return;try{this.storage?.setItem(SAVE_KEY+':'+this.owner,JSON.stringify(this.save));this.localPersisted=Boolean(this.storage);}catch(e){this.localPersisted=false;this.error=String(e);}}
 private touch(){this.revision++;this.localSave();if(this.player&&this.sync!=='newer')this.sync='pending';this.changed();}
 updateSettings(value:Settings){this.save.settings={at:Math.max(this.platform.now(),this.save.settings.at+1),value:{...value}};this.touch();this.schedule();}
 updateNickname(value:string){const clean=nickname(value);if(!clean)return;this.save.profile={at:Math.max(this.platform.now(),this.save.profile.at+1),nickname:clean};this.touch();void this.flush();}
 count(key:string,n=1){if((!this.enabled('analytics_enabled')&&!(publicStatKeys as readonly string[]).includes(key))||!Number.isFinite(n)||n<=0||!/^[a-zA-Z0-9_]{1,64}$/.test(key))return;const counters=this.save.counters[this.device]??={};if(!(key in counters)&&Object.keys(counters).length>=256)return;counters[key]=(counters[key]??0)+n;}
 checkpoint(checkpoint:Checkpoint){this.save.progress.checkpoint=checkpoint;if(checkpoint.chapter==='lower'){this.save.progress.section1Completed=true;this.save.progress.section2=true;this.save.progress.section3=true;}this.save.progress.at=this.platform.now();this.count('checkpoints');this.touch();void this.flush();}
 recordProgress(best:number){if(best<=this.save.progress.best)return;this.save.progress.best=best;this.save.progress.at=this.platform.now();this.touch();this.schedule();}
 complete(eligible:boolean,ms:number){this.save.progress.completed=true;this.save.progress.section1Completed=true;this.save.progress.section2=true;this.save.progress.section3=true;this.save.progress.at=this.platform.now();if(eligible){this.save.progress.best=Math.max(this.save.progress.best,182);this.count('completions');const c=this.save.counters[this.device]??={};c.fastestInverse=Math.max(c.fastestInverse??0,Number.MAX_SAFE_INTEGER-Math.round(ms));}this.count('allCompletions');this.touch();void this.flush();void this.submitScores();}
 schedule(){clearTimeout(this.timer);this.timer=setTimeout(()=>{void this.flush();},1500);}
 flush(){
  clearTimeout(this.timer);const epoch=this.epoch;
  const task=async()=>{if(epoch!==this.epoch||this.accountChanging)return;this.localSave();if(!this.player||this.sync==='newer'){this.changed();return;}
   this.sync='pending';this.changed();try{
    // Fetch before merging. SDK has no transaction/CAS API; concurrent devices are best effort.
    const data:any=await withTimeout(this.player.getData(['scp087']));if(epoch!==this.epoch)return;
    const cloud=migrateSave(data?.scp087,this.owner),previousSettings=JSON.stringify(this.save.settings.value);this.save=mergeSave(this.save,cloud);if(previousSettings!==JSON.stringify(this.save.settings.value))this.onSettings(this.save.settings.value);this.cloudLoaded=true;this.localSave();
    const revision=this.revision,payload=structuredClone(this.save);if(new TextEncoder().encode(JSON.stringify(payload)).length>190000)throw Error('Save capacity exceeded');
    await withTimeout(this.player.setData({scp087:payload},true));if(epoch!==this.epoch)return;
    this.sync=revision===this.revision?'saved':'pending';this.error='';if(this.sync==='pending')this.schedule();this.localSave();
    if(this.enabled('analytics_enabled')){const t=this.stats;const snapshot=Object.fromEntries(Object.entries(t).filter(([k])=>(publicStatKeys as readonly string[]).includes(k)).map(([k,v])=>[k,Math.round(v)]));try{await withTimeout(this.player.getStats?.(['sessions','deaths']));await withTimeout(this.player.setStats?.(snapshot));}catch{/* Durable JSON remains canonical. */}}
   }catch(e){if(epoch!==this.epoch)return;this.error=String(e);this.sync=String(e).includes('newer')?'newer':'error';clearTimeout(this.retry);if(this.sync==='error')this.retry=setTimeout(()=>{void this.flush();},30000);}this.changed();
  };
  this.queue=this.queue.then(task,task);return this.queue;
 }
 async switchAccount(){const epoch=++this.epoch;clearTimeout(this.timer);clearTimeout(this.retry);this.accountChanging=true;this.onAccount();this.entitlements.clear();this.entitlementsKnown=false;this.multiplayerSession=false;this.photo='';this.name='';try{await this.loadPlayer();await Promise.allSettled([this.restorePurchases(),this.checkPrompts()]);}finally{if(epoch===this.epoch){this.accountChanging=false;this.onOverlay(false);await this.syncBanner();this.changed();}}}
 private async overlay<T>(action:()=>Promise<T>):Promise<T>{this.overlays++;this.onOverlay(true);try{return await action();}finally{this.overlays--;if(!this.overlays)this.onOverlay(false);}}
 async authorize(){if(!this.sdk?.auth?.openAuthDialog)throw Error('Authorization unavailable');await this.flush();await this.overlay(()=>this.sdk.auth.openAuthDialog());await this.switchAccount();}
 async restorePurchases(){
  const epoch=this.epoch;this.entitlementsKnown=false;if(!this.sdk||this.platform.device.tv){this.entitlementsKnown=true;return;}
  try{const payments=await withTimeout(this.sdk.getPayments?.()??this.sdk.payments);if(epoch!==this.epoch)return;this.payments=payments;if(!this.payments)throw Error('Payments unavailable');
   const owned:any=await withTimeout(this.payments.getPurchases());if(!Array.isArray(owned))throw Error('Unexpected signed purchase response');
      // Requirement 1.13.1: anything that is not a permanent product is consumed so it can never stay unprocessed.
      for(const p of owned)if(p?.purchaseToken&&!Object.values(PRODUCTS).includes(p.productID))void withTimeout(this.payments.consumePurchase(p.purchaseToken)).catch(()=>{});
   if(epoch!==this.epoch)return;this.entitlements=new Set(owned.filter(p=>Object.values(PRODUCTS).includes(p.productID)).map(p=>p.productID));this.entitlementsKnown=true;
   // Non-consumables remain in purchase history. NEVER consume these two products.
   if(this.enabled('iap_enabled')){const catalog:any=await withTimeout(this.payments.getCatalog());if(epoch===this.epoch)this.catalog=Array.isArray(catalog)?catalog:[];}
  }catch(e){this.error=String(e);}this.changed();
 }
 async buy(id:string){if(this.platform.device.tv||!Object.values(PRODUCTS).includes(id as any)||!this.enabled('iap_enabled')||!this.payments)throw Error('Purchases unavailable');if(id===PRODUCTS.private)throw Error('Private-room servers are not available yet');if(this.entitlements.has(id))return;
  await this.overlay(()=>this.payments.purchase({id}));await this.restorePurchases();await this.syncBanner();this.count('purchases');await this.flush();
 }
 get adsAllowed(){return this.enabled('ads_enabled')&&this.entitlementsKnown&&!this.entitlements.has(PRODUCTS.ads)&&this.platform.now()>=this.quietUntil;}
 async syncBanner(){try{const adv=this.sdk?.adv;if(!adv)return;const status=await withTimeout(adv.getBannerAdvStatus());const show=this.adsAllowed&&this.enabled('banner_enabled');if(show&&!status.stickyAdvIsShowing)await adv.showBannerAdv();else if(!show&&status.stickyAdvIsShowing)await adv.hideBannerAdv();}catch{} }
 async showAd(rewarded=false,kind='quiet'){if(this.adBusy||!this.adsAllowed||!this.enabled(rewarded?'rewarded_enabled':'interstitial_enabled')||!this.sdk?.adv)return false;
  const epoch=this.epoch,now=this.platform.now();if(!rewarded&&now-this.lastAd<Number(this.flags.interstitial_cooldown_seconds)*1000)return false;
  this.adBusy=true;this.rewardedGranted=false;this.lastAd=now;
  try{return await this.overlay(()=>new Promise<boolean>(resolve=>{let settled=false,opened=false,reward=false;const finish=(ok:boolean)=>{if(settled)return;settled=true;clearTimeout(timer);resolve(ok);};const timer=setTimeout(()=>{if(!opened)finish(false);},15000);
   const callbacks={onOpen:()=>{opened=true;this.count('adViews');},onClose:(shown?:boolean)=>finish(rewarded?reward:Boolean(shown)),onError:()=>finish(false),onRewarded:()=>{if(reward||settled||epoch!==this.epoch)return;reward=true;this.rewardedGranted=true;this.grantReward(kind);this.count('rewardedViews');void this.syncBanner();}};
   try{if(rewarded)this.sdk.adv.showRewardedVideo({callbacks});else this.sdk.adv.showFullscreenAdv({callbacks});}catch{finish(false);}
  }));}finally{this.adBusy=false;this.changed();}
 }
 grantReward(kind:string){if(kind==='multiplayer')this.multiplayerSession=true;else if(kind==='section2'||kind==='section3'){this.save.progress[kind]=true;this.save.progress.at=this.platform.now();this.touch();void this.flush();}else this.quietUntil=this.platform.now()+Number(this.flags.rewarded_quiet_seconds)*1000;this.changed();}
 async reward(kind:string){if(this.entitlements.has(PRODUCTS.ads)){this.grantReward(kind);return true;}return this.showAd(true,kind);}
 privateTelemetry(){return Object.fromEntries(Object.entries(this.stats).filter(([k])=>!(publicStatKeys as readonly string[]).includes(k)&&k!=='fastestInverse'));}
 async checkPrompts(){try{this.canReview=this.enabled('rating_enabled')&&Boolean((await withTimeout(this.sdk?.feedback?.canReview?.()))?.value);}catch{this.canReview=false;}try{this.canShortcut=this.enabled('shortcut_enabled')&&Boolean((await withTimeout(this.sdk?.shortcut?.canShowPrompt?.()))?.canShow);}catch{this.canShortcut=false;}this.changed();}
 async review(){if(this.reviewUsed||!this.canReview)return;await this.checkPrompts();if(!this.canReview)return;this.reviewUsed=true;await this.overlay(()=>this.sdk.feedback.requestReview());this.canReview=false;this.changed();}
 async shortcut(){await this.checkPrompts();if(!this.canShortcut)return;await this.overlay(()=>this.sdk.shortcut.showPrompt());this.canShortcut=false;this.changed();}
 async loadGames(){if(this.platform.device.tv||!this.enabled('other_games_enabled'))return;try{const data:any=await withTimeout(this.sdk?.features?.GamesAPI?.getAllGames?.());this.games=(data?.games??[]).filter((g:any)=>String(g.appID)!==String(this.platform.environment.app?.id)&&safeURL(g.url));}catch{} }
 async gameLink(game:any){const result:any=await withTimeout(this.sdk.features.GamesAPI.getGameByID(Number(game.appID)));if(!result.isAvailable||!safeURL(result.game?.url))throw Error('Game unavailable');return result.game.url as string;}
 async leaderboard(id:string){if(!boards.some(b=>b.id===id)||!this.enabled('leaderboards_enabled')||!this.sdk?.leaderboards)throw Error('Leaderboard unavailable');const api=this.sdk.leaderboards;const description=await withTimeout(api.getDescription(id));const entries:any=await withTimeout(api.getEntries(id,{quantityTop:10,includeUser:this.authorized,quantityAround:3}));let own=null;if(this.authorized&&await this.platform.available('leaderboards.getPlayerEntry'))try{own=await withTimeout(api.getPlayerEntry(id));}catch{}return {description,entries,own};}
 private submitting=false;
 async submitScores(){if(this.submitting)return;this.submitting=true;try{await this.submitScoresNow();}finally{this.submitting=false;}}
 private async submitScoresNow(){const epoch=this.epoch;if(!this.enabled('leaderboards_enabled')||!this.authorized||!await this.platform.available('leaderboards.setScore'))return;const t=this.stats;const fastest=Math.max(0,...Object.values(this.save.counters).map(c=>c.fastestInverse??0));const scores:Record<string,number>={scp087depth:this.save.progress.best,scp087completions:t.completions??0,scp087steps:t.eligibleSteps??0,...(fastest?{scp087fastest:Number.MAX_SAFE_INTEGER-fastest}:{})};
  for(const b of boards){if(epoch!==this.epoch)return;const score=Math.floor(scores[b.id]??0);if(!score)continue;try{const previous:any=await this.platform.available('leaderboards.getPlayerEntry')?await withTimeout(this.sdk.leaderboards.getPlayerEntry(b.id)).catch(()=>null):null;if(previous&&(b.ascending?previous.score<=score:previous.score>=score))continue;await withTimeout(this.sdk.leaderboards.setScore(b.id,score));await new Promise(r=>setTimeout(r,1050));}catch{/* Console may not have this board yet. */}}
 }
 dispose(){clearTimeout(this.timer);clearTimeout(this.retry);}
}
export function safeURL(value:unknown){try{return typeof value==='string'&&new URL(value).protocol==='https:';}catch{return false;}}
