"""Block 7 production integration: source threshold probes plus real GPU/audio/input.
Run after npm run build. Playwright/Pillow are development dependencies only.
"""
import os,json,mimetypes,io
from pathlib import Path
from urllib.parse import urlparse,unquote
from PIL import Image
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
 def boot(name,floor=10,lang='en'):
  print('Boot',name,lang,flush=True);page.goto(f'https://scp.test/?platform=local&skipIntro=1&seed=42&event={name}&eventFloor={floor}&lang={lang}');page.wait_for_function('window.__scp?.frames>3')
  page.evaluate("""(()=>{const s=window.__scp;s.cues=[];const emit=s.gameAudio.emit.bind(s.gameAudio);s.gameAudio.emit=(cue,...args)=>{const c=emit(cue,...args);s.cues.push({path:cue.path,url:s.gameAudio.url(cue.path),channel:c});return c;};})()""")
  assert page.evaluate('!window.__scp.world.competitiveEligible')
  page.click('#start');page.wait_for_function('window.__scp.started')
 boot('TRANSITION',50)
 assert page.evaluate('window.__scp.world.rooms.find(r=>r.index===49).path')=='GFX/map_a1_transition.x'
 page.evaluate('window.__scp.player.position=[4,-99.28,-10];window.__scp.player.contacts=[];window.__scp.player.dropSpeed=0')
 page.wait_for_function('window.__scp.world.timers[50]>1');page.wait_for_function('Boolean(window.__scp.events.currentEnemy)')
 page.evaluate('if(window.__scp.world.timers[50]<300)window.__scp.world.timers[50]=299');page.wait_for_function('window.__scp.world.timers[50]===400')
 assert page.evaluate('window.__scp.events.resources.objects.length')==1
 page.evaluate("""(()=>{const s=window.__scp;s.player.position=[8.7,-99.28,-12.9];s.player.contacts=[];s.player.dropSpeed=0;s.player.yaw=-90;s.player.pitch=0;s.player.resetLook();window.pad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:10},()=>({pressed:false}))};Object.defineProperty(navigator,'getGamepads',{value:()=>[window.pad],configurable:true});})()""")
 page.wait_for_function('window.__scp.queryCamera().yaw===-90');page.evaluate('window.pad.buttons[0].pressed=true');page.wait_for_function('window.__scp.world.timers[50]>400')
 assert page.evaluate('window.__scp.events.currentEnemy===undefined')
 page.wait_for_function("window.__scp.cues.some(c=>c.path==='SFX/Events/transition.ogg' && c.channel.media.currentTime>0)")
 page.evaluate('window.pad.buttons[0].pressed=false;window.__scp.world.timers[50]=459');page.wait_for_function('window.__scp.world.timers[50]===0')
 assert page.evaluate("window.__scp.atmosphere.deepMusic && window.__scp.world.sourceMode.sector==='Lower'")
 assert page.evaluate('window.__scp.events.checkpointIntent.eligible')==False
 page.evaluate('window.oldObjects=[...window.__scp.events.resources.objects]');page.evaluate('window.__scp.restart()');page.wait_for_function('!window.__scp.rebuilding')
 assert page.evaluate("window.__scp.world.chapter==='lower' && window.__scp.world.firstFloor===49")
 assert page.evaluate('window.oldObjects.every(o=>!o.alive)')
 assert page.evaluate('window.__scp.gl.getError()')==0
 # Native spider object uses the existing static GLB and cached source materials.
 boot('SPIDER');page.evaluate('window.__scp.player.position=[3,-19.28,-6.5];window.__scp.player.contacts=[];window.__scp.player.dropSpeed=0')
 page.wait_for_function("Boolean(window.__scp.events.resources.read('spider'))")
 first=page.evaluate("window.__scp.events.resources.read('spider').position[0]");page.wait_for_timeout(100)
 assert page.evaluate("window.__scp.events.resources.read('spider').position[0]")>first
 page.evaluate("""(()=>{const s=window.__scp,b=s.events.resources.read('spider');s.world.actions.fill(0);s.world.timers.fill(0);s.player.feel.canMove=false;s.player.yaw=-90;s.player.pitch=0;s.player.resetLook();b.position=[s.player.position[0]+2,s.player.position[1]-.4,s.player.position[2]];s.scene.draws=[];s.scene.sprites=[];s.enemies.reset();s.atmosphere.introTimer=0;s.atmosphere.ambient=114;s.atmosphere.fogNear=1;s.atmosphere.fogFar=15;s.feedback.reset();})()""")
 page.wait_for_timeout(180);image=Image.open(io.BytesIO(page.screenshot())).convert('RGB');spiderPixels=sum(max(v)>8 for v in image.getdata());assert spiderPixels>20,spiderPixels
 assert page.evaluate("window.__scp.events.resources.read('spider').scale.every(v=>v===.001)")
 assert page.evaluate('window.__scp.gl.getError()')==0
 page.evaluate('window.oldSpider=window.__scp.events.resources.read("spider")');page.evaluate('window.__scp.restart()');page.wait_for_function('!window.__scp.rebuilding');assert page.evaluate('!window.oldSpider.alive')
 # Real localized GORIGHT voice channels and paired actor cleanup at 2400.
 voices={}
 for lang in ['en','ru']:
  boot('GORIGHT',10,lang)
  for timer,path in [(90,'dontgoleft.ogg'),(600,'goright.ogg'),(1100,'youwillstayforever.ogg')]:
   page.evaluate(f'window.__scp.world.timers[10]={timer}');page.wait_for_function(f"window.__scp.cues.some(c=>c.path.endsWith('{path}') && c.channel.media.currentTime>0)")
  voices[lang]=page.evaluate("window.__scp.gameAudio.url('SFX/Monsters/goright.ogg')")
  page.evaluate('window.__scp.world.timers[10]=2000');page.wait_for_function('window.__scp.enemies.items.length===2');page.wait_for_function('window.__scp.scene.actorBuffers.size===2')
  page.evaluate('window.__scp.world.timers[10]=2400');page.wait_for_function('window.__scp.world.timers[10]===0');assert page.evaluate('window.__scp.enemies.items.length')==0
  assert page.evaluate('window.__scp.gl.getError()')==0
 # The metal branch runs the real per-tick disturbance and existing MP3 channel.
 boot('RANDOM_SOUND');page.evaluate('window.__scp.world.timers[10]=0')
 oracle=json.loads((ROOT/'tests/fixtures/block7-reference.json').read_text());seed=next(c['seed']for c in oracle if c['id']==56 and any(7 in r['sound']for r in c['rows']))
 page.evaluate(f'window.__scp.random.restore({{state:{seed},calls:0}});window.__scp.world.timers[10]=180')
 page.wait_for_function("window.__scp.cues.some(c=>c.path==='SFX/Events/metal.ogg' && c.channel.media.currentTime>0)")
 page.evaluate('window.__scp.player.position=[3.5,-19.28,-6.5];window.__scp.player.contacts=[];window.__scp.player.dropSpeed=0;window.__scp.world.timers[10]=1080');page.wait_for_function('window.__scp.world.timers[10]===0');assert page.evaluate('window.__scp.gl.getError()')==0
 assert not errors,errors
 report={'browser':browser.version,'gpu':'Chromium software GPU','transitionPrefabHeldControllerAndAudio':'PASS','lowerCheckpointIntentAndRetry':'PASS; forced run remains ineligible, durable SDK storage is Block 12','spiderWorldTranslationAndGpuPixels':spiderPixels,'spiderRestartCleanup':'PASS','goRightThreeVoicesBothLocales':'PASS','goRightPairedActorsCleanup':'PASS','randomMetalAudioDisturbance':'PASS','pageErrors':errors,'webglErrors':0,'nativeExecutableAndPhysicalDevices':'not tested'}
 (ROOT/'reports/block7-browser-chromium.json').write_text(json.dumps(report,indent=2)+'\n');print('Block 7 transition/controller/checkpoint/retry, spider GPU, localized voices/pairs and metal audio PASS',flush=True);browser.close()
