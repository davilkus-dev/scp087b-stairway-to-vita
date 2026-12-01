"""Run after npm run build. Requires pip install playwright pillow; playwright install chromium firefox."""
import os, json, subprocess, time, io
from pathlib import Path
from PIL import Image
from playwright.sync_api import sync_playwright
ROOT=Path(__file__).resolve().parents[1]
try:
 with sync_playwright() as p:
  for name in os.getenv('BROWSERS','chromium,firefox').split(','):
   args={'headless':True}
   if name=='chromium':
    args['args']=['--no-sandbox','--disable-audio-output','--disable-features=AudioServiceOutOfProcess','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--js-flags=--expose-gc']
    if os.getenv('CHROMIUM_PATH'):args['executable_path']=os.environ['CHROMIUM_PATH']
   else: args['firefox_user_prefs']={'webgl.force-enabled':True}
   browser=getattr(p,name).launch(**args)
   import mimetypes
   from urllib.parse import urlparse,unquote
   def serve(route):
    path=unquote(urlparse(route.request.url).path).lstrip('/') or 'index.html'
    file=(ROOT/'dist'/path).resolve()
    if not file.is_relative_to((ROOT/'dist').resolve()) or not file.is_file(): return route.fulfill(status=404,body='missing')
    return route.fulfill(body=file.read_bytes(),content_type=mimetypes.guess_type(file.name)[0] or 'application/octet-stream')
   browser_context=browser.new_context(viewport={'width':640,'height':480})
   browser_context.add_init_script("Object.defineProperty(navigator,'getGamepads',{value:()=>[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...args)=>{if(!name.startsWith('gamepad'))add(name,...args)}")
   browser_context.route('https://scp.test/**',serve)
   page=browser_context.new_page()
   page.set_default_timeout(20000)
   errors=[];page.on('pageerror',lambda error:errors.append(str(error)))
   page.goto('https://scp.test/?platform=local&skipIntro=1&seed=42')
   page.wait_for_function('window.__scp?.frames>3 || document.querySelector("#status").textContent.includes("WebGL unavailable")')
   has_gpu=page.evaluate('Boolean(window.__scp)')
   if has_gpu:
    page.wait_for_function('window.__scp?.frames>3')
    expected=json.loads((ROOT/'tests/fixtures/block3-golden.json').read_text())
    upper=next(c for c in expected if c['seed']==42 and c['chapter']=='upper')
    generated=page.evaluate('({world:window.__scp.world,startup:window.__scp.startupRng,atlas:window.__scp.atlasSize,signs:window.__scp.scene.draws.filter(d=>d.uvRect).length})')
    assert generated['world']['actions']==upper['actions']
    assert generated['world']['timers']==upper['timers']
    assert generated['world']['glimpses']==upper['glimpses']
    assert generated['world']['mapString']==upper['mapString']
    assert generated['startup']==upper['afterStartup']
    assert generated['atlas']==2048 and generated['signs']==166
    assert len(generated['world']['rooms'])==168

    pixels=Image.open(io.BytesIO(page.screenshot()))
    assert len(pixels.getcolors(640*480) or [])>30,'Room should have textured geometry'
    assert page.evaluate('window.__scp.gl.getError()')==0
    page.click('#start');page.wait_for_function("window.__scp.intro.phase==='play'");page.keyboard.down('w');page.wait_for_timeout(500);page.keyboard.up('w')
    assert page.evaluate('window.__scp.player.position[0]')>-2.2
    assert page.evaluate('window.__scp.player.grounded')
    page.keyboard.down('w');assert page.evaluate('window.__scp.input.keys.has("KeyW")');page.keyboard.up('w')
    page.mouse.click(300,240)
    page.wait_for_function('window.__scp.audio.context.state === "running"')
    page.wait_for_function('window.__scp.atmosphere.introTimer===0')
    assert page.evaluate('window.__scp.player.pitch')==0
    assert page.evaluate('window.__scp.player.yaw')==-90
    lit=Image.open(io.BytesIO(page.screenshot()));assert len(lit.getcolors(640*480) or [])>30, 'Intro should reveal textured staircase'
    if os.getenv('SCREENSHOT_PATH'): page.screenshot(path=os.environ['SCREENSHOT_PATH'])
    page.wait_for_function('window.__scp.gameAudio.musicChannel?.media.currentTime > 0.1')
    assert page.evaluate('window.__scp.audio.memoryBytes') < 16*1024*1024
    page.keyboard.press('Escape');page.wait_for_function('window.__scp.userPaused && window.__scp.audio.context.state=== "suspended"')
    page.evaluate("window.dispatchEvent(new KeyboardEvent('keydown',{code:'Escape',repeat:true}))")
    page.wait_for_timeout(50);assert page.evaluate('window.__scp.userPaused')
    paused_time=page.evaluate('window.__scp.gameAudio.musicChannel.media.currentTime')
    page.wait_for_timeout(200);assert abs(page.evaluate('window.__scp.gameAudio.musicChannel.media.currentTime')-paused_time)<.03
    page.keyboard.press('Escape');page.wait_for_function('!window.__scp.userPaused && window.__scp.audio.context.state === "running"')
    page.set_viewport_size({'width':800,'height':600});page.wait_for_timeout(100)
    assert page.evaluate('window.__scp.gl.getError()')==0
    page.evaluate('window.__scp.atmosphere.matchTimer=1');page.wait_for_timeout(100)
    assert page.evaluate('window.__scp.atmosphere.feedbackPower')==.95
    assert page.evaluate('window.__scp.gl.getError()')==0
    print(name+': Block 2 streaming/pause/memory/blackout/feedback-resize PASS',flush=True)
    page.route('**/sdk.js',lambda route:route.fulfill(content_type='text/javascript',body="""
     window.__sdkTest={ready:0,events:{},copied:null};
     window.YaGames={init:async()=>({environment:{i18n:{lang:'ru'}},deviceInfo:{isMobile:()=>false,isTablet:()=>false},features:{LoadingAPI:{ready:()=>window.__sdkTest.ready++}},on:(e,cb)=>window.__sdkTest.events[e]=cb,clipboard:{writeText:async text=>window.__sdkTest.copied=text}})};
    """))
    page.goto('https://scp.test/?skipIntro=1&seed=42&chapter=lower')
    page.wait_for_function('window.__scp?.frames>3')
    assert page.evaluate('window.__sdkTest.ready')==1
    assert page.evaluate('window.__scp.world.chapter')=='lower'
    lower=next(c for c in expected if c['seed']==42 and c['chapter']=='lower')
    assert page.evaluate('window.__scp.startupRng')==lower['afterStartup']
    assert page.evaluate('document.documentElement.lang')=='ru'
    page.evaluate('window.__scp.platform.copyRoomCode("ABCD")');assert page.evaluate('window.__sdkTest.copied')=='ABCD'
    page.evaluate('window.__sdkTest.events.game_api_pause()')
    count=page.evaluate('window.__scp.frames');page.wait_for_timeout(200);assert page.evaluate('window.__scp.frames')==count
    page.evaluate('window.__sdkTest.events.game_api_resume()');page.wait_for_function(f'window.__scp.frames>{count}')
    # Emulated standard pad: mere connection must not change input mode.
    page.evaluate("""window.testPad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:[{pressed:false}]};Object.defineProperty(navigator,'getGamepads',{value:()=>[window.testPad],configurable:true})""")
    page.wait_for_timeout(50);assert page.evaluate('window.__scp.input.mode')=='keyboard'
    page.evaluate('window.testPad.buttons[0].pressed=true');page.wait_for_function('window.__scp.input.mode==="gamepad"')
    page.evaluate('''async () => {
     const app=window.__scp;
     const texture=await app.loadTexture(Object.keys(app.assets.manifest.textures)[0]); texture.dispose();
     const sound=Object.values(app.assets.manifest.audio)[0];
     const buffer=await app.audio.load(app.assets.url(sound.url));
     if(buffer.numberOfChannels!==sound.channels) throw new Error('Audio loader channels');
     const face=new FontFace('Pretext', `url(${app.assets.url(app.assets.manifest.fonts.pretext.url)})`);
     await face.load();
    }''')
    assert not errors, errors
   else: print(name+': WebGL unavailable in headless environment; testing asset decode/structure only.',flush=True)
   if os.getenv('SKIP_ASSETS')!='1':
    page.route('**/__assetcheck',lambda route:route.fulfill(content_type='text/html',body=(ROOT/'tests/asset-check.html').read_text()))
    page.goto('https://scp.test/__assetcheck')
    result=page.evaluate('runAssetCheck()')
    result['launcherGpuTested']=has_gpu
    (ROOT/f'reports/browser-{name}.json').write_text(json.dumps(result,indent=2))
    assert not result['failures'],result['failures']
    print(json.dumps({'browser':name,'version':browser.version,'models':len(result['models']),'images':len(result['images']),'audio':len(result['audio']),'gpuUploads':sum(x['status']=='uploaded and sampled' for x in result['compressed']),'failures':result['failures']}),flush=True)
   if has_gpu:
    # iPad desktop UA detection, touch controls, real pointer events, pad switching.
    context=browser.new_context(has_touch=True,user_agent='Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15) AppleWebKit/605.1.15')
    context.add_init_script("Object.defineProperty(navigator,'getGamepads',{value:()=>[],configurable:true});const add=window.addEventListener.bind(window);window.addEventListener=(name,...args)=>{if(!name.startsWith('gamepad'))add(name,...args)}")
    context.route('https://scp.test/**',serve)
    context.add_init_script("Object.defineProperty(navigator,'maxTouchPoints',{get:()=>5});Object.defineProperty(navigator,'platform',{get:()=> 'MacIntel'});")
    print('Checking touch mode', name, flush=True)
    mobile=context.new_page();mobile.set_default_timeout(15000);mobile_boot_errors=[];mobile.on('pageerror',lambda e:mobile_boot_errors.append(str(e)));mobile.goto('https://scp.test/?platform=local&skipIntro=1&seed=42&chapter=second')
    try:mobile.wait_for_function('window.__scp?.frames>3')
    except Exception:
     print(mobile.evaluate('({status:document.querySelector("#status").textContent,hidden:document.hidden,frames:window.__scp?.frames})'),mobile_boot_errors,flush=True);raise
    assert mobile.evaluate('window.__scp.platform.mobile')
    assert mobile.evaluate('window.__scp.world.chapter')=='second'
    second=next(c for c in expected if c['seed']==42 and c['chapter']=='second')
    assert mobile.evaluate('window.__scp.startupRng')==second['afterStartup']
    assert mobile.locator('#touch-controls').is_hidden()
    mobile_errors=[];mobile.on('pageerror',lambda e:mobile_errors.append(str(e)))
    mobile.locator('#start').tap();mobile.wait_for_function("window.__scp.started && window.__scp.intro.phase==='play'")
    stick=mobile.locator('#stick').bounding_box();run=mobile.locator('#sprint').bounding_box();look=mobile.locator('#look').bounding_box();action=mobile.locator('#action').bounding_box()
    points=[{'id':1,'x':stick['x']+stick['width']/2,'y':stick['y']+5},{'id':2,'x':run['x']+run['width']/2,'y':run['y']+run['height']/2},{'id':3,'x':look['x']+look['width']/2,'y':look['y']+look['height']/2},{'id':4,'x':action['x']+action['width']/2,'y':action['y']+action['height']/2}]
    simultaneous=context.new_cdp_session(mobile);simultaneous.send('Input.dispatchTouchEvent',{'type':'touchStart','touchPoints':points})
    mobile.wait_for_function('window.__scp.input.sprint && window.__scp.input.action && window.__scp.input.move.y < -.8')
    points[2]['x']+=20;simultaneous.send('Input.dispatchTouchEvent',{'type':'touchMove','touchPoints':points})
    mobile.wait_for_function('window.__scp.player.feel.stamina<229 && window.__scp.player.yaw < -90')
    simultaneous.send('Input.dispatchTouchEvent',{'type':'touchCancel','touchPoints':[]})
    mobile.wait_for_function('!window.__scp.input.sprint && !window.__scp.input.action && window.__scp.input.move.y===0')
    bounds=mobile.locator('#action').bounding_box()
    touch= context.new_cdp_session(mobile)
    touch.send('Input.dispatchTouchEvent',{'type':'touchStart','touchPoints':[{'x':bounds['x']+bounds['width']/2,'y':bounds['y']+bounds['height']/2}]})
    mobile.wait_for_function('window.__scp.input.action')
    touch.send('Input.dispatchTouchEvent',{'type':'touchCancel','touchPoints':[]})
    mobile.wait_for_function('!window.__scp.input.action')
    mobile.evaluate("""window.testPad={index:0,mapping:'standard',axes:[0,0,0,0],buttons:Array.from({length:10},(_,i)=>({pressed:i===0}))};Object.defineProperty(navigator,'getGamepads',{value:()=>[window.testPad],configurable:true})""")
    print('Touch to gamepad',flush=True)
    mobile.wait_for_function('window.__scp.input.mode==="gamepad"');assert mobile.locator('#touch-controls').is_hidden()
    mobile.evaluate('window.testPad.buttons[4].pressed=true');mobile.wait_for_function('window.__scp.input.sprint')
    mobile.evaluate('window.testPad.buttons[9].pressed=true');mobile.wait_for_function('window.__scp.userPaused')
    mobile.evaluate('window.testPad.buttons[9].pressed=false');mobile.wait_for_function('window.__scp.input.lastPadButtons.get(0)[9]===false')
    mobile.evaluate('window.testPad.buttons[9].pressed=true');mobile.wait_for_function('!window.__scp.userPaused')
    mobile.locator('#game').dispatch_event('pointerdown',{'pointerId':2,'pointerType':'touch'})
    mobile.wait_for_function('window.__scp.input.mode==="touch"');assert mobile.locator('#touch-controls').is_visible()
    assert not mobile_errors,mobile_errors
    (ROOT/f'reports/block2-browser-{name}.json').write_text(json.dumps({'browser':name,'version':browser.version,'streamingPauseSeekClock':True,'boundedDecodedMemory':True,'feedbackResizeAndBlackoutNoGLError':True,'simultaneousTouchMoveLookSprintAction':True,'gamepadSprintPauseResume':True,'autoInputSwitching':True,'failures':[]},indent=2))
    print(name+': Block 2 simultaneous touch/gamepad sprint/pause PASS',flush=True)
    (ROOT/f'reports/block3-browser-{name}.json').write_text(json.dumps({'browser':name,'version':browser.version,'seed':42,'chapterStartupOracle':['upper','lower','second'],'generatedRoomsUpper':168,'sharedAtlasSigns':166,'atlasSize':2048,'actionsTimersGlimpsesMapString':'source oracle match','startupRng':'source oracle match in all three chapters','failures':[]},indent=2))
    print(name+': Block 3 generation/chapter/atlas/runtime-source checks PASS',flush=True)
   browser.close()
finally: pass
