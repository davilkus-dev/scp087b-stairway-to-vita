"""Real MP3 intro playback, source pause gates, all selectable starts and cleanup.
Earlier suites separately test movement/collision/events; no native EXE claim.
"""
import os,json,mimetypes,time
from pathlib import Path
from urllib.parse import urlparse,unquote
from playwright.sync_api import sync_playwright
ROOT=Path(__file__).resolve().parents[1]
with sync_playwright()as p:
 args={'headless':True,'args':['--no-sandbox','--disable-audio-output','--disable-features=AudioServiceOutOfProcess','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']}
 if os.getenv('CHROMIUM_PATH'):args['executable_path']=os.environ['CHROMIUM_PATH']
 browser=p.chromium.launch(**args);context=browser.new_context(viewport={'width':800,'height':600})
 context.add_init_script("""Object.defineProperty(navigator,'getGamepads',{value:()=>window.testPad?[window.testPad]:[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...args)=>{if(!name.startsWith('gamepad'))add(name,...args)};
 window.sdkEvents={};window.YaGames={init:async()=>({environment:{i18n:{lang:new URLSearchParams(location.search).get('lang')||'en'}},deviceInfo:{isMobile:()=>false,isTablet:()=>false},features:{LoadingAPI:{ready:()=>{}}},on:(name,cb)=>window.sdkEvents[name]=cb})};""")
 def serve(route):
  path=unquote(urlparse(route.request.url).path).lstrip('/')or'index.html'
  if path=='sdk.js':return route.fulfill(body='',content_type='application/javascript')
  file=(ROOT/'dist'/path).resolve()
  if not file.is_relative_to((ROOT/'dist').resolve())or not file.is_file():return route.fulfill(status=404,body='missing')
  route.fulfill(body=file.read_bytes(),content_type=mimetypes.guess_type(file.name)[0]or'application/octet-stream')
 context.route('https://scp.test/**',serve);page=context.new_page();page.set_default_timeout(20000);errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
 results=[]
 for lang in ([] if os.getenv('BLOCK10_STARTS_ONLY') else ['en','ru']):
  print('Real intro',lang,flush=True);page.goto(f'https://scp.test/?seed=42&lang={lang}');page.wait_for_function('window.__scp?.frames>3')
  initial=page.evaluate('({rng:window.__scp.random.snapshot(),position:window.__scp.player.position,ticks:window.__scp.simulation.ticks})');assert initial['ticks']==0
  assert page.locator('#intro-presentation.ready').is_visible();assert page.evaluate('document.querySelector("#intro-presentation img").naturalWidth')>0
  page.keyboard.press('w');page.wait_for_timeout(80);assert not page.evaluate('window.__scp.started');assert page.evaluate('window.__scp.random.snapshot()')==initial['rng']
  page.evaluate("""(()=>{const s=window.__scp;s.introTrace=[];const advance=s.intro.advance.bind(s.intro);s.intro.advance=(...a)=>{const before=s.intro.phase+':'+s.intro.image;advance(...a);if(before!==s.intro.phase+':'+s.intro.image)s.introTrace.push([s.intro.phase,s.intro.image,s.simulation.ticks]);}})()""")
  if lang=='en':page.keyboard.press('Space')
  else:page.evaluate("window.testPad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:10},(_,i)=>({pressed:i===0}))}")
  page.wait_for_function("window.__scp.intro.phase==='voice1'");page.evaluate('if(window.testPad)window.testPad.buttons[0].pressed=false')
  page.wait_for_function('window.__scp.gameAudio.channels.get("IntroChannel")?.media.currentTime>0');assert page.evaluate('window.__scp.simulation.ticks')==0
  first_src=page.evaluate('window.__scp.gameAudio.channels.get("IntroChannel").media.src');print('Voice 1 playing',lang,flush=True)
  # No manual pause in a nested intro loop; mandatory owners still suspend it.
  page.keyboard.press('Escape');assert not page.evaluate('window.__scp.userPaused')
  page.evaluate("window.sdkEvents.game_api_pause();window.testHidden=true;Object.defineProperty(document,'hidden',{get:()=>window.testHidden,configurable:true});document.dispatchEvent(new Event('visibilitychange'))")
  page.wait_for_function("window.__scp.audio.context.state==='suspended'");phase=page.evaluate('window.__scp.intro.phase');position=page.evaluate('window.__scp.gameAudio.channels.get("IntroChannel").media.currentTime');page.wait_for_timeout(100)
  page.evaluate('window.sdkEvents.game_api_resume()');page.wait_for_timeout(80);assert page.evaluate("window.__scp.audio.context.state==='suspended'");assert abs(page.evaluate('window.__scp.gameAudio.channels.get("IntroChannel").media.currentTime')-position)<.03;assert page.evaluate('window.__scp.intro.phase')==phase
  page.evaluate("window.testHidden=false;document.dispatchEvent(new Event('visibilitychange'))");page.wait_for_function("window.__scp.audio.context.state==='running'")
  page.keyboard.down('w');page.wait_for_function("window.__scp.intro.phase==='voice2'",timeout=60000);page.wait_for_function('window.__scp.gameAudio.channels.get("IntroChannel")?.media.currentTime>0');second_src=page.evaluate('window.__scp.gameAudio.channels.get("IntroChannel").media.src');print('Voice 2 playing',lang,flush=True)
  assert page.evaluate('window.__scp.simulation.ticks')==0;assert page.evaluate('window.__scp.random.snapshot()')==initial['rng'];assert page.evaluate('window.__scp.player.position')==initial['position']
  page.wait_for_function("window.__scp.intro.phase==='play'",timeout=60000);page.keyboard.up('w');page.wait_for_function('window.__scp.atmosphere.introTimer===0');trace=page.evaluate('window.__scp.introTrace')
  assert [row[1]for row in trace if row[0]=='reverse']==[5,4,3,2,1],trace
  assert [row[1]for row in trace if row[0]=='forward']==[1,2,3,4,5],trace
  assert all(row[2]==0 for row in trace);assert page.evaluate('window.__scp.player.position[0]')==-2.5;assert page.locator('#intro-presentation').is_hidden()
  assert page.evaluate('window.__scp.gl.getError()')==0;results.append({'locale':lang,'voice1':Path(urlparse(first_src).path).name,'voice2':Path(urlparse(second_src).path).name,'imageOrder':trace,'gameplayFrozenThroughIntro':True})
 # Minimal start selector uses normal generated chapters without URL cheats.
 starts=[]
 for chapter in ['upper','lower','second']:
  page.goto('https://scp.test/?platform=local&seed=42&skipIntro=1');page.wait_for_function('window.__scp?.frames>3')
  if chapter=='second':page.select_option('#chapter','lower')
  page.select_option('#chapter',chapter);page.click('#start');page.wait_for_function("window.__scp.intro.phase==='play' && !window.__scp.rebuilding")
  assert page.evaluate('window.__scp.world.chapter')==chapter;assert not page.evaluate('window.__scp.world.competitiveEligible');page.wait_for_function('window.__scp.atmosphere.introTimer===0');assert page.evaluate('window.__scp.gl.getError()')==0
  if chapter=='second':assert page.evaluate('window.__scp.startChoiceIntent.sector')=='Lower';assert page.evaluate('window.__scp.world.sourceMode.sector')=='Lower'
  # Manual pause rejected on an active scare; mandatory platform pause succeeds.
  page.evaluate('window.__scp.atmosphere.gameStarted=true;window.__scp.world.timers[window.__scp.player.floor]=2');page.keyboard.press('Escape');page.wait_for_timeout(80);assert not page.evaluate('window.__scp.userPaused');assert "pause" in page.locator('#paused').inner_text().lower()
  page.evaluate('window.__scp.world.timers[window.__scp.player.floor]=0');page.keyboard.press('Escape');page.wait_for_function('window.__scp.userPaused');ticks=page.evaluate('window.__scp.simulation.ticks')
  page.evaluate("window.dispatchEvent(new Event('blur'))");page.keyboard.press('Escape');page.wait_for_timeout(50);assert page.evaluate('window.__scp.userPaused');assert page.evaluate('window.__scp.simulation.ticks')==ticks
  page.evaluate("window.dispatchEvent(new Event('focus'))");page.wait_for_timeout(50);assert page.evaluate('window.__scp.userPaused');page.keyboard.press('Escape');page.wait_for_function('!window.__scp.userPaused');starts.append(chapter)
 # Pointer-lock loss owns its pause; an explicit canvas acknowledgement clears it.
 page.click('#game');page.wait_for_function('document.pointerLockElement!==null');page.evaluate('document.exitPointerLock()');page.wait_for_function('window.__scp.pauses.has("pointer-lock")');ticks=page.evaluate('window.__scp.simulation.ticks');page.wait_for_timeout(100);assert page.evaluate('window.__scp.simulation.ticks')==ticks
 page.dispatch_event('#game','pointerdown',{'pointerId':77,'pointerType':'touch'});page.wait_for_function('!window.__scp.pauses.has("pointer-lock")');page.wait_for_function(f'window.__scp.simulation.ticks>{ticks}')
 # A held action preceding death must not become a synthetic fresh Retry press.
 page.evaluate("window.testPad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:10},(_,i)=>({pressed:i===0}))}");page.wait_for_function('window.__scp.input.action');page.wait_for_timeout(50);page.evaluate('window.__scp.player.feel.killTimer=1');page.wait_for_function('window.__scp.death.retryReady');page.wait_for_timeout(100);assert page.evaluate('window.__scp.death.retryReady');assert page.evaluate('document.pointerLockElement===null')
 page.evaluate('window.testPad.buttons[0].pressed=false');page.wait_for_function('!window.__scp.input.action');page.evaluate('window.testPad.buttons[0].pressed=true');page.wait_for_function('!window.__scp.rebuilding && !window.__scp.death.retryReady');assert page.evaluate('window.__scp.world.sourceMode.sector')=='Lower'
 # The hidden sector can change even when the chapter ends on its initial value.
 page.goto('https://scp.test/?platform=local&seed=42&chapter=second&skipIntro=1');page.wait_for_function('window.__scp?.frames>3');before=page.evaluate('window.__scp.startupRng');page.select_option('#chapter','lower');page.select_option('#chapter','second');page.click('#start');page.wait_for_function("window.__scp.intro.phase==='play'");assert page.evaluate('window.__scp.world.sourceMode.sector')=='Lower';assert page.evaluate('window.__scp.startupRng')==before
 assert not errors,errors
 report={'browser':browser.version,'gpu':'Chromium software GPU','actualIntroPlayback':results,'normalStartSelector':starts,'hiddenSectorPreferenceAndRetry':'PASS','pointerLockPauseAndAcknowledgement':'PASS','heldGamepadDoesNotAutoRetry':'PASS','manualScarePauseAndIndependentLifecycleReasons':'PASS','pageErrors':errors,'webglErrors':0,'nativeExecutableOrPhysicalDevices':'not tested'}
 name='block10-starts-chromium.json'if os.getenv('BLOCK10_STARTS_ONLY')else'block10-browser-chromium.json'
 (ROOT/'reports'/name).write_text(json.dumps(report,indent=2)+'\n');print('Block 10 '+('start/pause/pointer-lock/held-controller retry'if os.getenv('BLOCK10_STARTS_ONLY')else'real EN/RU intros, ready input lock, chapter starts and pause fidelity')+' PASS',flush=True);browser.close()
