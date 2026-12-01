"""Menu music streaming, Back after double settings click, Tab pause, scrollable games list with close button,
full-window field. Run after `npm run build`: python3 tests/menu-browser.py [chrome]"""
import asyncio, subprocess, sys, time
from pathlib import Path
from playwright.async_api import async_playwright
ROOT = Path(__file__).resolve().parents[1]
CHROME = sys.argv[1] if len(sys.argv) > 1 else None
async def main():
    server = subprocess.Popen(['npx', 'vite', 'preview', '--port', '4179', '--strictPort'], cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    problems, report = [], {}
    try:
        time.sleep(2)
        async with async_playwright() as p:
            b = await p.chromium.launch(executable_path=CHROME, args=['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--autoplay-policy=no-user-gesture-required'])
            page = await b.new_page(viewport={'width': 1920, 'height': 1080})
            await page.goto('http://localhost:4179/?platform=local&debug=1&lang=en')
            await page.wait_for_selector('#ui-root [data-screen=main]:not([hidden])', timeout=30000)
            vis = lambda: page.evaluate("[...document.querySelectorAll('[data-screen]')].filter(s=>!s.hidden).map(s=>s.dataset.screen)")
            report['audioElements'] = await page.evaluate("document.querySelectorAll('audio,video').length")
            if report['audioElements']: problems.append('<audio>/<video> element present')
            await page.mouse.click(900, 500)
            await page.wait_for_function("[...window.__scp.audio.streams].some(c=>!c.stopped&&c.media.src.includes('menu_theme'))", timeout=15000)
            await page.wait_for_function("[...window.__scp.audio.streams].some(c=>c.media.src.includes('menu_theme')&&!c.media.paused&&c.media.currentTime>0.3)", timeout=20000)
            report['menuMusic'] = 'playing'
            await page.click('.quick [data-action=settings]'); await page.click('.quick [data-action=settings]')
            await page.click('[data-screen=settings] [data-action=back]')
            if await vis() != ['main']: problems.append('Back after double settings click: %s' % await vis())
            await page.click('[data-action=credits]')
            if 'Ajoura' not in await page.inner_text('[data-screen=credits]'): problems.append('credits lack Ajoura')
            await page.click('[data-screen=credits] [data-action=back]')
            await page.evaluate("window.__scp.services.games=Array.from({length:40},(_,i)=>({appID:String(i),title:'Game '+i,url:'https://x/'+i}));window.__scp.ui.show('more')")
            await page.wait_for_timeout(200)
            r = await page.evaluate("(()=>{const l=document.querySelector('[data-screen=more] .scroll-list'),x=document.querySelector('[data-screen=more] .close-x'),bk=[...document.querySelectorAll('[data-screen=more] .menu-button')].pop();const q=bk.getBoundingClientRect();return {scrollable:l.scrollHeight>l.clientHeight,overflow:getComputedStyle(l).overflowY,close:!!x,backInView:q.bottom<=innerHeight}})()")
            report['more'] = r
            if not (r['scrollable'] and r['close'] and r['backInView']): problems.append('games list: %s' % r)
            await page.mouse.move(400, 400); await page.mouse.wheel(0, 600); await page.wait_for_timeout(700)
            if not await page.evaluate("document.querySelector('[data-screen=more] .scroll-list').scrollTop>0"): problems.append('games list does not scroll with the wheel')
            await page.click('[data-screen=more] .close-x')
            if await vis() != ['main']: problems.append('close button did not leave the list')
            await page.click('[data-action=solo]')
            if not await page.is_checked('#skip-intro'): await page.click('#skip-intro')
            await page.click('#start')
            await page.wait_for_function("window.__scp.started&&!window.__scp.intro.blocking&&!window.__scp.rebuilding", timeout=90000)
            await page.wait_for_timeout(800)
            report['streams'] = await page.evaluate("[...window.__scp.audio.streams].map(c=>[c.media.src.slice(-22),c.stopped])")
            await page.wait_for_function("![...window.__scp.audio.streams].some(c=>!c.stopped&&c.media.src.includes('menu_theme'))", timeout=5000)
            await page.keyboard.press('Tab'); await page.wait_for_timeout(300)
            report['tabPause'] = await vis()
            if await vis() != ['pause']: problems.append('Tab did not open the pause menu: %s' % await vis())
            await b.close()
    finally:
        server.terminate()
    print(report)
    if problems: print('PROBLEMS:', problems); sys.exit(1)
    print('ok')
asyncio.run(main())
