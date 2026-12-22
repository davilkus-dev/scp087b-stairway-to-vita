// The page: mode buttons, camera spots, walking (the game's speed and head bob), split screen.
const DATA = "__DATA__", BLOB = "__BLOB__";
const $ = id => document.getElementById(id);
const MODES = [['off', '0 · No relief'], ['was', '1 · Was (today)'], ['subtle', '2 · Subtle'], ['medium', '3 · Medium (recommended)'], ['strong', '4 · Strong']];
const SPEED = 1.2;                               // game.bb:1133: 0.02 per tick at 60 ticks per second

const state = { mode: 'medium', floor: 4, x: 0, z: 0, yaw: 0, pitch: 0, section: 'map', up: 0, side: 0, shake: 0, shakeX: 0, dirty: true };
const keys = new Set();
let preview = null;

// Walkable area of one floor, in the floor's own coordinates (CreateFloor turns odd floors by 180 degrees).
function inside(section, x, z) {
  const hall = section === 'map' ? (x >= 0.2 && x <= 7.8 && z >= -0.8 && z <= -0.2)
    : (x >= 0.2 && x <= 7.8 && z >= 0.2 && z <= 0.8) || (x >= 0.2 && x <= 0.8 && z >= -0.8 && z <= 0.8);
  const top = section === 'map' ? -0.2 : 0.8;
  return hall || (x >= 7.2 && x <= 7.8 && z >= -6.8 && z <= top);
}
const groundY = z => z > -1 ? -2 : z < -4.75 ? -4 : -2 - 2 * (-1 - z) / 3.75;    // hall, stair flight, landing
const toWorld = (n, x, z) => n % 2 === 0 ? [x, z] : [8 - x, -7 - z];
const yawToWorld = (n, yaw) => n % 2 === 0 ? yaw : yaw + 180;

function moveTo(x, z) {
  const flip = () => [8 - x, -7 - z];               // the same world point seen from the floor above or below
  if (inside(state.section, x, z)) {
    if (z < -6.2 && state.floor < 5) { [state.x, state.z] = flip(); state.floor++; state.yaw += 180; }
    else if (z < -6.2) return false;
    else { state.x = x; state.z = z; }
    return true;
  }
  const [ux, uz] = flip();                           // going up: into the flight of the floor above
  if (state.floor > 3 && uz < -4.75 && inside(state.section, ux, uz)) { state.x = ux; state.z = uz; state.floor--; state.yaw += 180; return true; }
  return false;
}

function camera() {
  const [wx, wz] = toWorld(state.floor, state.x, state.z), yaw = yawToWorld(state.floor, state.yaw);
  const bob = $('bob').checked, up = bob ? state.up : 0, side = bob ? state.side : 0, r = yaw * Math.PI / 180;
  return { pos: [wx + Math.cos(r) * side, -2 * state.floor + groundY(state.z) + 1.3 + up, wz + Math.sin(r) * side], yaw, pitch: state.pitch };
}

function tick(run) {                                 // one 60 Hz tick of walking
  let fwd = 0, side = 0;
  if (keys.has('KeyW') || keys.has('ArrowUp')) fwd += 1;
  if (keys.has('KeyS') || keys.has('ArrowDown')) fwd -= 0.8;
  if (keys.has('KeyA') || keys.has('ArrowLeft')) side -= 0.6;
  if (keys.has('KeyD') || keys.has('ArrowRight')) side += 0.6;
  if (!fwd && !side) return false;
  const speed = SPEED / 60 * (run ? 1.7 : 1), r = state.yaw * Math.PI / 180;
  const dx = (-Math.sin(r) * fwd + Math.cos(r) * side) * speed, dz = (Math.cos(r) * fwd + Math.sin(r) * side) * speed;
  // slide along walls; (dx, dz) is expressed in the floor's coordinates, so re-read the floor after each step
  const floor = state.floor;
  if (!moveTo(state.x + dx, state.z + dz)) {
    moveTo(state.x + dx, state.z);
    if (state.floor === floor) moveTo(state.x, state.z + dz);
  }
  // game.bb:1147-1183 head bob
  state.shake += (run ? 1.7 : 1) / 2;
  if (state.shake >= 10) state.shake = -10;
  state.up = Math.min(0.095, Math.max(-0.005, state.up + (state.shake < 0 ? -0.005 : 0.005)));
  state.shakeX += 0.5;
  if (state.shakeX >= 20) state.shakeX = -20;
  state.side += state.shakeX < 0 ? -0.002 : 0.002;
  return true;
}

function draw() {
  const split = $('split').checked, pos = $('splitPos').value / 100;
  preview.render(state.section, camera(), VARIANTS[state.mode], split ? VARIANTS.was : null, pos);
  $('divider').style.display = split ? 'block' : 'none';
  $('divider').style.left = (pos * 100) + '%';
  const label = MODES.find(m => m[0] === state.mode)[1].replace(/^\d · /, '');
  $('tag').textContent = (split ? 'Was  |  ' : '') + label;
}

let last = null, pending = 0;
function frame(now) {
  pending += last === null ? 0 : Math.min(0.1, (now - last) / 1000);
  last = now;
  while (pending >= 1 / 60) { if (tick(keys.has('ShiftLeft') || keys.has('ShiftRight'))) state.dirty = true; pending -= 1 / 60; }
  if (state.dirty) { state.dirty = false; draw(); }
  requestAnimationFrame(frame);
}

function setView(name) {
  const v = VIEWS[name];
  state.section = v.section;
  state.floor = 4;                                   // an even floor: local = world
  state.x = v.pos[0]; state.z = v.pos[2]; state.yaw = v.yaw; state.pitch = v.pitch;
  state.up = state.side = state.shake = state.shakeX = 0;
  state.dirty = true;
}

function showValues() {
  const rows = [['', 'Wall 1 (brick, first area)', 'Wall 2 (second area)']];
  const v = VARIANTS[state.mode];
  if (v.off) rows.push(['Relief', 'off', 'off']);
  else {
    const w = [v.w1, v.w2];
    rows.push(['Light', ...w.map(p => v.light === 'camera' ? `camera + ${v.rise} up` : p.shear[0] ? `fixed, from above and one side (shear ${p.shear.join(', ')})` : 'fixed, from straight above')]);
    rows.push(['Strength', ...w.map(p => p.strength.toFixed(2))]);
    rows.push(['Brightness correction', ...w.map(p => (p.tone ?? 1).toFixed(3))]);
    rows.push(['Normal map', ...w.map(() => v.map === 'fixed' ? 'mips re-centred' : 'as shipped today')]);
  }
  $('values').innerHTML = rows.map((r, i) => '<tr>' + r.map((c, j) => i === 0 || j === 0 ? `<th>${c}</th>` : `<td>${c}</td>`).join('') + '</tr>').join('');
}

function setMode(mode) {
  state.mode = mode;
  for (const b of $('modes').children) b.setAttribute('aria-pressed', String(b.dataset.mode === mode));
  showValues();
  state.dirty = true;
}

function wire() {
  for (const [id, label] of MODES) {
    const b = document.createElement('button');
    b.textContent = label; b.dataset.mode = id; b.onclick = () => setMode(id);
    $('modes').appendChild(b);
  }
  for (const [id, v] of Object.entries(VIEWS)) $('view').add(new Option(v.label, id));
  $('view').onchange = e => { setView(e.target.value); e.target.blur(); };
  $('split').onchange = () => state.dirty = true;
  $('splitPos').oninput = () => { $('split').checked = true; state.dirty = true; };
  $('bob').onchange = () => state.dirty = true;
  $('bright').onchange = e => { $('c').style.filter = e.target.checked ? 'brightness(3)' : ''; $('warn').style.display = e.target.checked ? 'block' : 'none'; };
  $('brightness').oninput = e => { preview.settings.brightness = +e.target.value; $('brightnessOut').textContent = e.target.value; state.dirty = true; };
  $('gamma').oninput = e => { preview.settings.gamma = e.target.value / 100; $('gammaOut').textContent = (e.target.value / 100).toFixed(2); state.dirty = true; };
  const digits = { 0: 'off', 1: 'was', 2: 'subtle', 3: 'medium', 4: 'strong' };
  addEventListener('keydown', e => {
    if (e.target.tagName === 'INPUT' && e.target.type === 'range') return;
    if (digits[e.key]) setMode(digits[e.key]);
    if (e.code === 'KeyC') { $('split').checked = !$('split').checked; state.dirty = true; }
    if (/^(Key[WASD]|Arrow|Shift)/.test(e.code)) { keys.add(e.code); e.preventDefault(); }
  });
  addEventListener('keyup', e => keys.delete(e.code));
  addEventListener('blur', () => keys.clear());
  for (const b of $('pad').querySelectorAll('button')) {
    b.addEventListener('pointerdown', e => { keys.add(b.dataset.k); b.setPointerCapture(e.pointerId); });
    for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(ev, () => keys.delete(b.dataset.k));
    b.addEventListener('contextmenu', e => e.preventDefault());
  }
  let drag = null;
  const c = $('c');
  c.addEventListener('pointerdown', e => { drag = [e.clientX, e.clientY]; c.setPointerCapture(e.pointerId); });
  c.addEventListener('pointermove', e => {
    if (!drag) return;
    const k = 100 / c.clientWidth;
    state.yaw += (e.clientX - drag[0]) * k;          // drag the picture: it follows the finger
    state.pitch = Math.max(-70, Math.min(70, state.pitch - (e.clientY - drag[1]) * k));
    drag = [e.clientX, e.clientY]; state.dirty = true;
  });
  for (const ev of ['pointerup', 'pointercancel']) c.addEventListener(ev, () => drag = null);
}

(async () => {
  try {
    preview = new Preview($('c'));
    await preview.load(DATA, BLOB);
    wire();
    setView('head1');
    setMode('medium');
    window.demo = { state, preview, setMode, setView, moveTo, camera, tick, keys };
    requestAnimationFrame(frame);
  } catch (e) {
    $('tag').textContent = 'This page cannot run here: ' + e.message;
    console.error(e);
  }
})();
