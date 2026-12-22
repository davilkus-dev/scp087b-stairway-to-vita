// Three.js copy of the Vita picture of the stairwell's brick walls, for the normal-map look (OPEN_ITEMS / TODO A19).
// The game's own meshes, tangents, textures (DXT blocks of the pack, decoded here), shaders (translated line by line) and
// numbers. Research only: nothing here is part of the game.
'use strict';

const W = 960, H = 544;                       // the Vita screen
const NEAR = 0.001, FAR = 10;                 // game.bb:474
const TAN_H = 0.75;                           // tan(vfov / 2): camera.cpp:60-62, zoom 1, 4:3 vertical kept (D-117)
const TAN_W = TAN_H * W / H;
const EYE = 1.3;                              // camera above the floor: collider radius 0.72 + 0.58 (game.bb:432, 1087)
const LOD_BIAS = -0.5;                        // D-173: walls and floors; NOT the normal maps, not the vignette
const FLOORS = [2, 3, 4, 5, 6];               // map.x / map_a2.x placed as CreateFloor does (game.bb:2049-2054)

// ---------------------------------------------------------------------------------------------- shaders
// world_ffp.vert / world_ffp.frag (the floor, and the walls with "no relief")
const VS_FFP = `precision highp float;
uniform mat4 mvp; uniform vec3 ambient; uniform vec4 brushColor; uniform vec3 uvU0; uniform vec3 uvV0;
in vec3 position; in vec2 uv0;
out vec4 vcolor; out vec3 vuvz;
void main() {
  vec4 clipPos = mvp * vec4(position, 1.0);
  vec3 st = vec3(uv0, 1.0);
  vcolor = vec4(clamp(ambient * brushColor.rgb, 0.0, 1.0), brushColor.a);
  vuvz = vec3(dot(st, uvU0), dot(st, uvV0), clipPos.w);
  gl_Position = clipPos;
}`;
const TEXTURE_STAGE = `
uniform sampler2D tex0; uniform vec4 stage0Mode; uniform float stage0Alpha; uniform vec3 fogColor; uniform vec2 fogParams;
uniform float lodBias0; uniform float invGamma;
vec4 TextureStage(vec4 current, vec4 texel, vec4 mode, float useTexelAlpha) {
  vec3 blendA = vec3(mode.y + mode.x * (1.0 - texel.a));
  vec3 blendB = vec3(mode.y + mode.x * texel.a);
  vec3 rgb = current.rgb * blendA + texel.rgb * blendB + current.rgb * texel.rgb * (mode.z + 2.0 * mode.w);
  return vec4(clamp(rgb, 0.0, 1.0), current.a * mix(1.0, texel.a, useTexelAlpha));
}`;
const FS_FFP = `precision highp float;
${TEXTURE_STAGE}
in vec4 vcolor; in vec3 vuvz; out vec4 outColor;
void main() {
  vec4 shaded = TextureStage(vcolor, texture(tex0, vuvz.xy, lodBias0), stage0Mode, stage0Alpha);
  float fogFactor = clamp(fogParams.x - vuvz.z * fogParams.y, 0.0, 1.0);
  outColor = vec4(pow(mix(fogColor, shaded.rgb, fogFactor), vec3(invGamma)), shaded.a);
}`;
// world_ffp_bump.vert / .frag, today's baked shader. Every no-bake candidate uses exactly this program.
const VS_BUMP = `precision highp float;
uniform mat4 mvp; uniform mat4 model; uniform vec4 lightPos; uniform vec3 ambient; uniform vec4 brushColor;
uniform vec3 uvU0; uniform vec3 uvV0; uniform vec2 bumpUv;
in vec3 position; in vec2 uv0; in vec4 tangent; in vec4 bitangent;
out vec4 vcolor; out vec3 vuvz; out vec2 vbump; out vec3 vlight;
void main() {
  vec4 clipPos = mvp * vec4(position, 1.0);
  vec3 st = vec3(uv0, 1.0);
  vec2 uv = vec2(dot(st, uvU0), dot(st, uvV0));
  vcolor = vec4(clamp(ambient * brushColor.rgb, 0.0, 1.0), brushColor.a);
  vuvz = vec3(uv, clipPos.w);
  vbump = vec2(uv.x, uv.y * bumpUv.x + bumpUv.y);
  vec3 world = (model * vec4(position, 1.0)).xyz;
  vec3 axisU = normalize((model * vec4(tangent.xyz * (255.0 / 127.0) - (128.0 / 127.0), 0.0)).xyz);
  vec3 axisV = normalize((model * vec4(bitangent.xyz * (255.0 / 127.0) - (128.0 / 127.0), 0.0)).xyz);
  vec3 faceNormal = normalize(cross(axisU, axisV));
  vec3 toCamera = lightPos.xyz - vec3(0.0, lightPos.w, 0.0) - world;
  faceNormal *= dot(faceNormal, toCamera) < 0.0 ? -1.0 : 1.0;
  vec3 toLight = lightPos.xyz - world;
  vlight = vec3(dot(toLight, axisU), dot(toLight, axisV), dot(toLight, faceNormal));
  gl_Position = clipPos;
}`;
const FS_BUMP = `precision highp float;
${TEXTURE_STAGE}
uniform sampler2D tex1; uniform float bumpStrength;
in vec4 vcolor; in vec3 vuvz; in vec2 vbump; in vec3 vlight; out vec4 outColor;
void main() {
  vec4 shaded = TextureStage(vcolor, texture(tex0, vuvz.xy, lodBias0), stage0Mode, stage0Alpha);
  vec2 slope = texture(tex1, vbump).ag * 2.0 - 1.0;
  vec3 toLight = normalize(vlight);
  float relief = dot(slope, toLight.xy) - 0.5 * dot(slope, slope) * max(toLight.z, 0.0);
  shaded.rgb = clamp(shaded.rgb * (1.0 + bumpStrength * relief), 0.0, 1.0);
  float fogFactor = clamp(fogParams.x - vuvz.z * fogParams.y, 0.0, 1.0);
  outColor = vec4(pow(mix(fogColor, shaded.rgb, fogFactor), vec3(invGamma)), shaded.a);
}`;
// A candidate that needs a NEW BAKE: a light direction fixed relative to the wall (bumpBend.xy), bent by a part of the camera
// light's direction (bumpBend.z); no |slope|^2 term, so the factor's mean is exactly 1 at every distance and angle.
const FS_BENT = `precision highp float;
${TEXTURE_STAGE}
uniform sampler2D tex1; uniform float bumpStrength; uniform vec3 bumpBend;
in vec4 vcolor; in vec3 vuvz; in vec2 vbump; in vec3 vlight; out vec4 outColor;
void main() {
  vec4 shaded = TextureStage(vcolor, texture(tex0, vuvz.xy, lodBias0), stage0Mode, stage0Alpha);
  vec2 slope = texture(tex1, vbump).ag * 2.0 - 1.0;
  float relief = dot(slope, bumpBend.xy + normalize(vlight).xy * bumpBend.z);
  shaded.rgb = clamp(shaded.rgb * (1.0 + bumpStrength * relief), 0.0, 1.0);
  float fogFactor = clamp(fogParams.x - vuvz.z * fogParams.y, 0.0, 1.0);
  outColor = vec4(pow(mix(fogColor, shaded.rgb, fogFactor), vec3(invGamma)), shaded.a);
}`;
const VS_VIG = `precision highp float;
in vec2 position; out vec2 vuv;
void main() { vuv = vec2(position.x * 0.5 + 0.5, 0.03125 + (0.5 - position.y * 0.5) * 0.9375); gl_Position = vec4(position, 0.0, 1.0); }`;
const FS_VIG = `precision highp float;
uniform sampler2D tex0; uniform float invGamma; in vec2 vuv; out vec4 outColor;
void main() { outColor = vec4(pow(texture(tex0, vuv).rgb, vec3(invGamma)), 1.0); }`;

// ---------------------------------------------------------------------------------------------- variants
// Each is what the CPU would put into the uniforms of the walls (w1 = brickwall.jpg, w2 = brickwall_a2.jpg).
//   light  'camera': lightPos = camera + (0, rise, 0)  |  'sun': lightPos = camera + (0, 1e4, 0), model matrix sheared so that
//          the light comes from above and to the side, always exactly along the wall (z of the light = 0)
//   map    'pack' = the normal maps as shipped today; 'fixed' = mip chain without the downward bias (asset change only)
const VARIANTS = {
  off:    { label: 'No relief', off: true },
  was:    { label: 'Was (today)', light: 'camera', rise: 0.3, map: 'pack', w1: { strength: 0.8 }, w2: { strength: 0.8 } },
  subtle: { label: 'Subtle', light: 'sun', map: 'fixed', w1: { strength: 0.55, shear: [0.7, 0.7], tone: 0.993 }, w2: { strength: 0.7, shear: [0, 0] } },
  medium: { label: 'Medium', light: 'sun', map: 'fixed', w1: { strength: 0.95, shear: [0.7, 0.7], tone: 0.987 }, w2: { strength: 1.2, shear: [0, 0] } },
  strong: { label: 'Strong', light: 'sun', map: 'fixed', w1: { strength: 1.4, shear: [0.7, 0.7], tone: 0.976 }, w2: { strength: 1.8, shear: [0, 0] } },
};

// ---------------------------------------------------------------------------------------------- data
async function inflate(b64) {
  const bytes = Uint8Array.from(atob(b64), c => c.charCodeAt(0));
  const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate'));
  return new Uint8Array(await new Response(stream).arrayBuffer());
}
// DXT1 / DXT5 to RGBA8, as tests/dxt_decode.py (a real GPU may round a palette entry one step differently).
function decodeDxt(data, off, w, h, fmt) {
  const out = new Uint8Array(w * h * 4);
  const bw = Math.ceil(w / 4), bh = Math.ceil(h / 4);
  const pal = new Uint8Array(16), alpha = new Uint8Array(8);
  let p = off;
  for (let by = 0; by < bh; by++) for (let bx = 0; bx < bw; bx++) {
    let abits = null;
    if (fmt === 2) {
      const a0 = data[p], a1 = data[p + 1];
      alpha[0] = a0; alpha[1] = a1;
      for (let k = 2; k < 8; k++) alpha[k] = a0 > a1 ? ((8 - k) * a0 + (k - 1) * a1) / 7 | 0 : (k < 6 ? ((6 - k) * a0 + (k - 1) * a1) / 5 | 0 : (k === 6 ? 0 : 255));
      abits = [data[p + 2] | data[p + 3] << 8 | data[p + 4] << 16, data[p + 5] | data[p + 6] << 8 | data[p + 7] << 16];
      p += 8;
    }
    const c0 = data[p] | data[p + 1] << 8, c1 = data[p + 2] | data[p + 3] << 8;
    for (const [i, c] of [[0, c0], [1, c1]]) {
      const r = c >> 11, g = (c >> 5) & 63, b = c & 31;
      pal[i * 4] = (r << 3) | (r >> 2); pal[i * 4 + 1] = (g << 2) | (g >> 4); pal[i * 4 + 2] = (b << 3) | (b >> 2); pal[i * 4 + 3] = 255;
    }
    const four = c0 > c1 || fmt === 2;
    for (let k = 0; k < 3; k++) {
      pal[8 + k] = four ? (2 * pal[k] + pal[4 + k]) / 3 | 0 : (pal[k] + pal[4 + k]) / 2 | 0;
      pal[12 + k] = four ? (pal[k] + 2 * pal[4 + k]) / 3 | 0 : 0;
    }
    pal[11] = 255; pal[15] = 255;
    const bits = (data[p + 4] | data[p + 5] << 8 | data[p + 6] << 16 | data[p + 7] << 24) >>> 0;
    p += 8;
    for (let i = 0; i < 16; i++) {
      const x = bx * 4 + (i & 3), y = by * 4 + (i >> 2);
      if (x >= w || y >= h) continue;
      const o = (y * w + x) * 4, s = ((bits >>> (2 * i)) & 3) * 4;
      out[o] = pal[s]; out[o + 1] = pal[s + 1]; out[o + 2] = pal[s + 2];
      out[o + 3] = fmt === 2 ? alpha[(abits[i >> 3] >> (3 * (i & 7))) & 7] : 255;
    }
  }
  return out;
}
function makeTexture(entry, blob, clamp) {
  const mips = [];
  let off = entry.offset, w = entry.width, h = entry.height;
  for (let m = 0; m < entry.mips; m++) {
    mips.push({ data: decodeDxt(blob, off, w, h, entry.format), width: w, height: h });
    off += Math.ceil(w / 4) * Math.ceil(h / 4) * (entry.format === 2 ? 16 : 8);
    w = Math.max(1, w >> 1); h = Math.max(1, h >> 1);
  }
  const t = new THREE.DataTexture(mips[0].data, entry.width, entry.height, THREE.RGBAFormat, THREE.UnsignedByteType);
  t.mipmaps = mips;
  t.wrapS = t.wrapT = clamp ? THREE.ClampToEdgeWrapping : THREE.RepeatWrapping;
  t.magFilter = THREE.LinearFilter;
  t.minFilter = THREE.LinearMipmapLinearFilter;
  t.generateMipmaps = false;
  t.flipY = false;
  t.anisotropy = 1;                         // the Vita has none (D-172)
  t.needsUpdate = true;
  return t;
}

// ---------------------------------------------------------------------------------------------- matrices (column-major)
function mul(a, b) {
  const r = new Array(16);
  for (let c = 0; c < 4; c++) for (let l = 0; l < 4; l++) r[c * 4 + l] = a[l] * b[c * 4] + a[4 + l] * b[c * 4 + 1] + a[8 + l] * b[c * 4 + 2] + a[12 + l] * b[c * 4 + 3];
  return r;
}
// CreateFloor: even floors at (0, -2n, 0); odd floors turned by 180 degrees at (8, -2n, -7).
function floorModel(n) {
  return n % 2 === 0 ? [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -2 * n, 0, 1] : [-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, 8, -2 * n, -7, 1];
}
// Blitz camera: left-handed, yaw turns left, positive pitch looks down.
function cameraAxes(yaw, pitch) {
  const y = yaw * Math.PI / 180, p = pitch * Math.PI / 180;
  return {
    r: [Math.cos(y), 0, Math.sin(y)],
    u: [-Math.sin(y) * Math.sin(p), Math.cos(p), Math.cos(y) * Math.sin(p)],
    f: [-Math.sin(y) * Math.cos(p), -Math.sin(p), Math.cos(y) * Math.cos(p)],
  };
}
function projectionView(cam) {
  const { r, u, f } = cameraAxes(cam.yaw, cam.pitch);
  const d = v => -(v[0] * cam.pos[0] + v[1] * cam.pos[1] + v[2] * cam.pos[2]);
  const view = [r[0], u[0], f[0], 0, r[1], u[1], f[1], 0, r[2], u[2], f[2], 0, d(r), d(u), d(f), 1];
  // camera.cpp PerspectiveProjection: w' = z (the eye depth the fog uses)
  const proj = [1 / TAN_W, 0, 0, 0, 0, 1 / TAN_H, 0, 0, 0, 0, (FAR + NEAR) / (FAR - NEAR), 1, 0, 0, -2 * FAR * NEAR / (FAR - NEAR), 0];
  return mul(proj, view);
}

// ---------------------------------------------------------------------------------------------- the scene
class Preview {
  constructor(canvas, antialias = true) {
    this.renderer = new THREE.WebGLRenderer({ canvas, antialias, preserveDrawingBuffer: true, powerPreference: 'high-performance' });
    if (!this.renderer.capabilities.isWebGL2) throw new Error('This page needs WebGL 2.');
    this.renderer.setPixelRatio(1);
    this.renderer.setSize(W, H, false);
    this.renderer.autoClear = false;
    this.renderer.sortObjects = false;
    this.camera3 = new THREE.Camera();
    this.settings = { brightness: 80, introBonus: 24, gamma: 1.0, fogNear: 1.0, fogFar: 2.8, bias: LOD_BIAS, vignette: true };
  }

  async load(data, blobB64) {
    const blob = await inflate(blobB64);
    this.data = data;
    this.tex = {};
    for (const [name, entry] of Object.entries(data.textures)) this.tex[name] = makeTexture(entry, blob, false);
    this.tex['gfx/fog.jpg.t9'].wrapS = this.tex['gfx/fog.jpg.t9'].wrapT = THREE.RepeatWrapping;
    this.scenes = {};
    for (const section of ['map', 'map_a2']) this.scenes[section] = this.buildSection(data.meshes[section]);
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.BufferAttribute(new Float32Array([-1, -1, 1, -1, -1, 1, 1, -1, 1, 1, -1, 1]), 2));
    const vig = new THREE.Mesh(g, new THREE.RawShaderMaterial({
      glslVersion: THREE.GLSL3, vertexShader: VS_VIG, fragmentShader: FS_VIG, side: THREE.DoubleSide, depthTest: false, depthWrite: false,
      uniforms: { tex0: { value: this.tex['gfx/fog.jpg.t9'] }, invGamma: { value: 1 } },
      blending: THREE.CustomBlending, blendSrc: THREE.DstColorFactor, blendDst: THREE.ZeroFactor, blendSrcAlpha: THREE.ZeroFactor, blendDstAlpha: THREE.OneFactor,
      transparent: true,
    }));
    vig.frustumCulled = false;
    this.vignette = new THREE.Scene();
    this.vignette.add(vig);
  }

  buildSection(surfaces, floors = FLOORS) {
    const scene = new THREE.Scene();
    const items = [];
    for (const s of surfaces) {
      const g = new THREE.BufferGeometry();
      g.setAttribute('position', new THREE.BufferAttribute(new Float32Array(s.positions), 3));
      g.setAttribute('uv0', new THREE.BufferAttribute(new Float32Array(s.uv), 2));
      const t = new Uint8Array(s.tangents), tg = new Uint8Array(t.length / 2), bt = new Uint8Array(t.length / 2);
      for (let i = 0; i < t.length / 8; i++) { tg.set(t.subarray(i * 8, i * 8 + 4), i * 4); bt.set(t.subarray(i * 8 + 4, i * 8 + 8), i * 4); }
      g.setAttribute('tangent', new THREE.BufferAttribute(tg, 4, true));
      g.setAttribute('bitangent', new THREE.BufferAttribute(bt, 4, true));
      g.setIndex(new THREE.BufferAttribute(new Uint16Array(s.indices), 1));
      const wall = s.texture.includes('brickwall') ? (s.texture.includes('_a2') ? 'w2' : 'w1') : null;
      for (const floor of floors) {
        const uniforms = {
          mvp: { value: new THREE.Matrix4() }, model: { value: new THREE.Matrix4() }, lightPos: { value: new THREE.Vector4() },
          ambient: { value: new THREE.Vector3() }, brushColor: { value: new THREE.Vector4(1, 1, 1, 1) },
          uvU0: { value: new THREE.Vector3(1, 0, 0) }, uvV0: { value: new THREE.Vector3(0, 1, 0) }, bumpUv: { value: new THREE.Vector2(1, 0) },
          tex0: { value: this.tex[s.texture] }, tex1: { value: null },
          stage0Mode: { value: new THREE.Vector4(0, 0, 1, 0) }, stage0Alpha: { value: 0 }, bumpStrength: { value: 0 },
          bumpBend: { value: new THREE.Vector3() }, fogColor: { value: new THREE.Vector3(0, 0, 0) }, fogParams: { value: new THREE.Vector2(1, 0) },
          lodBias0: { value: LOD_BIAS }, invGamma: { value: 1 },
        };
        const mk = (vs, fs) => new THREE.RawShaderMaterial({ glslVersion: THREE.GLSL3, vertexShader: vs, fragmentShader: fs, uniforms, side: THREE.BackSide }); // BackSide = glFrontFace(GL_CW), back faces culled
        const materials = { ffp: mk(VS_FFP, FS_FFP) };
        if (wall) { materials.bump = mk(VS_BUMP, FS_BUMP); materials.bent = mk(VS_BUMP, FS_BENT); }
        const mesh = new THREE.Mesh(g, materials.ffp);
        mesh.frustumCulled = false;
        scene.add(mesh);
        items.push({ mesh, materials, uniforms, floor, wall });
      }
    }
    return { scene, items };
  }

  ambientValue() { return Math.min(255, Math.max(0, this.settings.brightness + this.settings.introBonus)) / 255; }

  apply(section, cam, variant) {
    const st = this.settings, pv = projectionView(cam), a = this.ambientValue();
    const span = st.fogFar - st.fogNear;
    for (const it of this.scenes[section].items) {
      const u = it.uniforms, model = floorModel(it.floor), wall = it.wall;
      u.mvp.value.fromArray(mul(pv, model));
      u.ambient.value.set(a, a, a);
      u.fogParams.value.set(st.fogFar / span, 1 / span);
      u.lodBias0.value = st.bias;
      u.invGamma.value = 1 / st.gamma;
      u.brushColor.value.set(1, 1, 1, 1);
      it.mesh.material = it.materials.ffp;
      if (!wall || variant.off) continue;
      const p = variant[wall], a2 = wall === 'w2';
      it.mesh.material = variant.bent ? it.materials.bent : it.materials.bump;
      const base = a2 ? 'gfx/brickwallbump.jpg.nm' : 'gfx/bump.jpg.nm';
      u.tex1.value = this.tex[variant.map === 'fixed' ? base + '.fixed' : base];
      u.bumpUv.value.set(a2 ? 28 / 26 : 1, a2 ? 0.0183 : 0);      // game/bump_maps.h
      u.bumpStrength.value = p.strength;
      const tone = p.tone ?? 1;                 // brushColor of the wall: cancels the small mean shift of the relief
      u.brushColor.value.set(tone, tone, tone, 1);
      let m = model, rise = variant.rise;
      if (variant.light === 'sun') {
        const [ax, az] = p.shear || [0, 0];
        m = mul([1, ax, 0, 0, 0, 1, 0, 0, 0, az, 1, 0, 0, 0, 0, 1], model);
        rise = 1e4;
      }
      u.model.value.fromArray(m);
      const [ox, oz] = variant.offset || [0, 0];   // only used by tried variants, not by a candidate
      u.lightPos.value.set(cam.pos[0] + ox, cam.pos[1] + rise, cam.pos[2] + oz, rise);
      if (variant.bent) u.bumpBend.value.set(p.bend[0], p.bend[1], p.bend[2]);
    }
  }

  // section: 'map' | 'map_a2'; cam: {pos, yaw, pitch}; variants: one, or two with `split` (0..1) for a wipe
  render(section, cam, variant, other, split) {
    const r = this.renderer;
    r.setScissorTest(false);
    r.setClearColor(0x000000, 1);
    r.clear(true, true, true);
    const draw = (v, x0, x1) => {
      r.setScissorTest(true);
      r.setScissor(x0, 0, x1 - x0, H);
      this.apply(section, cam, v);
      r.render(this.scenes[section].scene, this.camera3);
      if (this.settings.vignette) {
        this.vignette.children[0].material.uniforms.invGamma.value = 1 / this.settings.gamma;
        r.render(this.vignette, this.camera3);
      }
    };
    if (other) { const x = Math.round(W * split); draw(other, 0, x); draw(variant, x, W); }
    else draw(variant, 0, W);
    r.setScissorTest(false);
  }

  pixels() {
    const gl = this.renderer.getContext();
    const out = new Uint8Array(W * H * 4);
    gl.readPixels(0, 0, W, H, gl.RGBA, gl.UNSIGNED_BYTE, out);
    return out;                                 // bottom row first
  }
}

// ---------------------------------------------------------------------------------------------- views
const floorY = n => -2 * n - 2;                 // the walking surface of floor n
const eyeY = n => floorY(n) + EYE;
const VIEWS = {
  head1:   { label: 'Head-on, 1 unit', section: 'map', pos: [7.45, eyeY(4), -0.97], yaw: 0, pitch: 0 },
  head04:  { label: 'Head-on, 0.4 units', section: 'map', pos: [4.0, eyeY(4), -0.4], yaw: 0, pitch: 0 },
  graze:   { label: 'Along the wall', section: 'map', pos: [6.4, eyeY(4), -0.25], yaw: 82, pitch: 0 },
  corner:  { label: 'Corner', section: 'map', pos: [7.25, eyeY(4), -0.72], yaw: -38, pitch: 4 },
  stairs:  { label: 'Stair flight, looking down', section: 'map', pos: [7.5, eyeY(4) - 0.32, -1.6], yaw: 180, pitch: 42 },
  area2:   { label: 'Second area wall', section: 'map_a2', pos: [4.4, eyeY(4), 0.1], yaw: 16, pitch: 2 },
  far:     { label: 'Far view, 2.2 units', section: 'map', pos: [2.2, eyeY(4), -0.5], yaw: 90, pitch: 0 },
};
