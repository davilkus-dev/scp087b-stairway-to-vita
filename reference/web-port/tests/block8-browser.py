"""Block 8 production WebGL/audio/input/collision integration.
Source late thresholds are probed; independent C++ fixtures replay full timelines.
Run after npm run build, with development-only Playwright/Pillow installed.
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
 def boot(name,floor=10,extra=''):
  print('Boot',name,flush=True);page.goto(f'https://scp.test/?platform=local&skipIntro=1&seed=42&event={name}&eventFloor={floor}{extra}');page.wait_for_function('window.__scp?.frames>3')
  page.evaluate("""(()=>{const s=window.__scp;s.cues=[];const emit=s.gameAudio.emit.bind(s.gameAudio);s.gameAudio.emit=(cue,...args)=>{const c=emit(cue,...args);s.cues.push({path:cue.path,channel:c});return c;};})()""")
  assert page.evaluate('!window.__scp.world.competitiveEligible');page.click('#start');page.wait_for_function('window.__scp.started')
 def place(pos,yaw=-90):
  page.evaluate(f"window.__scp.player.position={json.dumps(pos)};window.__scp.player.contacts=[];window.__scp.player.dropSpeed=0;window.__scp.player.yaw={yaw};window.__scp.player.pitch=0;window.__scp.player.resetLook()")
 def timer(value,floor=10):page.evaluate(f'window.__scp.world.timers[{floor}]={value}')
 # Long elevator: actual start/end rooms, native doors, music and cross-map landing.
 boot('ELEVATOR_START',92,'&chapter=lower')
 assert page.evaluate("window.__scp.world.rooms.find(r=>r.index===91).path")=='GFX/map_elevator.x'
 assert page.evaluate("window.__scp.world.rooms.find(r=>r.index===125).path")=='GFX/map_elevator_end.x'
 page.wait_for_function('Boolean(window.__scp.gameAudio.musicChannel)');page.evaluate('window.oldMusic=window.__scp.gameAudio.musicChannel');place([5.4,-183.28,-8.5]);page.wait_for_function('window.__scp.world.timers[92]>3')
 assert page.evaluate('window.__scp.atmosphere.musicOn')==False
 page.wait_for_function("window.__scp.cues.some(c=>c.path==='SFX/Music/Elevator.ogg' && c.channel.media.currentTime>0)")
 assert page.evaluate('window.oldMusic.stopped')
 page.evaluate('window.firstDoors=[...window.__scp.events.resources.objects]');timer(1900,92)
 page.wait_for_function('window.__scp.player.floor===126')
 assert page.evaluate('window.__scp.player.feel.killTimer')==0
 assert -251.8<page.evaluate('window.__scp.player.position[1]')<-250.7
 assert page.evaluate('window.__scp.events.resources.objects.length')==4
 assert page.evaluate('window.firstDoors.every(o=>o.alive)')
 page.wait_for_function("window.__scp.gameAudio.musicChannel?.media.src.includes('ambient_cave') && window.__scp.gameAudio.musicChannel.media.currentTime>0")
 assert page.evaluate('window.__scp.gameAudio.musicChannel.media.loop')
 timer(2000,92);page.wait_for_function('window.__scp.world.timers[92]===1');page.wait_for_timeout(80)
 assert page.evaluate('window.__scp.world.timers[92]')==1
 assert page.evaluate('window.__scp.events.resources.objects.length')==4
 assert page.evaluate('window.__scp.gl.getError()')==0
 page.evaluate('window.oldObjects=[...window.__scp.events.resources.objects]');page.evaluate('window.__scp.restart()');page.wait_for_function('!window.__scp.rebuilding');assert page.evaluate('window.oldObjects.every(o=>!o.alive)')
 # Radio is the original mesh, 3D cue and collision geometry; apparition uses view.
 boot('BROKENROOM');place([0,-19.28,-18.8],90)
 page.wait_for_function("Boolean(window.__scp.events.resources.read('Radio'))")
 page.wait_for_function("window.__scp.gameAudio.channels.get('SoundChannel')?.media.currentTime>0")
 assert page.evaluate("window.__scp.events.resources.read('Radio').collisionTriangles.length")>12
 page.wait_for_function('Boolean(window.__scp.events.currentEnemy)')
 assert page.evaluate('window.__scp.events.currentEnemy.fx')==8
 assert page.evaluate('window.__scp.enemies.doAnimation')==False
 page.evaluate('window.__scp.player.yaw=-90;window.__scp.player.resetLook()');page.wait_for_function('window.__scp.events.currentEnemy===undefined')
 assert page.evaluate("window.__scp.events.resources.read('Radio').alive")
 assert page.evaluate("window.__scp.gameAudio.channels.get('SoundChannel').panner.positionZ.value")>18
 # Isolated GPU view of the source radio mesh (at its original scale).
 page.evaluate("""(()=>{const s=window.__scp,r=s.events.resources.read('Radio');s.world.actions.fill(0);s.world.timers.fill(0);s.enemies.reset();s.scene.draws=[];s.scene.sprites=[];s.player.feel.canMove=false;s.player.yaw=-90;s.player.pitch=0;s.player.resetLook();r.position=[s.player.position[0]+1.5,s.player.position[1]-.2,s.player.position[2]];s.atmosphere.introTimer=0;s.atmosphere.ambient=114;s.atmosphere.fogNear=1;s.atmosphere.fogFar=15;s.feedback.reset();})()""")
 page.wait_for_timeout(160);im=Image.open(io.BytesIO(page.screenshot())).convert('RGB');radioPixels=sum(max(v)>8 for v in im.getdata());assert radioPixels>20,radioPixels
 assert page.evaluate('window.__scp.gl.getError()')==0
 page.evaluate('window.oldRadio=window.__scp.events.resources.read("Radio")');page.evaluate('window.__scp.restart()');page.wait_for_function('!window.__scp.rebuilding');assert page.evaluate('!window.oldRadio.alive')
 # Large-stair button works while behind the player and on the adjacent floor.
 boot('BIGSTAIRSROOM',52);page.wait_for_function("Boolean(window.__scp.events.resources.read('btn3'))")
 b=page.evaluate("window.__scp.events.resources.read('btn3').position");place([b[0]+.5,b[1]-.2,b[2]],-90)
 page.wait_for_function('window.__scp.queryCamera().yaw===-90')
 page.evaluate("window.pad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:10},()=>({pressed:false}))};Object.defineProperty(navigator,'getGamepads',{value:()=>[window.pad],configurable:true});window.pad.buttons[0].pressed=true")
 page.wait_for_function('window.__scp.world.timers[52]>3');assert page.evaluate('Boolean(window.__scp.events.currentEnemy)')
 page.evaluate('window.pad.buttons[0].pressed=false');timer(499,52);page.wait_for_function('window.__scp.world.timers[52]===0');assert page.evaluate('window.__scp.events.resources.objects.length')==2
 assert page.evaluate('window.__scp.gl.getError()')==0
 # Optional elevator's view gate and late flash/relocation/cleanup.
 boot('ELEVATOR');place([4.5,-19.28,-9],180);page.wait_for_function('window.__scp.world.timers[10]>3')
 page.evaluate('window.__scp.atmosphere.introTimer=0;window.__scp.player.feel.introTimer=0');timer(199);page.wait_for_function('Boolean(window.__scp.events.currentEnemy)');timer(299);page.wait_for_function('!window.__scp.enemies.doAnimation');assert page.evaluate('window.__scp.events.currentEnemy.speed')==0
 timer(399)
 try:page.wait_for_function('window.__scp.atmosphere.ambient===255')
 except Exception:
  print(page.evaluate('({timer:window.__scp.world.timers[10],position:window.__scp.player.position,floor:window.__scp.player.floor,kill:window.__scp.player.feel.killTimer,ambient:window.__scp.atmosphere.ambient,intro:window.__scp.atmosphere.introTimer})'),flush=True);raise
 assert page.evaluate("window.__scp.events.resources.read('wall').position")==[0,10,0]
 timer(469);page.wait_for_function('window.__scp.world.timers[10]===0');assert page.evaluate('window.__scp.events.currentEnemy===undefined')
 assert page.evaluate('window.__scp.gl.getError()')==0
 boot('BLUR');place([4.8,-19.28,-15.45]);page.wait_for_function('Boolean(window.__scp.events.currentEnemy)')
 page.wait_for_function("window.__scp.cues.some(c=>c.path==='SFX/Monsters/eyekiller.ogg' && c.channel.media.currentTime>0)")
 page.wait_for_function('window.__scp.player.feel.blurTimer>=268');assert page.evaluate('window.__scp.player.feel.killTimer')==0
 assert page.evaluate('window.__scp.gl.getError()')==0;assert not errors,errors
 report={'browser':browser.version,'gpu':'Chromium software GPU','longElevatorDoorsStopCueAndLoop':'PASS','cross34FloorCollisionResetLanding126':'PASS','terminalTimer1AndOldDoorsRetained':'PASS','radioMp3SpatialMeshCollisionAndGpuPixels':radioPixels,'radioViewApparitionAndRestart':'PASS','bigStairsHeldControllerBehindPlayer':'PASS','optionalElevatorViewFlashAndCleanup':'PASS','eyekillerMp3AndFeedback':'PASS','pageErrors':errors,'webglErrors':0,'nativeExecutableAndPhysicalDevices':'not tested'}
 (ROOT/'reports/block8-browser-chromium.json').write_text(json.dumps(report,indent=2)+'\n');print('Block 8 elevator landing/audio, radio GPU/collision, controller button, optional elevator and Eyekiller PASS',flush=True);browser.close()
