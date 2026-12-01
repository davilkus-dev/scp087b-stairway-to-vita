import { test } from 'node:test';
import assert from 'node:assert/strict';
import { detectMobile } from '../src/platform/yandex-bridge.js';
import { FrameClock } from '../src/core/frame-clock.js';
test('SDK desktop false continues to iPad checks',()=>{
 assert.equal(detectMobile({deviceInfo:{isMobile:()=>false,isTablet:()=>false}},{userAgent:'Mozilla Macintosh',platform:'MacIntel',maxTouchPoints:5},{}),true);
 assert.equal(detectMobile(undefined,{userAgent:'Macintosh',maxTouchPoints:0}, {ontouchend:null}),false);
 assert.equal(detectMobile(undefined,{userAgent:'Macintosh'}, {ontouchend:null}),true);
 assert.equal(detectMobile(undefined,{userAgent:'Linux Android',maxTouchPoints:1},{}),true);
 assert.equal(detectMobile(undefined,{userAgent:'Windows',maxTouchPoints:10},{}),false);
 assert.equal(detectMobile({deviceInfo:{isTablet:()=>true}},{userAgent:''},{}),true);
});
test('render cap at 60/120/144Hz and reset after pause',()=>{
 for(const hz of [60,120,144]) {const c=new FrameClock(); let frames=0; for(let i=0;i<hz*10;i++) if(c.due(i*1000/hz)) frames++; assert.ok(frames>=599&&frames<=601,`${hz}: ${frames}`); c.reset(); assert.equal(c.due(50000),true); }
});
