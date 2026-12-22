// Numeric checks of the preview: is the copy faithful, and does each variant meet the hard conditions?
//   node checks.js WORK [part ...]     parts: copy sweep slide seams shimmer fog visible   (default: all)
// Needs what build.py put into WORK and Playwright's Chromium. Writes ../results/checks_<part>.json. About 10 minutes.
'use strict';
const fs = require('fs');
const path = require('path');
const { open: h } = require('./browser.js');
const WORK = process.argv[2];
const RESULTS = path.join(__dirname, '..', 'results');

// Tried but not proposed. Same format as VARIANTS in app.js.
const TRIED = {
  more_strength: { light: 'camera', rise: 0.3, map: 'pack', w1: { strength: 2.4 }, w2: { strength: 2.4 } },
  higher:        { light: 'camera', rise: 2.0, map: 'pack', w1: { strength: 1.5 }, w2: { strength: 1.5 } },
  side:          { light: 'camera', rise: 1.0, offset: [0.8, 0.8], map: 'pack', w1: { strength: 1.2 }, w2: { strength: 1.2 } },
  medium_old_maps: { light: 'sun', map: 'pack', w1: { strength: 0.95, shear: [0.7, 0.7], tone: 0.987 }, w2: { strength: 1.2, shear: [0, 0] } },
  top_only:      { light: 'sun', map: 'fixed', w1: { strength: 1.2, shear: [0, 0] }, w2: { strength: 1.2, shear: [0, 0] } },
  bent_bake:     { light: 'camera', rise: 0.3, map: 'fixed', bent: true, w1: { strength: 1.0, bend: [0.45, 0.65, 0.5] }, w2: { strength: 1.2, bend: [0, 0.8, 0.5] } },
};
const CANDIDATES = ['was', 'subtle', 'medium', 'strong'];
// one line per leaf object, to keep the result files small
const save = (part, data) => fs.writeFileSync(path.join(RESULTS, `checks_${part}.json`), JSON.stringify(data, null, 1).replace(/\{[^{}]*\}/g, m => m.replace(/\n\s*/g, ' ')) + '\n');

// ------------------------------------------------------------------------------------- page helpers
async function setup(page) {
  await page.evaluate(tried => {
    Object.assign(V, tried);
    const wall = (tex, pos, uv, t) => ({ texture: tex, positions: pos, uv, indices: [0, 1, 2, 0, 2, 3], tangents: [].concat(...[0, 1, 2, 3].map(() => [...t, 128, 128, 255, 128, 128])) });
    const zq = [[-20, -4], [20, -4], [20, 4], [-20, 4]];
    for (const [name, tex] of [['w1', 'gfx/brickwall.jpg.t9'], ['w2', 'gfx/brickwall_a2.jpg.t9']]) {
      // a wall in z = 0 (u along +x) and a wall in x = 0 (u along -z), with the game's texel density: 0.5 uv per unit
      P.scenes[name + 'z'] = P.buildSection([wall(tex, [].concat(...zq.map(([a, y]) => [a, y, 0])), [].concat(...zq.map(([a, y]) => [a / 2, y / 2])), [255, 128, 128])], [0]);
      P.scenes[name + 'x'] = P.buildSection([wall(tex, [].concat(...zq.map(([a, y]) => [0, y, -a])), [].concat(...zq.map(([a, y]) => [a / 2, y / 2])), [128, 128, 1])], [0]);
      for (const k of ['z', 'x']) for (const it of P.scenes[name + k].items) for (const m of Object.values(it.materials)) m.side = THREE.DoubleSide;
    }
    window.wallCam = (axis, d, angle) => axis === 'z' ? { pos: [0, 0, -d], yaw: angle, pitch: 0 } : { pos: [-d, 0, 0], yaw: -90 + angle, pitch: 0 };
    window.shot = (section, cam, v) => { P.render(section, cam, typeof v === 'string' ? V[v] : v); return P.pixels(); };
    window.settings = s => { P.settings = Object.assign({ brightness: 80, introBonus: 24, gamma: 1, fogNear: 1, fogFar: 2.8, bias: -0.5, vignette: true }, s); };
  }, TRIED);
}

// ------------------------------------------------------------------------------------- 1. the copy
// (a) relief path with strength 0 = world_ffp, pixel for pixel; (b) an independent CPU implementation of the Vita
// pipeline on sample points (MSAA off: one sample per pixel centre).
async function copy(open) {
  const { browser, page } = await open(false);
  const out = await page.evaluate(() => {
    const res = { strength0: {}, reference: {} };
    const zero = { light: 'camera', rise: 0.3, map: 'pack', w1: { strength: 0 }, w2: { strength: 0 } };
    for (const [name, v] of Object.entries(VW)) {
      const a = shot(v.section, v, 'off'), b = shot(v.section, v, zero);
      let diff = 0, max = 0;
      for (let i = 0; i < a.length; i++) { const d = Math.abs(a[i] - b[i]); if (d) diff++; if (d > max) max = d; }
      res.strength0[name] = { channelsThatDiffer: diff, max };
    }

    // --- CPU reference
    const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
    const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    const norm = a => { const l = Math.hypot(...a); return a.map(x => x / l); };
    const clamp01 = x => Math.min(1, Math.max(0, x));
    function bilinear(level, u, v) {
      const { data, width: w, height: hh } = level, x = u * w - 0.5, y = v * hh - 0.5;
      const x0 = Math.floor(x), y0 = Math.floor(y), fx = x - x0, fy = y - y0, c = [0, 0, 0, 0];
      for (const [dx, dy, k] of [[0, 0, (1 - fx) * (1 - fy)], [1, 0, fx * (1 - fy)], [0, 1, (1 - fx) * fy], [1, 1, fx * fy]]) {
        const xi = ((x0 + dx) % w + w) % w, yi = ((y0 + dy) % hh + hh) % hh, o = (yi * w + xi) * 4;
        for (let n = 0; n < 4; n++) c[n] += data[o + n] * k / 255;
      }
      return c;
    }
    function sample(tex, uv, ddx, ddy, bias) {
      const w = tex.mipmaps[0].width, hh = tex.mipmaps[0].height;
      const rho = Math.max(Math.hypot(ddx[0] * w, ddx[1] * hh), Math.hypot(ddy[0] * w, ddy[1] * hh));
      const lambda = Math.min(tex.mipmaps.length - 1, Math.max(0, Math.log2(rho) + bias)), l = Math.floor(lambda), f = lambda - l;
      const a = bilinear(tex.mipmaps[l], uv[0], uv[1]);
      if (f === 0 || l + 1 >= tex.mipmaps.length) return a;
      const b = bilinear(tex.mipmaps[l + 1], uv[0], uv[1]);
      return a.map((x, i) => x * (1 - f) + b[i] * f);
    }
    function triangles(section) {
      const list = [];
      for (const s of P.data.meshes[section]) for (const floor of [2, 3, 4, 5, 6]) {
        const M = p => floor % 2 === 0 ? [p[0], p[1] - 2 * floor, p[2]] : [8 - p[0], p[1] - 2 * floor, -7 - p[2]];
        const R = d => floor % 2 === 0 ? d : [-d[0], d[1], -d[2]];
        const dec = i => [0, 4].map(o => R([0, 1, 2].map(k => (s.tangents[i * 8 + o + k] - 128) / 127)));
        for (let t = 0; t < s.indices.length; t += 3) {
          const ix = s.indices.slice(t, t + 3);
          list.push({ s, p: ix.map(i => M(s.positions.slice(i * 3, i * 3 + 3))), uv: ix.map(i => s.uv.slice(i * 2, i * 2 + 2)), tb: ix.map(dec) });
        }
      }
      return list;
    }
    function ray(cam, px, py) {
      const y = cam.yaw * Math.PI / 180, p = cam.pitch * Math.PI / 180;
      const r = [Math.cos(y), 0, Math.sin(y)], u = [-Math.sin(y) * Math.sin(p), Math.cos(p), Math.cos(y) * Math.sin(p)], f = [-Math.sin(y) * Math.cos(p), -Math.sin(p), Math.cos(y) * Math.cos(p)];
      const nx = (px + 0.5) / 960 * 2 - 1, ny = 1 - (py + 0.5) / 544 * 2, ax = nx * 0.75 * 960 / 544, ay = ny * 0.75;
      return [0, 1, 2].map(i => f[i] + r[i] * ax + u[i] * ay);
    }
    // barycentrics of the ray on the triangle's plane; t is the eye depth
    function hit(tri, o, d) {
      const e1 = sub(tri.p[1], tri.p[0]), e2 = sub(tri.p[2], tri.p[0]), pv = cross(d, e2), det = dot(e1, pv);
      if (Math.abs(det) < 1e-12) return null;
      const tv = sub(o, tri.p[0]), u = dot(tv, pv) / det, qv = cross(tv, e1), v = dot(d, qv) / det;
      return { t: dot(e2, qv) / det, b: [1 - u - v, u, v] };
    }
    const nearest = (tris, o, d) => { let best = null; for (const tri of tris) { const r = hit(tri, o, d); if (r && r.t > 0.001 && r.b.every(x => x >= -1e-6) && (!best || r.t < best.t)) best = { ...r, tri }; } return best; };
    const mix3 = (a, b) => a[0].map((_, k) => a[0][k] * b[0] + a[1][k] * b[1] + a[2][k] * b[2]);
    function shade(tri, cam, px, py, variant) {
      const o = cam.pos, at = (x, y) => { const r = hit(tri, o, ray(cam, x, y)); return { ...r, uv: mix3(tri.uv, r.b) }; };
      const c = at(px, py), x1 = at(px + 1, py), y1 = at(px, py + 1);
      const ddx = [x1.uv[0] - c.uv[0], x1.uv[1] - c.uv[1]], ddy = [y1.uv[0] - c.uv[0], y1.uv[1] - c.uv[1]];
      const amb = P.ambientValue(), isWall = tri.s.texture.includes('brickwall'), a2 = tri.s.texture.includes('_a2');
      const vp = isWall && !variant.off ? variant[a2 ? 'w2' : 'w1'] : null;
      const texel = sample(P.tex[tri.s.texture], c.uv, ddx, ddy, -0.5);
      let rgb = [0, 1, 2].map(k => clamp01(amb * (vp?.tone ?? 1) * texel[k]));
      if (vp) {
        const su = a2 ? 28 / 26 : 1, so = a2 ? 0.0183 : 0;
        const base = a2 ? 'gfx/brickwallbump.jpg.nm' : 'gfx/bump.jpg.nm';
        const n = sample(P.tex[variant.map === 'fixed' ? base + '.fixed' : base], [c.uv[0], c.uv[1] * su + so], [ddx[0], ddx[1] * su], [ddy[0], ddy[1] * su], 0);
        const slope = [n[3] * 2 - 1, n[1] * 2 - 1];
        const sun = variant.light === 'sun', rise = sun ? 1e4 : variant.rise, [ax, az] = sun ? (vp.shear || [0, 0]) : [0, 0];
        const S = p => [p[0], p[1] + ax * p[0] + az * p[2], p[2]];       // the sheared model matrix of the light
        const light = [o[0], o[1] + rise, o[2]];
        const vl = [0, 1, 2].map(i => {
          const world = S(tri.p[i]), U = norm(S(tri.tb[i][0])), W = norm(S(tri.tb[i][1]));
          let N = norm(cross(U, W));
          const toCam = sub(sub(light, [0, rise, 0]), world);
          if (dot(N, toCam) < 0) N = N.map(x => -x);
          const tl = sub(light, world);
          return [dot(tl, U), dot(tl, W), dot(tl, N)];
        });
        const L = norm(mix3(vl, c.b));
        const relief = slope[0] * L[0] + slope[1] * L[1] - 0.5 * (slope[0] ** 2 + slope[1] ** 2) * Math.max(L[2], 0);
        rgb = rgb.map(x => clamp01(x * (1 + vp.strength * relief)));
      }
      const st = P.settings, fog = clamp01((st.fogFar - c.t) / (st.fogFar - st.fogNear));
      const world = rgb.map(x => Math.round(x * fog * 255));
      if (!st.vignette) return world;
      const vig = bilinear(P.tex['gfx/fog.jpg.t9'].mipmaps[0], (px + 0.5) / 960, 0.03125 + (py + 0.5) / 544 * 0.9375);
      return world.map((x, k) => Math.round(x * vig[k]));
    }
    for (const vn of ['head04', 'head1', 'graze', 'corner', 'area2']) {
      const view = VW[vn], tris = triangles(view.section);
      for (const mode of ['off', 'was', 'medium']) {
        for (const [light, st] of [['game', {}], ['bright', { brightness: 150 }]]) {
          settings(st);
          const gpu = shot(view.section, view, mode);
          let n = 0, sum = 0, max = 0, within2 = 0;
          for (let py = 7; py < 540; py += 23) for (let px = 11; px < 956; px += 29) {
            const best = nearest(tris, view.pos, ray(view, px, py));
            if (!best) continue;
            // skip pixels within a pixel of a triangle edge or a silhouette
            if (![[1.5, 0], [-1.5, 0], [0, 1.5], [0, -1.5]].every(([dx, dy]) => nearest(tris, view.pos, ray(view, px + dx, py + dy))?.tri === best.tri)) continue;
            const want = shade(best.tri, view, px, py, V[mode]), o = ((543 - py) * 960 + px) * 4;
            const d = Math.max(...[0, 1, 2].map(k => Math.abs(gpu[o + k] - want[k])));
            n++; sum += d; max = Math.max(max, d); if (d <= 2) within2++;
          }
          res.reference[`${vn}/${mode}/${light}`] = { samples: n, meanError: +(sum / n).toFixed(3), maxError: max, within2: +(100 * within2 / n).toFixed(1) };
        }
      }
    }
    settings({});
    return res;
  });
  await browser.close();
  save('copy', out);
  console.log(JSON.stringify(out, null, 1));
}

// ------------------------------------------------------------------------------------- 2. mean brightness over distance and angle
async function sweep(open) {
  const { browser, page } = await open(true);
  const out = {};
  for (const mode of [...CANDIDATES, ...Object.keys(TRIED)]) {
    out[mode] = await page.evaluate(mode => {
      const rows = [];
      for (const wall of ['w1', 'w2']) for (const axis of ['z', 'x']) for (const fog of [true, false]) {
        settings({ brightness: 104, vignette: false, ...(fog ? {} : { fogNear: 90, fogFar: 100 }) });
        for (const d of [0.3, 0.4, 0.6, 0.8, 1, 1.5, 2, 2.5, 3, 4, 5, 6]) for (const angle of [0, 30, 60, 80]) {
          if (fog && d >= 3 && angle === 0) continue;                 // black
          const cam = wallCam(axis, d, angle), a = shot(wall + axis, cam, 'off'), b = shot(wall + axis, cam, mode);
          const bw = 6, bh = 4, on = new Float64Array(bw * bh), off = new Float64Array(bw * bh);
          for (let y = 0; y < 544; y++) for (let x = 0; x < 960; x++) {
            const i = (y * 960 + x) * 4, k = (y / 136 | 0) * bw + (x / 160 | 0);
            off[k] += a[i] + a[i + 1] + a[i + 2]; on[k] += b[i] + b[i + 1] + b[i + 2];
          }
          const sa = off.reduce((s, x) => s + x), sb = on.reduce((s, x) => s + x);
          if (sa / (960 * 544 * 3) < 3) continue;                     // under 3 of 255 on average: black for the eye
          let block = 0;
          for (let k = 0; k < bw * bh; k++) if (off[k] / (160 * 136 * 3) > 6) block = Math.max(block, Math.abs(on[k] / off[k] - 1));
          rows.push({ wall, axis, fog, d, angle, ratio: sb / sa, worstBlock: block, level: sa / (960 * 544 * 3) });
        }
      }
      settings({});
      return rows;
    }, mode);
    const r = out[mode], worst = r.reduce((a, b) => Math.abs(b.ratio - 1) > Math.abs(a.ratio - 1) ? b : a);
    console.log(mode.padEnd(14), 'cases', r.length, 'mean brightness vs no relief:', (100 * (Math.min(...r.map(x => x.ratio)) - 1)).toFixed(2), '..', (100 * (Math.max(...r.map(x => x.ratio)) - 1)).toFixed(2), '%  worst', worst.wall, worst.axis, 'd', worst.d, 'angle', worst.angle, 'fog', worst.fog);
  }
  await browser.close();
  save('sweep', out);
}

// ------------------------------------------------------------------------------------- 3. does the light move?
// The light direction in the wall's own axes (what the fragment shader normalises) at fixed wall points while the player
// walks past, comes close and bobs. Turning cannot change it: no candidate's light depends on the view direction.
async function slide(open) {
  const { browser, page } = await open(true);
  const out = {};
  for (const mode of [...CANDIDATES, ...Object.keys(TRIED)]) {
    out[mode] = await page.evaluate(mode => {
      const res = {};
      for (const axis of ['z', 'x']) {
        const points = [];
        for (let a = -1.5; a <= 1.5; a += 0.25) for (const y of [-1.2, -0.6, 0, 0.5]) points.push(axis === 'z' ? [a, y, 0] : [0, y, -a]);
        const T = axis === 'z' ? [1, 0, 0] : [0, 0, -1];
        const direction = (cam, p) => {
          P.apply('w1' + axis, cam, V[mode]);
          const u = P.scenes['w1' + axis].items[0].uniforms, M = u.model.value.elements, L = u.lightPos.value;
          const mul = (v, w) => [0, 1, 2].map(i => M[i] * v[0] + M[4 + i] * v[1] + M[8 + i] * v[2] + M[12 + i] * w);
          const norm = v => { const l = Math.hypot(...v); return v.map(x => x / l); };
          const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
          const world = mul(p, 1), U = norm(mul(T, 0)), W = norm(mul([0, 1, 0], 0));
          let N = norm([U[1] * W[2] - U[2] * W[1], U[2] * W[0] - U[0] * W[2], U[0] * W[1] - U[1] * W[0]]);
          if (dot(N, [L.x - world[0], L.y - L.w - world[1], L.z - world[2]]) < 0) N = N.map(x => -x);
          const tl = [L.x - world[0], L.y - world[1], L.z - world[2]];
          const v = V[mode].off ? [0, 0, 1] : norm([dot(tl, U), dot(tl, W), dot(tl, N)]);
          if (V[mode].bent) { const b = V[mode].w1.bend; return [b[0] + v[0] * b[2], b[1] + v[1] * b[2], 0]; }
          return v;
        };
        const step = 0.05;                            // one walking step of the camera per frame pair
        const paths = {
          walk: Array.from({ length: 61 }, (_, i) => wallCam(axis, 0.5, 0)).map((c, i) => { const s = -1.5 + i * step; return { ...c, pos: axis === 'z' ? [s, 0, c.pos[2]] : [c.pos[0], 0, -s] }; }),
          approach: Array.from({ length: 55 }, (_, i) => wallCam(axis, 3 - i * step, 0)),
          bob: [-0.04, 0.04].map(dy => { const c = wallCam(axis, 0.5, 0); c.pos[1] += dy; return c; }),
          turn: [-60, 0, 60].map(a => wallCam(axis, 0.5, a)),
        };
        for (const [name, cams] of Object.entries(paths)) {
          let range = 0, lz = 0, perStep = 0;
          for (const p of points) {
            const seen = cams.map(c => direction(c, p));
            for (let i = 0; i < seen.length; i++) {
              lz = Math.max(lz, Math.abs(seen[i][2]));
              for (let j = i + 1; j < seen.length; j++) range = Math.max(range, Math.hypot(seen[i][0] - seen[j][0], seen[i][1] - seen[j][1]));
              if (i) perStep = Math.max(perStep, Math.hypot(seen[i][0] - seen[i - 1][0], seen[i][1] - seen[i - 1][1]));
            }
          }
          res[`${axis}/${name}`] = { changeOfLightXY: +range.toFixed(4), perStep: +perStep.toFixed(4), maxLightZ: +lz.toFixed(4) };
        }
      }
      return res;
    }, mode);
    const r = Object.values(out[mode]);
    console.log(mode.padEnd(14), 'light xy changes by up to', Math.max(...r.map(x => x.changeOfLightXY)).toFixed(4), ' per step', Math.max(...r.map(x => x.perStep)).toFixed(4), ' max |light z|', Math.max(...r.map(x => x.maxLightZ)).toFixed(4));
  }
  await browser.close();
  save('slide', out);
}

// ------------------------------------------------------------------------------------- 4. seams and mirrored UVs
// Every brick surface of every game mesh, on even and odd floors: the light direction in world space must be the same
// everywhere on one plane (one value per wall direction, whatever the UVs do).
function seams() {
  const walls = JSON.parse(fs.readFileSync(path.join(WORK, 'walls.json'))).filter(w => !w.mesh.includes('endingscene'));   // lightmapped: never drawn with relief
  const sub = (a, b) => a.map((x, i) => x - b[i]), cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
  const norm = a => { const l = Math.hypot(...a); return a.map(x => x / l); }, dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  const res = { surfaces: walls.length, meshes: new Set(walls.map(w => w.mesh)).size, triangles: 0, degenerate: 0, verticalArea: 0, slopedOrFlatArea: 0,
    irregularArea: 0, irregularMeshes: [], mirroredPlanes: 0, directions: {}, topOnlySpreadAllTriangles: 0 };
  const perDirection = {}, hands = {}, irregular = new Set();
  for (const s of walls) {
    const a2 = s.texture.includes('_a2');
    for (let t = 0; t < s.indices.length; t += 3) {
      const ix = s.indices.slice(t, t + 3), p = ix.map(i => s.positions.slice(i * 3, i * 3 + 3));
      const face = cross(sub(p[1], p[0]), sub(p[2], p[0])), area = Math.hypot(...face) / 2;
      res.triangles++;
      if (area < 1e-6) { res.degenerate++; continue; }
      const n = norm(face);
      if (Math.abs(n[1]) > 0.1) { res.slopedOrFlatArea += area; continue; }
      res.verticalArea += area;
      const tb = ix.map(i => [0, 4].map(o => [0, 1, 2].map(k => (s.tangents[i * 8 + o + k] - 128) / 127)));
      // "regular": u runs level along the wall and v runs straight up or down (every flat brick wall of the stairwell)
      const regular = tb.every(([T, B]) => Math.abs(T[1]) < 0.02 && Math.abs(B[1]) > 0.98);
      if (!regular) { res.irregularArea += area; irregular.add(s.mesh); }
      for (const flip of [1, -1]) {                       // even floor, odd floor (turned by 180 degrees)
        const R = v => [flip * v[0], v[1], flip * v[2]], rn = R(n);
        const axis = Math.abs(rn[0]) > 0.9995 ? 'x' : Math.abs(rn[2]) > 0.9995 ? 'z' : 'angled';
        for (const [T0, B0] of tb) {
          const T = norm(R(T0)), B = norm(R(B0));
          for (const [name, sun] of [['diagonal', a2 ? [0, 0] : [0.7, 0.7]], ['top', [0, 0]]]) {
            const S = v => [v[0], v[1] + sun[0] * v[0] + sun[1] * v[2], v[2]];
            const l = norm([norm(S(T))[1], norm(S(B))[1], 0]);
            const world = [0, 1, 2].map(k => l[0] * T[k] + l[1] * B[k]);
            if (name === 'top') {
              const d = Math.hypot(world[0], world[1] - 1, world[2]);
              if (d > res.topOnlySpreadAllTriangles) { res.topOnlySpreadAllTriangles = d; res.topWorst = { mesh: s.mesh, T, B, n, area }; }
            }
            else if (regular && axis !== 'angled') (perDirection[`${a2 ? 'wall2' : 'wall1'}/${axis}`] ||= []).push(world);
          }
          if (regular) (hands[`${s.mesh}/${n.map(x => x.toFixed(2))}/${dot(n, p[0]).toFixed(2)}`] ||= new Set()).add(dot(cross(T0, B0), n) > 0 ? 1 : -1);
        }
      }
    }
  }
  res.mirroredPlanes = Object.values(hands).filter(h => h.size > 1).length;
  for (const [key, list] of Object.entries(perDirection)) {
    const spread = list.reduce((m, v) => Math.max(m, Math.hypot(...v.map((x, i) => x - list[0][i]))), 0);
    res.directions[key] = { corners: list.length, worldLightDirection: list[0].map(x => +x.toFixed(3)), spread: +spread.toFixed(4) };
  }
  res.irregularMeshes = [...irregular];
  for (const k of ['verticalArea', 'slopedOrFlatArea', 'irregularArea']) res[k] = +res[k].toFixed(1);
  res.topOnlySpreadAllTriangles = +res.topOnlySpreadAllTriangles.toFixed(4);
  save('seams', res);
  console.log(JSON.stringify(res, null, 1));
}

// ------------------------------------------------------------------------------------- 5. shimmer
// The camera slides by a third of a pixel per frame; mean frame-to-frame change of the picture, with and without relief.
async function shimmer(open) {
  const { browser, page } = await open(true);
  const out = {};
  for (const mode of ['off', ...CANDIDATES, 'bent_bake']) {
    out[mode] = await page.evaluate(mode => {
      settings({});
      const rows = [];
      for (const wall of ['w1', 'w2']) for (const d of [0.6, 1, 1.5, 2, 2.5]) for (const angle of [0, 75]) {
        let prev = null, sum = 0, n = 0, level = 0;
        for (let f = 0; f < 7; f++) {
          const cam = wallCam('z', d, angle);
          cam.pos[0] += f * d * 1.5 / 544 / 3;
          const a = shot(wall + 'z', cam, mode);
          if (prev) for (let i = 0; i < a.length; i += 4) { sum += Math.abs(a[i + 1] - prev[i + 1]); level += a[i + 1]; n++; }
          prev = a;
        }
        rows.push({ wall, d, angle, change: sum / n, level: level / n });
      }
      return rows;
    }, mode);
  }
  for (const [mode, rows] of Object.entries(out)) {
    const rel = rows.map((r, i) => (r.change / r.level) / (out.off[i].change / out.off[i].level));
    console.log(mode.padEnd(10), 'frame-to-frame change relative to no relief: median', rel.slice().sort((a, b) => a - b)[rel.length >> 1].toFixed(2), 'max', Math.max(...rel).toFixed(2), ' max at d>=2:', Math.max(...rel.filter((_, i) => rows[i].d >= 2)).toFixed(2), ' mean levels', (rows.reduce((s, r) => s + r.change, 0) / rows.length).toFixed(3));
  }
  await browser.close();
  save('shimmer', out);
}

// ------------------------------------------------------------------------------------- 6. fog, black, everything that is not a brick wall
async function fog(open) {
  const { browser, page } = await open(false);
  const out = await page.evaluate(modes => {
    const res = {};
    const mask = { light: 'camera', rise: 0.3, map: 'pack', w1: { strength: 0, tone: 0 }, w2: { strength: 0, tone: 0 } };
    for (const mode of modes) {
      const r = res[mode] = { blackPixelsOff: 0, blackThatGotLit: 0, brightestOfThose: 0, otherPixels: 0, otherThatChanged: 0 };
      for (const view of Object.values(VW)) {
        const off = shot(view.section, view, 'off'), other = shot(view.section, view, mask), on = shot(view.section, view, mode);
        for (let i = 0; i < off.length; i += 4) {
          if (!(off[i] | off[i + 1] | off[i + 2])) { r.blackPixelsOff++; if (on[i] | on[i + 1] | on[i + 2]) { r.blackThatGotLit++; r.brightestOfThose = Math.max(r.brightestOfThose, on[i], on[i + 1], on[i + 2]); } continue; }
          // floor and ceiling: drawn although the walls are black; MSAA edge pixels (a mix with a wall) are left out
          if (other[i] === off[i] && other[i + 1] === off[i + 1] && other[i + 2] === off[i + 2] && (other[i] | other[i + 1])) {
            r.otherPixels++; if (on[i] !== off[i] || on[i + 1] !== off[i + 1] || on[i + 2] !== off[i + 2]) r.otherThatChanged++;
          }
        }
      }
    }
    return res;
  }, CANDIDATES);
  await browser.close();
  save('fog', out);
  console.log(JSON.stringify(out));
}

// ------------------------------------------------------------------------------------- 7. how visible is it?
async function visible(open) {
  const { browser, page } = await open(true);
  const out = await page.evaluate(modes => {
    settings({});
    const res = {};
    for (const [name, wall, d, angle] of [['wall 1 head-on 0.4', 'w1', 0.4, 0], ['wall 1 head-on 1', 'w1', 1, 0], ['wall 1 head-on 2', 'w1', 2, 0], ['wall 1 grazing 1', 'w1', 1, 75], ['wall 2 head-on 1', 'w2', 1, 0]]) {
      const a = shot(wall + 'z', wallCam('z', d, angle), 'off');
      let mean = 0, sq = 0; const n = a.length / 4;
      for (let i = 0; i < a.length; i += 4) { mean += a[i + 1]; sq += a[i + 1] ** 2; }
      mean /= n;
      const row = res[name] = { meanLevel: +mean.toFixed(1), textureContrastRMS: +Math.sqrt(sq / n - mean * mean).toFixed(2) };
      for (const mode of modes) {
        const b = shot(wall + 'z', wallCam('z', d, angle), mode);
        let e = 0, big = 0;
        for (let i = 0; i < a.length; i += 4) { const x = b[i + 1] - a[i + 1]; e += x * x; if (Math.abs(x) >= 4) big++; }
        row[mode] = { reliefRMS: +Math.sqrt(e / n).toFixed(2), pixelsChangedBy4OrMore: +(100 * big / n).toFixed(1) };
      }
    }
    return res;
  }, [...CANDIDATES, ...Object.keys(TRIED)]);
  await browser.close();
  save('visible', out);
  console.log(JSON.stringify(out));
}

(async () => {
  const open = async msaa => {
    const r = await h(path.join(WORK, msaa ? 'test.html' : 'test_nomsaa.html'));
    await setup(r.page);
    return r;
  };
  const parts = process.argv.slice(3);
  const all = { copy: () => copy(open), sweep: () => sweep(open), slide: () => slide(open), seams, shimmer: () => shimmer(open), fog: () => fog(open), visible: () => visible(open) };
  for (const p of parts.length ? parts : Object.keys(all)) { console.log('=== ' + p); await all[p](); }
})();
