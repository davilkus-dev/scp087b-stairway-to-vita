"""Block 9 production GPU/audio/input integration; late thresholds are accelerated.
C++ traces cover unskipped puzzle/control timelines and the complete Delay-16 loop.
"""
import os,json,mimetypes,io
from pathlib import Path
from urllib.parse import urlparse,unquote
from PIL import Image,ImageChops
from playwright.sync_api import sync_playwright
ROOT=Path(__file__).resolve().parents[1]
with sync_playwright()as p:
 args={'headless':True,'args':['--no-sandbox','--disable-audio-output','--disable-features=AudioServiceOutOfProcess','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']}
 if os.getenv('CHROMIUM_PATH'):args['executable_path']=os.environ['CHROMIUM_PATH']
 browser=p.chromium.launch(**args);context=browser.new_context(viewport={'width':800,'height':600})
 context.add_init_script("Object.defineProperty(navigator,'getGamepads',{value:()=>[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...a)=>{if(!name.startsWith('gamepad'))add(name,...a)}")
 def serve(route):
  path=unquote(urlparse(route.request.url).path).lstrip('/')or'index.html';file=(ROOT/'dist'/path).resolve()
  if not file.is_relative_to((ROOT/'dist').resolve())or not file.is_file():return route.fulfill(status=404,body='missing')
  route.fulfill(body=file.read_bytes(),content_type=mimetypes.guess_type(file.name)[0]or'application/octet-stream')
 context.route('https://scp.test/**',serve);page=context.new_page();page.set_default_timeout(20000);errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
 def boot(name,floor,lang='en',chapter='second'):
  print('Boot',name,lang,flush=True);page.goto(f'https://scp.test/?platform=local&skipIntro=1&seed=42&chapter={chapter}&event={name}&eventFloor={floor}&lang={lang}');page.wait_for_function('window.__scp?.frames>3')
  page.evaluate("""(()=>{const s=window.__scp;s.cues=[];const emit=s.gameAudio.emit.bind(s.gameAudio);s.gameAudio.emit=(cue,...args)=>{const c=emit(cue,...args);s.cues.push({path:cue.path,channel:c});return c;};window.pad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:10},()=>({pressed:false}))};Object.defineProperty(navigator,'getGamepads',{value:()=>[window.pad],configurable:true});})()""")
  page.click('#start');page.wait_for_function('window.__scp.started');page.evaluate('window.__scp.atmosphere.introTimer=0;window.__scp.player.feel.introTimer=0')
 def timer(value,floor):page.evaluate(f'window.__scp.world.timers[{floor}]={value}')
 def cue(path):page.wait_for_function(f"window.__scp.cues.some(c=>c.path==={json.dumps(path)} && c.channel.media.currentTime>0)")
 def click(name,floor):
  print('Button',name,flush=True)
  page.evaluate("""name=>{const s=window.__scp,b=s.events.resources.read(name);s.player.position=[b.position[0],b.position[1]+.3,b.position[2]+.5];s.player.contacts=[];s.player.dropSpeed=0;s.player.yaw=180;s.player.pitch=60;s.player.resetLook();window.gate=s.world.timers[s.events.finale.floor>=0?s.events.finale.floor:window.activeFloor];} """,name)
  page.wait_for_function('window.__scp.queryCamera().yaw===180')
  before=page.evaluate(f'window.__scp.world.timers[{floor}]');page.evaluate('window.pad.buttons[0].pressed=true');page.wait_for_function(f'window.__scp.world.timers[{floor}]!=={before}');page.evaluate('window.pad.buttons[0].pressed=false')
 # Five real held-controller interactions, the carry boundary and continuous area state.
 boot('ENDING',127,chapter='lower');page.evaluate('window.activeFloor=127')
 page.wait_for_function('window.__scp.events.resources.objects.length===7');timer(200,127);page.wait_for_function('window.__scp.world.timers[127]===201');click('btn1',127)
 timer(259,127);page.wait_for_function("Boolean(window.__scp.events.resources.read('EnemyRedmist'))")
 page.evaluate("(()=>{const s=window.__scp,r=s.events.resources.read('EnemyRedmist');s.player.position=[r.position[0]+4,r.position[1],r.position[2]];s.player.contacts=[];s.player.dropSpeed=0;s.player.yaw=90;s.player.pitch=0;s.player.resetLook()})()")
 page.wait_for_function('window.__scp.world.timers[127]===300');click('btn2',127);timer(359,127);page.wait_for_function('window.__scp.world.timers[127]===400');click('btn3',127)
 timer(459,127);page.wait_for_function('window.__scp.world.timers[127]===500');click('btn4',127);timer(559,127);page.wait_for_function('window.__scp.world.timers[127]>=600')
 page.evaluate("(()=>{const s=window.__scp,p=s.events.resources.read('platform2');s.player.position=[7.5,p.position[1]+3.1,15.5];s.player.contacts=[];s.player.dropSpeed=0;s.world.timers[127]=1799})()")
 page.wait_for_function('window.__scp.world.timers[127]>=1801');assert page.evaluate("Math.abs(window.__scp.player.position[1]-window.__scp.events.resources.read('platform2').position[1]-3.1)")<.1
 timer(2999,127);page.wait_for_function('window.__scp.world.timers[127]===500');click('btn5',127);page.wait_for_function('window.__scp.world.timers[127]>=3500')
 timer(3799,127);page.wait_for_function("window.__scp.events.finale.phase==='white'");tick=page.evaluate('window.__scp.events.tickNumber');frames=page.evaluate('window.__scp.frames');page.wait_for_timeout(120);assert page.evaluate('window.__scp.events.tickNumber')==tick;assert page.evaluate('window.__scp.frames')==frames
 page.wait_for_function("window.__scp.events.finale.phase==='play'");cue('SFX/Events/crush1.ogg');timer(4119,127);cue('SFX/Events/crush2.ogg');timer(4239,127);page.wait_for_function('!window.__scp.player.feel.canMove')
 timer(4979,127);page.wait_for_function('window.__scp.player.floor===140');timer(5019,127);page.wait_for_function("window.__scp.world.sourceMode.area==='The Second'")
 assert page.evaluate('window.__scp.events.enemies.items.length')==0;assert page.evaluate('window.__scp.world.timers[127]')==0;assert page.evaluate('window.__scp.events.resources.objects.length')==7
 page.wait_for_function("window.__scp.gameAudio.musicChannel?.media.src.includes('ice_demon') && window.__scp.gameAudio.musicChannel.media.currentTime>0")
 assert page.evaluate('window.__scp.gameAudio.musicChannel.media.loop');assert page.evaluate('window.__scp.events.checkpointIntent.eligible')==False;assert page.evaluate('window.__scp.gl.getError()')==0
 page.evaluate('window.__scp.restart()');page.wait_for_function('!window.__scp.rebuilding');assert page.evaluate("window.__scp.world.chapter==='second'")
 locales=[];lightmapDelta=0
 for lang in ['en','ru']:
  boot('ENDING_2',163,lang);page.evaluate('window.activeFloor=163');page.wait_for_function('window.__scp.events.resources.objects.length===4');timer(99,163);page.wait_for_function('window.__scp.world.timers[163]===100');click('btn1',163);timer(159,163);page.wait_for_function('window.__scp.world.timers[163]===200');click('btn2',163)
  timer(259,163);page.wait_for_function('window.__scp.world.timers[163]===300')
  page.evaluate('window.__scp.player.position=[0,-329.28,14];window.__scp.player.contacts=[];window.__scp.player.dropSpeed=0');page.wait_for_function('window.__scp.world.timers[163]>=1000');cue('SFX/Music/Escape.ogg')
  timer(2019,163);page.wait_for_function('window.__scp.player.floor===200');assert page.evaluate('window.__scp.world.progress.ordinal===null');cue('SFX/Music/Last Seconds Of Life.ogg')
  timer(2919,163);page.wait_for_function('window.__scp.player.feel.ending');page.wait_for_function('window.__scp.enemies.items.length===2')
  if lang=='en':
   page.evaluate("""(()=>{const s=window.__scp;s.world.timers[163]=0;s.player.feel.canMove=false;s.player.yaw=0;s.player.pitch=0;s.player.resetLook();s.atmosphere.fogNear=.1;s.atmosphere.fogFar=30;s.atmosphere.fogColor=[0,0,0];s.atmosphere.ambient=80;window.savedDraws=s.scene.draws;window.savedEnemies=s.scene.enemies;s.scene.enemies=[];s.scene.draws=s.scene.draws.filter(d=>d.lightmap);s.scene.sprites=[];window.maps=s.scene.draws.map(d=>[d,d.lightmap]);s.feedback.reset()})()""")
   assert page.evaluate('new Set(window.maps.map(v=>v[1])).size')==5
   page.wait_for_timeout(150);lit=Image.open(io.BytesIO(page.screenshot())).convert('RGB')
   page.evaluate('window.maps.forEach(([d])=>d.lightmap=null);window.__scp.feedback.reset()');page.wait_for_timeout(100);plain=Image.open(io.BytesIO(page.screenshot())).convert('RGB');lightmapDelta=sum(max(v)>2 for v in ImageChops.difference(lit,plain).getdata());assert lightmapDelta>100,lightmapDelta
   page.evaluate('window.maps.forEach(([d,m])=>d.lightmap=m);document.getElementById("control-hint").style.display="none";window.savedObjects=window.__scp.scene.objects;window.__scp.scene.draws=[];window.__scp.scene.objects=[];window.__scp.atmosphere.fogColor=[255,255,255];window.__scp.feedback.reset()')
   page.wait_for_timeout(80);empty=Image.open(io.BytesIO(page.screenshot())).convert('RGB');assert max(max(v)for v in empty.getdata())<=2
   page.evaluate('document.getElementById("control-hint").style.display="";window.__scp.scene.draws=window.savedDraws;window.__scp.scene.enemies=window.savedEnemies;window.__scp.scene.objects=window.savedObjects;window.__scp.atmosphere.fogColor=[0,0,0];window.__scp.player.feel.canMove=true')
  timer(4000,163);page.wait_for_function('window.__scp.events.currentEnemy===undefined');timer(4590,163);page.wait_for_function("window.__scp.events.resources.read('EnemyMental').speed===0")
  timer(5499,163);page.wait_for_function("window.__scp.events.finale.phase==='credits'");cue('SFX/Events/bellEnding.ogg');ticks=page.evaluate('window.__scp.events.tickNumber')
  page.evaluate('window.__scp.advancePresentation((5620-window.__scp.events.finale.creditTick)*16)');page.wait_for_function("window.__scp.events.finale.view==='logo'");page.locator('#finale-presentation img').wait_for(state='visible');assert page.evaluate('document.querySelector("#finale-presentation img").naturalWidth')>0;cue('SFX/Events/lightsOn.ogg')
  page.evaluate("window.hideGame=true;Object.defineProperty(document,'hidden',{get:()=>window.hideGame,configurable:true});document.dispatchEvent(new Event('visibilitychange'))");page.wait_for_function("window.__scp.audio.context.state==='suspended'");ct=page.evaluate('window.__scp.events.finale.creditTick');page.wait_for_timeout(80);assert page.evaluate('window.__scp.events.finale.creditTick')==ct
  page.evaluate("window.hideGame=false;document.dispatchEvent(new Event('visibilitychange'))");page.wait_for_function("window.__scp.audio.context.state==='running'")
  page.evaluate('window.__scp.advancePresentation((5720-window.__scp.events.finale.creditTick)*16)');cue('SFX/Music/Ending.ogg');cue('SFX/Radio/radioEnding.ogg')
  page.evaluate('window.__scp.advancePresentation((8500-window.__scp.events.finale.creditTick)*16)');page.wait_for_function("!document.querySelector('#finale-presentation p').hidden");assert page.locator('#finale-presentation p').inner_text()==('Создано JackFastGame'if lang=='ru'else'Created by JackFastGame')
  page.evaluate('window.__scp.advancePresentation((8900-window.__scp.events.finale.creditTick)*16)');page.wait_for_function("document.querySelector('#finale-presentation p').textContent.includes('Спасибо') || document.querySelector('#finale-presentation p').textContent.includes('Thank')")
  page.evaluate('window.__scp.advancePresentation((9261-window.__scp.events.finale.creditTick)*16)');page.wait_for_function("window.__scp.events.finale.phase==='complete'");page.locator('#completed').wait_for(state='visible');assert page.locator('#completed').is_visible();assert page.evaluate('window.__scp.events.tickNumber')==ticks;assert page.evaluate('window.__scp.events.completionIntent.eligible')==False;assert page.evaluate('window.__scp.gl.getError()')==0
  if lang=='ru':page.keyboard.press('Escape')
  else:page.click('#completed button')
  page.wait_for_function('!window.__scp.rebuilding && !window.__scp.started');assert page.locator('[data-action=solo]').is_visible();assert page.evaluate("window.__scp.ui.screen==='main'");assert page.locator('#completed').is_hidden();assert page.evaluate('window.__scp.enemies.items.length')==0;assert page.evaluate('window.__scp.events.resources.objects.length')==0;locales.append(lang)
 assert not errors,errors
 report={'browser':browser.version,'gpu':'Chromium software GPU','firstFiveHeldButtonsAndPlatformCarry':'PASS','whiteLoopNoFlipAndFrozenGameplay':'PASS','continuousSecondAreaMusicCheckpointAndRetry':'PASS','secondPuzzleEscapeFinalTeleportAndActors':'PASS','fiveUv1LightmapsGpuDifferencePixels':lightmapDelta,'fogColourIndependentFromBlackCameraClear':'PASS','creditsAudioLogoFadesPauseResumeAndCompletedMenu':locales,'competitiveFloor200':'not awarded; development completion ineligible','pageErrors':errors,'webglErrors':0,'nativeExecutableAndPhysicalDevices':'not tested'}
 (ROOT/'reports/block9-browser-chromium.json').write_text(json.dumps(report,indent=2)+'\n');print('Block 9 two finales, real buttons, UV1 lightmaps, EN/RU credits audio/pause/completion/menu PASS',flush=True);browser.close()
