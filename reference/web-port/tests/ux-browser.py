"""Patch 014: boot without a loading screen, bytes before menu/first step, intro keeps aspect and can be
skipped, no selection or context menu, full-window field. Run after `npm run build`: python3 tests/ux-browser.py [chrome]"""
import asyncio, json, subprocess, sys, time
from pathlib import Path
from playwright.async_api import async_playwright
ROOT = Path(__file__).resolve().parents[1]
CHROME = sys.argv[1] if len(sys.argv) > 1 else None
async def main():
    server = subprocess.Popen(['npx', 'vite', 'preview', '--port', '4177', '--strictPort'], cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    report, problems = {}, []
    try:
        time.sleep(2)
        async with async_playwright() as p:
            b = await p.chromium.launch(executable_path=CHROME, args=['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--autoplay-policy=no-user-gesture-required'])
            page = await b.new_page(viewport={'width': 2560, 'height': 1080})
            sizes = []
            page.on('response', lambda r: sizes.append((time.time(), r.url, r.headers.get('content-length'))))
            errors = []
            page.on('pageerror', lambda e: errors.append(str(e)))
            t = time.time()
            await page.goto('http://localhost:4177/?platform=local&debug=1&lang=ru')
            await page.wait_for_selector('#ui-root [data-screen=main]:not([hidden])', timeout=30000)
            menu_at = time.time()
            report['menuSeconds'] = round(menu_at - t, 2)
            async def bytes_until(stamp):
                return sum(int(s or 0) for ts, u, s in sizes if ts <= stamp)
            report['bytesBeforeMenu'] = await bytes_until(menu_at)
            report['loadingScreenShown'] = await page.evaluate("!!document.querySelector('#loading-screen:not([hidden]),progress')")
            report['field'] = await page.evaluate("(()=>{const r=document.getElementById('game').getBoundingClientRect();return [Math.round(r.width),Math.round(r.height)]})()")
            if report['field'] != [2560, 1080]: problems.append('field does not fill the window: %s' % report['field'])
            report['hygiene'] = await page.evaluate("""(()=>{const h=document.querySelector('#ui-root h1'),e=new MouseEvent('contextmenu',{bubbles:true,cancelable:true});h.dispatchEvent(e);
              const s=new Event('selectstart',{bubbles:true,cancelable:true});h.dispatchEvent(s);
              return {contextMenuBlocked:e.defaultPrevented,selectBlocked:s.defaultPrevented,userSelect:getComputedStyle(h).userSelect,scroll:document.scrollingElement.scrollHeight>innerHeight}})()""")
            if not (report['hygiene']['contextMenuBlocked'] and report['hygiene']['selectBlocked']): problems.append('selection/context menu not blocked')
            await page.click('[data-action=solo]')
            if await page.is_checked('#skip-intro'): await page.click('#skip-intro')
            await page.click('#start')
            await page.wait_for_function("window.__scp.started&&window.__scp.intro.phase!=='ready-delay'", timeout=60000)
            report['bytesToFirstStep'] = await bytes_until(time.time())
            await page.wait_for_function("['reverse','voice1','forward'].includes(window.__scp.intro.phase)", timeout=30000)
            report['introImage'] = await page.evaluate("(()=>{const i=document.querySelector('#intro-presentation img');const r=i.getBoundingClientRect();return {fit:getComputedStyle(i).objectFit,natural:i.naturalWidth/i.naturalHeight,box:r.width/r.height}})()")
            if report['introImage']['fit'] != 'contain': problems.append('intro image stretched')
            await page.screenshot(path='/tmp/ux-intro.png')
            await page.keyboard.press('Enter')
            await page.wait_for_function("window.__scp.intro.phase==='play'", timeout=5000)
            report['introSkippedWithEnter'] = True
            report['errors'] = errors[:5]
            if errors: problems.append('page errors')
            await b.close()
    finally:
        server.terminate()
    print(json.dumps(report, indent=1))
    if problems: print('PROBLEMS', problems)
    sys.exit(1 if problems else 0)
asyncio.run(main())
