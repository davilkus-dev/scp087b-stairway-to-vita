"""Patch 014: every menu screen fits without scrolling or clipping at phone, tablet and desktop sizes.
Run after `npm run build`: python3 tests/layout-browser.py [chrome-path]"""
import asyncio, json, subprocess, sys, time
from pathlib import Path
from playwright.async_api import async_playwright
ROOT = Path(__file__).resolve().parents[1]
CHROME = sys.argv[1] if len(sys.argv) > 1 else None
SIZES = [(360, 640), (640, 360), (390, 844), (844, 390), (768, 1024), (1366, 768), (1920, 1080), (2560, 1080)]
SCREENS = ['main', 'solo', 'settings:controls', 'settings:display', 'settings:sound', 'settings:game', 'credits', 'stats', 'leaderboards', 'pause', 'death', 'complete', 'confirm', 'more', 'profile']
CHECK = r'''(name)=>{const [screen,tab]=name.split(':');const s=window.__scp;s.ui.show(screen);if(tab)s.ui.tab(tab);
 const root=document.getElementById('ui-root'),panel=root.querySelector(`[data-screen=${screen}]`),r=root.getBoundingClientRect(),bad=[];
 if(document.scrollingElement.scrollHeight>innerHeight+1||document.scrollingElement.scrollWidth>innerWidth+1)bad.push('page scrolls');
 if(panel&&panel.scrollHeight>panel.clientHeight+2)bad.push(`panel clipped ${panel.scrollHeight}>${panel.clientHeight}`);
 for(const el of root.querySelectorAll('button,select,input,h1,h2,p,a')){if(el.closest('[hidden]')||!el.getClientRects().length)continue;const b=el.getBoundingClientRect();
  if(b.right>r.right+1||b.bottom>r.bottom+1||b.left<r.left-1||b.top<r.top-1)bad.push(`${el.tagName}.${el.className||el.id} outside`);}
 return bad.slice(0,4);}'''
async def main():
    server = subprocess.Popen(['npx', 'vite', 'preview', '--port', '4176', '--strictPort'], cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    failures = {}
    try:
        time.sleep(2)
        async with async_playwright() as p:
            b = await p.chromium.launch(executable_path=CHROME, args=['--use-angle=swiftshader', '--enable-unsafe-swiftshader'])
            for w, h in SIZES:
                for lang in ('ru', 'en'):
                    page = await b.new_page(viewport={'width': w, 'height': h}, has_touch=w < 900, is_mobile=w < 900)
                    await page.goto(f'http://localhost:4176/?platform=local&debug=1&lang={lang}')
                    await page.wait_for_selector('#ui-root [data-screen=main]:not([hidden])', timeout=30000)
                    for name in SCREENS:
                        bad = await page.evaluate(CHECK, name)
                        if bad: failures[f'{w}x{h} {lang} {name}'] = bad
                    await page.evaluate("window.__scp.ui.show('main')")
                    await page.screenshot(path=f'/tmp/layout-{w}x{h}-{lang}.png')
                    await page.close()
            await b.close()
    finally:
        server.terminate()
    print(json.dumps(failures, indent=1, ensure_ascii=False) if failures else 'all screens fit')
    sys.exit(1 if failures else 0)
asyncio.run(main())
