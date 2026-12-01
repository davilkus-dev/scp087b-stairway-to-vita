# Patch 014 — streamed web build, new menu, Yandex compliance (single-player only)

Extract over Patch 013. **Delete `public/assets/audio`, `public/assets/images`, `public/assets/models` and
`public/assets/textures` first** (replaced by `tex`, `img`, `sfx`, `mdl`). Then `npm ci`, `npm test`, `npm run package`.
Upload the produced `SCP087_Yandex.zip`. Multiplayer is unchanged and hidden behind the `multiplayer_enabled` flag.

## Delivery
- Build: 28.8 MB unpacked / 25.6 MB zipped (was 137 MB). `npm run package` writes the ZIP with forward-slash
  paths, refuses spaces/Cyrillic names, requires `index.html` at the root and stops above 100 MB.
- Textures: KTX2 (Basis ETC1S at best quality; UASTC for monster skins, glimpses and lightmaps). No browser
  transcodes KTX2 natively, so the Basis WASM transcoder (527 KB, lazy) always runs: in module workers
  (2 on phones, up to 4 on desktop), or on the main thread one file per task when workers are unavailable.
  Target per device: ETC1/ETC2 → BC1/BC3 → ASTC → BC7 → PVRTC (square only) → RGB565/RGBA4444.
  Until a texture arrives its draws use a 1×1 average colour (transparent textures: 1×1 transparent).
- Vignette: 512² grayscale PNG uploaded as LUMINANCE, no mipmaps (source flag 1).
- Intro/ready/logo/sign art: WebP. Non-power-of-two textures are rescaled to powers of two like Blitz3D does.
- Audio: Ogg Opus 48 kHz from the original OGG (80 kbps stereo / 40 kbps mono; stereo kept where the source is
  stereo). Short sounds: native decode when the browser passes a 60 ms probe, otherwise the WASM decoder
  (`ogg-opus-decoder`, worker or main thread). Files over 12 s are streamed: decoded 24 KB at a time, 3–6 s ahead
  of the play head, scheduled back to back on a 48 kHz AudioContext, trimmed to the manifest's exact sample count
  so loops are seamless. No `<audio>` element anywhere (no system media notification).
- Models: unused files dropped, NORMAL removed (ambient lighting only), textures referenced via
  `KHR_texture_basisu`. All 49 GLBs validate with zero errors.
- Runtime manifest 49 KB (was 322 KB). `tools/asset-inventory.json` + `tools/build_assets.py` rebuild everything
  from the original v4.1 EN/RU folders (needs Pillow, NumPy, FFmpeg with libopus, basisu).

## Loading and memory
- No loading screen. `index.html` paints the backdrop with inline CSS; the menu appears once the SDK answers;
  `LoadingAPI.ready()` fires on the first interactive menu frame. World streaming starts after that.
- Start shows the original "SCP" ready screen for at least 1.5 s, longer only until the nearby floors exist.
- Generation is unchanged (same RNG calls). Only nearby floors are built (12 units below, 10 above the camera,
  plus ±4 around live enemies), in four budgeted steps per floor, and released when far. Collision searches
  resident floors in the original order: 2,560 random sweeps match the full-map collision exactly
  (`tests/streaming-browser.py`). A 205-floor descent never lacked a floor.
- Shared priority queue: needed-now requests start immediately and idle prefetch never takes the last slot.
- Budgets: GPU textures 48/128 MB (mobile/desktop) LRU plus 30 s idle eviction; decoded audio 24/64 MB plus 90 s
  idle eviction; compressed bytes 12/32 MB. Entry-room door/label textures are released once you descend.
- GPU skinning for monsters (was ~16k vertices skinned on the CPU per animated frame); per-draw state and
  uniforms cached; back-face culling on room geometry; WebGL 2 context when available (same GLSL 1.00 shaders).

## UX and compliance
- New menu: the live stairwell in darkness, a Foundation file header (Item #: SCP-087, Euclid), one primary
  action, quick language/sound/settings icons, Remove-ads card with SDK price and currency icon on the main
  screen, tabbed settings. Every screen fits at 360×640 … 2560×1080 in RU and EN (`tests/layout-browser.py`).
- No text selection, context menu, long-press callout, drag, pinch/double-tap/ctrl zoom or page scroll.
- Desktop field clamped to 2:1 (rule 1.6.2.2). Portrait renders with a 90° vertical view; visibility checks keep
  the original landscape frustum, which contains the portrait view.
- Intro keeps its aspect ratio; Enter/Space/Esc or gamepad A/Start skip it, touch needs three taps in 1.5 s.
- Credits are plain text (no external links). Products not on sale are not listed. Non-permanent purchases are
  consumed at launch. The in-game title matches "SCP-087-B Ремастер Онлайн" / "SCP-087-B Remaster Online"
  (check the EN catalog name).

## Tests
`npm test` (436 pass), `node tests/gltf.mjs`, `node tests/singleplayer-route.mjs`, and after a build:
`python3 tests/streaming-browser.py`, `tests/layout-browser.py`, `tests/ux-browser.py` (pass Chrome's path).
Debug URL flags: `fallback=main` (no texture workers), `opus=wasm` (no native Opus), `debug=1` (window.__scp).
The block1–13 browser harnesses inspect Patch 013 internals (all-floor draw lists, PNG/MP3 files) and were not
ported; they are superseded by the three new harnesses. Real-device runs (Redmi 4A class, iPhone, TV) are still
needed: all browser runs here used software WebGL (SwiftShader).
