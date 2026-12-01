"""Block 4 GPU/integration checks against production build; Playwright required.
CHROMIUM_PATH=... python3 tests/block4-browser.py
"""
import os,json,mimetypes,io
from pathlib import Path
from urllib.parse import urlparse,unquote
from PIL import Image
from playwright.sync_api import sync_playwright
ROOT=Path(__file__).resolve().parents[1]
with sync_playwright() as p:
 args={'headless':True,'args':['--no-sandbox','--disable-audio-output','--disable-features=AudioServiceOutOfProcess','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']}
 if os.getenv('CHROMIUM_PATH'):args['executable_path']=os.environ['CHROMIUM_PATH']
 browser=p.chromium.launch(**args)
 def serve(route):
  path=unquote(urlparse(route.request.url).path).lstrip('/') or 'index.html';file=(ROOT/'dist'/path).resolve()
  if not file.is_relative_to((ROOT/'dist').resolve()) or not file.is_file():return route.fulfill(status=404,body='missing')
  route.fulfill(body=file.read_bytes(),content_type=mimetypes.guess_type(file.name)[0] or 'application/octet-stream')
 context=browser.new_context(viewport={'width':800,'height':600});context.route('https://scp.test/**',serve)
 context.add_init_script("Object.defineProperty(navigator,'getGamepads',{value:()=>[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...args)=>{if(!name.startsWith('gamepad'))add(name,...args)}")
 page=context.new_page();page.set_default_timeout(30000);errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
 page.goto('https://scp.test/?platform=local&skipIntro=1&seed=42&event=LIGHT&eventFloor=2&actor=mental');page.wait_for_function('window.__scp?.frames>3');
 assert page.evaluate('!window.__scp.world.competitiveEligible && !window.__scp.world.progress.eligible')
 assert page.evaluate('window.__scp.world.actions.filter(Boolean).length')==1
 page.click('#start')
 try:page.wait_for_function('window.__scp.events.world.timers[2]===0',timeout=12000)
 except Exception:
  print(page.evaluate('({position:window.__scp.player.position,timer:window.__scp.world.timers[2],kill:window.__scp.player.feel.killTimer,started:window.__scp.started,frames:window.__scp.frames})'),errors,flush=True);raise
 assert page.evaluate('window.__scp.scene.rig.frameCount')==305
 assert page.evaluate('window.__scp.scene.actorBuffers.size')==1
 assert page.evaluate('window.__scp.enemies.items[0].frame')>=205
 assert page.evaluate('window.__scp.gl.getError()')==0
 # All five skins, distinct source poses and real shared CPU/GPU rig buffers.
 page.evaluate("""(()=>{const s=window.__scp;s.player.feel.canMove=false;const skins=['mental','173','eyekiller','clothwander','unknown'];s.enemies.reset();s.enemies.doAnimation=false;s.actors=skins.map((skin,i)=>{const e=s.enemies.create(88,s.player.position[0]+3,s.player.position[1]-.2,s.player.position[2]+(i-2)*.65,skin);e.modelPosition=[e.position[0],e.position[1]-.4,e.position[2]];e.frame=[7,38.25,205,250.5,301][i];e.modelYaw=90;return e;});s.player.yaw=-90;s.player.pitch=0;s.player.resetLook();})()""")
 page.wait_for_function('window.__scp.scene.actorBuffers.size===5')
 hashes=page.evaluate("window.__scp.actors.map(e=>Array.from(window.__scp.scene.actorPositions.get(e).slice(0,60)).reduce((sum,x)=>sum+x,0))")
 assert len(set(round(v,5) for v in hashes))>=3
 image=Image.open(io.BytesIO(page.screenshot()));assert len(image.getcolors(800*600) or [])>40
 if os.getenv('SCREENSHOT_PATH'):page.screenshot(path=os.environ['SCREENSHOT_PATH'])
 assert page.evaluate('window.__scp.gl.getError()')==0
 page.evaluate('window.__scp.enemies.doAnimation=true')
 # Held interaction from physical mouse input; the same query is wired to controller/touch action.
 page.evaluate("""(()=>{const s=window.__scp,p=s.player.position;s.button=s.events.resources.cube(99,'test-button',[p[0]+.45,p[1]+.3,p[2]],[.06,.06,.06]);s.target={position:s.button.worldPosition,bounds:{min:[-1,-1,-1],max:[1,1,1]},matrix:s.button.matrix};})()""")
 page.mouse.move(400,300);page.mouse.down();page.wait_for_function('window.__scp.input.action');assert page.evaluate('window.__scp.interact(window.__scp.target,.6)');page.wait_for_timeout(80);assert page.evaluate('window.__scp.interact(window.__scp.target,.6)');page.mouse.up();page.wait_for_function('!window.__scp.input.action')
 page.evaluate("window.testPad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:10},()=>({pressed:false}))};Object.defineProperty(navigator,'getGamepads',{value:()=>[window.testPad],configurable:true});window.testPad.buttons[0].pressed=true")
 page.wait_for_function("window.__scp.input.mode==='gamepad' && window.__scp.input.action")
 page.evaluate('window.__scp.player.yaw=-90;window.__scp.player.pitch=0;window.__scp.player.resetLook();window.__scp.input.look={x:0,y:0}')
 page.wait_for_function('window.__scp.queryCamera().yaw===-90 && window.__scp.queryCamera().pitch===0');assert page.evaluate('window.__scp.interact(window.__scp.target,.6)')
 page.evaluate('window.testPad.buttons[0].pressed=false');page.wait_for_function('!window.__scp.input.action')
 # Full non-skipped death timeline. Retry remains hidden until KillTimer > 240.
 page.evaluate('window.__scp.player.feel.killTimer=1');page.wait_for_function('window.__scp.player.feel.killTimer>10');assert page.locator('#death').is_hidden()
 page.wait_for_function('window.__scp.death.retryReady');assert page.evaluate('window.__scp.player.feel.killTimer')==241
 page.wait_for_function('!document.querySelector("#death").hidden');assert page.evaluate('window.__scp.death.rgb')==[0,0,0]
 before=page.evaluate('window.__scp.events.tickNumber');page.wait_for_timeout(100);assert page.evaluate('window.__scp.events.tickNumber')==before
 assert page.evaluate('window.__scp.gl.getError()')==0
 page.click('#death button');page.wait_for_function('!window.__scp.rebuilding && window.__scp.player.feel.killTimer===0 && document.querySelector("#death").hidden')
 assert page.evaluate('window.__scp.events.resources.count')==1 # developer actor only
 assert page.evaluate('window.__scp.input.mouseButtons.size')==0
 for i in range(3):
  page.evaluate('window.__scp.restart()');page.wait_for_function('!window.__scp.rebuilding');page.wait_for_timeout(80)
  assert page.evaluate('window.__scp.enemies.items.length')==1
  assert page.evaluate('window.__scp.events.resources.objects.length')==0
  assert page.evaluate('window.__scp.scene.resourceCounts.actorBuffers')<=1
  assert page.evaluate('window.__scp.scene.resourceCounts.sprites')==len(page.evaluate('window.__scp.world.glimpses'))
  assert page.evaluate('window.__scp.audio.streams.size')<=2
  assert page.evaluate('window.__scp.gl.getError()')==0
 desktop=page.evaluate('({resources:window.__scp.scene.resourceCounts,decodedBytes:window.__scp.audio.memoryBytes,kill:window.__scp.player.feel.killTimer})');assert desktop['decodedBytes']<16*1024*1024
 # iPad-style touch action then automatic gamepad switching and touch recovery.
 mobile=browser.new_context(viewport={'width':800,'height':600},has_touch=True,is_mobile=True,user_agent='Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15) AppleWebKit/605.1.15 Version/17.0 Safari/605.1.15')
 mobile.add_init_script("Object.defineProperty(navigator,'maxTouchPoints',{value:5});Object.defineProperty(navigator,'getGamepads',{value:()=>[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...args)=>{if(!name.startsWith('gamepad'))add(name,...args)}")
 mobile.route('https://scp.test/**',serve);tab=mobile.new_page();tab.on('pageerror',lambda e:errors.append(str(e)));tab.goto('https://scp.test/?platform=local&skipIntro=1&seed=42');tab.wait_for_function('window.__scp?.frames>3');assert tab.evaluate('window.__scp.platform.mobile');tab.tap('#start');tab.wait_for_function("window.__scp.intro.phase==='play'")
 bounds=tab.locator('#action').bounding_box();touch=mobile.new_cdp_session(tab);point={'x':bounds['x']+bounds['width']/2,'y':bounds['y']+bounds['height']/2}
 touch.send('Input.dispatchTouchEvent',{'type':'touchStart','touchPoints':[point]});tab.wait_for_function('window.__scp.input.action');assert tab.evaluate("window.__scp.input.mode==='touch'")
 touch.send('Input.dispatchTouchEvent',{'type':'touchCancel','touchPoints':[]});tab.wait_for_function('!window.__scp.input.action')
 tab.evaluate("window.pad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:[{pressed:true}]};Object.defineProperty(navigator,'getGamepads',{value:()=>[window.pad],configurable:true})")
 tab.wait_for_function("window.__scp.input.mode==='gamepad' && window.__scp.input.action");assert tab.locator('#touch-controls').is_hidden()
 tab.evaluate("window.pad.buttons[0].pressed=false;document.querySelector('#game').dispatchEvent(new PointerEvent('pointerdown',{pointerId:56,pointerType:'touch',bubbles:true}));")
 tab.wait_for_function("window.__scp.input.mode==='touch'");assert tab.locator('#touch-controls').is_visible()
 touch.send('Input.dispatchTouchEvent',{'type':'touchStart','touchPoints':[point]});tab.wait_for_function('window.__scp.input.action')
 touch.send('Input.dispatchTouchEvent',{'type':'touchCancel','touchPoints':[]});tab.wait_for_function('!window.__scp.input.action');assert tab.evaluate('window.__scp.gl.getError()')==0
 assert not errors,errors
 report={'browser':'Chromium software GPU','forcedEvent':'ACT_LIGHT, floor 2','allFiveAnimatedSkins':'PASS','heldMouseGamepadTouch':'PASS','iPadDetectionInputSwitching':'PASS','fullDeathRetry':'PASS','restarts':4,'desktopAfterRestarts':desktop,'pageErrors':errors,'webglErrors':0,'nativeExecutableOrPhysicalDevices':'not tested'}
 (ROOT/'reports/block4-browser-chromium.json').write_text(json.dumps(report,indent=2)+'\n');print('Block 4 GPU, five skins, mouse/gamepad/touch action, death and four restarts PASS',flush=True)
 browser.close()
