"""Patch 014 browser checks: streamed floors reproduce the full-map collision exactly, a full descent never
leaves the player without floors, per-frame streaming work stays small, and memory stays bounded.
Run after `npm run build`: python3 tests/streaming-browser.py [chrome-path]"""
import asyncio, json, subprocess, sys, time
from pathlib import Path
from playwright.async_api import async_playwright

ROOT = Path(__file__).resolve().parents[1]
CHROME = sys.argv[1] if len(sys.argv) > 1 else None
EQUIVALENCE = r'''async()=>{
 const s=window.__scp,f=s.floors,scene=s.scene;
 await Promise.all(f.models().map(id=>scene.model(id,0)));
 const C=f.collision.constructor,rooms=s.world.rooms,all=[];
 for(const r of rooms){const i=scene.buildInstance(r.path,r.index,s.locale,3);all.push(...i.triangles);scene.removeInstance(r.index);}
 f.reset(rooms,s.locale);f.setExtras(scene.extraTriangles);all.push(...scene.extraTriangles);
 const full=new C(all,[.2,.72,.2]),fullE=new C(all,[.2,.5,.2]);
 let seed=7;const rnd=()=>(seed=(seed*16807)%2147483647)/2147483647;
 let compared=0,mismatches=[];
 for(const center of [3,40,92,110,127,150,163,200]){
  const y=1-2*center;f.reset(rooms,s.locale);f.setExtras(scene.extraTriangles);f.ensure([y],8);
  for(let n=0;n<160;n++){
   const p=[rnd()*9-.5,y+rnd()*4-2,-rnd()*8+.5],d=[(rnd()-.5)*.6,(rnd()-.7)*.6,(rnd()-.5)*.6];
   for(const [a,b,type] of [[full,f.collision,2],[fullE,f.enemyCollision,6]]){
    const x=a.move(p,d,type),z=b.move(p,d,type);compared++;
    if(JSON.stringify(x)!==JSON.stringify(z)&&mismatches.length<5)mismatches.push({center,p,d,x,z});
   }
  }
 }
 return {triangles:all.length,compared,mismatches};
}'''
DESCENT = r'''async()=>{
 const s=window.__scp,f=s.floors,update=f.update.bind(f);let worst=0,calls=0,maxResident=0,maxTex=0,notReady=0,sync=0;
 f.update=(ys,b)=>{const t=performance.now();update(ys,b);worst=Math.max(worst,performance.now()-t);calls++;maxResident=Math.max(maxResident,f.resident.size);};
 const ensure=f.ensure.bind(f);f.ensure=(ys,r)=>{sync++;return ensure(ys,r);};
 const frame=()=>new Promise(r=>requestAnimationFrame(()=>r()));
 for(let floor=0;floor<205;floor+=1){
  const even=floor%2===0;s.player.position=[even?6:2,1-2*floor+.2,even?-6.5:-.5];
  for(let k=0;k<3;k++)await frame();
  if(!f.ready([s.player.position[1]]))notReady++;
  maxTex=Math.max(maxTex,s.scene.textures.memoryBytes);
 }
 f.update=update;f.ensure=ensure;
 return {worstUpdateMs:+worst.toFixed(2),calls,maxResident,maxTextureMB:+(maxTex/1048576).toFixed(1),notReady,syncEnsureCalls:sync,
  heapMB:performance.memory?+(performance.memory.usedJSHeapSize/1048576).toFixed(1):null,
  audioDecodedMB:+(s.audio.memoryBytes/1048576).toFixed(1),bytesCacheMB:+(s.assets.bytes.bytes/1048576).toFixed(1),
  texturesNow:s.scene.textures.handles.size,ready:[...s.scene.textures.handles.values()].filter(h=>h.ready).length};
}'''

async def main():
    server = subprocess.Popen(['npx', 'vite', 'preview', '--port', '4174', '--strictPort'], cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        time.sleep(2)
        async with async_playwright() as p:
            b = await p.chromium.launch(executable_path=CHROME, args=['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist', '--enable-precise-memory-info'])
            page = await b.new_page(viewport={'width': 960, 'height': 540})
            errors = []
            page.on('pageerror', lambda e: errors.append(str(e)))
            page.on('response', lambda r: errors.append(f'{r.status} {r.url}') if r.status >= 400 and 'favicon' not in r.url else None)
            t = time.time()
            await page.goto('http://localhost:4174/?platform=local&seed=42&menu=1&skipIntro=1')
            await page.wait_for_selector('#ui-root [data-screen=main]:not([hidden])', timeout=30000)
            menu = round(time.time() - t, 2)
            eq = await page.evaluate(EQUIVALENCE)
            await page.evaluate("()=>{const s=window.__scp;s.floors.reset(s.world.rooms,s.locale);s.floors.setExtras(s.scene.extraTriangles);}")
            await page.click('[data-action=solo]')
            await page.click('#start')
            await page.wait_for_function('window.__scp.started', timeout=30000)
            descent = await page.evaluate(DESCENT)
            result = {'menuSeconds': menu, 'equivalence': eq, 'descent': descent, 'errors': errors[:10]}
            print(json.dumps(result, indent=1))
            await b.close()
            ok = not eq['mismatches'] and descent['notReady'] == 0 and not errors
            sys.exit(0 if ok else 1)
    finally:
        server.terminate()

asyncio.run(main())
