"""Block 6 production WebGL/audio/input integration (source threshold probes).
Run after npm run build; requires playwright and pillow. No native EXE is run.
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
 browser=p.chromium.launch(**args);context=browser.new_context(viewport={'width':640,'height':480})
 context.add_init_script("Object.defineProperty(navigator,'getGamepads',{value:()=>[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...args)=>{if(!name.startsWith('gamepad'))add(name,...args)}")
 def serve(route):
  path=unquote(urlparse(route.request.url).path).lstrip('/')or'index.html';file=(ROOT/'dist'/path).resolve()
  if not file.is_relative_to((ROOT/'dist').resolve())or not file.is_file():return route.fulfill(status=404,body='missing')
  route.fulfill(body=file.read_bytes(),content_type=mimetypes.guess_type(file.name)[0]or'application/octet-stream')
 context.route('https://scp.test/**',serve);page=context.new_page();page.set_default_timeout(20000);errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
 def boot(name,floor=10):
  print('Boot',name,flush=True);page.goto(f'https://scp.test/?platform=local&skipIntro=1&seed=42&event={name}&eventFloor={floor}')
  try:page.wait_for_function('window.__scp?.frames>3')
  except Exception:
   print(page.locator('#status').text_content(),errors,flush=True);raise
  page.click('#start');page.wait_for_function('window.__scp.started')
  assert page.evaluate('!window.__scp.world.competitiveEligible')
 # All four actual source prefab variants, common steering and global cleanup.
 variants=[]
 for name,id,yaw,path in [('RUN',34,-90,'GFX/map.x'),('RUN_2',35,178,'GFX/map26.x'),('RUN_3',36,180,'GFX/map26.x'),('RUN_4',37,180,'GFX/map.x')]:
  boot(name);assert page.evaluate('window.__scp.world.rooms.find(r=>r.index===9).path')==path
  page.evaluate('window.__scp.player.position=[3.5,-19.28,-6.5];window.__scp.player.contacts=[];window.__scp.player.dropSpeed=0;window.__scp.world.timers[10]=99');page.wait_for_function('Boolean(window.__scp.events.currentEnemy)')
  assert abs(page.evaluate('window.__scp.events.currentEnemy.speed')-.035)<.00001
  assert page.evaluate('window.__scp.events.currentEnemy.yaw')==yaw
  page.wait_for_function('window.__scp.scene.actorBuffers.size===1')
  if id==34:
   # Real render-loop kill transition, with actor retained at zero speed.
   page.evaluate("(()=>{const s=window.__scp,e=s.events.currentEnemy;s.player.position=[e.position[0]+.5,e.position[1],e.position[2]];s.player.contacts=[];s.player.dropSpeed=0;s.world.timers[10]=101;})()")
   page.wait_for_function('window.__scp.player.feel.killTimer>0');assert page.evaluate('window.__scp.world.timers[10]')==451;assert page.evaluate('window.__scp.events.currentEnemy.speed')==0
   page.wait_for_function('window.__scp.death.retryReady');page.click('#death button');page.wait_for_function('!window.__scp.rebuilding && window.__scp.player.feel.killTimer===0');assert page.evaluate('window.__scp.enemies.items.length')==0
  else:
   page.evaluate('window.__scp.world.timers[10]=449');page.wait_for_function('window.__scp.world.timers[10]===0');assert page.evaluate('window.__scp.events.currentEnemy===undefined')
  assert page.evaluate('window.__scp.gl.getError()')==0;variants.append(name)
 # Two prerecorded voices play once per active channel, with live source gains.
 boot('173_2');page.wait_for_function("Boolean(window.__scp.events.resources.read('EnemyRedmist'))")
 page.wait_for_function("window.__scp.gameAudio.channels.get('SoundChannel')?.media.currentTime>0 && window.__scp.gameAudio.channels.get('SoundChannelReverb')?.media.currentTime>0")
 assert page.evaluate("window.__scp.events.resources.read('EnemyRedmist').fx")==8
 assert page.evaluate("window.__scp.events.currentEnemy===undefined")
 handles=page.evaluate("({a:window.__scp.gameAudio.channels.get('SoundChannel').media.src,b:window.__scp.gameAudio.channels.get('SoundChannelReverb').media.src})")
 assert 'dontlook' in handles['a']and 'dontlook_reverb' in handles['b']
 # Held controller action reaches the real current-floor button handler.
 page.evaluate("""(()=>{const s=window.__scp,b=s.events.resources.read('btn1');s.player.position=[b.position[0],-19.28,b.position[2]+.8];s.player.yaw=180;s.player.pitch=0;s.player.resetLook();s.player.contacts=[];s.player.dropSpeed=0;s.world.timers[10]=3;window.pad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:10},()=>({pressed:false}))};Object.defineProperty(navigator,'getGamepads',{value:()=>[window.pad],configurable:true});})()""")
 page.wait_for_function('window.__scp.queryCamera().yaw===180')
 page.evaluate('window.pad.buttons[0].pressed=true');page.wait_for_function('window.__scp.world.timers[10]>3')
 assert page.evaluate("window.__scp.events.resources.read('btn1').position[2]")<-14.9
 page.evaluate('window.pad.buttons[0].pressed=false;window.__scp.player.position=[3.5,-19.28,-6.5];window.__scp.player.contacts=[];window.__scp.player.dropSpeed=0;window.__scp.world.timers[10]=61');page.wait_for_function('window.__scp.world.timers[10]>=101')
 assert page.evaluate("window.__scp.events.resources.read('door').position[1]")>-19
 page.evaluate('window.__scp.world.timers[10]=200')
 try:page.wait_for_function('window.__scp.world.timers[10]===201')
 except Exception:
  print(page.evaluate('({timer:window.__scp.world.timers[10],position:window.__scp.player.position,floor:window.__scp.player.floor,kill:window.__scp.player.feel.killTimer,red:window.__scp.events.resources.read("EnemyRedmist")?.position})'),flush=True);raise
 assert page.evaluate('window.__scp.gl.getError()')==0
 # FX 8 really disables fog in the shader, while keeping ambient lighting.
 page.evaluate("""(()=>{const s=window.__scp;s.world.actions.fill(0);s.world.timers.fill(0);s.enemies.reset();s.player.feel.canMove=false;s.player.feel.killTimer=0;s.death.reset();s.atmosphere.introTimer=0;s.atmosphere.matchTimer=10000;s.atmosphere.ambient=114;s.atmosphere.fogNear=1;s.atmosphere.fogFar=2.8;s.player.yaw=-90;s.player.pitch=0;s.player.resetLook();s.scene.draws=[];s.scene.objects=[];s.scene.sprites=[];const e=s.enemies.create(-5,s.player.position[0]+5,s.player.position[1],s.player.position[2],'173');e.modelPosition=[e.position[0],e.position[1]-.4,e.position[2]];e.frame=205;e.modelYaw=90;window.fxActor=e;e.fx=0;s.feedback.reset();})()""")
 page.wait_for_timeout(150)
 dark=Image.open(io.BytesIO(page.screenshot())).convert('RGB');darkCount=sum(max(pixel)>8 for pixel in dark.getdata())
 page.evaluate('window.fxActor.fx=8;window.__scp.feedback.reset()');page.wait_for_timeout(150)
 clear=Image.open(io.BytesIO(page.screenshot())).convert('RGB');clearCount=sum(max(pixel)>8 for pixel in clear.getdata())
 assert clearCount>darkCount+100,(darkCount,clearCount)
 assert page.evaluate('window.__scp.gl.getError()')==0
 page.evaluate('window.oldObjects=[...window.__scp.events.resources.objects];window.oldActors=[...window.__scp.enemies.items]');page.evaluate('window.__scp.restart()');page.wait_for_function('!window.__scp.rebuilding')
 assert page.evaluate('window.oldObjects.every(o=>!o.alive) && window.oldActors.every(e=>!e.alive)')
 # The forced 173_2 room immediately creates its fresh encounter on the next tick.
 assert page.evaluate('window.__scp.events.resources.objects.length')<=2
 assert page.evaluate('window.__scp.enemies.items.length')<=1
 assert not errors,errors
 report={'browser':browser.version,'gpu':'Chromium software GPU','sourceChasePrefabs':variants,'runDeathAndRetry':'PASS','chaseCleanup':'PASS','redmistVoiceAndReverb':'PASS','heldControllerButtonAndDoor':'PASS','noFogPixels':{'fogged':darkCount,'fx8':clearCount},'restartOldResourcesFreed':'PASS','pageErrors':errors,'glErrors':0,'nativeExecutableAndPhysicalDevices':'not tested'}
 (ROOT/'reports/block6-browser-chromium.json').write_text(json.dumps(report,indent=2)+'\n');print('Block 6 chase prefabs/actors/death, Redmist audio/button/door, FX8 and restart GPU checks PASS',flush=True);browser.close()
