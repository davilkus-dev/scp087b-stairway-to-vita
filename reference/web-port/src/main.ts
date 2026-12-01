import {pixelRatio,FrameMetrics} from './core/presentation.ts';
import * as twgl from 'twgl.js';
import { initializePlatform } from './platform/yandex-bridge.js';
import { FrameClock } from './core/frame-clock.js';
import { AudioSystem } from './audio/audio';
import { InputSystem } from './input/input';
import { Assets } from './assets/assets';
import {TextureLoader} from './assets/textures.ts';
import {FloorStreamer} from './render/floors.ts';
import './style.css';
import './ui/menu.css';
import {PlatformServices} from './platform/services.ts';
import {RunAnalytics} from './platform/analytics.ts';
import {PlatformMenu} from './ui/platform-menu.ts';
import {GENERATOR_VERSION} from './game/generation.ts';
import {Menu} from './ui/menu.ts';
import {SettingsStore,effectiveLocale,type Settings} from './ui/settings.ts';
import { SimulationClock } from './core/simulation-clock.ts';
import { Player } from './game/player.ts';
import { CollisionWorld } from './game/collision.ts';
import {completeCameraPose,drawCameraPose,turnCameraPose} from './game/camera-frame.ts';
import { BlitzRandom } from './game/random.ts';
import { Atmosphere } from './game/atmosphere.ts';
import { GameAudio } from './audio/game-audio';
import { MenuMusic } from './audio/menu-music';
import { FeedbackRenderer } from './render/feedback';
import {generateWorld,type Chapter} from './game/generation.ts';
import { RoomScene } from './render/rooms';
import {Enemies,enemySkins,type EnemySkin} from './game/enemies.ts';
import {Glimpses} from './game/glimpses.ts';
import {EventRuntime,selectEvent,floorCoordinates} from './game/events.ts';
import {eventRegistry} from './game/event-registry.ts';
import {DeathSequence} from './game/death.ts';
import {restartRun} from './game/restart.ts';
import {Visibility,heldInteraction,type QueryCamera} from './game/visibility.ts';
import {IntroSequence} from './game/intro.ts';
import {startRun} from './game/start-run.ts';
import {PauseReasons,PausePrompt,sourcePauseAllowed} from './core/pause-reasons.ts';
async function main() {
  const bootAt=performance.now();
  const status = document.querySelector<HTMLElement>('#status')!;
  const manifestTask=Assets.initialize();manifestTask.catch(()=>{});
  const platform = await initializePlatform();
  const services=new PlatformServices(platform);await services.initialize();
  const storage=services.storage;
  const settings=new SettingsStore(storage);settings.value=services.save.settings.value;const environment=platform.language;let locale=effectiveLocale(settings.value.language,environment);
  document.documentElement.lang=locale;
  document.querySelector('#action')!.textContent=locale==='ru'?'Действие':'Action';
  const startButton=document.querySelector<HTMLButtonElement>('#start')!;
  startButton.disabled=true;
  startButton.textContent=locale==='ru'?'Начать':'Start';
  document.querySelector('#sprint')!.textContent=locale==='ru'?'Бег':'Sprint';
  document.querySelector('#pause')!.textContent=locale==='ru'?'Пауза':'Pause';
  const canvas = document.querySelector<HTMLCanvasElement>('#game')!;
  const attributes={alpha:false,antialias:false,depth:false,stencil:false,powerPreference:'default'} as const;
  const gl = (canvas.getContext('webgl2',attributes) ?? canvas.getContext('webgl',attributes)) as WebGLRenderingContext|null;
  if (!gl) throw new Error(locale==='ru'?'WebGL недоступен':'WebGL unavailable');
  const assets = await manifestTask;assets.configure(platform.mobile);
  const audio = new AudioSystem({meta:url=>assets.audioEntry(url),fetch:(url,priority)=>assets.fetch(url,priority,true)},platform.mobile);
  const input = new InputSystem(canvas, platform.mobile,platform.device.tv);
  let scene=new RoomScene(gl,assets,new TextureLoader(gl,assets,platform.mobile),platform.mobile);
  const ui=new Menu(settings,environment);
  const analytics=new RunAnalytics(services);
  const options=new URLSearchParams(location.search);let chapter=(options.get('chapter')??'upper') as Chapter;
  let seed=options.has('seed')?Number(options.get('seed')):Date.now();if(!Number.isSafeInteger(seed))throw Error('Invalid map seed');
  const forced=selectEvent(options),actor=options.get('actor');
  if(actor&&!enemySkins.includes(actor as EnemySkin))throw Error('Unknown actor skin');
  const random=new BlitzRandom(seed);random.tracing=import.meta.env.DEV||options.has('seed');
  const player=new Player(random),atmosphere=new Atmosphere(random,player.feel,true),simulation=new SimulationClock();
  let world=generateWorld(random,chapter,'',forced);
  if(options.has('seed')||actor){world.competitiveEligible=false;world.progress.eligible=false;}
  atmosphere.initializeMatch();let startupRng=random.snapshot();
  const enemies=new Enemies(random),events=new EventRuntime(world,player,atmosphere,enemies),death=new DeathSequence();
  let glimpses=new Glimpses(world.glimpses,random),collision:CollisionWorld,enemyCollision:CollisionWorld;
  let nextCamera=completeCameraPose(player),renderPlayer=drawCameraPose(nextCamera,player),sourceFloor=player.floor;
  const queryCamera=():QueryCamera=>({...nextCamera,zoom:player.feel.zoom,aspect:canvas.width/canvas.height,far:atmosphere.cameraFar});
  const queries:Visibility=new Visibility(()=>[...floors.pickTargets,...events.resources.objects.filter(o=>o.alive).map(o=>({id:o,triangles:o.triangles,pickMode:o.pickMode,hidden:o.hidden,obscurer:o.obscurer}))]);
  const floors:FloorStreamer=new FloorStreamer(scene,queries);collision=floors.collision;enemyCollision=floors.enemyCollision;
  events.resources.meshGeometry=path=>scene.scriptMeshGeometry(path);events.primaryHeld=()=>input.action&&!suppressAction;events.queries=queries;events.camera=queryCamera;
  events.interact=(target,threshold)=>heldInteraction(input.action&&!suppressAction,player.position,target,events.viewCamera(),queries,threshold);
  let vignetteId=assets.resolve('GFX/fog.jpg',locale);
  let loadedFiles=0;
  const rigBounds=assets.manifest.models[assets.resolve('GFX/npc/mental.b3d',locale)].bounds!;
  /** Streams the run: floors appear around the player as models arrive; nothing here waits. */
  const prepareRun=()=>{
    scene.clearRun();scene.signs.locale=locale;floors.reset(world.rooms,locale);
    scene.addGlimpses(glimpses.items,locale);
    enemies.modelBounds={min:[rigBounds.min[0],rigBounds.min[1],-rigBounds.max[2]],max:[rigBounds.max[0],rigBounds.max[1],-rigBounds.min[2]]};for(const enemy of enemies.items)enemy.modelBounds=enemies.modelBounds;
    scene.addCube([-3.5,-1,-.5],[.5,1,.5],assets.resolve('GFX/map/door.jpg',locale));
    scene.addCube([.34,-.7,-1.49],[.35,.35,.35],assets.resolve('GFX/map/label.jpg',locale));
    floors.setExtras(scene.extraTriangles);
    scene.enemies=enemies.items;scene.objects=events.resources.objects;
    scene.texture(vignetteId,0);for(const path of ['GFX/brickwall.jpg','GFX/sign.jpg','GFX/white.jpg','GFX/brickwall_a2.jpg'])scene.texture(assets.resolve(path,locale),2);
    floors.prefetch(player.position[1]);
    void scene.prepareEnemies(locale,1).catch(e=>console.warn('Rig unavailable',e));
    if(world.actions.includes(53))void scene.prepareScriptMesh('GFX/map/spider.x',locale).catch(()=>{});
    if(world.actions.includes(29))void scene.prepareScriptMesh('GFX/map/radio.x',locale).catch(()=>{});
  };
  /** What the first seconds of play need: nearby floors, script meshes, and (briefly) their textures. */
  const pump=()=>new Promise(r=>setTimeout(()=>{scene.textures.pump(8);r(0);},25));
  const runReady=async(textureWaitMs=6000)=>{
    const ys=[player.position[1],...(forced?[floorCoordinates(forced.floor,'global').y]:[])];
    const needs:Promise<unknown>[]=[];
    if(world.actions.includes(53))needs.push(scene.prepareScriptMesh('GFX/map/spider.x',locale));
    if(world.actions.includes(29))needs.push(scene.prepareScriptMesh('GFX/map/radio.x',locale));
    while(!floors.ensure(ys))await pump();
    await Promise.all(needs);
    const until=performance.now()+textureWaitMs;
    while(performance.now()<until&&[...floors.resident.values()].some(r=>Math.abs(r.inst.index*-2-ys[0])<8&&r.inst.textures.some((t:{ready:boolean;failed:boolean})=>!t.ready&&!t.failed)))await pump();
  };
  const developmentSpawn=()=>{
    if(forced){const c=floorCoordinates(forced.floor,'global'),candidates=[c.x-.5,c.startX===8?7.5:.5,c.endX===8?7.5:.5];
      for(const x of candidates){const ground=queries.linePick([x,c.y+.5,c.z],[0,-2,0]);if(ground){player.position=[x,ground.position[1]+.75,c.z];break;}}player.yaw=-90;}
    if(actor){const e=enemies.create(-1,player.position[0]+2,player.position[1]-.2,player.position[2],actor as EnemySkin);events.resources.own(-1,()=>enemies.remove(e));}
  };
  player.position=[...world.spawn];player.yaw=world.spawnYaw;
  if(chapter!=='upper'){atmosphere.gameStarted=true;atmosphere.deepMusic=true;}
  nextCamera=completeCameraPose(player);renderPlayer=drawCameraPose(nextCamera,player);let spawnPending=Boolean(forced||actor);
  const gameAudio=new GameAudio(audio,assets,locale,()=>player.position);const soundsReady=gameAudio.prepare().catch(e=>console.warn('Player sounds unavailable',e));events.channelPlaying=name=>gameAudio.channels.get(name)?.playing??false;
  let feedback=new FeedbackRenderer(gl);
  const refreshDynamic=()=>{const objects=events.resources.objects.filter(o=>o.alive&&!o.hidden&&o.type),triangles=objects.flatMap(o=>o.collisionTriangles),types=objects.flatMap(o=>o.collisionTriangles.map(()=>o.type));collision.setDynamic(triangles,types);enemyCollision.setDynamic(triangles,types);};
  player.beforeGravity=()=>enemies.update(player,queryCamera(),queries,enemyCollision);
  player.beforeLanding=()=>{atmosphere.ambientTick(player.position);const alive=!player.feel.killTimer;death.checkFall(player);if(alive&&player.feel.killTimer)analytics.lastCause='fall';};
  events.onObservation=(id,killed,skin,floor)=>analytics.event(id,killed,skin,floor);
  player.afterLanding=()=>{events.update(sourceFloor);if(events.finale.blocking){glimpses.sounds=[];death.sounds=[];refreshDynamic();return;}sourceFloor=events.playerFloor;glimpses.update(sourceFloor,player.position,queryCamera(),queries);death.update(player,atmosphere,nextCamera);refreshDynamic();};
  let started=false,userPaused=false,starting=false,fatalError=false,suppressAction=false,suppressUntil=0;let pendingLook={x:0,y:0};let rebuilding=false,lastAction=false,promptTime=0;
  const intro=new IntroSequence(),pauses=new PauseReasons(),pausePrompt=new PausePrompt();let resumeCheckpoint=false,freshRequired=false,introLast=0,pauseLast=0,hintUntil=0,hintMode=input.mode;
  const entry=document.createElement('section');entry.id='singleplayer-start';
  const chapterLabel=document.createElement('label');chapterLabel.textContent=locale==='ru'?'Начало: ':'Start: ';
  const chapterSelect=document.createElement('select');chapterSelect.id='chapter';
  for(const [value,en,ru]of [['upper','First area — Upper sector','Первая зона — Верхний сектор'],['lower','First area — Lower sector','Первая зона — Нижний сектор'],['second','Second area','Вторая зона']]){const option=document.createElement('option');option.value=value;option.textContent=locale==='ru'?ru:en;chapterSelect.append(option);}chapterSelect.value=chapter;chapterLabel.append(chapterSelect);
  let selectedSector:'Upper'|'Lower'=chapter==='lower'?'Lower':'Upper';chapterSelect.addEventListener('change',()=>{if(chapterSelect.value!=='second')selectedSector=chapterSelect.value==='lower'?'Lower':'Upper';});
  const skipLabel=document.createElement('label'),skipInput=document.createElement('input');skipInput.type='checkbox';skipInput.id='skip-intro';skipInput.checked=options.get('skipIntro')==='1';skipLabel.append(skipInput,locale==='ru'?' Пропустить вступление':' Skip intro');
  const chapterNote=document.createElement('p');chapterNote.textContent=locale==='ru'?'Все начала доступны. Рекорд засчитывается только с верхнего сектора.':'All starts are available. Only an upper-sector run can count toward a record.';
  entry.append(chapterLabel,skipLabel,chapterNote);document.body.append(entry);
  const introPanel=document.createElement('div');introPanel.id='intro-presentation';const introImage=document.createElement('img');introImage.alt='';introPanel.append(introImage);document.body.append(introPanel);
  const introImages=new Map<number,HTMLImageElement>();
  const introSrc=(n:number)=>assets.image(n?`GFX/intro${n}.jpg`:'GFX/scpdone.jpg',locale);
  async function prepareIntroImages(){
    for(const n of [0,...(!skipInput.checked&&chapterSelect.value==='upper'?[1,2,3,4,5]:[])])if(!introImages.has(n)){const img=new Image();img.src=introSrc(n);await img.decode();introImages.set(n,img);}
  }
  introImage.src=introSrc(0);introImage.draggable=false;introPanel.classList.add('ready');
  let introSkip=false,taps:number[]=[];const skipHint=document.createElement('p');skipHint.className='intro-skip';introPanel.append(skipHint);
  window.addEventListener('keydown',e=>{if(started&&intro.blocking&&intro.phase!=='ready'&&(e.code==='Enter'||e.code==='Space')&&!e.repeat){introSkip=true;e.preventDefault();}},true);
  introPanel.addEventListener('pointerdown',e=>{if(!started||!intro.blocking||intro.phase==='ready')return;e.preventDefault();const now=performance.now();taps=[...taps.filter(t=>now-t<1500),now];
    // Several taps, so one accidental touch never skips the original intro.
    if(taps.length>=3){introSkip=true;taps=[];}else{skipHint.textContent=ui.t('skipTaps').replace('{n}',String(3-taps.length));skipHint.dataset.shown=String(now);}});
  const showIntro=()=>{const isReady=intro.phase==='ready'||intro.phase==='ready-delay';
    if(!isReady&&intro.phase!=='play'&&!(skipHint.dataset.shown&&performance.now()-Number(skipHint.dataset.shown)<1500))skipHint.textContent=ui.t(input.mode==='touch'?'skipTouch':input.mode==='gamepad'?'skipPad':'skipKeys');skipHint.hidden=isReady;introPanel.hidden=intro.phase==='play';document.body.classList.toggle('intro-locked',intro.phase!=='play');introPanel.classList.toggle('ready',isReady);const n=isReady?0:intro.image;introImage.hidden=!isReady&&!n;if(!introImage.hidden&&introImage.dataset.n!==String(n)){introImage.src=introImages.get(n)?.src??introSrc(n);introImage.dataset.n=String(n);}};
  showIntro();
  const pauseLabel=document.createElement('p');pauseLabel.id='paused';pauseLabel.hidden=true;pauseLabel.textContent=locale==='ru'?'Пауза':'Paused';document.body.append(pauseLabel);
  const begin=async()=>{if(ui.active&&ui.screen!=='solo')return;if(!online.unlocked(chapterSelect.value)){online.offer(chapterSelect.value==='lower'?'section2':'section3','solo');return;}if(started||starting||pauses.paused||(ui.active&&ui.screen!=='solo'))return;starting=true;menuMusic.set(false);ui.busy=true;startButton.disabled=true;const shownAt=performance.now();introImage.src=introSrc(0);introImage.dataset.n='0';document.body.classList.add('scp-wait');try{
    if(platform.mobile||platform.device.tv)void platform.toggleFullscreen().catch(()=>{});
    await audio.setPaused(false);await audio.unlock();
    const playIntro=!skipInput.checked&&chapterSelect.value==='upper';if(playIntro)gameAudio.fetchNow(['SFX/intro1.ogg','SFX/intro2.ogg']);
    const art=prepareIntroImages().catch(e=>console.warn('Intro art unavailable',e));
    if(freshRequired||chapterSelect.value!==chapter){if(freshRequired&&!options.has('seed')&&!resumeCheckpoint)seed=Date.now();resumeCheckpoint=false;savedCheckpointRevision=0;rebuilding=true;gameAudio.resetRun();events.resources.reset();enemies.reset();glimpses.reset();death.reset();chapter=chapterSelect.value as Chapter;world=startRun(player,atmosphere,seed,chapter,forced,options.has('seed')||Boolean(actor));startupRng=random.snapshot();events.reset(world);events.checkpointIntent=null;events.checkpointRevision=0;events.endingFogLight=0;events.endingFogRange=2;glimpses=new Glimpses(world.glimpses,random);prepareRun();spawnPending=Boolean(forced||actor);rebuilding=false;freshRequired=false;}
    // The original "SCP" ready screen covers the last loading: at least 1.5 s, longer only if the first floors are not in yet.
    await Promise.all([runReady(),art,Promise.race([soundsReady,new Promise(r=>setTimeout(r,4000))])]);
    if(spawnPending){developmentSpawn();spawnPending=false;}nextCamera=completeCameraPose(player);renderPlayer=drawCameraPose(nextCamera,player);
    await new Promise(r=>setTimeout(r,Math.max(0,1500-(performance.now()-shownAt))));
    world.sourceMode.sector=selectedSector;
    intro.confirm(chapter,skipInput.checked,path=>gameAudio.emit({path},'IntroChannel'));
    started=true;analytics.start(world.competitiveEligible&&world.progress.eligible);hintUntil=performance.now()+Number(services.flags.hint_seconds)*1000;suppressAction=true;suppressUntil=performance.now()+100;ui.hasRun=true;ui.show('playing');entry.hidden=true;startButton.hidden=true;input.clear();introLast=0;simulation.reset();feedback.reset();showIntro();
  }catch(error){showError(error);console.warn(error);}finally{rebuilding=false;starting=false;ui.busy=false;startButton.disabled=false;document.body.classList.remove('scp-wait');pauseState();}};
  startButton.disabled=false;
  startButton.addEventListener('click',()=>{void begin();});
  window.addEventListener('keydown',e=>{if(['Space','Enter'].includes(e.code)&&!e.repeat&&!(e.target instanceof HTMLSelectElement)&&!(e.target instanceof HTMLInputElement))void begin();});
  canvas.addEventListener('pointerdown',()=>{void begin();});
  const clock = new FrameClock();
  let sdkOverlayPaused=false,platformPaused=platform.paused, contextLost=false, frames=0,presentationLast=0;let completedShown=false;
  function pauseState() {
    presentationLast=0;introLast=0;pauseLast=0;pauses.set('hidden',document.hidden);pauses.set('platform',platformPaused||sdkOverlayPaused||services.accountChanging);pauses.set('context',contextLost);pauses.set('user',userPaused);const paused=pauses.paused||ui.active;
    pauseLabel.hidden=!userPaused;feedback.reset();
    platform.gameplay(started&&!paused&&!intro.blocking&&!death.retryReady&&!events.finale.blocking);
    if(paused)pendingLook={x:0,y:0};
    input.consumePause();input.setPaused(paused); void audio.setPaused(pauses.paused||(ui.active&&started)).catch(console.warn); clock.reset(); simulation.reset();player.resetLook();
    if (paused && document.pointerLockElement) {heldPointerLock=false;document.exitPointerLock();}
  }
  document.addEventListener('visibilitychange', pauseState);
  window.addEventListener('blur',()=>{services.count('focusLosses');pauses.set('focus',true);pauseState();});
  window.addEventListener('focus',()=>{pauses.set('focus',false);pauseState();});
  let heldPointerLock=false;
  const releasePointerLock=()=>{heldPointerLock=false;if(document.pointerLockElement)document.exitPointerLock();};
  document.addEventListener('pointerlockchange',()=>{const locked=document.pointerLockElement===canvas;if(!locked&&heldPointerLock&&started)pauses.set('pointer-lock',true);if(locked)pauses.set('pointer-lock',false);heldPointerLock=locked;pauseState();});
  // Explicit click/tap acknowledgement also works on devices without pointer lock.
  canvas.addEventListener('pointerdown',()=>{if(pauses.has('focus')||pauses.has('pointer-lock')){pauses.set('focus',false);pauses.set('pointer-lock',false);pauseState();}});
  input.onDisconnect=()=>{if(started){userPaused=true;ui.show('pause');}pauseState();};
  platform.onPause(()=>{platformPaused=true;pauseState();});
  platform.onResume(()=>{platformPaused=false;pauseState();});
  canvas.addEventListener('webglcontextlost', e=>{services.count('contextLosses');void services.flush();e.preventDefault();contextLost=true;pauseState();});
  canvas.addEventListener('webglcontextrestored',()=>{void(async()=>{rebuilding=true;try{scene=new RoomScene(gl!,assets,new TextureLoader(gl!,assets,platform.mobile),platform.mobile);floors.rebind(scene);feedback=new FeedbackRenderer(gl!);feedback.gamma=settings.value.gamma;prepareRun();await runReady(0);for(const o of events.resources.objects)if(o.meshPath)await scene.prepareScriptMesh(o.meshPath,locale);contextLost=false;}catch(error){showError(error);}finally{rebuilding=false;pauseState();}})();});
  const deathPanel=document.createElement('div');deathPanel.id='death';deathPanel.hidden=true;
  const deathTitle=document.createElement('p');deathTitle.textContent=locale==='ru'?'ВЫ ПОГИБЛИ':'YOU DIED';
  const retryButton=document.createElement('button');retryButton.textContent=locale==='ru'?'Повторить':'Retry';
  deathPanel.append(deathTitle,retryButton);document.body.append(deathPanel);
  const restart=async()=>{
    if(rebuilding)return;rebuilding=true;analytics.finish();try{await services.showAd();}catch{}completedShown=false;document.body.classList.remove('finale-locked');presentation.hidden=true;completed.hidden=true;input.clear();pendingLook={x:0,y:0};userPaused=false;pauseLabel.hidden=true;deathPanel.hidden=true;
    
    gameAudio.resetRun();events.resources.reset();enemies.reset(true);glimpses.reset();death.reset();
    pausePrompt.close();savedCheckpointRevision=0;world=restartRun(player,atmosphere,world,forced);events.reset(world);glimpses=new Glimpses(world.glimpses,random);
    try{prepareRun();await runReady();analytics.start(world.chapter==='upper'&&world.competitiveEligible&&world.progress.eligible);developmentSpawn();nextCamera=completeCameraPose(player);renderPlayer=drawCameraPose(nextCamera,player);feedback.reset();status.hidden=true;}
    catch(error){showError(error);throw error;}
    finally{rebuilding=false;lastAction=false;simulation.reset();clock.reset();pauseState();}
  };
  retryButton.addEventListener('click',()=>{if(death.retryReady){ui.show('playing');void restart().catch(console.error);}});
  const presentation=document.createElement('div');presentation.id='finale-presentation';presentation.hidden=true;
  const logo=document.createElement('img');logo.src=assets.image('GFX/scplogo.png',locale);logo.alt='SCP';logo.draggable=false;
  const credit=document.createElement('p');presentation.append(logo,credit);document.body.append(presentation);
  const completed=document.createElement('section');completed.id='completed';completed.hidden=true;const completedTitle=document.createElement('p');completedTitle.textContent=locale==='ru'?'Игра пройдена':'Run completed';const menuButton=document.createElement('button');menuButton.textContent=locale==='ru'?'В меню':'Main menu';completed.append(completedTitle,menuButton);document.body.append(completed);
  const leaveRun=()=>{const showAd=completedShown;analytics.finish();void services.flush();gameAudio.resetRun();events.reset(world);enemies.reset();glimpses.reset();death.reset();scene.objects=events.resources.objects;scene.enemies=enemies.items;started=false;userPaused=false;deathShown=false;completedShown=false;freshRequired=true;pausePrompt.close();presentation.hidden=true;deathPanel.hidden=true;completed.hidden=true;intro.reset();showIntro();entry.hidden=false;startButton.hidden=false;releasePointerLock();input.clear();ui.hasRun=false;ui.show('main');pauseState();if(showAd)void services.showAd();};
  menuButton.addEventListener('click',leaveRun);
  ui.root.querySelector('#solo-controls')!.append(entry,startButton);
  const online=new PlatformMenu(ui,services);
  ui.root.querySelector('#death-slot')!.append(deathPanel);
  ui.root.querySelector('#complete-slot')!.append(completed);
  const continueButton=document.createElement('button');continueButton.className='menu-button';continueButton.dataset.t='continue';continueButton.hidden=true;ui.root.querySelector('.continue-slot')!.append(continueButton);continueButton.addEventListener('click',()=>ui.onResume());
  ui.onRetry=()=>{if(death.retryReady){ui.show('playing');void restart().catch(console.error);}};ui.onMenu=leaveRun;ui.onResume=()=>{userPaused=false;pausePrompt.close();suppressAction=true;suppressUntil=performance.now()+100;ui.show('playing');pauseState();void audio.unlock().catch(console.warn);};
  online.onCheckpoint=()=>{const cp=services.save.progress.checkpoint;if(!cp||cp.generator!==GENERATOR_VERSION)return;chapterSelect.value=cp.chapter;selectedSector=cp.sector;seed=cp.seed;resumeCheckpoint=true;freshRequired=true;skipInput.checked=true;void begin();};
  services.onOverlay=active=>{sdkOverlayPaused=active;pauseState();};services.onAccount=()=>{leaveRun();};
  platform.on('HISTORY_BACK',()=>{if(ui.screen==='playing'){userPaused=true;ui.show('pause');}else if(ui.screen==='main'||ui.screen==='pause')ui.show('tv-exit');else if(started)ui.show('pause');else ui.show('main');pauseState();});
  window.addEventListener('pagehide',()=>{void services.flush();});
  document.addEventListener('visibilitychange',()=>{if(document.hidden){services.count('backgrounds');void services.flush();}});
  let switching=false;
  const applySettings=async(value:Settings)=>{
    player.sensitivity=value.mouseSensitivity;player.invertY=value.invertY;input.lookJoystick=value.lookJoystick;input.deadzone=value.deadzone;input.haptics=value.haptics;if(!value.haptics)input.cancelHaptics();
    if(atmosphere.brightness!==value.brightness){const ratio=value.brightness/atmosphere.brightness;atmosphere.ambient*=ratio;atmosphere.brightness=value.brightness;}
    feedback.gamma=value.gamma;clock.limit=value.fpsLimit;audio.master.gain.value=value.masterVolume;audio.music.gain.value=value.musicVolume;audio.effects.gain.value=value.effectsVolume;
    const language=effectiveLocale(value.language,environment);
    if(language===locale)return;if(switching)return;switching=true;rebuilding=true;ui.busy=true;releasePointerLock();pauseState();
    try{locale=language;introImages.clear();introImage.dataset.n='';vignetteId=assets.resolve('GFX/fog.jpg',locale);prepareRun();if(started)await runReady(0);for(const o of events.resources.objects)if(o.meshPath)await scene.prepareScriptMesh(o.meshPath,locale);await gameAudio.setLocale(locale);void prepareIntroImages().catch(()=>{});logo.src=assets.image('GFX/scplogo.png',locale);showIntro();feedback.reset();localize();}
    catch(error){showError(error);}
    finally{switching=false;rebuilding=false;ui.busy=false;simulation.reset();clock.reset();pauseState();if(effectiveLocale(settings.value.language,environment)!==locale)void applySettings(settings.value);}
  };
  const hint=document.createElement('p');hint.id='control-hint';document.body.append(hint);
  function localize(){ui.translate();for(const [el,key]of [[startButton,'start'],[retryButton,'retry'],[menuButton,'mainMenu']]as const){el.dataset.t=key;el.textContent=ui.t(key);}const keys=['upper','lower','second']as const;for(let n=0;n<3;n++)chapterSelect.options[n].text=ui.t(keys[n]);chapterLabel.firstChild!.textContent=ui.t('choose')+': ';skipLabel.lastChild!.textContent=' '+ui.t('skip');chapterNote.textContent=ui.t('recordNote');for(const id of ['action','sprint','pause']as const)document.querySelector('#'+id)!.textContent=ui.t(id);}
  services.onSettings=value=>{settings.update(value);ui.locale=effectiveLocale(value.language,environment);localize();void applySettings(value);};
  ui.onSettings=value=>{services.count('settingsChanges');if(settings.value.language!==services.save.settings.value.language)services.count('languageChanges');services.updateSettings(value);void applySettings(value);};localize();document.querySelector('#loading-screen h1')!.textContent=ui.t('loading');document.querySelector('#loading-screen p')!.textContent=ui.t('loadingCopy');document.querySelector('#loading-screen button')!.textContent=ui.t('reload');void applySettings(settings.value);
  function showError(error:unknown){services.count('assetErrors');void services.flush();fatalError=true;const screen=document.querySelector<HTMLElement>('#loading-screen')!;screen.hidden=false;screen.querySelector('h1')!.textContent=ui.t('errorTitle');screen.querySelector('p')!.textContent=ui.t('errorCopy');const detail=screen.querySelector<HTMLElement>('#load-detail')!;detail.textContent=String(error);screen.querySelector('button')!.hidden=false;ui.busy=true;}
  const flushEvents=()=>{for(const command of events.audioCommands){if(command.kind==='sound')gameAudio.emit(command.cue,command.channel);else if(command.kind==='channel-volume')gameAudio.channels.get(command.channel)?.setVolume(command.value);else if(command.kind==='music-volume')gameAudio.musicChannel?.setVolume(command.value);else if(command.kind==='music-stop')gameAudio.stopMusic();else gameAudio.replaceMusic(command.path,command.loop);}};
  const metrics=new FrameMetrics();
  const diagnostics = {metrics,services,online,analytics,ui,settings,get locale(){return locale;},applySettings,get loadedFiles(){return loadedFiles;},get startChoiceIntent(){return {area:chapterSelect.value==='second'?'The Second':'The First',sector:selectedSector,skipIntro:skipInput.checked};},intro,pauses,advancePresentation:(ms:number)=>{world.competitiveEligible=false;world.progress.eligible=false;events.advancePresentation(ms);flushEvents();},get world(){return world;},seed,get startupRng(){return startupRng;},get atlasSize(){return scene.signs.size;},floors,events,enemies,get glimpses(){return glimpses;},death,queries,eventRegistry,restart,queryCamera,
    interact:(target:Parameters<typeof heldInteraction>[2],threshold:number)=>events.interact(target,threshold),
    atmosphere,gameAudio,get menuMusic(){return menuMusic;},get feedback(){return feedback;},random,get started(){return started;},get rebuilding(){return rebuilding;},get userPaused(){return userPaused;},player,simulation,get scene(){return scene;},get collision(){return collision;},platform,assets,audio,input,get textureCaps(){return scene.textures.caps;},get frames(){return frames;},gl};
  if(import.meta.env.DEV||options.has('seed')||options.has('debug')||platform.local)window.__scp = diagnostics;
  let ready=false,deathShown=false,savedCheckpointRevision=0;
  const menuMusic=new MenuMusic(audio,()=>assets.url(assets.manifest.audio.menu_theme.url));
  const onScreen=ui.onScreen;ui.onScreen=screen=>{services.count('screen_'+screen);menuMusic.set(screen!=='playing'&&!started&&!starting);onScreen(screen);queueMicrotask(pauseState);};
  menuMusic.set(true);
  function drawWorld(power=atmosphere.feedbackPower){
    twgl.resizeCanvasToDisplaySize(canvas,pixelRatio(canvas.clientWidth,canvas.clientHeight,window.devicePixelRatio,platform.mobile,gl!.getParameter?.(gl!.MAX_RENDERBUFFER_SIZE)||4096));
    const view=ui.active&&!started?{eye:world.spawn.map((v,i)=>v+(i===1?.58:0)),viewYaw:world.chapter==='lower'?90:-90,viewPitch:12,viewRoll:0,feel:{zoom:.85}}:renderPlayer;
    feedback.begin();scene.render(view,{ambient:atmosphere.ambient,fogNear:atmosphere.fogNear,fogFar:atmosphere.fogFar,ambientRGB:death.rgb,fogColor:atmosphere.fogColor,cameraFar:atmosphere.cameraFar});feedback.end(scene.texture(vignetteId,0).color!,power);metrics.record(performance.now());frames++;services.count('renderedFrames');
  }
  function frame(now:number) {
    requestAnimationFrame(frame);
    if (fatalError || document.hidden || platformPaused || sdkOverlayPaused || services.accountChanging || contextLost || rebuilding || pauses.has('focus')) {promptTime=now;presentationLast=0;introLast=0;return;}
    input.poll();ui.poll(now,input.mode);online.poll(now);
    platform.gameplay(started&&!pauses.paused&&!ui.active&&!intro.blocking&&!death.retryReady&&!events.finale.blocking);
    if(!input.action&&now>suppressUntil)suppressAction=false;
    const focusY=started?player.position[1]:world.spawn[1],idle=ui.active||!started;
    floors.update([focusY,...enemies.items.filter(e=>e.alive).map(e=>e.position[1])],idle?6:3);scene.textures.pump(idle?8:3);scene.setExtrasActive(Math.abs(focusY-world.spawn[1])<24);
    if(ui.active){const menuPause=input.consumePause();if(menuPause&&ui.screen==='pause'){ui.onResume();return;}pendingLook={x:0,y:0};simulation.reset();presentationLast=0;introLast=0;continueButton.hidden=!ui.hasRun||death.retryReady||events.finale.phase==='complete';if(clock.due(now))drawWorld(userPaused?.97:atmosphere.feedbackPower);if(!ready){ready=true;status.hidden=true;platform.ready();}return;}
    if(death.retryReady&&!deathShown){deathShown=true;online.milestone();releasePointerLock();deathPanel.hidden=false;ui.show('death');pauseState();return;}else if(!death.retryReady)deathShown=false;
    const pausePressed=input.consumePause(),actionPressed=input.action&&!lastAction;lastAction=input.action;
    if(death.retryReady&&(pausePressed||(input.mode==='gamepad'&&actionPressed))){void restart().catch(console.error);return;}
    if(pausePressed&&started){
      if(userPaused){userPaused=false;pausePrompt.close();pauseLast=0;pauseState();}
      else if(sourcePauseAllowed(player.feel.killTimer,atmosphere.gameStarted,world.timers[player.floor]??0,events.finale.blocking||intro.blocking)){userPaused=true;player.feel.blurTimer=250;pausePrompt.open();pauseLast=0;ui.show('pause');pauseState();return;}
      else if(player.feel.killTimer===0&&!intro.blocking&&!events.finale.blocking)pausePrompt.deny();
    }
    death.advancePrompt(promptTime?Math.min(250,now-promptTime):0);promptTime=now;deathPanel.hidden=!death.retryReady;deathTitle.style.opacity=String(death.blink/255);
    pauseLabel.hidden=!userPaused&&pausePrompt.timer===0&&!pauses.has('pointer-lock');pauseLabel.textContent=ui.t(pauses.has('pointer-lock')?'capture':'denied');pauseLabel.style.opacity=String((pausePrompt.timer||200)/255);
    if(userPaused||pauses.has('pointer-lock')){if(userPaused){pausePrompt.advance(pauseLast?Math.min(250,now-pauseLast):0);player.feel.blurTimer=250;if(clock.due(now))drawWorld(.97);}pauseLast=now;presentationLast=0;introLast=0;return;}
    if (input.consumeControllerWake()) {if(!started&&input.action)void begin();else void audio.unlock().catch(console.warn);}
    if(started&&intro.blocking){
      if((introSkip||pausePressed||(input.mode==='gamepad'&&actionPressed))&&intro.skipNow()){gameAudio.channels.get('IntroChannel')?.stop();gameAudio.channels.delete('IntroChannel');}
      introSkip=false;
      const channel=gameAudio.channels.get('IntroChannel');
      if(channel?.failed){showError(ui.t('loadError'));introLast=0;return;}
      intro.advance(introLast?Math.max(0,now-introLast):0,()=>gameAudio.channels.get('IntroChannel')?.playing??false);introLast=now;showIntro();simulation.reset();pendingLook={x:0,y:0};input.endFrame();
      if(!intro.blocking){hintUntil=now+Number(services.flags.hint_seconds)*1000;input.clear();player.resetLook();nextCamera=completeCameraPose(player);renderPlayer=drawCameraPose(nextCamera,player);introLast=0;}
      return;
    }
    if(hintMode!==input.mode){hintMode=input.mode;hintUntil=now+Number(services.flags.hint_seconds)*1000;}hint.hidden=now>hintUntil;hint.textContent=platform.device.tv&&input.mode!=='gamepad'?(locale==='ru'?'ТВ: ↑ ходьба/бег/стоп · ↓ стоп · ← → поворот · ОК действие · удержание ОК: обзор ↑ ↓ · Назад: пауза':'TV: ↑ walk/run/stop · ↓ stop · ← → turn · OK interact · hold OK: aim ↑ ↓ · Back pause'):ui.t(input.mode==='touch'?'touchHint':input.mode==='gamepad'?'gamepadHint':'keyboardHint');
    const factor=input.mode==='touch'?settings.value.touchSensitivity:1;const dx=input.look.x*factor,dy=input.look.y*factor;input.endFrame();
    pendingLook.x+=dx;pendingLook.y+=dy;
    let consumed=false;
    const presentationDelta=presentationLast?Math.max(0,now-presentationLast):0;presentationLast=now;
    const wasBlocked=events.finale.blocking;
    if(wasBlocked){const wasWhite=events.finale.phase==='white';events.advancePresentation(presentationDelta);flushEvents();simulation.reset();pendingLook={x:0,y:0};if(wasWhite&&!events.finale.blocking){refreshDynamic();glimpses.update(sourceFloor,player.position,queryCamera(),queries);death.update(player,atmosphere,nextCamera);renderPlayer=drawCameraPose(nextCamera,player);player.look(0,0);nextCamera=completeCameraPose(player);atmosphere.postTick();}}
    // A floor that is not built yet (only after a teleport or a slow download) holds the simulation, never skips it.
    const floorsReady=!started||floors.ready([player.position[1]])||floors.ensure([player.position[1]]);if(!floorsReady)simulation.reset();
    if(started&&!wasBlocked&&floorsReady)simulation.advance(now,()=>{
      if(death.retryReady||events.finale.blocking)return false;
      pausePrompt.gameplayTick();
      sourceFloor=player.floor;enemies.sounds=[];
      const spheres=enemies.items.map(e=>({id:e,position:[...e.position],radius:.2}));collision.setSpheres(spheres);enemyCollision.setSpheres([...spheres,{id:player,position:[...player.position],radius:.2}]);
      const analog=input.mode!=='keyboard'||platform.device.tv;
      const key=(...codes:string[])=>Number(codes.some(c=>input.keys.has(c)));
      const actions=analog?{forward:Math.max(0,-input.move.y),back:Math.max(0,input.move.y),left:Math.max(0,-input.move.x),right:Math.max(0,input.move.x)}:{forward:key('KeyW','ArrowUp'),back:key('KeyS','ArrowDown'),left:key('KeyA','ArrowLeft'),right:key('KeyD','ArrowRight')};
      const controls={...actions,sprint:Number(input.sprint),keyboardW:analog?Number(actions.forward>0):key('KeyW'),keyboardUp:analog?0:key('ArrowUp')};
      const desired=atmosphere.musicForFloor(player.floor);
      const created=gameAudio.updateMusic(desired,atmosphere.musicGain,atmosphere.gameStarted&&atmosphere.deepMusic,!atmosphere.gameStarted||atmosphere.musicOn);
      if(created&&atmosphere.deepMusic&&atmosphere.gameStarted)atmosphere.musicTimer=100;
      atmosphere.preTick();
      const look=input.mode==='gamepad'||platform.device.tv||(input.mode==='touch'&&input.lookJoystick)?{x:input.lookRate.x*8*(input.mode==='touch'?settings.value.touchSensitivity:settings.value.controllerSensitivity),y:input.lookRate.y*8*(input.mode==='touch'?settings.value.touchSensitivity:settings.value.controllerSensitivity)}:consumed?{x:0,y:0}:pendingLook;
      refreshDynamic();player.tick(controls,collision);analytics.tick(simulation.step,player,world,input.mode);
      if(events.checkpointIntent&&events.checkpointRevision!==savedCheckpointRevision){savedCheckpointRevision=events.checkpointRevision;services.checkpoint({chapter:events.checkpointIntent.area==='The Second'?'second':'lower',seed,generator:GENERATOR_VERSION,sector:events.checkpointIntent.sector,eligible:false});}
      enemies.resolve(enemyCollision,player);events.resources.commit();
      renderPlayer=death.camera?{eye:death.camera.eye,viewYaw:death.camera.yaw,viewPitch:death.camera.pitch,viewRoll:death.camera.roll,feel:{zoom:player.feel.zoom}}:drawCameraPose(nextCamera,player);
      if(!death.camera&&events.cameraTurns.length){const turned=turnCameraPose({eye:renderPlayer.eye,yaw:renderPlayer.viewYaw,pitch:renderPlayer.viewPitch,roll:renderPlayer.viewRoll},events.cameraTurns);renderPlayer={...renderPlayer,viewYaw:turned.yaw,viewPitch:turned.pitch,viewRoll:turned.roll};}
      if(!events.finale.blocking){player.look(look.x,look.y);nextCamera=death.camera??completeCameraPose(player);}consumed=true;
      audio.listener(renderPlayer.eye,renderPlayer.viewYaw,renderPlayer.viewPitch);
      for(const cue of [...atmosphere.sounds,...player.feel.sounds,...enemies.sounds])gameAudio.emit(cue);
      flushEvents();
      for(const cue of [...glimpses.sounds,...death.sounds])gameAudio.emit(cue);
      gameAudio.musicChannel?.setVolume(atmosphere.musicGain);if(death.channelGain!==null)gameAudio.deathGain(death.channelGain);if(death.sounds.length||events.haptic)input.rumble();if(events.finale.blocking)return false;atmosphere.postTick();
    });
    const view=events.finale.view;document.body.classList.toggle('finale-locked',events.finale.blocking);presentation.hidden=view==='world'||events.finale.phase==='complete';presentation.style.background=view==='white'?'#fff':'#000';logo.hidden=view!=='logo';credit.hidden=view!=='credit';credit.style.opacity=String(events.finale.alpha);credit.textContent=ui.t(events.finale.text==='Created by JackFastGame'?'created':'thanks');
    completed.hidden=events.finale.phase!=='complete';if(!completed.hidden&&!completedShown){completedShown=true;services.complete(analytics.eligible&&world.competitiveEligible&&world.progress.eligible,analytics.elapsed);analytics.finish(true);online.milestone();releasePointerLock();gameAudio.resetRun();input.clear();ui.show('complete');pauseState();}
    if(consumed)pendingLook={x:0,y:0};
    // Source's 31-step Delay-20 loop renders its back buffer without Flip.
    if(events.finale.phase==='white'||events.finale.phase==='complete'||(events.finale.phase==='credits'&&view!=='world'))return;
    if(!clock.due(now))return;
    drawWorld();input.endFrame();
    if (!ready) { ready=true; status.hidden=true; platform.ready(); }
  }
  await Promise.all([document.fonts.load('500 20px Oswald'),document.fonts.load('400 12px \"Roboto Mono\"')]);
  services.count('loadMs',performance.now()-bootAt);
  document.body.classList.toggle('desktop',!platform.mobile&&!platform.device.tv);
  ui.show(options.has('seed')&&!options.has('menu')?'solo':'main');document.getElementById('boot-shell')?.remove();
  // World streaming starts once the menu is up, so it never competes with the menu's own files.
  prepareRun();
  const ref=platform.environment.referrer;if(ref){services.count('promotionEntries');if(['disable_ads','private_rooms'].includes(ref.inappId)||ref.intent==='shop')ui.show('shop');else if(ref.intent==='leaderboards'){ui.show('leaderboards');void online.loadLeaderboard();}else if(ref.intent==='multiplayer')online.multiplayer();}
  if(typeof platform.environment.payload==='string'&&/^room:[A-Z0-9]{4,16}$/.test(platform.environment.payload))online.multiplayer();pauseState(); requestAnimationFrame(frame);
}
main().catch(error=>{
  console.error(error);
  const screen=document.querySelector<HTMLElement>('#loading-screen')!;screen.hidden=false;screen.querySelector('h1')!.textContent=document.documentElement.lang==='ru'?'Передача прервана':'Transmission interrupted';screen.querySelector('#load-detail')!.textContent=String(error);screen.querySelector('button')!.hidden=false;
});
