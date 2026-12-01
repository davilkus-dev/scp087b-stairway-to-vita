"""Production WebGL/audio integration for Block 5; run after npm run build.
Requires Playwright. CHROMIUM_PATH can select a headless Chromium executable.
"""
import os,json,mimetypes
from pathlib import Path
from urllib.parse import urlparse,unquote
from playwright.sync_api import sync_playwright
ROOT=Path(__file__).resolve().parents[1]
with sync_playwright() as p:
 args={'headless':True,'args':['--no-sandbox','--disable-audio-output','--disable-features=AudioServiceOutOfProcess','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']}
 if os.getenv('CHROMIUM_PATH'):args['executable_path']=os.environ['CHROMIUM_PATH']
 browser=p.chromium.launch(**args)
 def serve(route):
  path=unquote(urlparse(route.request.url).path).lstrip('/')or'index.html';file=(ROOT/'dist'/path).resolve()
  if not file.is_relative_to((ROOT/'dist').resolve())or not file.is_file():return route.fulfill(status=404,body='missing')
  route.fulfill(body=file.read_bytes(),content_type=mimetypes.guess_type(file.name)[0]or'application/octet-stream')
 context=browser.new_context(viewport={'width':800,'height':600});context.route('https://scp.test/**',serve)
 # This restricted Linux runner cannot create hardware gamepad monitor sockets.
 context.add_init_script("Object.defineProperty(navigator,'getGamepads',{value:()=>[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...a)=>{if(!name.startsWith('gamepad'))add(name,...a)}")
 page=context.new_page();page.set_default_timeout(20000);errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
 page.goto('https://scp.test/?platform=local&skipIntro=1&seed=42&event=PROCEED&eventFloor=1');page.wait_for_function('window.__scp?.frames>3')
 page.evaluate("""(()=>{const s=window.__scp;s.cues=[];const emit=s.gameAudio.emit.bind(s.gameAudio);s.gameAudio.emit=(cue,...args)=>{const channel=emit(cue,...args);s.cues.push({tick:s.events.tickNumber,path:cue.path,url:s.gameAudio.url(cue.path),channel});return channel;};s.isolate=(id,timer=1,x=3.5)=>{s.world.actions.fill(0);s.world.timers.fill(0);s.world.actions[2]=id;s.world.timers[2]=timer;s.player.position=[x,-3.28,-6.5];s.player.contacts=[];s.player.dropSpeed=0;s.player.yaw=-90;s.player.pitch=0;s.player.resetLook();s.input.clear();};})()""")
 page.click('#start');page.wait_for_function('window.__scp.world.timers[1]===0')
 page.wait_for_function("window.__scp.cues.some(c=>c.path==='SFX/Radio/radio1.ogg' && c.channel.media.currentTime>0)")
 assert page.evaluate('window.__scp.audio.memoryBytes')<16*1024*1024
 # The real floor-7 lock replaces MusicChannel without stopping the muted intro.
 page.evaluate("""(()=>{const s=window.__scp;s.oldMusic=s.gameAudio.musicChannel;s.world.actions.fill(0);s.world.timers.fill(0);s.world.actions[7]=13;s.world.timers[7]=1;s.player.position=[3.5,-13.28,-.5];s.player.contacts=[];s.player.dropSpeed=0;})()""")
 page.wait_for_function('window.__scp.atmosphere.gameStarted && window.__scp.world.timers[7]>3')
 assert page.evaluate("window.__scp.gameAudio.musicChannel.media.src.includes('gathering_darkness')")
 assert page.evaluate('!window.__scp.oldMusic.stopped && window.__scp.oldMusic.gain.gain.value===0')
 assert page.evaluate('window.__scp.events.resources.objects.length')==2
 assert page.evaluate('window.__scp.events.resources.objects.every(o=>o.type===1 && o.pickMode===0)')
 page.evaluate('window.__scp.world.timers[7]=179')
 page.wait_for_function("window.__scp.cues.some(c=>c.path==='SFX/Ambients/ambient2.ogg')")
 y=page.evaluate("window.__scp.cues.find(c=>c.path==='SFX/Ambients/ambient2.ogg').channel.panner.positionY.value");page.wait_for_timeout(100)
 assert page.evaluate("window.__scp.cues.find(c=>c.path==='SFX/Ambients/ambient2.ogg').channel.panner.positionY.value")>y
 page.evaluate('window.__scp.world.timers[7]=249');page.wait_for_function('window.__scp.world.timers[7]>=251')
 frozenY=page.evaluate('window.__scp.events.resources.read("door").position[1]');page.wait_for_timeout(80);assert abs(page.evaluate('window.__scp.events.resources.read("door").position[1]')-frozenY)<.0001
 for timer,path in [(410,'ambient19.ogg'),(510,'ambient18.ogg'),(610,'ambient3.ogg'),(720,'ambient19.ogg'),(800,'loudstep.ogg'),(840,'loudstep.ogg'),(880,'loudstep.ogg')]:
  count=page.evaluate(f'window.__scp.cues.filter(c=>c.path.endsWith({json.dumps(path)})).length');page.evaluate(f'window.__scp.world.timers[7]={timer}');page.wait_for_function(f'window.__scp.cues.filter(c=>c.path.endsWith({json.dumps(path)})).length>{count}')
 page.evaluate('window.__scp.world.timers[7]=999');page.wait_for_function('window.__scp.world.timers[7]===0');assert page.evaluate('window.__scp.events.resources.objects.length')==2
 # Every radio dispatch is connected to actual MP3 media playback.
 for id,radio in [(15,2),(16,3),(17,4)]:
  page.evaluate(f'window.__scp.isolate({id},149)');page.wait_for_function(f"window.__scp.cues.some(c=>c.path==='SFX/Radio/radio{radio}.ogg' && c.channel.media.currentTime>0)")
 # Moving SoundEmitter applies to already-playing spatial cues.
 page.evaluate('window.__scp.isolate(1,149,.5)');page.wait_for_function("window.__scp.cues.some(c=>c.path==='SFX/Events/loudstep.ogg' && c.channel.panner)")
 page.evaluate('window.__scp.world.timers[2]=0;window.__scp.atmosphere.ambientTimer=1000;window.__scp.atmosphere.soundEmitter=[9,8,7]');page.wait_for_function("window.__scp.cues.some(c=>c.path==='SFX/Events/loudstep.ogg' && c.channel.panner?.positionY.value===8)")
 for n in range(2):
  count=page.evaluate("window.__scp.cues.filter(c=>c.path==='SFX/Events/breath.ogg').length");page.evaluate('window.__scp.isolate(7,599,.5)');page.wait_for_function(f"window.__scp.cues.filter(c=>c.path==='SFX/Events/breath.ogg').length>{count}")
 # Three transient source FLASH variants: frame zero, no death, actor cleanup.
 for timer,x in [(1,.5),(2,4),(3,7.5)]:
  page.evaluate(f'window.__scp.isolate(3,{timer},{x})');page.wait_for_function('Boolean(window.__scp.events.currentEnemy)')
  assert page.evaluate('window.__scp.events.currentEnemy.frame')==0
  assert page.evaluate('window.__scp.enemies.doAnimation')==False
  page.wait_for_function('window.__scp.world.timers[2]===0');assert page.evaluate('window.__scp.enemies.items.length')==0
  assert page.evaluate('window.__scp.player.feel.killTimer')==0
 # LIGHTS creates the common actor on 100; proximity after that is lethal.
 page.evaluate('window.__scp.isolate(2,1,4)');page.wait_for_function('window.__scp.world.timers[2]===2 || window.__scp.world.timers[2]>2')
 page.wait_for_function('Boolean(window.__scp.events.currentEnemy)');assert page.evaluate('window.__scp.events.currentEnemy.speed')>0
 page.evaluate("(()=>{const s=window.__scp,e=s.events.currentEnemy;s.player.position=[e.position[0]+.5,-3.28,e.position[2]];s.player.contacts=[];s.player.dropSpeed=0;})()")
 page.wait_for_function('window.__scp.player.feel.killTimer>0');page.wait_for_function('window.__scp.death.retryReady')
 assert page.evaluate('window.__scp.gl.getError()')==0
 page.click('#death button');page.wait_for_function('!window.__scp.rebuilding && window.__scp.player.feel.killTimer===0')
 assert page.evaluate('window.__scp.events.resources.objects.length')==0
 assert page.evaluate('window.__scp.enemies.items.length')==0
 assert page.evaluate('window.__scp.audio.streams.size')<=2
 # Russian radio2 uses its distinct original asset; radio4 remains shared.
 ru=context.new_page();ru.on('pageerror',lambda e:errors.append(str(e)));ru.goto('https://scp.test/?platform=local&skipIntro=1&lang=ru&seed=42&event=RADIO2&eventFloor=2&eventTimer=149');ru.wait_for_function('window.__scp?.frames>3')
 ru.evaluate("(()=>{window.lastRadio=null;const emit=window.__scp.gameAudio.emit.bind(window.__scp.gameAudio);window.__scp.gameAudio.emit=(cue,...a)=>{const c=emit(cue,...a);if(cue.path==='SFX/Radio/radio2.ogg')window.lastRadio=c;return c};})()")
 ru.click('#start');ru.wait_for_function('window.lastRadio?.media.currentTime>0');assert ru.evaluate('document.documentElement.lang')=='ru'
 enurl=page.evaluate("window.__scp.gameAudio.url('SFX/Radio/radio2.ogg')");ruurl=ru.evaluate("window.__scp.gameAudio.url('SFX/Radio/radio2.ogg')");assert enurl!=ruurl
 assert ru.evaluate('window.__scp.gl.getError()')==0;assert not errors,errors
 report={'browser':browser.version,'gpu':'Chromium software GPU','openingRadioAndLocalePlayback':'PASS','lockMusicReplacementAndMovingEmitter':'PASS','lockBoundaryAndLateCues':'PASS','stepsAndRepeatingBreath':'PASS','threeFlashVariants':'PASS','lightsDeathAndRetryCleanup':'PASS','webglErrors':0,'pageErrors':errors,'nativeOrPhysicalDevices':'not tested'}
 (ROOT/'reports/block5-browser-chromium.json').write_text(json.dumps(report,indent=2)+'\n');print('Block 5 opening/audio/locale/geometry/FLASH/LIGHTS/death/retry GPU integration PASS',flush=True);browser.close()
