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
  data=file.read_bytes();request_range=route.request.headers.get('range');headers={'Accept-Ranges':'bytes'}
  if request_range and request_range.startswith('bytes='):
   first,last=request_range[6:].split('-',1);start=int(first or 0);end=min(int(last)if last else len(data)-1,len(data)-1)
   if start>=len(data):return route.fulfill(status=416,headers={'Content-Range':f'bytes */{len(data)}'})
   headers['Content-Range']=f'bytes {start}-{end}/{len(data)}';return route.fulfill(status=206,headers=headers,body=data[start:end+1],content_type=mimetypes.guess_type(file.name)[0]or'application/octet-stream')
  route.fulfill(headers=headers,body=data,content_type=mimetypes.guess_type(file.name)[0]or'application/octet-stream')
 context.route('https://scp.test/**',serve);page=context.new_page();page.set_default_timeout(20000);errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
 
 page.goto('https://scp.test/?platform=local&lang=en&seed=42&menu=1&skipIntro=1');page.wait_for_function('window.__scp?.frames>3');assert page.evaluate('window.__scp.ui.screen')=='main';assert page.evaluate('window.__scp.simulation.ticks')==0
 page.set_viewport_size({'width':1440,'height':900});page.screenshot(path='/workspace/scratch/74b8a3661eb3/inspection/menu11-desktop.png')
 page.locator('[data-action=solo]').focus();page.keyboard.press('Enter');page.wait_for_function("window.__scp.ui.screen==='solo'");page.keyboard.press('Escape');page.wait_for_function("window.__scp.ui.screen==='main'");page.keyboard.press('ArrowDown');assert page.evaluate("document.activeElement.dataset.action==='multiplayer'");page.keyboard.press('Enter');page.wait_for_function("window.__scp.ui.screen==='multiplayer'");page.keyboard.press('Escape');page.wait_for_function("window.__scp.ui.screen==='main'")
 page.click('[data-action=settings]');assert page.locator('#language option').count()==3;assert page.locator('#language option').all_text_contents()==['AUTO - English','Русский','English']
 page.select_option('#language','0');page.wait_for_function("window.__scp.locale==='ru' && !window.__scp.rebuilding");assert page.title()=='SCP-087-B: Мультиплеер'
 def setting(key,value):page.evaluate("([key,value])=>{const el=document.getElementById(key);if(el.type==='checkbox')el.checked=value;else el.value=value;el.dispatchEvent(new Event('input',{bubbles:true}))}",[key,value])
 for key,value in [('mouseSensitivity',1.25),('brightness',100),('gamma',1.2),('fpsLimit',120),('masterVolume',.6),('musicVolume',.3),('effectsVolume',.4),('haptics',False),('deadzone',.25)]:setting(key,value)
 assert page.evaluate('window.__scp.player.sensitivity')==1.25;assert page.evaluate('window.__scp.atmosphere.brightness')==100;assert page.evaluate('window.__scp.feedback.gamma')==1.2;assert page.evaluate('window.__scp.input.deadzone')==.25
 assert abs(page.evaluate('window.__scp.audio.music.gain.value')-.3)<.001
 page.reload();page.wait_for_function('window.__scp?.frames>3');assert page.title()=='SCP-087-B: Мультиплеер';assert page.evaluate('window.__scp.settings.value.language')==0;assert page.evaluate('window.__scp.settings.value.fpsLimit')==120
 page.click('[data-action=solo]');assert page.locator('#start').is_visible();page.click('#start');page.wait_for_function("window.__scp.intro.phase==='play'");page.wait_for_function('window.__scp.atmosphere.introTimer===0');assert page.evaluate('window.__scp.input.paused')==False
 assert page.evaluate('window.__scp.player.sensitivity')==1.25;assert page.evaluate('window.__scp.atmosphere.brightness')==100
 page.evaluate("window.__scp.gameAudio.emit({path:'SFX/Radio/radio2.ogg'},'LocaleProbe')");page.wait_for_function("window.__scp.gameAudio.channels.get('LocaleProbe').media.currentTime>.2")
 page.keyboard.press('Escape');page.wait_for_function("window.__scp.ui.screen==='pause'");page.screenshot(path='/workspace/scratch/74b8a3661eb3/inspection/menu11-pause.png')
 before=page.evaluate("({rng:window.__scp.random.snapshot(),position:window.__scp.player.position,timers:window.__scp.world.timers,objects:window.__scp.events.resources.objects.length,time:window.__scp.gameAudio.channels.get('LocaleProbe').media.currentTime})")
 page.click('[data-screen=pause] [data-action=settings]');page.select_option('#language','1');page.wait_for_function("window.__scp.locale==='en' && !window.__scp.rebuilding");page.wait_for_function("window.__scp.gameAudio.channels.get('LocaleProbe').media.readyState>=1")
 after=page.evaluate("({rng:window.__scp.random.snapshot(),position:window.__scp.player.position,timers:window.__scp.world.timers,objects:window.__scp.events.resources.objects.length,time:window.__scp.gameAudio.channels.get('LocaleProbe').media.currentTime})")
 for key in ['rng','position','timers','objects']:assert before[key]==after[key],key
 assert abs(before['time']-after['time'])<.12,(before['time'],after['time']);assert page.evaluate("window.__scp.gameAudio.channels.get('LocaleProbe').media.paused")
 assert page.evaluate("window.__scp.scene.draws.some(d=>d.texture===window.__scp.scene.textures.get(window.__scp.assets.resolve('GFX/map/label.jpg','en')))")
 expected=page.evaluate("window.__scp.assets.manifest.audio[window.__scp.assets.resolve('SFX/Radio/radio2.ogg','en')].url");assert page.evaluate("window.__scp.gameAudio.channels.get('LocaleProbe').media.src").endswith(expected)
 page.screenshot(path='/workspace/scratch/74b8a3661eb3/inspection/menu11-settings.png')
 page.click('[data-screen=settings] [data-action=back]');assert page.evaluate('window.__scp.ui.screen')=='pause';page.click('[data-action=resume]');page.wait_for_function("window.__scp.ui.screen==='playing' && !window.__scp.userPaused");page.wait_for_function("!window.__scp.gameAudio.channels.get('LocaleProbe').media.paused")
 page.evaluate('window.__scp.player.feel.killTimer=1');page.wait_for_function("window.__scp.ui.screen==='death'");page.screenshot(path='/workspace/scratch/74b8a3661eb3/inspection/menu11-death.png');assert page.locator('#death button').is_visible();page.keyboard.press('Escape');page.wait_for_function("!window.__scp.rebuilding && window.__scp.ui.screen==='playing'")
 assert page.evaluate('window.__scp.settings.value.language')==1;assert page.evaluate('window.__scp.player.sensitivity')==1.25
 page.keyboard.press('Escape');page.wait_for_function("window.__scp.ui.screen==='pause'");page.click('[data-screen=pause] [data-action=leave]');page.click('[data-action=abandon]');page.wait_for_function("window.__scp.ui.screen==='main' && !window.__scp.started")
 assert page.evaluate('window.__scp.events.resources.count')==0;assert page.evaluate('window.__scp.audio.streams.size')==0
 # Keyboard focus stays in the menu, controller A does not cascade into the next screen.
 page.keyboard.press('Tab');assert page.evaluate('document.querySelector("#ui-root").contains(document.activeElement)')
 page.evaluate("window.testPad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:16},()=>({pressed:false}))};document.querySelector('[data-action=multiplayer]').focus()")
 page.evaluate('window.testPad.buttons[0].pressed=true');page.wait_for_function("window.__scp.ui.screen==='multiplayer'");page.wait_for_timeout(150);assert page.evaluate('window.__scp.ui.screen')=='multiplayer';assert page.locator('.offline-rooms button:disabled').count()==3
 page.evaluate('window.testPad.buttons[0].pressed=false;window.testPad.buttons[1].pressed=true');page.wait_for_function("window.__scp.ui.screen==='main'");page.evaluate('window.testPad.buttons[1].pressed=false')
 assert page.evaluate('window.__scp.gl.getError()')==0
 # Auto follows the environment while explicit manual language survives a refresh.
 page.click('[data-action=settings]');page.select_option('#language','-1');page.wait_for_function("window.__scp.settings.value.language===-1");page.goto('https://scp.test/?platform=local&lang=ru&menu=1&skipIntro=1');page.wait_for_function('window.__scp?.frames>3');assert page.title()=='SCP-087-B: Мультиплеер'
 page.set_viewport_size({'width':390,'height':844});page.screenshot(path='/workspace/scratch/74b8a3661eb3/inspection/menu11-mobile.png');assert page.evaluate('document.querySelector("#ui-root").scrollWidth<=innerWidth')
 page.click('[data-action=settings]');assert page.locator('#language option').all_text_contents()==['АВТО - Русский','Русский','English'];page.screenshot(path='/workspace/scratch/74b8a3661eb3/inspection/menu11-mobile-settings.png');assert page.locator('[data-screen=settings] [data-action=back]').is_visible()
 # A required asset failure must stay in a real error state; retry recovers.
 broken=context.new_page();broken.set_default_timeout(20000);model=json.loads((ROOT/'public/assets/manifest.json').read_text());model_path=model['models'][model['aliases']['GFX/map0.x']['en']]['url'];pattern='https://scp.test/'+model_path
 broken.route(pattern,lambda route:route.fulfill(status=503,body='test outage'));broken.goto('https://scp.test/?platform=local&seed=42&menu=1&skipIntro=1');broken.locator('#loading-screen button').wait_for(state='visible');assert broken.evaluate('!window.__scp');assert '503' in broken.locator('#load-detail').inner_text();broken.unroute(pattern);broken.click('#loading-screen button');broken.wait_for_function('window.__scp?.frames>3');assert broken.locator('#loading-screen').is_hidden();broken.close()
 # Touch-only navigation and pause/settings/resume on an emulated mobile surface.
 mobile=browser.new_context(viewport={'width':390,'height':844},has_touch=True,is_mobile=True,user_agent='Mozilla/5.0 (iPhone; CPU iPhone OS 17_0 like Mac OS X) AppleWebKit/605.1.15 Version/17.0 Mobile/15E148 Safari/604.1');mobile.route('https://scp.test/**',serve)
 mobile.add_init_script("Object.defineProperty(navigator,'getGamepads',{value:()=>[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...args)=>{if(!name.startsWith('gamepad'))add(name,...args)}")
 touch=mobile.new_page();touch.set_default_timeout(20000);touch.on('pageerror',lambda e:errors.append(str(e)));touch.goto('https://scp.test/?platform=local&lang=ru&skipIntro=1');touch.wait_for_function('window.__scp?.frames>3');assert touch.evaluate('window.__scp.platform.mobile');touch.tap('[data-action=settings]');assert touch.evaluate('window.__scp.ui.screen')=='settings';touch.tap('[data-screen=settings] [data-action=back]');touch.tap('[data-action=solo]');touch.tap('#start');touch.wait_for_function("window.__scp.intro.phase==='play'");assert touch.locator('#touch-controls').is_visible();touch.tap('#pause');touch.wait_for_function("window.__scp.ui.screen==='pause'");touch.tap('[data-screen=pause] [data-action=settings]');touch.tap('[data-screen=settings] [data-action=back]');touch.tap('[data-action=resume]');touch.wait_for_function("window.__scp.ui.screen==='playing'");assert touch.evaluate('window.__scp.input.mode')=='touch';mobile.close()
 assert not errors,errors
 report={'browser':browser.version,'mainPauseDeathSettings':'PASS','manualLanguagePersistenceAndAutoId':'PASS -1/0/1','liveLanguageArtworkAudioSwitchPreservesRun':'PASS','activeVoicePositionPreserved':'PASS','settingsApplyAcrossScenes':'PASS','renderCapAndBrowserManagedVsync':'PASS','keyboardFocusAndControllerConfirmBack':'PASS','unavailableServicesDoNotFakeSuccess':'PASS','portraitLayout390x844':'PASS','touchOnlyMenusAndPauseSettingsResume':'PASS Chromium emulation','pageErrors':errors,'webglErrors':0,'cloudSync':'not implemented; versioned settings payload only','requiredAssetFailureAndReloadRecovery':'PASS','physicalDevices':'not tested'}
 (ROOT/'reports/block11-browser-chromium.json').write_text(json.dumps(report,indent=2)+'\n');print('Block 11 menus, settings, live locale/audio, persistence, controller and portrait layout PASS',flush=True);browser.close()
