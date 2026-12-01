# SCP-087-B WebGL port

**Patch 014 changed asset formats, loading, menus and packaging — read `docs/PATCH_014.md` first.** Assets: `npm run assets -- --en <EN dir> --ru <RU dir> --basisu <path>`. Upload: `npm run package` → `SCP087_Yandex.zip`.

Vite + TypeScript + TWGL.js. WebGL 1, no runtime WASM. Patch 001 replaces the triangle with the original entry room and six adjoining staircase instances. WASD/arrow keys, mouse look, touch movement/look and standard gamepads control the player. Patch 003 replaces the fixed slice with source procedural generation for upper, lower and second-area starts. Patch 002 adds sprint, stamina/exhaustion, camera motion, music/effects, vignette and temporal feedback. Patch 004 adds shared queries, held interaction, the event/monster foundations, animated mental skins, glimpse lifetimes, death and retries. Patch 005 ports the original opening radios/lock transition and basic steps, breathing, lighting and FLASH scares. Patch 006 ports the four RUN variants, both Redmist encounters, WAIT, BEHIND, CHARGE173 and SUDDEN_ATTACK. Patch 007 adds the sector transition/checkpoint-aware retry, remaining cue/trap variants and source-moved spider. Patch 008 adds the special rooms, both elevator sequences, landing marker and callable legacy traps. Patch 009 completes second-area encounters and both source finales through the lightmapped final scene, recordings, credits and completed-run menu. Patch 010 adds the original ready/intro sequence, three selectable starts, source pause gates and the 53-ID source ledger, and corrects enemy updates during movement locks. Patch 011 adds the complete SCP-themed HTML menu system, persisted settings and live RU/EN text/artwork/recording changes. Patch 012 adds Yandex SDK services, durable account-scoped saves, four leaderboards, profiles, other-game carousel, fullscreen, ads/purchases, section unlocks, public/private statistics and an explicitly offline room menu. See docs/YANDEX_CONSOLE_SETUP.md for all console IDs, flags and required draft checks. Patch 013 adds TV remote policy, mobile/gamepad refinements, PNG capability support, render budgeting/culling, context reconstruction and Web Audio transport. This is a single-player candidate: see docs/PATCH_013.md and DEVICE_ACCEPTANCE.md for physical/browser/native and active-audio-memory release gates. T109/native parity and live multiplayer remain open.

## Start

Install Node.js 24 LTS (Node 22.12+ also works), then extract this archive and open a terminal inside `scp087-web`:

```sh
npm ci
npm run dev
```

Open the URL Vite prints. Development mode is explicitly local: no SDK request. For Russian boot text, append `?lang=ru`. Choose Singleplayer, choose a start, then confirm with Start, Space/Enter, a canvas tap/click or controller A/right trigger. The original intro runs for an upper-sector start unless Skip intro is enabled. Movement keys alone do not start gameplay. Standard-mapped gamepads are polled; fresh controller activity hides mobile touch controls. Touching the canvas reveals touch controls again. Click the canvas for mouse capture. Hold left Shift to sprint; Escape pauses/resumes where the original permits it; active scares and nested intro/ending loops reject manual pause. Background/platform interruptions always suspend. Touch has sprint/pause buttons and gamepad uses left bumper/Start. No jump is added.

```sh
npm test
npm run test:models
npm run build
npm run preview
```

For local testing of the production preview, open the printed URL with `?platform=local` (optionally `&lang=ru`). Without this explicit parameter a production build uses the real Yandex SDK and expects `/sdk.js` supplied by Yandex hosting. Do not open `index.html` directly with file://.

To prepare a Yandex upload, build and zip the **contents** of `dist/`, with `index.html` at archive root. Do not upload this development archive as the game build. Use a draft in the Yandex console to validate the live SDK, Game Ready, language and pause events. No game ID is hardcoded. Never use `platform=local` in the production game link.

The launcher follows the asynchronous connection pattern from the official example:
https://yandex.com/dev/games/doc/en/sdk/sdk-example
The example is an integration example, not a downloadable engine template. Advertising controls/calls are omitted. SDK loading and all bridge operations are in `src/platform/yandex-bridge.js`; Vite emits that bridge into its own JavaScript chunk. SDK initialization occurs once, before the app boots. Game Ready is sent after the first rendered frame. GameplayAPI lifecycle integration remains its later SDK task; this development slice does not report a full game session.

## Structure

- `index.html`: full-window canvas and minimal touch controls.
- `src/main.ts`: staircase scene initialization, independent 60 Hz simulation and 60 FPS capped rendering.
- `src/platform/yandex-bridge.js`: SDK initialization, language, supplied iPad-aware mobile detection, pause/resume and SDK clipboard helper.
- `src/audio/audio.ts`: Web Audio master bus, gesture unlock, cached MP3 loading and pause handling. A Start gesture unlocks audio; short effects use a bounded decoded cache and long tracks stream.
- `src/input/input.ts`: keyboard/mouse, pointer-lock mouse look, touch joystick/look/action and standard browser gamepads. Input mode and mobile device classification are independent.
- `src/assets/assets.ts`: locale alias lookup and direct BC/ETC upload. ETC alpha is a separate texture plane for future material shaders. No KTX/transcoder or image fallback chain.
- `public/assets`: one shared collection and locale aliases; all prepared game media.
- `reports`: asset conversion, cleanup and verification evidence.
- `tests`: repeatable clock/device checks, Khronos GLB validation and browser asset/launcher checks.
- `tools`: optional offline conversion tools and retained third-party notices. Not shipped to browser.
- `docs`: design v1.1 and EN/RU differences from preproduction. See current status below for counts superseding the historical document.

World boot shares unique GLBs and required compressed textures across generated instances, builds one sign atlas, and preloads the slice's short effects. It does not download/decode the entire game library into RAM. All media are available for later selective loading. `window.__scp` exposes input/audio/assets and diagnostic texture upload in this starter.

## Asset decisions in this milestone

| Asset | Prepared result |
| --- | --- |
| Ordinary raster images | 74 unique PNGs, directly from originals, retaining original dimensions and alpha |
| GPU textures | 74 BC1 opaque / BC3 alpha DDS files, 74 ETC1 RGB mip chains, separate ETC1 alpha chains where needed |
| Format selection | S3TC, otherwise ETC2 extension with compatible ETC1 blocks, otherwise ETC1 extension; unsupported family is explicit failure when a texture is requested |
| Models | 62 GLBs, including intentional empty `mapnothing.x` prefab; Uint16 indices, rigs/UV metadata; Patch 004 repairs all original mental KEYS chunks |
| Excluded models | Unused zero-byte `map25.x` and unreferenced editor scene `test.x` |
| Audio | 132 MP3s, 128 kbps CBR, 44.1 kHz; 47 mono and 85 stereo |
| Audio channel policy | Original mono remains mono; two channels become mono only when every decoded source sample is exactly identical; genuinely differing channels stay stereo |
| Font | Source title/sign font retained; bundled Oswald/Roboto Mono WOFF for Latin/Cyrillic menus |

The three duplicate texture pairs share physical output records: concretefloor/concretewall, concretefloor_a2/concretewall_a2, and Spinnen_Bein_tex_COLOR_ JPG/PNG aliases. Both names still resolve in `manifest.json`. EN/RU variants are kept only where original content differs. Legacy JPG source extensions may appear in logical keys/provenance, but no JPEG files are distributed under public/assets.

Browser render scheduling uses requestAnimationFrame with a 60 FPS draw cap. Display refresh callbacks can exceed 60 Hz; draws do not follow that higher target. The browser controls vsync. No universal WebGL vsync toggle exists.

## Browser checks

Optional development-only Python dependencies:

```sh
python -m pip install playwright pillow
python -m playwright install chromium firefox
npm run build
npm run test:browser
```

The browser harness serves the actual production output through Playwright HTTPS request interception, without an external server. It checks textured-room rendering, player movement, input state, audio unlock, font decode, SDK calls with a stub, pause/resume, touch/gamepad mode switching, every PNG and MP3, every model accessor and mesh upload/draw, and every compressed family exposed by the browser. Gamepad hardware and SDK services are emulated for automation; actual controller compatibility and real Yandex integration require device/draft testing. This Linux run cannot create a headless Firefox WebGL context; Firefox GPU rendering and launcher input checks therefore remain unverified here. Its asset decode/structure checks are separate. Physical iOS, Android, macOS/Safari and Windows are not claimed as tested by this Linux run.

For physical phones/tablets use an HTTPS test origin or Yandex draft. A plain LAN HTTP origin may restrict Gamepad and other secure browser APIs. Movement, atmosphere, source generation and Block 4 foundations are implemented. See docs/PATCH_004.md for the full changes, source-compatible restart details and remaining native acceptance. A foundation replay is `?seed=42&event=LIGHT&eventFloor=2&actor=mental` (add `platform=local` in production preview). Every explicit seed/forced event/actor test is ineligible for competitive progress. Held mouse button 1 / touch Action / gamepad A or right trigger interacts; after the full death sequence, Retry, Escape or a fresh controller action retries. No Exit option. The opening/basic scares, Block 6 chases and Block 7 sector/remaining encounter handlers are implemented; special rooms/elevator are implemented by Patch 008; second-area encounters and both finales are implemented by Patch 009; original intro and full menus are implemented by Patches 010/011; final native parity acceptance remains open. See docs/PATCH_005.md for source details and replay URLs. Run `python tests/block5-browser.py` after building for opening, locale, music/geometry, scare and retry integration checks. Run `python tests/block4-browser.py` after building for the additional GPU/input/death/reset checks. See docs/PATCH_006.md for chase/observation replay URLs and source details; run `python tests/block6-browser.py` for its GPU/audio/button/death/retry checks. See docs/PATCH_007.md and `python tests/block7-browser.py` for transition/checkpoint retry, spider rendering, localized warnings and metal audio checks. The transition retains a session checkpoint intent; durable Yandex cloud persistence remains Block 12. See docs/PATCH_008.md and `python tests/block8-browser.py` for special-room/elevator replays, radio mesh collision/rendering, long-elevator landing/audio and legacy-event reachability. See docs/PATCH_009.md and `python tests/block9-browser.py` for both finale puzzles, UV1 lightmaps, source Delay clocks, EN/RU ending audio/credits and completion/menu checks.

## Optional asset regeneration

Already-converted assets are included; you do not need conversion tools to start or build. To regenerate, supply the audited original study directory (its `audit/inventory.json`, `audit/manifest.json` and `originals/` tree):

```sh
python tools/convert_assets.py --study /path/to/scp087b-web-port
```

Offline requirements: Python, Pillow, NumPy, fontTools/brotli, FFmpeg/ffprobe with libmp3lame, g++/OpenMP and native libassimp. No WASM is used by this pipeline or runtime. Source archives and native tools are not browser download dependencies.

Original authorship and localization notices are retained in `reference/`; encoder notices are in `tools/vendor/THIRD_PARTY.md`. This private port starter does not establish a new license for original media. Git has not been initialized; create the repository yourself when ready.

## Patch 010 verification limits

See `docs/PATCH_010.md` and `reports/singleplayer-source-coverage.json`. All reachable solo ACT handlers have source implementations; the normal-generated scheduler route suite reaches credits in both locales. Its waypoint/LOS emulation does not verify a continuous collision/input playthrough or the Windows executable. T109 and T012 remain open; this is not yet a 1:1-approved single-player build.

```sh
node tests/coverage-ledger.mjs
node tests/singleplayer-route.mjs
python3 tests/block10-browser.py
```

Older isolated browser replays explicitly use `skipIntro=1` so they keep testing their event/movement targets. The Block 10 browser suite plays the actual EN/RU intro MP3s through completion. All diagnostic seeds, forced ACTs, chapter shortcuts and presentation fast-forward remain ineligible for competitive progress.

## Patch 011 — menus and live settings

The release entry point opens the Foundation-themed main menu. Pause offers Resume, Settings and Main menu; death offers Retry/Main menu; completion returns to the menu. Settings persist on this device. Language IDs are `-1` Auto, `0` Russian and `1` English; changing language from pause updates text, textures and active voices without resetting the run. Cloud synchronization remains Block 12.

Mouse/touch/controller sensitivity, deadzone, invert-Y, brightness/gamma, master/music/effects volumes, haptics and render cap apply to the real subsystems. Rendering defaults to 60 FPS with 30/60/90/120/144/display-rate options. Gameplay stays at 60 Hz. VSync is browser-managed; no portable WebGL on/off API exists. Two shared Google Fonts subsets are bundled locally with Cyrillic and OFL notices. No font CDN is contacted.

See `docs/PATCH_011.md` for visual research, exact settings/storage behavior, tested scope and deferred service work. MP3 hosting must support byte-range requests to preserve playback position during language changes. `python3 tests/block11-browser.py` checks the menus and a real required-asset failure/recovery. Diagnostic `seed` URLs open the single-player entry panel; add `menu=1` to inspect the main menu.
