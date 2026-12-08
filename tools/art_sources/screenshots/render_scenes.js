// Renders the scenes of scenes.json with the owner's WebGL port running at localhost:5173 (see README.md). D-158.
// Usage: node render_scenes.js <out dir> <scenes.json> [palettes.json]
// Each scene: {name, seed?, query?, scale?, steps: [JS run in the page with s = window.__scp, or a wait in ms]}.
// palettes.json (made by palettes.py) holds the mental.b3d bone palettes of the Blitz-exact pose evaluator of this repository
// (tests/skin_pose.py) for the frames the scenes use; the page's own rig is replaced by them at run time (the web port's rig gives
// different poses), so a scene's step only sets e.frame and switches the game's animation off.
const {chromium}=require('playwright');const fs=require('fs');
(async()=>{
 const out=process.argv[2],scenes=JSON.parse(fs.readFileSync(process.argv[3]));
 const palettes=process.argv[4]?JSON.parse(fs.readFileSync(process.argv[4])):null;
 const b=await chromium.launch({args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
 for(const sc of scenes){
  const p=await b.newPage({viewport:{width:960,height:544},deviceScaleFactor:sc.scale??1});  // scale 2: a 1920x1088 render
  // The web port draws the scene into a 16-bit depth renderbuffer with a 0.001 near plane: wall-mounted signs z-fight at a metre.
  // For these renders only, the depth buffer is made 24-bit (WebGL 2); nothing else is changed.
  await p.addInitScript(()=>{const P=WebGL2RenderingContext.prototype,own=P.renderbufferStorage;
   P.renderbufferStorage=function(t,f,w,h){return own.call(this,t,f===this.DEPTH_COMPONENT16?this.DEPTH_COMPONENT24:f,w,h);};});
  p.on('pageerror',e=>console.log('PAGEERR',e.message));
  await p.goto(`http://localhost:5173/?platform=local&skipIntro=1&seed=${sc.seed??42}${sc.query??''}`,{waitUntil:'load'});
  await p.waitForFunction('window.__scp',null,{timeout:60000});
  await p.click('#start');await p.waitForFunction('window.__scp.started',null,{timeout:120000});
  await p.waitForTimeout(1500);
  await p.addStyleTag({content:'#control-hint,#touch-controls,.hud,#hud{display:none!important}'});
  if(palettes){
   await p.waitForFunction('window.__scp.scene.rig',null,{timeout:60000});
   await p.evaluate(pal=>{const r=window.__scp.scene;const own=r.rig.pose.bind(r.rig);
    r.rig.pose=f=>{const key=(Math.round(f*10)/10).toFixed(1);if(!pal[key])throw Error('no palette for frame '+key);return {...own(f),palette:pal[key]};};
    r.palettes.clear();},palettes);
  }
  for(const step of sc.steps){
   if(typeof step==='number'){await p.waitForTimeout(step);continue;}
   const r=await p.evaluate(`(()=>{const s=window.__scp;${step}})()`);if(r!==undefined)console.log(sc.name,JSON.stringify(r));
  }
  await p.screenshot({path:`${out}/${sc.name}.png`});
  await p.close();
 }
 await b.close();
})();
