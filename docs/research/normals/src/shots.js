// Renders every camera spot with every mode at 960 x 544:  node shots.js WORK   (after build.py)
'use strict';
const fs = require('fs');
const path = require('path');
const { open } = require('./browser.js');

(async () => {
  const work = process.argv[2], out = path.join(work, 'shots');
  fs.mkdirSync(out, { recursive: true });
  const { browser, page } = await open(path.join(work, 'test.html'));
  const views = await page.evaluate(() => Object.keys(VW));
  for (const v of views) for (const m of ['off', 'was', 'subtle', 'medium', 'strong']) {
    const url = await page.evaluate(([v, m]) => { const w = VW[v]; P.render(w.section, w, V[m]); return P.renderer.domElement.toDataURL('image/png'); }, [v, m]);
    fs.writeFileSync(path.join(out, `${v}_${m}.png`), Buffer.from(url.split(',')[1], 'base64'));
  }
  await browser.close();
})();
