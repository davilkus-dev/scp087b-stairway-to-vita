// Opens one of the test pages in Playwright's Chromium (software WebGL 2, so it runs on a machine without a GPU).
// three.js comes from cdnjs, or from the file named by THREE_JS (the same r128 three.min.js) when there is no network.
'use strict';
const { chromium } = require('playwright');
const path = require('path');

const ARGS = ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'];

async function launch() {
  return chromium.launch({ args: ARGS, proxy: process.env.HTTPS_PROXY ? { server: process.env.HTTPS_PROXY } : undefined });
}

async function prepare(page) {
  page.on('pageerror', e => console.log('PAGE ERROR', e.message));
  if (process.env.THREE_JS) await page.route('https://cdnjs.cloudflare.com/**', r => r.fulfill({ path: path.resolve(process.env.THREE_JS), contentType: 'text/javascript', headers: { 'access-control-allow-origin': '*' } }));
}

async function open(file) {
  const browser = await launch();
  const page = await browser.newPage({ viewport: { width: 960, height: 544 } });
  await prepare(page);
  await page.goto('file://' + path.resolve(file));
  await page.evaluate(() => window.ready);
  return { browser, page };
}

module.exports = { launch, prepare, open };
