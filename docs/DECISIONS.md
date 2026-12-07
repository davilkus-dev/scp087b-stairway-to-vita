# Decisions

**Accepted** = in force. **Proposed** = recommended, not confirmed by the owner. **Open** = the owner decides; implement
nothing. Agents may add Proposed entries and options; only the owner accepts. Code that deliberately differs from the
original cites an entry: `// DEVIATION(D-xxx): …`. The resulting stack: [STACK.md](STACK.md). Entries keep their history
(proposal, corrections, hardware results); where an older line inside an entry is superseded, the later line wins and
[Inconsistencies to settle](#inconsistencies-to-settle) lists what is not yet cleaned up.

## Index (all Accepted; none Proposed or Open)

| ID | Decision |
|---|---|
| [D-001](#d-001-package-identity) | Package identity |
| [D-002](#d-002-toolchain-and-build) | Toolchain and build |
| [D-003](#d-003-deployment) | Deployment |
| [D-004](#d-004-starting-point-black-canvas) | Starting point: black canvas |
| [D-005](#d-005-reference-material-and-authority) | Reference material and authority |
| [D-010](#d-010-fixed-60-hz-simulation) | Fixed 60 Hz simulation |
| [D-011](#d-011-behaviour-fidelity-over-code-fidelity) | Behaviour fidelity over code fidelity |
| [D-012](#d-012-blitz-compatible-engine-layer) | Blitz-compatible engine layer |
| [D-013](#d-013-offline-asset-conversion) | Offline asset conversion |
| [D-014](#d-014-settings-storage) | Settings storage |
| [D-015](#d-015-one-implementation-per-subsystem--no-fallbacks) | One implementation per subsystem — no fallbacks |
| [D-101](#d-101-renderer-vitagl) | Renderer: vitaGL |
| [D-102](#d-102-audio-soloud) | Audio: SoLoud |
| [D-103](#d-103-text-rendering-baked-bitmap-fonts) | Text rendering: baked bitmap fonts |
| [D-104](#d-104-scope) | Scope |
| [D-105](#d-105-controls) | Controls |
| [D-106](#d-106-russian-game-content) | Russian game content |
| [D-107](#d-107-asset-formats) | Asset formats |
| [D-108](#d-108-performance-targets) | Performance targets |
| [D-109](#d-109-system-services-direct-vita-apis) | System services: direct Vita APIs |
| [D-110](#d-110-no-pc-build) | No PC build |
| [D-111](#d-111-testing-in-vita3k-and-on-hardware) | Testing in Vita3K and on hardware |
| [D-112](#d-112-titles-localisation-of-metadata-and-livearea) | Titles, localisation of metadata and LiveArea |
| [D-113](#d-113-touchscreen-main-menu-only-optional) | Touchscreen: main menu only, optional |
| [D-114](#d-114-save-games-through-the-system-save-data-api) | Save games through the system save data API |
| [D-115](#d-115-verification-of-blitz-primitives-on-vita) | Verification of Blitz primitives on Vita |
| [D-116](#d-116-threads-and-cores) | Threads and cores |
| [D-117](#d-117-widescreen-field-of-view) | Widescreen field of view |
| [D-118](#d-118-npc-texture-size) | NPC texture size |
| [D-119](#d-119-main-menu-and-sections) | Main menu and sections |
| [D-120](#d-120-project-licence-and-third-party-notices) | Project licence and third-party notices |
| [D-121](#d-121-asset-pipeline-host-tools-audio-split-and-output-location) | Asset pipeline: host tools, audio split and output location |
| [D-122](#d-122-pack-layout-manifest-and-pack-assignment-m2-step-1) | Pack layout, manifest and pack assignment (M2 step 1) |
| [D-123](#d-123-press-spacebar-prompts) | "Press SPACEBAR" prompts |
| [D-124](#d-124-texture-and-image-conversion-where-it-differs-from-blitz3d-m2-step-2) | Texture and image conversion: where it differs from Blitz3D (M2 step 2) |
| [D-125](#d-125-texture-entry-format-and-names-m2-step-2) | Texture entry format and names (M2 step 2) |
| [D-126](#d-126-fidelity-logic-exact-assets-optimised-for-the-vita) | Fidelity: logic exact, assets optimised for the Vita |
| [D-127](#d-127-bugs-of-the-original-game) | Bugs of the original game |
| [D-128](#d-128-audio-conversion-and-entry-format-m2-step-3) | Audio conversion and entry format (M2 step 3) |
| [D-129](#d-129-static-mesh-conversion-and-entry-format-m2-step-4) | Static mesh conversion and entry format (M2 step 4) |
| [D-130](#d-130-skinned-mesh-conversion-and-entry-format-m2-step-5) | Skinned mesh conversion and entry format (M2 step 5) |
| [D-131](#d-131-font-conversion-and-entry-format-m2-step-6) | Font conversion and entry format (M2 step 6) |
| [D-132](#d-132-build-integration-cache-key-pack-reader-and-boot-check-m2-step-7) | Build integration, cache key, pack reader and boot check (M2 step 7) |
| [D-133](#d-133-shader-set-shader-baker-and-the-stale-binary-check-m3-step-31) | Shader set, Shader Baker and the stale-binary check (M3 step 3.1) |
| [D-134](#d-134-gpu-resources-from-the-packs-the-read-path-and-the-debug-screens-m3-step-32) | GPU resources from the packs, the read path and the debug screens (M3 step 3.2) |
| [D-135](#d-135-blitz-scene-graph-camera-render-states-and-the-renderer-frame-m3-step-33) | Blitz scene graph, camera, render states and the renderer frame (M3 step 3.3) |
| [D-136](#d-136-stacked-floors-culling-and-the-live-render-profiles-m3-step-34) | Stacked floors, culling and the live render profiles (M3 step 3.4) |
| [D-137](#d-137-the-2d-layer-screen-effects-and-the-vita-prompts-m3-step-35) | The 2D layer, screen effects and the Vita prompts (M3 step 3.5) |
| [D-138](#d-138-floor-signs-the-vita-prompts-and-the-logo-check-m3-step-36) | Floor signs, the Vita prompts and the logo check (M3 step 3.6) |
| [D-139](#d-139-collisions-picks-entityvisible-and-entityinview-m4-step-41) | Collisions, picks, EntityVisible and EntityInView (M4 step 4.1) |
| [D-140](#d-140-animation-gpu-skinning-the-animation-view-and-the-shared-logo-m4-step-42) | Animation, GPU skinning, the animation view and the shared logo (M4 step 4.2) |
| [D-141](#d-141-engine-audio-on-soloud-commands-threads-channels-and-the-3d-model-m4-step-43) | Engine audio on SoLoud: commands, threads, channels and the 3D model (M4 step 4.3) |
| [D-142](#d-142-the-run-generation-the-main-loop-the-player-the-input-layer-and-the-event-files-m5-step-51) | The run: generation, the main loop, the player, the input layer and the event files (M5 step 5.1) |
| [D-143](#d-143-enemies-glimpses-death-and-restart-m5-step-52) | Enemies, glimpses, death and restart (M5 step 5.2) |
| [D-144](#d-144-the-small-floor-events-m5-step-53) | The small floor events (M5 step 5.3) |
| [D-145](#d-145-the-set-pieces-the-endings-and-the-intro-events-as-proven-templates-blocking-loops-as-sequences-m5-step-54) | The set pieces, the endings and the intro: events as proven templates, blocking loops as sequences (M5 step 5.4) |
| [D-146](#d-146-developer-tools-stay-in-the-game-hidden-behind-a-debug-menu-owner-2026-12-04) | Developer tools stay in the game, hidden behind a debug menu (owner, 2026-12-04) |
| [D-147](#d-147-ci-pinned-vitasdk-and-cloud-builds-owner-2026-12-04) | CI, pinned VitaSDK and cloud builds (owner, 2026-12-04) |
| [D-148](#d-148-m6-groundwork-storage-menu-font-button-symbols-touch-debug-combos-gamma-owner-2026-12-05) | M6 groundwork: storage, menu font, button symbols, touch, debug combos, gamma (owner, 2026-12-05) |
| [D-149](#d-149-save-data-the-system-api-ab-slots-the-writer-thread-and-the-damaged-save-notice-m6-step-62) | Save data: the system API, A/B slots, the writer thread and the damaged-save notice (M6 step 6.2) |
| [D-150](#d-150-the-app-flow-and-the-menu-toolkit-m6-step-61) | The app flow and the menu toolkit (M6 step 6.1) |
| [D-151](#d-151-the-main-menu-the-section-selector-the-credits-and-the-manual-screen-m6-step-64) | The main menu, the section selector, the credits and the manual screen (M6 step 6.4) |
| [D-152](#d-152-settings-the-pause-menu-and-the-intro-skip-m6-step-65) | Settings, the pause menu and the intro skip (M6 step 6.5) |
| [D-154](#d-154-the-boot-sequence-the-intro-video-the-boot-image-and-the-language-switch-m6-step-66) | The boot sequence, the intro video, the boot image and the language switch (M6 step 6.6) |

## Accepted

### D-001 Package identity
Title ID `DAVG00087`, owner UUID in `cmake/Game.cmake`, version `00.01` until first public
release. Never change Title ID or owner UUID for updates (deploy ownership check uses them).
Titles: D-112.

### D-002 Toolchain and build
VitaSDK (GCC, `arm-vita-eabi`), CMake ≥ 3.21 with presets, Ninja, C++17 (C11 for C), WSL2 Ubuntu
host. Build only via `./build.sh` / presets; no new toolchain or global SDK package replacement
without asking.
- Macros checked against vita-toolchain `ae84811` (2026-11-23): `vita_create_vpk` passes the
  param.sfo name as one argument (spaces OK), every `FILE` path through a flag string: packaged
  paths must not contain spaces.
- **Correction (2026-12-01)** of the wrong "shell quoting rules" note: `$VITASDK/share/vita.cmake`
  (line 406) runs `separate_arguments(VITA_MKSFOEX_FLAGS)` without a mode: split on every space,
  quotes ignored. Owner's first hardware-test build: Russian title cut, `издание` became the output
  file name, `game.vpk_param.sfo` never written. Fix (root `CMakeLists.txt`): value spaces written
  as `%20`, `vita-mksfoex` run via a generated wrapper restoring them; cached `VITA_MKSFOEX_FLAGS`
  dropped before setting (macro caches it; each reconfigure re-appended entries).

### D-003 Deployment
VitaShell USB mode (SD2Vita as `ux0`) via `tools/deploy.py`, ownership checks, transactional
replacement. No FTP, no kernel plugins. [DEPLOYMENT.md](DEPLOYMENT.md).

### D-004 Starting point: black canvas
`src/main.cpp`: black 960×544 framebuffer via `sceDisplaySetFrameBuf`, no renderer/audio library;
replaced by vitaGL initialisation when rendering work starts (done in M1/M3).

### D-005 Reference material and authority
`reference/` read-only. Authority: original `.bb` > Blitz3D engine source > web port (hints only).
[reference/README.md](../reference/README.md).

### D-012 Blitz-compatible engine layer
Thin runtime mirroring the Blitz3D concepts the game uses (entities with parent/child transforms,
camera with fog, ellipsoid-vs-mesh sliding collisions, 3D sound emitters, Blitz RNG, 2D
text/images) so `game.bb` translates almost line by line. No SCP-087-B code in the engine (reuse
for SCP – Containment Breach). Collision, animation, math, RNG ported from `reference/blitz3d/`
(zlib).

### D-013 Offline asset conversion
Media converted on the PC (WSL) by `tools/`; console loads only converted files. D-107,
[ASSETS.md](ASSETS.md).

### D-014 Settings storage
**Corrected by the owner 2026-12-05 (D-148 item 1):** settings and progress are stored together through the system
save data API (D-114, plan §19), not as a file. `ux0:data/DAVG00087/` keeps only logs and developer files (`boot.log`,
`platform.log`); the M1 test file `options.ini` (`clock_profile`) is retired once step 6.2 lands (the Mode setting
replaces it). Never `app0:`/`ux0:app/`.

### D-015 One implementation per subsystem — no fallbacks
One library/approach per area: no alternative backends, runtime switching or "try A, else B". A
failed choice is replaced by a new decision.

### D-101 Renderer: vitaGL
- Own build from a pinned commit, `NO_DEBUG=1 NO_SPLASHSCREEN=1`: **never a vitaGL splash**
  (VitaSDK package lacks that flag, so not linked). Current CMake also passes
  `HAVE_ACCURATE_MSAA=1` (S-1 multisampled render-to-texture) and `HAVE_SHARK_LOG`: 0 for the game
  (`cmake/VitaGL.cmake:53`), 1 only for Shader Baker (`tools/graphics_probe/CMakeLists.txt:10`;
  reason: Compiler diagnostics below). Deps (vitaShaRK, mathneon, SceShaccCgExt, taihen) from
  VitaSDK packages. All GL in one engine renderer module; own small shader set; no immediate mode
  in the frame loop; no native GXM. [STACK.md](STACK.md#graphics--vitagl).
- **Precompiled shaders only**: `glProgramBinary`; never `glCompileShader` or vitaGL
  fixed-function emulation (compiles on demand). Baked on the developer's console by
  `tools/shader_baker/` (`glGetProgramBinary`), committed, so only the developer needs
  `libshacccg.suprx`. vitaGL tries loading the compiler at start-up and continues without it
  (`start_shader_compiler()` in `source/gxm.c`); its clear/blit shaders are precompiled. Verify:
  temporarily rename `ur0:data/libshacccg.suprx`.
- **Compiler diagnostics**: Shader Baker links an archive with `HAVE_SHARK_LOG=1`
  (`glGetShaderInfoLog` needs it); game and Graphics Probe link `HAVE_SHARK_LOG=0`; same pin and
  rendering flags.
- **Hardware (2026-12-01)**, owner's PS Vita Slim (latest SoC revision, as reported): S-5 passed
  (Shader Baker red with `libshacccg.suprx` renamed, green with it; Graphics Probe drew the moving
  triangle with it renamed). S-1: right history pane froze/resumed as expected; 4× MSAA triangle
  visibly smoother than 1× control at native pixel scale. S-2: DXT1 and DXT5 960×540 panels
  matched 1024×512 controls, incl. DXT5 alpha stripe. Covers base-level nearest sampling only;
  frame cost, linear filtering, mipmaps not measured. Owner confirmed the game VPK from commit [`edcfdc7`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/edcfdc748f42ad32e41cedbfc3e5e289ad4b22f0)
  drew its stationary cyan triangle without the compiler.

### D-102 Audio: SoLoud
VitaSDK `soloud` (native Vita backend): mixing, 3D positioning (inverse-distance attenuation),
Ogg Vorbis decoding, music streaming. OpenAL Soft rejected (old 1.19.1 package, needs separate
decoder and streaming). Blitz mapping: [STACK.md](STACK.md#audio--soloud); checked against SCP –
Containment Breach's audio use: [STACK.md](STACK.md#notes-for-the-future-scp--containment-breach-port).
**S-4 hardware (2026-12-01):** owner reported PASS in the Platform Probe log (PS Vita Slim, latest
SoC revision, as reported): signed 16-bit SoLoud source played both stereo test tones; log: five
completed voices, 44.1 kHz stereo, affinity mask `0x00040000`, callback CPU 2.

### D-103 Text rendering: baked bitmap fonts
Offline tool rasterises TTF to atlases + metrics at the game's sizes; console draws textured
quads; no runtime font library. Missing `Courier.ttf` (ASSETS.md) replaced by **Liberation Mono**
(SIL OFL 1.1, Latin and Cyrillic), owner-approved 2026-12-01 as closest to the original's
Courier-style text (launcher screenshot reviewed); antialiased, softer than the hard GDI glyphs.
Source and licence: `tools/font_sources/liberation_mono/`. Refined by D-131 (Accepted): two baked
fonts, sizes (Blitz 128 and 18 are GDI cell heights: em 100 and 15), entry format.

### D-107 Asset formats
Textures DXT1 (opaque) / DXT5 (alpha), mipmapped. Meshes: own binary format (skinning and
animation for `mental.b3d`), Blitz3D axes and winding. Audio: original Ogg Vorbis, renamed to
lowercase space-free paths; re-encode only if measurements require. Refined by D-121 (≤ 5 s to
16-bit PCM offline, not re-encoded).

### D-109 System services: direct Vita APIs
Controls, power/clock, time, file paths, logging: `<psp2/...>` in `src/platform/`. No SDL.

### D-110 No PC build
Vita only; no desktop/debug build or SDL/OpenGL desktop path. Revisit only via a new decision.

### D-111 Testing in Vita3K and on hardware
Daily testing in Vita3K; acceptance (performance, audio, controls) on a real console; Vita3K-only
results reported as such. No `libshacccg.suprx` needed (D-101); confirm this in Vita3K with the
first vitaGL build.

### D-112 Titles, localisation of metadata and LiveArea
- `TITLE` "SCP-087-B Extended Edition", `STITLE` (under the bubble) "SCP-087-B"; `TITLE_08`
  "SCP-087-B Расширенное издание", `STITLE_08` "SCP-087-B" (8 = `SCE_SYSTEM_PARAM_LANG_RUSSIAN`).
  Defined in `cmake/Game.cmake`, written by `CMakeLists.txt` via `VITA_MKSFOEX_FLAGS`.
- LiveArea `a5`: Start gate top right, six 480×68 rows left (frames 1–6), 360×210 frame under the
  gate (frame7). EN/RU liveitems where content differs:
  - frames 1–2: logo split in two (`logo_en_1/2.png`, `logo_ru_1/2.png`) between title and
    subtitle so no seam cuts a letter; frame3: empty on purpose (gap before text);
  - frame4: credits (original: Regalis (Joonas Rikkonen), 2012; Extended Edition: JackFastGame);
    frame5: "PS Vita port: Davilkus Games"; frame6: "Based on SCP-087 from the SCP Wiki · CC
    BY-SA 3.0 / Unofficial fan project", tap opens the SCP-087 article;
  - frame7: `screenshot_0..2.png` at gate size (280×158), centred to align with the gate, cycling
    every 5 s (`multi="o"`, `autoflip="5"`); placeholders until real captures. Vita3K reads
    `autoflip` as seconds; confirm on the console.
  Lines hand-broken for 480×68. Text `margin-left="24"`, logo indented 24 px too (`LEFT_MARGIN` in
  `tools/make_art.py`): one shared left edge, off the frame edge.
- Art: `tools/make_art.py` (placeholders until real art).
- Manual: `sce_sys/manual/001.png…` (English, default for other languages), `sce_sys/manual/08/…`
  (Russian), 960×544, by `tools/make_manual.py` from `tools/manual/en.txt` / `ru.txt`. Pages:
  cover, health and safety, playing safely, controls, how to play, credits, licences, legal.
  Controls page follows D-105; update it with D-105.
- Update history: `sce_sys/changeinfo/changeinfo.xml`, `changeinfo_08.xml` (Russian), one
  `<changes app_ver="NN.NN">` per released version.
- `param.sfo` `ATTRIBUTE` `0x208000` = packager default `0x8000` (no communication zone) +
  `0x200000` (health warning); check on console what the system shows for it.
- `param.sfo` has no developer/publisher/year/description: LiveArea, README, (later) release
  listing.
- Russian voice-over credit in LiveArea only once Russian audio ships (D-106).

### D-113 Touchscreen: main menu only, optional
Optional touch in main menu and sub-menus; all actions also on buttons; none in gameplay (PS TV
has no touchscreen). **Owner 2026-12-05 (D-148 item 4):** touch is built into the M6 menu toolkit (6.1) from the start;
every menu still works fully with buttons only, on a Vita without touching the screen and on PS TV.

### D-114 Save games through the system save data API
Vita save data API, not plain files, so saves show in system saved-data management and Content
Manager backups with the game's icon and title. **Corrected by the owner 2026-12-05 (D-148 item 1):** settings
are stored there too, in the same payload as progress (plan §19: `save_a.bin` / `save_b.bin`, CRC, versioned layout);
no settings file. Implemented in M6 step 6.2.

### D-105 Controls
Owner-approved 2026-12-01 (plan §17, P-08):

| Action | Vita control |
|---|---|
| Move | Left stick (and D-pad); speed never scales with tilt |
| Look | Right stick |
| Sprint (hold) | **L**; on PS TV also **L3** |
| Interact / press world buttons (hold) | **R** or **Cross** |
| Pause | Start |
| Confirm / skip | The system's enter button (Cross, or Circle if the system is set that way) |

Handheld has no L3/R3 (sticks don't click, rear touchpad isn't a button); SDK L3/R3 bits come only
on PS TV with a DualShock 4, so L3 is an extra binding, not a second implementation. No rear touch
or motion. First playthrough: control hints for the first seconds only (flag in save data;
TODO.md). Manual controls page follows this table.

### D-106 Russian game content
Owner, 2026-12-01 (plan §16, P-07): **one build, English and Russian**. 35 Russian media files
(voice, intro, launcher and sign textures) in the same package (7 launcher images dropped, D-122).
Language follows the system language (Russian or English), changeable in Settings. In-game text
English in both, as in the original Russian release.

### D-116 Threads and cores
Approved 2026-12-01 (P-01): render core 0, 60 Hz simulation core 1, audio mixer and jobs core 2;
snapshot hand-off, one frame extra input latency.
[IMPLEMENTATION_PLAN.md §4](IMPLEMENTATION_PLAN.md#4-using-all-three-cores). Core-2 audio pin
verified on hardware (S-4).

### D-117 Widescreen field of view
Approved 2026-12-01 (P-02): render keeps the original 4:3 vertical FOV, widened horizontally for
16:9; logic frustum (`EntityInView`) stays 4:3.
[IMPLEMENTATION_PLAN.md §7.4](IMPLEMENTATION_PLAN.md#74-field-of-view-and-aspect-ratio).

### D-118 NPC texture size
Approved 2026-12-01 (P-04): 567×567 NPC textures converted offline to 512×512, stored so (Blitz
stretched them to 1024). No run-time resizing.

### D-119 Main menu and sections
Approved 2026-12-01 (P-05, P-06): no Quit item (PS button closes apps). Unreached sections locked;
Settings has **Unlock all sections**. Owner supplies main-menu music and background image at the
end of development (TODO.md).

### D-120 Project licence and third-party notices
Owner, 2026-12-02: port's own code, tools, tests, documents under **Creative Commons
Attribution-ShareAlike 4.0 International** (`LICENSE`), (c) Davilkus Games. Third-party material
keeps its licence (full texts in `THIRD_PARTY_NOTICES.md`, `licenses/`): Blitz3D (zlib/libpng),
vitaGL and vitaShaRK (LGPL-3.0), SoLoud (zlib/libpng) with stb_vorbis (public domain), Liberation
Mono (SIL OFL 1.1), vita-headers and libvita2d (MIT), VitaSDK samples (CC0). Original Windows
executable and `fmod.dll` not distributed.

**Owner statements and decisions (2026-12-02):**
- Original game under Creative Commons (confirmed by Regalis to the community); Extended Edition
  CC as a work on it; this port CC BY-SA 4.0 as a work on both. Owner's statement; exact variants
  and a link to the authors' statements still to be added to `THIRD_PARTY_NOTICES.md`.
- Attribution required (CC BY-SA 4.0): "Davilkus Games". Non-commercial. Owner knows CC advises
  against its licences for software.
- Kevin MacLeod ("Gathering Darkness", "Ice Demon", CC BY 3.0) credited in the e-manual.
- `Pretext.TTF` (metadata: (c) 1997 enStep, all rights reserved) used without a separate licence
  by owner decision (company gone; owner states it digitises an older public-domain face): risk
  accepted by the owner, not a licence.

Still open: authorship of remaining textures, models, sounds, and differently tagged music
("Deep Hell", "Elevator").

### D-121 Asset pipeline: host tools, audio split and output location
Owner, 2026-12-02, for M2:
- **Pillow** in texture/font converters only to decode JPG/PNG and rasterise TTF glyphs.
  Power-of-two resizing, mipmaps, DXT1/DXT5 are our Python (deterministic, Pillow-independent).
- **Short sounds** (≤ 5 s) decoded offline to 16-bit PCM in our container (plan §12.2; refines
  D-107) with host `ffmpeg` (WSL, `apt`); downmix (mono for `Load3DSound`) and resampling (48 kHz
  and 22.05 kHz to 44.1 kHz) in our Python. Longer sounds and music: original Ogg bytes, renamed
  only. Vorbis never re-encoded.
- **Converted assets generated, not committed**: `build.sh` converts into the build directory
  (cache keyed on input hashes and tool versions); packs go into the VPK from there. Nothing
  converted from `reference/` committed to `assets/`.

### D-122 Pack layout, manifest and pack assignment (M2 step 1)
M2 worker proposal, owner-accepted 2026-12-02; format: [ASSETS.md](ASSETS.md#packs-and-manifest).
- Four uncompressed packs: sorted TOC (the runtime lookup), 4 KiB-aligned entries, CRC-32 each.
  `manifest.json` = host-side record (Blitz path, sizes, source SHA-256, tool versions), unused at
  run time.
- Name = normalised Blitz path (lowercase, `/`, spaces to `_`); the game normalises ported strings
  alike, so `"GFX\pretext.ttf"` finds `Pretext.TTF`.
- `menu.pak` = `SFX/Button.ogg` only (only language-neutral asset the original loads before play;
  menu art, font, music are new, later). `en.pak`/`ru.pak`: every shipped path in the Russian
  overlay (English / overlay file), incl. `GFX/scp.jpg` (loading screen), so mount the language
  pack before Play. `game.pak`: the rest.
- 7 `GFX/launcher*` images shipped in neither language (owner, 2026-12-02; main menu replaces the
  launcher, plan §13). Supersedes D-106's launcher entries: `ru.pak` has 28 entries, not 35.
- `GFX/npc/player.jpg` (multiplayer avatar, `game.bb:1596`) not shipped, as in §13.

### D-124 Texture and image conversion: where it differs from Blitz3D (M2 step 2)
M2 worker proposal, owner-accepted 2026-12-02; rules, evidence:
[ASSETS.md](ASSETS.md#textures-and-images-m2-step-2). As Blitz3D: RGB|MIPMAP added to every
texture's flags, alpha rules (`ddutil.cpp:494-509`), nearest stretch to next power of two, mip
chain (floor of 2x2 mean of stored 8-bit values: encoded colour space, not linear light);
`LoadImage` ignores file alpha, as do we. Differences (`DEVIATION(D-124)` in code):
1. **No black colour key on 2D images.** `DrawImage` treats RGB (0,0,0) as transparent
   (`gxcanvas.cpp:114, :454-460`). Every `DrawImage` of a loaded image in `game.bb` follows a `Cls`
   (`ClsColor` only ever black, `game.bb:59, 380`): 384-385, 745-747, 768-769, 780-781, 4301-4302,
   4319-4320; the only other draw, `sign.jpg` (2103-2104), has no black pixel. Keyed pixels would
   show black anyway; stored as opaque DXT1 (blocks next to black keep full quality). Converter can
   bake the key into DXT1 1-bit alpha (tested) if one is ever drawn over non-black.
2. **Area average for every shrink**: NPC 567x567 to 512x512 (D-118); `intro1-5`, `scplogo` to 960x540
   (original scales at run time, bilinear, to window size).
3. PC-card limits (square only, aspect ratio, max size in `adjustTexSize`) not reproduced; power
   of two, ≤ 1024.
4. DXT lossy where Blitz kept 16/32 bit surfaces. DXT-step PSNR median 40.7 dB, worst 29.5 dB
   (`map/door.jpg`), measured on host against the compressed pixels; unseen on a Vita yet.

**`npc/glimpse4.png` at 512x512 (owner, 2026-12-02), an extension of D-118:** 434x529 stored as
512x512, not Blitz's 512x1024; normalised UVs keep the on-screen shape, 17 rows of vertical detail
merged. **Implemented in M2 step 3** (grey alpha on source pixels, nearest stretch width 434 to
512, exact area average height 529 to 512, 10-level mip chain, DXT5; `textures.fit`,
`DEVIATION(D-124)`): `gfx/npc/glimpse4.png.t11` = 349,568 bytes (0.33 MiB; first written as
0.17 MiB, a DXT1 figure; 512x1024 entry was 0.67 MiB). DXT-step PSNR RGB 30.83 dB (33.22 dB at
512x1024), alpha 43.70 dB (46.29 dB).

### D-125 Texture entry format and names (M2 step 2)
M2 worker proposal, owner-accepted 2026-12-02; layout: [ASSETS.md](ASSETS.md#output). Entry type
`texture` (1) for JPG and PNG: 16-byte header (format DXT1 / DXT1 1-bit alpha / DXT5, mip count,
effective Blitz flags with `0x8000` for 2D images, source size), then every mip to 1x1; TOC has
width, height. Name: normalised path + `.t<effective flags>` (3D, e.g. `gfx/npc/173.jpg.t9`) or
`.img` (2D); one entry per flag set or texture/image use (e.g. `sign.jpg`). Engine derives it from
`LoadTexture` flags by the rule in `uses.effective_flags`. Clamp flags are in the name though they
only pick a sampler state, so uses differing only in wrapping would store pixels twice; no such
pair today.

### D-128 Audio conversion and entry format (M2 step 3)
M2 worker proposal, owner-accepted 2026-12-02; rules, measurements, Blitz/FMOD evidence:
[ASSETS.md](ASSETS.md#audio-m2-step-3). Applies D-121 and D-107. Adds:
1. **Names** `<normalised path>.2d` (`LoadSound`) / `.3d` (`Load3DSound`), one per distinct use,
   `pcm` and `ogg` alike; load command decides (`gxaudio.cpp:217`), not play command
   (`PlaySound`/`EmitSound`). Needed: `radio2.ogg`, `goright.ogg` are `pcm` in one language, `ogg`
   in the other; plain names would make the engine try two.
2. **Entry type 2 `pcm`**: 16-byte header (rate, frames, channels, sample format, source channels,
   source rate), interleaved little-endian int16; TOC `meta0` frames, `meta1` rate.
3. **Short = ≤ 5.0 s of ffmpeg-decoded frames** (`frames <= 5 x rate`); equals the Ogg granule
   position for all 130 shipped files (tested), i.e. the encoder's own length.
4. **Resampler**: Kaiser-windowed sinc (beta 9, 128 taps, stop band from the lower Nyquist
   frequency, exact unity DC per phase, taps on a 2^-32 grid, `math.fsum`). Stereo to mono plain
   (L+R)/2; int16 `round(x x 32768)` half to even, clipped, no dither.
5. **Report groups** `short` / `medium` / `music` (music > 20 s, reproducing the plan's "17
   tracks, 19.3 min"); labels only, no byte changes.

Differences (`DEVIATION(D-128)` in code):
- Blitz loads via FMOD 3, resampling to the mixer's 44.1 kHz at play time; we do it offline
  (D-121); not bit-identical to FMOD's decode.
- FMOD mixes 3D sounds to mono at load (`FSOUND_FORCEMONO`); plain averaging **not verified** (no
  FMOD in `reference/`). 3D sounds kept Ogg (26 entries, 13 stereo) aren't down-mixed by the
  converter: engine must play them mono.
- Never-played 3D copies (`dontlook*.ogg.3d`) ship because the inventory marks the files used
  (0.16 MiB English, 0.30 MiB Russian).

**Owner decisions (2026-12-02):**
- The 13 stereo 3D Ogg entries stay Ogg, engine audio mixes them to mono while playing (option
  (a); option (b), mono `pcm` for the ambients, about 6.7 MiB more RAM).
- `LoadSound` sounds played with `EmitSound` behave as original: load command decides, no 3D
  positioning (FMOD 3 leaves `FSOUND_2D` samples out of 3D processing; per FMOD docs, untested).
- `dontlook*.ogg` 3D copies keep shipping (was "owner may drop them"): OB-011, original bug, fixed
  at the end by playing them where most likely intended.

### D-126 Fidelity: logic exact, assets optimised for the Vita
Owner, 2026-12-02: faithful but Vita-optimised.
- **Logic critical**, identical: tick order, `Rand` call order, timers, collision response,
  rounding, every gameplay value (refines D-011).
- **Assets/presentation not critical**: unnoticeable changes allowed (opaque images needing no
  alpha, area-average shrinking, ignoring PC texture limits, lossy DXT, smaller textures as D-118);
  each still gets a decision and `DEVIATION(D-xxx)` in code.
- **Logic optimisation last**: mathematically identical speed rewrites (SIMD, restructured loops)
  in an end pass (M7), after the port behaves like the original.

### D-127 Bugs of the original game
Owner, 2026-12-02. Goal: the game the developer intended, not the broken original. Obvious
unintended bugs (variable name one character off, feature code commented out or never called):
ported **as is**, marked `// ORIGINAL-BUG(OB-xxx)`, logged in [ORIGINAL_BUGS.md](ORIGINAL_BUGS.md)
with evidence and proposed fix; fixed in one pass at the end, owner tests each for faithfulness.
Deliberate quirks (D-011) are not logged.

### D-115 Verification of Blitz primitives on Vita

[M1](IMPLEMENTATION_PLAN.md#22-milestones) and [§23](IMPLEMENTATION_PLAN.md#23-verification) call
for tests of Blitz RNG, conversions, maths, strings; D-110: host prepares expected results, Vita
runs the compiled primitives.

**Source of expected behaviour**
- [`bbruntime/bbmath.cpp`, `rnd`, `bbRnd`, `bbRand`, `bbSeedRnd`, `bbRndSeed`](../reference/blitz3d/bbruntime/bbmath.cpp#L28-L51):
  seed masking, Park–Miller step, low 16-bit midpoint per float draw, inclusive integer bounds
  (reversed swapped); `bbRand` truncates its scaled draw in the runtime. Test zero/negative seeds,
  equal/reversed bounds, interleaved `Rand`/`Rnd` checking shared RNG state after each call.
- [`compiler/exprnode.cpp`, `FloatConstNode::intValue`](../reference/blitz3d/compiler/exprnode.cpp#L237-L247)
  folds constants with `_RC_NEAR` and x87 `fistp`; at runtime [`CastNode::translate`](../reference/blitz3d/compiler/exprnode.cpp#L41-L50)
  emits `IR_CAST`, [`Codegen_x86::munchReg`](../reference/blitz3d/compiler/codegen_x86/codegen_x86.cpp#L347-L397)
  lowers to `fistp`, [`Runtime::execute`](../reference/blitz3d/bbruntime_dll/bbruntime_dll.cpp#L92-L115)
  sets `_RC_NEAR` and 24-bit precision. Test nearest-even (representable integer results): ± half
  ties, adjacent binary32 values either side.
- [`bbSin`, `bbCos`, `bbATan2`, `bbFloor` and `bbCeil`](../reference/blitz3d/bbruntime/bbmath.cpp#L11-L26),
  [`pitchMatrix`, `yawMatrix` and `rollMatrix`](../reference/blitz3d/blitz3d/geom.h#L450-L460):
  maths; exact comparisons where defined, explicit tolerances for non-exact transcendentals.
- [`bbMid` and `bbInstr`](../reference/blitz3d/bbruntime/bbstring.cpp#L35-L48): one-based indexing,
  missing-match result. [`_bbStrToInt`, `_bbStrToFloat`, `_bbStrFromInt` and `_bbStrFromFloat`](../reference/blitz3d/bbruntime/basic.cpp#L145-L161):
  conversion entry points, incl. the runtime's [`ftoa`](../reference/blitz3d/stdutil/stdutil.cpp#L187-L247).
  Test empty strings, index boundaries, representative numeric strings; compare output bytes for
  formatting.

Options:
- **A. Python vectors and a separate Vita self-test.** Standard-library generator in `tools/`
  emits independently derived vectors (checked against hand-verified or captured Blitz cases); a
  probe VPK links the game's primitive sources and compares integer outputs, RNG state, selected
  float bit patterns, string bytes, catching target compiler/runtime differences. Cost: generator,
  fixed fixture, small probe target; regenerate/extend vectors for new primitives. Owner runs the probe once
  per relevant toolchain or primitive change; reads pass count and first mismatch in its log.
- **B. Host generator tests and a game debug log.** Unit tests check the Python model and fixture
  stability; a Vita debug build logs some primitive outputs and, once generation exists, the
  fixed-seed `FloorActions`, `FloorTimer` and sign texts (§23), proven via the game path only as
  far as the debug run reaches. Cost: reuses game build/logging; fewer probe files, more manual
  log comparison, needs game startup. Owner launches the debug VPK, runs the documented fixed-seed
  scenario, compares the log with Python output.

**Accepted by the owner 2026-12-01: Option A**; B not used. Three separate PRs: vector generator
with host tests, primitives in `src/core/`, self-test probe.
### D-129 Static mesh conversion and entry format (M2 step 4)
**Accepted 2026-12-02 (owner; proposed by M2 worker)**, incl. fixed surface order and case-insensitive `.x` template names. Rules, Blitz3D evidence, measurements: [ASSETS.md](ASSETS.md#static-meshes-m2-step-4). Each shipped `.x` + static `endingScene.b3d` (48 files; `mental.b3d` is step 5) → one `mesh` (4) entry in `game.pak`; ports `loader_x.cpp`, `loader_b3d.cpp`, `meshloader.cpp`, `collapseMesh`, `MeshModel::add` / `transform`, IEEE single after every operation.
1. **Names.** `<normalised path>.m` = `LoadMesh` result (nodes merged in `collapseMesh` order, world transforms applied); `<path>.h` = `LoadAnimMesh` result (hierarchy kept, vertices in node space, per-node position, scale, rotation quaternion as in `Entity`). Of the 48 only `spider.x` is `.h` (frames, no `AnimationSet`: static); `mental.b3d` is `.h` + skin section (D-130). Command per file from call sites; any other access stops the build.
2. **Layout:** header, node table, surface table, strings; per surface vertex block (f32 position, f32 UV0, opt. RGBA8, opt. f32 UV1) + u16 index block, Blitz order and count (no welding, reordering, dropping). Brush: RGBA8 colour, effective blend and fx, ≤ 2 texture refs (packed entry name, D-125 flags, texture blend, `TEX_COORDS2`). TOC `meta0` / `meta1` = vertex / triangle count. Engine builds collision triangles from these surfaces in `getCollider` order (surfaces, then triangles); no second copy.
3. **Surface order.** Original sorts by brush `memcmp`, which includes the texture canvas heap address: for shipped files (all brushes white, differing only by texture) not a function of the files. Converter: file material order (canvas pointer → creation rank, rest compared as original); affects at most draw order and collision-query tie-breaks.
4. **Stops the build (D-015):** missing texture entry (brush needs the `.t9` entry); surface > 65,535 vertices; brush shininess; texture matrix; bones; animation keys; `.x` `AnimationSet`; missing/ambiguous material reference; triangle index out of range; model file reached by a command other than `LoadMesh` / `LoadAnimMesh`.

`DEVIATION(D-129)`: surface order (3; original's unspecified); no normals (no `CreateLight` in the source, only `AmbientLight`; no specular, sphere or cube mapping); brush colour/alpha as RGBA8 (all shipped 1.0); vertex colours and UV set 1 only where used (none, and `endingScene.b3d`); `.x` decimals rounded to double then single (DXFile's conversion not in `reference/`); `.x` type names case-insensitive (`TextureFileName` is D3DRM `TextureFilename`): assumption, backed only by the game showing textured walls.
Worker asked the owner to confirm surface order (3) and the spider's kept hierarchy (1).

### D-130 Skinned mesh conversion and entry format (M2 step 5)
**Accepted 2026-12-02 (owner; proposed by M2 worker)**, incl. u8 weights summing to 255, unknown `.b3d` chunks stopping the build, mesh entry version 2. Rules, evidence (file:line), measurements: [ASSETS.md](ASSETS.md#skinned-mesh-m2-step-5). Extends D-129 to `GFX/npc/mental.b3d`, the one skinned model; ports bone, key and `ANIM` parts of `loader_b3d.cpp`, `MeshLoader::addBone` / `endMesh`, `MeshModel::createBones`, key storage of `animation.cpp`.
1. **Entry** `gfx/npc/mental.b3d.h` (`LoadAnimMesh` result). Mesh entry **version 2** for all 49 (static ones differ from v1 only in the version field and the now-used last header field). Vertex flag adds `u8 bone[4]`, `u8 weight[4]`; **skin section**: animator objects (mesh, then each `BONE` node in file order), each with inverse bind transform exactly as Blitz computes it at load, plus key tracks.
2. **Keys as Blitz holds them after load:** a node's `KEYS` chunks merged into one sorted map per kind (position, scale, rotation), later key at same frame replaces earlier; rotation keys not normalised; no resampling, reduction, baking. `ANIM` flags, frame count (305), fps stored; Blitz uses only the frame count. `SEQS` (Blitz skips) only noted in the manifest.
3. **Bones per vertex:** Blitz's rule ported exactly (≤ 4, sorted by weight, equal weight behind the older, smaller fifth dropped, rest renormalised to sum 1). **Never fires: all 3,348 `mental.b3d` vertices have one bone, weight 1.0**; Blitz skins them without reading the weight.
4. **Weights u8, sum 255** (plan 12.3): `floor(w*255)`, missing units to the largest fractional parts; error < 1/255 per weight, **0 here**. Not taken: f32 (12 bytes more per vertex, 40 KB here; entry version 3).
5. **Texture:** `mental.png` (brush texture) does not exist, so as in Blitz none (`.b3d` brush colour 0.8 kept, stored 204). Game gives each instance one of five via `EntityTexture` (`game.bb:2037`): `mental`, `173`, `clothwander`, `eyekiller`, `unknown`, all `.jpg.t9`; engine applies per instance, entry names none.
6. **Stops the build (D-015):** `BONE` / `KEYS` / `ANIM` in a `LoadMesh` file; skinned mesh not root; `ANIM` without skinned mesh; `KEYS` on a non-bone; `KEYS` flags other than 1, 2, 4; a chunk the original skips (all but `SEQS`); `BONE` naming a nonexistent vertex; non-finite weight; vertex weights summing ≤ 0; > 254 bones; missing `ANIM` frame count; texture file existing without an entry.

`DEVIATION(D-130)`: u8 weights (4); normals dropped (D-129); brush colour RGBA8; **unused bone slots/weights read as 255 / 0.0** (original leaves them uninitialised, `surface.h:19-22`, `loader_b3d.cpp:155`, ASSETS.md "Findings"; nothing else possible).
Unchanged, needs a decision when the engine is written: Blitz culls the skinned mesh by the rest-pose vertex box, which the animation leaves (plan 9).

### D-131 Font conversion and entry format (M2 step 6)
**Accepted 2026-12-02 (owner; proposed by M2 worker)**: `font` entry and format. The three GDI ASSUMPTION rules (3) stay unconfirmed by owner's choice (optional Windows check not run; revisit only if text placement looks wrong in game). Rules, evidence (file:line), measurements: [ASSETS.md](ASSETS.md#fonts-m2-step-6). Applies D-103 (baked bitmap fonts, Liberation Mono for missing `Courier.ttf`), D-121 (Pillow only rasterises glyphs), D-126 (logic exact, assets free).
1. **Two fonts:** `GFX\pretext.ttf` at Blitz size 128, `GFX\Courier.ttf` at 18 (Liberation Mono) → `gfx/pretext.ttf.f128`, `gfx/courier.ttf.f18` (`<normalised path>.f<size>`). Not baked: launcher fonts (`game.bb:38-39`), future menu font.
2. **Blitz size = GDI cell height** (`CreateFont` positive height, `gxgraphics.cpp:255-259`); em from font tables: Pretext **em 100** (cell 128 = ascent 104 + descent 24, VDMX), Liberation Mono **em 15** (cell 18 = 13 + 5). `FontHeight()`, `StringWidth`, `Text` centring use these, with Blitz's cell widening for negative bearings (80 of 91 Pretext characters), from the tables, never Pillow's layout.
3. **Assumptions (no Windows in repo):** (a) no VDMX → ascent/descent = ceilings of `usWinAscent` / `usWinDescent` (Pretext's VDMX agrees in all 248 rows); (b) advance of exactly half a pixel rounds up (each Pretext digit 85.5 px → 86; Pillow's FreeType agrees); (c) GDI ABC widths = floor/ceiling of the glyph box. If wrong: a width off by a pixel (b, c) or Liberation Mono's em changes (a). Optional check (Blitz3D on Windows, `Pretext.TTF` in a `GFX` folder beside the program), expected `128 412 258`:

   ```blitzbasic
   Graphics 640,480
   f = LoadFont("GFX\Pretext.ttf",128)
   SetFont f
   Print FontHeight() + " " + StringWidth("PAUSED") + " " + StringWidth("152")
   WaitKey
   ```
4. **Pretext aliased** (1-bit coverage 0 / 255 = smoothing off, `gxgraphics.cpp:250-253`): 1024 x 1024 A8 atlas, full mips (11 levels, 1.335 MiB), one atlas texel per sign texel; 8 px glyph margin on 8 px grid, so mips 0-3 do not bleed (recorded in format; M = 4 does not fit 1024 x 1024). **Liberation Mono antialiased** (D-103), 128 x 128, no mips, 17,952 bytes.
5. **Entry type 5 `font`:** 48-byte header (atlas size, mip count, bleed-free levels, em size, cell height, ascent, descent, internal/external leading, default character, glyph count), 16-byte glyph records (code, atlas rectangle, drawing offset from pen and line top, advance), then A8 levels. In `game.pak`; TOC `meta0` / `meta1` = atlas width / height. `GFX\Courier.ttf` moves from manifest list `missing` to new list `substituted`.
6. **Characters** (from `game.bb`): Pretext 32-122 (91: random sign characters `Chr(Rand(33,122))`, sign literals, `PAUSED`, `YOU DIED`), Liberation Mono 32-126 (95). Other characters in a text stop the build; a character missing from an entry draws as default character 32, as Blitz does outside the font.
7. **Engine colour:** Blitz draws black text as RGB (0, 0, 16) (`gxfont.cpp:34-36`), floor signs included; `sign_text` and `ui_text` must use it.
8. **HUD font shader:** Liberation Mono is antialiased, so `ui_text` alpha-blends it (plan 8: alpha-tested for every original text); only Pretext alpha-tested.

`DEVIATION(D-131)`: FreeType glyph bitmaps, not GDI's (shapes may differ by a pixel); ink not clipped to the Blitz cell (9 Pretext glyphs keep one pixel column); only used characters baked; Liberation Mono instead of Windows' unknown substitute; bleed-free mips to level 3 only. Not an original bug: credits (`game.bb:4336`, `4348`) use the HUD font, not Pretext.


### D-010 Fixed 60 Hz simulation
**Accepted 2026-12-02 (owner; implemented and tested in M1).** Original: all state advances once per loop at 60 loops/s (`CreateTimer(60)`), no delta time. Fixed 60 Hz tick; never scale per-tick constants. Rendering may skip frames under load; simulation never slows (the original's did).

### D-011 Behaviour fidelity over code fidelity
**Accepted 2026-12-02 (owner; refined by D-126).** Reproduce what the player sees and hears, incl. gameplay-relevant quirks (RNG call order, float rounding, collision response); restructure code freely.

### D-104 Scope
**Accepted 2026-12-02 (owner).** Single-player first. Not ported: multiplayer (`server.bb`), Windows launcher, auto-updater, debug features; launcher's Area/Sector choice → Vita-native start menu. Main menu shows a **Multiplayer** item, visible but disabled for now (options: plan §21).

### D-132 Build integration, cache key, pack reader and boot check (M2 step 7)
**Accepted 2026-12-02 (owner; proposed by M2 worker) after the Vita Slim pass below.** Applies D-121 (cache, output location), D-122 (pack format), D-015, D-110, layering rule 8. Details: [ASSETS.md](ASSETS.md#build-integration-m2-step-7). Worker's choices (docs left them open):
1. **CMake runs the pipeline:** custom target `game_assets` (not in ALL); game VPK depends on it, so each game build first runs `python3 tools/assets build --out build/<preset>/assets`. `build.sh` checks prerequisites (Pillow, ffmpeg, ffprobe) only for the game target; probe targets never touch the pipeline. `--clean` deletes the build folder, so assets rebuild.
2. **Cache key** (`tools/assets/cache.py`): SHA-256 over every file in the game and overlay folders (not only shipped ones: no list to go stale), the substitute font file, `manifest.tool_versions()`, **and the pipeline's own sources** (beyond D-121's list; only adds misses: a converter edited without a version bump still rebuilds). A hit also needs the four packs on disk to match the manifest's size and SHA-256. A miss rebuilds all (no per-file reuse). `manifest.json` deleted when a rebuild starts, written last: a stopped build never looks finished. `manifest_version` 2 (new `cache` record); pack bytes unchanged.
3. **Packaging:** `app0:assets/menu.pak`, `game.pak`, `en.pak`, `ru.pak`; no `manifest.json`.
4. **Reader** (`src/engine/assets/pack.{h,cpp}`): plain C++17 over `std::FILE`, status codes, no exceptions. `Open` checks the format rules plus some the writer's Python reader does not (flags 0, header padding 0, pack id = expected, TOC after header, path alphabet, file < 2 GiB). No CRC at open (would read all 58 MiB every start); CRC-32 on demand (`assets::Crc32`, checked against the zlib test vector at compile time). One heap block per open pack (32 bytes per entry + path strings).
5. **Boot check** (`src/main.cpp`, temporary): first and last entry of each pack + `sfx/button.ogg.2d`, `gfx/pretext.ttf.f128`, `gfx/npc/mental.b3d.h`, into one static 1,597,440-byte buffer (largest sample rounded up to 4 KiB). Failure logged; game boots anyway.
6. **Proof without a console:** reader cannot run on a host (D-110); `tests/pack_reader_port.py` ports its rules to Python one by one, tests run it on the real packs and damaged copies, other tests keep both texts in step.

**Hardware result (2026-12-02, Vita Slim, SD2Vita, owner):** `./build.sh --clean` converted assets in 32.0 s; next `./build.sh` printed `[OK] assets up to date`, no repack. VPK 43 MB (VitaSDK packer deflates; 44,513,679 bytes): four packs, no `manifest.json`. Owner's packs byte-identical to the maintainer's rebuild of the same commit (different Pillow and ffmpeg builds). `boot.log`: four `header+toc=ok`, ten `sample ... ok`, `ASSETS: OK`, triangle submitted; measured **10 samples (5.2 MB) read and checked in 2019 ms** (about 2.6 MB/s from `app0:` on SD2Vita with `fread`; TODO "Asset loading speed"). `platform.log`: Performance clocks verified at start and after both resumes (LiveArea: `pause reason=system-ui`, `resume`; sleep: `resume` only, process frozen before it can poll, as in M1); no late or dropped ticks.

### D-133 Shader set, Shader Baker and the stale-binary check (M3 step 3.1)
**Accepted 2026-12-02 (owner; proposed by M3 worker) after the hardware pass below.** Implements plan §8 and D-101. At proposal nothing had run on a Vita (shaders only read against the probe sources and vitaGL's Cg in `third_party/vitaGL/source/shaders/`, not compiled). Choices where the plan left one:

**1. Programs (8):** `world_ffp`, `world_ffp_lm`, `sign_text`, `ui_2d`, `ui_text`, `fx_blur`, `fx_fade`, `post_final`; `world_skinned` is M4. Sources `src/engine/render/shaders/` (`<program>.vert/.frag`; `ui_text` uses `ui_2d.vert`, `fx_blur` and `post_final` use `fullscreen.vert`). The table in `src/engine/render/shader_programs.h` is the one list for baker, game registry and `tools/check_shaders.py` (which reads its `{"name", "vert", "frag",` lines).

**2. World variants: two, from the data.** `tools/shader_variants.py` sorts every surface of the 49 mesh entries (run on real pipeline output by `tests/test_shaders.py`): **115 surfaces** one texture on UV set 0 → `world_ffp`; **17** (all of `endingScene.b3d`) two textures, second on UV set 1 with the lightmap → `world_ffp_lm`; 1 skinned `mental.b3d` (no texture in file, `EntityTexture` per instance, `game.bb:2037`) → `world_skinned`, M4. Sprites, cubes, enemies, vignette: one-texture surfaces drawn by `world_ffp` (`bbCreateSprite` is full-bright, `bbblitz3d.cpp:1108-1113`). A separate program only where a uniform would change what the GPU compiles: texture count (second fetch is real cost), stage 1 UV set (an attribute). All else uniforms: texture blend (one-hot `stageNMode`: alpha 1, multiply 2, add 3, multiply x2 5, branch-free), texture alpha flag (`stageNAlpha`), `ScaleTexture` and other texture-matrix commands (two `float3` rows per stage), ambient (white for `EntityFX 1`), brush colour and alpha, fog on/off (`EntityFX 8` is `fogParams = (1, 0)`).
**Not baked, no data needs it** (each fails `test_shaders.py` the day data changes; a new variant costs one bake): zero textures; **alpha test** (no texture has mask flag 4, `brush.cpp:158` is the only way `FX_ALPHATEST` is set, `discard` would disable early depth rejection for every pixel of the program); vertex colours and `EntityFX 2` (`COLORVERTEX`; no stored surface has vertex colours, `EntityFX` only called with 1 and 8); flat shading (`EntityFX 4`); sphere and cube mapping; specular (no lights, D-129). Entity blend, culling, depth, double-sided (`EntityFX 16`) are GL state, not shader code.

**3. Interface.**
- Baked attribute locations: `position` 0 (3 floats in `world_ffp`, `world_ffp_lm`, `sign_text`; 2 in 2D and full-screen programs), `uv0` 1, `uv1` 2. Uniform names and their programs in the table; all used (compiler drops unused ones, baker reports it).
- `mvp` = projection x view x world, uploaded with `glUniformMatrix4fv(..., GL_FALSE, column-major GL array)` (vitaGL `skybox_env_map` sample convention); clip `w` must be eye-space depth (any perspective projection gives it). Samplers `tex0 : TEXUNIT0`, `tex1 : TEXUNIT1`.
- `ambient`, `fogColor`: 0..1 values of Blitz's 8-bit `int(x*255)` packing (`gxscene.cpp:249-252, 308-315, 353-357`), computed by the engine.
- 2D positions in pixels, origin top left; `screen = (2/w, -2/h, -1, 1)`. Font atlases read from `.a` (engine uploads as `GL_ALPHA`). `ui_text`'s `textEdge = (1, 128/255)` for 1-bit Pretext, `(0, x)` for the antialiased HUD font; a tint with rgb exactly 0 becomes (0, 0, 16/255) (`gxfont.cpp:34-36`, D-131 item 7).
- `fullscreen.vert`'s `uvMap`: (1, 1, 0, 0) for an OpenGL-oriented render target, (1, -1, 0, 1) for an image; M3 step 3.5 chooses after the render-to-texture check.

**4. Equations** (file:line in shader comments):
- Ambient-only lighting: colour = clamp(ambient x brush colour), alpha = brush alpha (`gxscene.cpp:36-41, 249-252, 405-417, 455-457`).
- Stages BLENDTEXTUREALPHA / MODULATE / ADD / MODULATE2X, ARG1 = texture, ARG2 = current; alpha op MODULATE or SELECTARG2 by texture alpha flag (`gxscene.cpp:80-83, 186-204`).
- Texture matrix `u' = u c sx + v s sx + tx`, `v' = -u s sy + v c sy + ty` (`texture.cpp:169-180`, `gxscene.cpp:175-181`).
- Linear W-fog per pixel `f = clamp((end - z)/(end - start))`, rgb = mix(fog, rgb, f) (`gxscene.cpp:63-65, 254-257, 353-364`), passed as `fogParams = (end/(end-start), 1/(end-start))`.
- `sign_text` colours the glyph with the **lit** (0, 0, 16): original text is a texel of the sign texture (plan §10 left lighting out).
- `fx_blur` has **no fog**: the blur sprite's second camera has default fog mode `FOG_NONE` (`dreamfilter.bb:8-28`, `camera.cpp:16`).

**5. `DEVIATION(D-133)`** (in the sources): stages compute in float, round once (D3D 7 hardware: 8 bits per stage); `ui_text` turns the alpha test into a 0-or-1 blend factor, not `discard`.

**6. Files.** Baked `<program>.bin` and `manifest.json` in `tools/shader_baker/baked/` beside `probe.bin`; packaged as `app0:assets/shaders/<program>.bin`. Baker writes to `ux0:data/DAVG00087-shaders/` (`baker.log` too), still exporting the graphics probe's `probe.bin` and `texture.bin` in the same all-or-nothing transaction (not in the manifest; boot triangle keeps its own `probe.json` record). Manifest format: `tools/shader_baker/README.md`.

**7. Stale check.** `tools/check_shaders.py`, run by the game build before packaging (CMake custom command depending on every source, the table, manifest, binaries), stops naming the program if: a table program is missing from the manifest or has no binary (or the reverse); a source's SHA-256 differs from the manifest; a source is missing or unused; manifest's vitaGL commit ≠ `third_party/vitaGL`'s HEAD; a binary's size or SHA-256 differs from the manifest or its envelope is invalid. No fallback, no override (D-015). **Consequence: game package cannot be built until the first bake is committed**; probe VPKs unaffected.

**8. Game side.** `engine/render/shader_registry` loads the **table**'s programs (no manifest parsing in game; the build check guarantees packaged files are the manifest's), checks link status, attribute locations, every uniform; logs one line per program and `SHADERS: OK` or `SHADERS: FAIL <program>: <reason>`; never stops the boot. A uniform missing from a baked program fails; an extra compiler-added parameter does not.

**Open points handed on:** fog with `start == end` (`game.bb:881` calls `CameraFogRange camera, 0.1, 0.1`): D3D result undefined, engine picks `fogParams` (3.3); engine must reproduce Blitz's non-clamping 8-bit packing of ambient and fog colour (`gxscene.cpp:308-310, 353-354`; `game.bb:5434` and `5445` pass `255-KillTimer` and `150-KillTimer`) (3.3); `uvMap` orientation (3.5); A8 upload format (3.2).
Worker asked the owner to confirm the two world variants and "no alpha test, no vertex colour", or ask for them.

**Hardware result (2026-12-02, Vita Slim, owner):** Shader Baker baked all ten programs (`PASS: wrote every program and manifest.json`, vitaGL `a226645`); its `probe.bin` byte-identical to the committed one. With that bake committed, the game logged `SHADER: <name> ok` for all eight programs and `SHADERS: OK`, then drew the triangle. Owner reports the run used `ur0:data/libshacccg.suprx` renamed and that pause/resume worked (copied `platform.log` shows no pause event for that run). `boot.log` sizes are 12 bytes below the baked files: the staged envelope header.
### D-134 GPU resources from the packs, the read path and the debug screens (M3 step 3.2)
**Proposed by the M3 worker; accepted 2026-12-02 (owner) after the hardware pass below.** Nothing had run on a Vita when proposed (syntax-checked vs VitaSDK headers, vitaGL sources; rules proven in `tests/loader_port.py`). Applies D-015, D-101, D-122, D-125, D-129 to D-131, D-133, layering rule 8. Details: [ASSETS.md](ASSETS.md#runtime-loading-m3-step-32), [ARCHITECTURE.md](ARCHITECTURE.md#gpu-resources-m3-step-32).

1. **Samplers.** 3D: trilinear (`LINEAR_MIPMAP_LINEAR` with stored chain, `LINEAR` for one level), mag `LINEAR`, wrap `REPEAT`, `CLAMP_TO_EDGE` on S for flag 16 / on T for flag 32 (Blitz clamp u / clamp v); set before the first level goes up (vitaGL picks chain use from the min filter). 2D (`0x8000`, one level): **`NEAREST`, `CLAMP_TO_EDGE`**, as Blitz `DrawImage` is an unfiltered copy (S-2: nearest matches it on the Vita; bilinear blurs 1:1 images); the original never scales 2D images (loading screens).
2. **One vertex + one index buffer per surface.** Rejected: one pair per mesh with offsets (fewer GL objects; a mesh has 1 to 17 surfaces): needs a base offset per draw, ties all surfaces' lifetime. Drawing is per surface anyway (one brush = one program, textures, blend); meshes small (largest English mesh entry 230,272 bytes). Vertex block uploaded as stored, interleaved (vitaGL packed draw path): position at 0, UV set 0 at 12, then optional colours, UV set 1, skin data. Attributes (`shader_programs.h`): 0 position, 1 UV0, 2 UV1. Clockwise front faces (Blitz / D3D): `glFrontFace(GL_CW)`, back-face culling.
3. **RAM copies (M4 collision, skinning).** Per surface: positions (3 floats/vertex, de-interleaved) + u16 index list = exactly the original's collision-order triangles (D-129); mental.b3d skin section byte for byte (unused until M4); nothing else of a vertex block, no texture. English set: 992,828 bytes for 49 meshes (891,000 positions + indices, 101,828 skin section); 3,072 bytes glyph tables for 2 fonts.
4. **Fonts.** A8 atlas = `GL_ALPHA` (`ui_text.frag` reads `.a`). vitaGL ignores stored A8 levels: level 0 uploaded, chain generated (`glGenerateMipmap`) when the entry stores one. Mag `NEAREST` (text 1:1, 1-bit Pretext stays hard), min `LINEAR_MIPMAP_LINEAR`. Glyph table + metrics (first 48 + 16 x glyphs bytes of the entry) in RAM; `StringWidth` = sum of advances (`gxFont::getWidth`); missing code → default character.
5. **Read path, one implementation (D-015).** Proposed **`sceIoOpen` / `sceIoRead` in 1 MiB requests** (`platform::FileReader`, used by `assets::Pack` for header, table, entries); owner had measured plain `fread` at about 2.6 MB/s from SD2Vita (D-132). `src/debug/read_compare` read the same 82 texture, mesh and font entries of `game.pak` (15,495,309 bytes) by each method in table order, CRC-32 checked vs the table of contents, one `READCMP:` line per method. Owner, 2026-12-02, Vita Slim + SD2Vita (MB/s): stdio `fread` default buffer (what M2 had) 3.0; stdio `setvbuf` 1 MiB 11.5; sceIo 64 KiB 11.1, 256 KiB 11.7, **1 MiB (product default) 11.8**, 4 MiB 11.7; stdio default again (spread of two identical runs) 3.0.
   Pre-set rule (code in the PR recording the numbers). *sceIo faster than the spread of the two stdio runs*: delete `src/debug/read_compare.{h,cpp}` (every `ViaStdio` line, `<cstdio>` use), their two `GAME_SOURCES` lines in `CMakeLists.txt`, the `debug/read_compare.h` include and `RunReadComparison` call in `src/main.cpp`; `FileReader::kDefaultRequestBytes` = fastest size; drop the `requestBytes` parameter of `ReadAt`; `platform/file_reader`, `assets::Pack` unchanged. *Else* back to stdio: delete `src/platform/file_reader.{h,cpp}` + its `GAME_SOURCES` line, `SceIofilemgr_stub` in `target_link_libraries`, `read_compare` (`ViaFileReader` / sceIo lines, then the module); `assets::Pack` back to `<cstdio>` (`fopen`, `fseek`, `fread`; prior `src/engine/assets/pack.{h,cpp}` in git history), `setvbuf` at the best size if it helps; `tests/test_pack_reader.py::test_reader_layering` allows `<cstdio>` again; `memory_info` stays. One read path either way; numbers also into D-108 and TODO "Asset loading speed".
   **Outcome:** sceIo 1 MiB stays (already under `assets::Pack`), no stdio; `src/debug/read_compare.*` removed in M3 step 3.3 (built and tested there).
6. **Other choices.** Malformed/missing entry, a name in both packs, or a mesh texture link without texture entry: loading stops, one `RESOURCES: FAIL <pack> <entry>: <reason>` line, all created freed, game keeps running (red screen) for the log; no placeholder. No load-time CRC-32 (CPU each start; decoders check every structural rule); read comparison checks it. One read buffer sized at load from the largest entry of the three types (1,400,832 bytes). A frame presented per 2 MiB stored and three after the last upload (vitaGL frees temp upload memory on swap); simulation thread starts before loading (pause, resume, quit work while reading); loading frames wait while paused. M2 boot check removed (amends D-132 item 5); D-132 item 4 (reader over `std::FILE`) amended by item 5 once the owner decided; pack reader rules unchanged. Two-texture surfaces `world_ffp_lm`, others `world_ffp`; no new/changed shader (the 8 baked programs). Debug screens (`src/debug/resource_screen`, `engine/render/painter`) are a viewer, not the 3.3 renderer: one draw per call, white ambient, fog off, no texture matrices, 2D quads from vitaGL client arrays.
7. **To settle on hardware** (unknown when proposed): textures upright, ungarbled; DXT5 glimpse transparent; room textured, not inside-out (Triangle toggles culling); mip strip (page a/6) clean to the smallest quad (DXT 2 x 2 and 1 x 1 tail levels hand `sceGxmTransferCopy` width 0; if noisy, stop at 4 x 4); `gpu_est` vs `gpu_measured` (960 x 540 images in 1024 x 1024 boxes, ASSETS.md); read numbers; PS button and back keeps both screens (vitaGL: no suspend code or shadow copy; relies on the system keeping app memory, as for the M1 triangle).

**Hardware result (2026-12-02, Vita Slim, SD2Vita, owner):** read numbers in item 5 (stdio default 3.0 MB/s twice). English set (39 textures, 49 meshes, 2 fonts; 16.5 MiB on disk) in **1631 ms**, 11.4 MB/s (textures 1279, meshes 185, fonts 136 ms). GPU memory estimated 18,957,392 bytes, measured 18,960,784 (vitaGL VRAM free 85,896 -> 67,380 KiB); RAM copies 995,900 bytes; `RESOURCES: OK`. Owner: textures, models, `endingScene` lightmaps correct and sharp; pause/resume OK (LiveArea and sleep, in `platform.log`). Pages a/4-a/6 (not opened in the logged run) confirmed in an earlier run of the same build: Pretext atlas, HUD text, mip strip **clean at every mip level down to 1x1** (2x2 and 1x1 DXT tail levels work on hardware).

### D-135 Blitz scene graph, camera, render states and the renderer frame (M3 step 3.3)
**Proposed by the M3 worker; accepted 2026-12-02 (owner) after the hardware pass below.** Nothing had run on a Vita when proposed: syntax-checked vs VitaSDK headers, vitaGL sources; maths checked by a Python port (`tests/b3d_math_port.py`, `tests/test_b3d_math.py`) vs first-principles values and numbers printed by the real C++ compiled on the build machine by a throwaway harness (not in the repository; D-110). Applies D-015, D-101, D-116, D-117, D-126, D-127, D-133. Owner can change any choice. Details: [ARCHITECTURE.md](ARCHITECTURE.md#scene-graph-camera-and-renderer-m3-step-33-d-135-accepted).

1. **Meshes shared:** `CopyMesh`, `CopyEntity`, `LoadMesh` of a loaded mesh share GPU buffers; only editing a copy's vertices would need a real copy, and the game never does (it moves, turns, scales, textures).
2. **Stored surface blend counts as explicit** (D-129), combined like `Brush::Brush(a, b)` with the entity brush, so `EntityBlend` wins (brush.cpp:58-80).
3. **Untextured surfaces and sprites:** 1 x 1 white texture, multiply stage mode: brush colour alone, the Direct3D result with no texture bound.
4. **Culling.** CCW front faces (Blitz meshes are clockwise from the front: `glFrontFace(GL_CW)`), back faces culled, off for EntityFX 16. Negative scale does **not** flip winding (corrects this step's plan text): `gxscene.cpp` flips cull mode only for `Mirror`, which `ScaleEntity` does not call. Test row shows a mirrored cube.
5. **Fog `start == end`** (`CameraFogRange camera, 0.1, 0.1`, game.bb:881): D3D formula divides by zero; span limited to 1e-6 → a step at `end` (lit before, fog colour after). Real D3D7 driver behaviour **not known** (Blitz source and help silent). Game uses it only with ambient 0 and black fog (all black); owner may compare on the PC.
6. **Ties** (equal `EntityOrder`, or equal origin distance in the transparent queue): traversal order (`World::enumVisible`); Blitz's `std::multimap` / priority queue leaves it unspecified.
7. **Fixed pools** (no allocation after start; overflow dropped, counted in the stats line): entities 1024, textures 64, snapshot items 512, cameras 2, sprite quads per frame 64, queued transparent surfaces 1024. Debug scene about 50 entities; whole game about 400 (to be measured in M4).
8. **Two texture slots per brush** (world programs have two stages); slot 2..7 rejected when set.
9. **EntityFX bits** 2, 4, 32, 0x4000, 0x8000 and mask (alpha-test) textures: not in the baked programs, ignored, logged once (`SCENE: fx bits ...`). Game uses 1 and 8 only, ships no mask texture.
10. **Logic frustum** hard-codes the 800 x 600 viewport of `options.ini` (`kLogicViewportWidth/Height`), which `EntityInView` must reproduce (D-117, OB-012). Render frustum: same height, widened to 960 x 544.
11. **MSAA is a parameter** of `SceneRenderer::Init` (1, 2 or 4), not tied to a clock profile; test scene 4. Frame time unknown until measured on the Vita (D-108 stays Open).
12. **Thread hand-off** per D-116, no deviation: lock-free triple buffer of snapshots, one frame latency; HUD numbers a second triple buffer; simulation-thread log lines a 64-slot ring (`debug/log_queue.h`).
13. **`kSceneUvMap` unverified.** Scene target renders through an FBO; vitaGL flips an FBO's viewport; per its source (`misc.c`, `framebuffers.c`) the texture is in OpenGL orientation, so `post_final` gets `uvMap = (1, 1, 0, 0)`. If upside down, set `kSceneUvMap` to `(1, -1, 0, 1)`.
14. **Test-scene vignette** widened by `(960/544) / (800/600)` to reach the sides of the wider frustum; presentation (D-126), debug scene only, game port decides the final value; `// DEVIATION(D-135)`.
15. **Test scene presets.** Default Brightness 80 (shipped `options.ini`; game.bb:46 clamps 10..150). Ending-scene camera = middle of the mesh's bounding box, not a game position (M4 gameplay code places it).
16. **Transcendentals.** Vita `sinf` / `cosf` / `atan2f` may differ from PC by an ulp; no x87 emulation (D-126 note); tests compare angles to 2e-5 degrees.
17. **Depth range** near 0.001, far 10 (game.bb:474) kept despite z-fighting risk; if seen at distance, owner says where and the near value (presentation) can be revisited.
18. **Removed:** `debug/read_compare.*` (D-134 item 5; 1 MiB reads stay, measured 11.8 MB/s), `debug/resource_screen.*`, the 3D parts of `engine/render/painter` (BeginFrame/Present too).

**Hardware result (2026-12-02, Vita Slim, owner):** after a console restart (TODO "Launch error C1-2755-9 after reinstall"): `SHADERS: OK`, `RESOURCES: OK` (1605 ms, 11.8 MB/s), `SCENE: ok target=960x544
msaa=4x`. Owner: start view 1:1 with the PC original; fog and brightness presets, nine test objects, `endingScene` lightmaps, movement, culling, pause/resume all correct. Measured (387 one-second samples, 4x MSAA): 59.9 fps, 16.68 ms average frame; floor 0 at 11-18 draws, about 650-750 triangles; `endingScene` 18 draws, 2,815 triangles; worst second 54.9 fps (114 ms max frame) except one 6 fps sample (2.7 s frame), most likely the suspend. No dropped snapshot items. Evidence for D-108, not a target. Only visible difference (blurry textures at grazing angles) is the original's filtering (D3D 7 trilinear, no anisotropic: `gxscene.cpp` stage defaults); kept, listed in plan §21.

### D-123 "Press SPACEBAR" prompts
No Space key on the Vita; the original asks for it twice: `GFX/scpdone.jpg` (EN and RU overlay, 640×480) has "Press SPACEBAR to continue" baked in (shown after loading, waits for `KeyHit(57)`, `game.bb:746-755`; `scp.jpg`, "Creating stairwell . . .", needs no change); "Press SPACEBAR to quit" is run-time text (`game.bb:906-908`, `5502-5504`).

Options (originals in `reference/` untouched in all; run-time text follows the same wording): **A.** converter blacks out the line (fixed rectangle, both languages), game draws a Vita prompt with the baked font, e.g. "Press ✕ to continue" (enter button per D-105, Circle when the system uses it), EN or RU. **B.** converter blacks out the line, no prompt, any button continues. **C.** hand-made EN and RU images committed under `assets/`. Until decided, step 2 converts `scpdone.jpg` unchanged.

**Decided by the owner on 2026-12-02: option A**, the prompt naming the system's enter button (Cross, or Circle when the system uses it; D-105) in the active language; the run-time quit texts get the same wording rule. `DEVIATION(D-123)` where coded. Implemented in M3 step 3.5 (D-137 Proposed): converter rectangle, string table, prompts; not yet run on the Vita.

### D-108 Performance targets
**Accepted by the owner on 2026-12-02** (owner direction of 2026-12-01): two clock profiles. **Performance** (default): stock maximum ARM 444 / BUS 222 / GPU 222 / XBAR 166 MHz, 60 fps, 4x MSAA. **Battery saver** (setting): ARM 333 / BUS 222 / GPU 111 / XBAR 111 MHz, locked to 30 fps, no MSAA. Simulation always 60 ticks/s (D-010); each profile applied explicitly, read back, logged, re-applied after resume. Tuning rule (plan §3): in M7 a mode's clocks may drop to the lowest step still holding its target with at least 20 % headroom; never above stock. Render resolution 960x544. Measurements: M3 step 3.3 59.9 fps at 4x MSAA in the test room (D-135); M3 step 3.4 59.9 fps at 4x MSAA over floors 0-60 with up to 5,436 triangles, Battery saver 30.0 fps (D-136).

Original question: target frame rate (60 vs 30 render with 60 Hz tick), CPU clock policy (default vs `scePowerSetArmClockFrequency(444)`), render resolution; measure on hardware first, record here.

**Boot timings (M6 step 6.6, D-154 item 8): to be measured on the Vita** (time to the first game frame, time to the main menu cold and warm, longest gap between frames while booting, lowest free memory while booting; the `BOOT:` lines of `boot.log`). No number yet.

Owner's notes (2026-12-01): 111 MHz is the system default, 222 MHz the stock maximum. The Platform Probe log shows a 41 MHz GPU clock at launch (S-3 excerpt below, commit [`e173d6a`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/e173d6a6fc33f831d18bc2dde666fd0ba04d63fe)). Owner's reading (not yet verified on hardware): the system lowers the GPU clock under very low load (a single triangle), so the game applies exactly 111 MHz or 222 MHz itself. Frame budgets and final clock values still need hardware measurements.

**S-3 hardware result (2026-12-01, owner, same Vita Slim):** Platform Probe passed the clock profiles and verified restoration of the starting values. Cross started the test with a brief flicker of black horizontal lines before the left panel turned green; cause not isolated (probe updates a single framebuffer in place): check a profile change with the double-buffered game renderer before choosing when to apply clocks. Production clock policy and frame budgets remain open. **Evidence from `platform.log`, 2026-12-01** (first test cycle; profile names above each readback; the log has six successful restores to the captured pre-test values):

```text
S-3 launch baseline: ARM=333 BUS=222 GPU=41 GPU XBAR=111 (MHz, negative values are errors)
Battery saver
  Requested profile readback: ARM=333 BUS=222 GPU=111 GPU XBAR=111 (MHz, negative values are errors)
Performance
  Requested profile readback: ARM=444 BUS=222 GPU=222 GPU XBAR=166 (MHz, negative values are errors)
  Restored readback: ARM=333 BUS=222 GPU=41 GPU XBAR=111 (MHz, negative values are errors)
S-3 restore: PASS
```

### D-136 Stacked floors, culling and the live render profiles (M3 step 3.4)
**Proposed by the M3 worker; accepted 2026-12-03 (owner) after the hardware pass below.** Nothing had run when proposed: syntax-checked vs Vita headers, vitaGL sources; rules checked by `tests/test_floors.py` (Python twin + counts from the real C++ compiled on the build machine by a throwaway harness not in the repository, D-110). Applies D-010, D-012, D-015, D-101, D-108 (accepted), D-116, D-117, D-126, D-127, D-135. Owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#stacked-floors-culling-and-the-render-profiles-m3-step-34-d-136-accepted).

1. **Placement is game code** (`game/floor_placement`): function of floor number and room mesh, no random numbers; engine knows no floors (D-012). Ported with game.bb line numbers; M5 calls it unchanged.
2. **Sign cube = placement data only** (`PlaceSign`); texture and glyph quads in step 3.6. None on floors 0 and 140.
3. **Test layout** (`debug/test_layout.h`): floor 0 `map0`, 1-6 `map`, 7-60 the 35 other first-area meshes in `LoadMesh` order, repeating; 200 `endingScene` (reused from 3.3). `FloorTestMode` branches not ported; `mapnothing` (empty mesh) included.
4. **Active window 3 above / 6 below the player floor, one floor of hysteresis** (per plan), as a *minimum*: floors outside stay while the frustum can reach them ("kept by reach"). First update no slack; growth immediate; shrinking waits until a floor is one past the wanted edge.
5. **Vertical reach = real y extent of the frustum's corners**, not plan 9's `camY +- far` (corners exceed `far` from `camY` vertically only when tilted; a symmetric band is inexact either way); exact for the frustum, same two compares.
6. **Fog-distance culling** only if all hold: linear fog, `end > start`, fog colour == clear colour in 8 bits, one camera clearing colour and depth, `fog end + 0.5` strictly inside the camera range. Excluded: `EntityOrder` != 0, entities or meshes with any `EntityFX 8` surface, `start == end` (Direct3D behaviour unknown, D-135). Margin 0.5 from plan 9; test exact in eye depth (a frustum plane at that depth).
7. **`Scene::SetRenderCulled`** (render-only skip) next to `HideEntity`: a floor outside the window is hidden (`HideEntity`, so M4 can drop it from collision too); one merely off screen is only render-culled (collision, logic stay on).
8. **Profile switch.** Clocks first (simulation thread, owner of `platform.log`; stored so resume re-applies the current profile); then the render thread frees the old scene target, logs memory, presents `kSettleFrames = 8` black frames (vitaGL frees GPU objects a few swaps later; 8 is a guess, memory lines show if enough), creates the new target, sets `eglSwapInterval`, logs memory. Screen black about 8 frames. New target failure: renderer stops with a red frame (D-015, no fallback). `ApplyClockProfileWithRetry` moved from `main.cpp` to `platform/clock_profile`.
9. **Debug controls.** Start switches profile (ignored during a switch or fly-through); Up starts/cancels the fly-through (R + Up = 4x); 3.3 vignette toggle dropped to free Up. Free camera: left stick squared, up to 0.12 per tick; L / R ramp 0.025 to 0.2 per tick over 1.5 s (6 floors/s). Debug player floor `PlayerFloorAtY(camY - 0.58)`.
10. **Fly-through.** Down an assumed stair centreline of `map.x`, start view to the corridor of floor 40 and back (about 1084 units), at the original's walking speed (0.02 per tick), 4x on request; first resets fog, ambient, zoom, range to game defaults; Start ignored meanwhile. About 15 minutes at 1x. Not verified against rooms other than `map`.
11. **`updateWorldEveryNthTick`** (1 at 60 fps, 2 at 30 fps; game.bb:986-995): documented hook in `render/render_profile.h` that nothing reads; M4 decides collision use. *(M4 step 4.1, D-139 item 9: the debug walker reads it; the real game loop will in M5.)*
12. **Measurements:** per-second and per-run averages on the render thread, switch black frames excluded; frame time = time between two `Frame()` calls (includes vsync wait). Plan 9 numbers stay estimates.
13. **Deploy fix** (`tools/deploy.py`): with `--drive` a PowerShell check of the drive's `app\VITASHELL\eboot.bin` and `data` runs before any `sudo mount`; missing drive → same clean error as discovery; failed mount → `DeployError` naming the drive. Ownership checks and write locations unchanged.

**Open when proposed:** 8 settle frames enough, black frames acceptable (owner sees it); S-3 flicker during a switch; frame times in both profiles (none measured yet).

**Hardware result (2026-12-03, Vita Slim, owner):** floors 0-60 and 200 placed and stable, nothing pops, door and label cubes in place; layout ends at floor 60 (expected: room choice, transition and ending floors are M5). Both profiles, live switch both ways (four times), pause/resume in both profiles work; `platform.log` shows every `profile-switch` and `resume` with `verified=yes`. Deploy check: clean "Vita USB storage not found" with the Vita disconnected. Measured: Performance (4x MSAA, vsync 1) 59.9 fps in 99 of 105 one-second samples flying through the floors, up to 24 draws and 5,436 triangles, at most about 9 floors drawn, worst second 53.9 fps (one 6.4 fps sample = the suspend); Battery saver (no MSAA, vsync 2) 30.0 fps in all 16 samples. Fly-through path not run (no `FLY:` lines); owner flew by hand.
**Open finding:** `MEM profile switch` lines suggested MSAA does not return after a live Battery saver → Performance switch: first 4x scene target about 10,200 KiB of vitaGL VRAM, every re-created "4x" target the same 4,080 KiB as the 1x target (TODO "MSAA after a live profile switch"); start-up in Performance unaffected. *(Explained in D-137 item 16 and its hardware result.)*

### D-137 The 2D layer, screen effects and the Vita prompts (M3 step 3.5)
**Proposed by the M3 worker; accepted 2026-12-03 (owner) after the hardware pass below**, including button-symbol option B (generated symbols in the HUD atlas) and the 2D layer after the gamma pass. Checks (source sentence truncated): against the Vita headers and vitaGL sources; host tests `tests/test_draw2d.py`, `tests/test_fonts.py`, `tests/test_textures.py`, `tests/test_loader_port.py` and a throwaway C++ harness not in the repository (D-110). Applies D-010, D-012, D-015, D-101, D-105, D-106, D-116, D-123 (accepted, option A), D-126, D-127, D-131, D-133, D-135. Owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#the-2d-layer-and-screen-effects-m3-step-35-d-137-accepted).

**2D coordinates and drawing**
1. **Coordinates:** 960 x 544 pixel grid, origin top left, y down; `GraphicsWidth()` 960, `GraphicsHeight()` 544 (original: options.ini size 800 x 600); integer pixels. Game code keeps the original expressions (`GraphicsWidth()/2 - 197`, C integer division), landing where the original's did relative to the screen centre, not the corner; arithmetic in `engine/draw2d/layout.h`. Tested hand values from `game.bb`: PAUSED `Text GW/2-197, GH/2-115` (`game.bb:895`), YOU DIED `GW/2-227` (`game.bb:5491`), "Can't pause" `(GW/2-151, GH-150)` (`game.bb:1846`), scpdone prompt `(GW/2, GH/2+140)`.
2. **Blitz semantics** (`engine/render/draw2d.*`, each function carries its Blitz file:line): `Text` centring with C int division (`bbgraphics.cpp:596-601`); `DrawImage` subtracts the handle (`806-810`, `MidHandle` `877-881`), 1:1, NEAREST, black colour key; `Color` packs `(r<<16)|(g<<8)|b` unclamped, overflowing into the next channel as in Blitz (`547-549`); `Rect` solid or outline (`gxcanvas.cpp:365-390`); `Cls` uses `ClsColor` (`576`); black text drawn as RGB(0,0,16) by `ui_text.frag` (D-133).
3. **UTF-8 text** (`core/utf8.h`): invalid byte = one character with the byte value; code point above U+FFFF = font default character. ASCII measures and draws byte-identically to before (tested).
4. **2D layer drawn on the display after `post_final`**, not in the scene target (task order "2D overlay -> post_final" not followed): gamma leaves text, fades, pictures alone, and the feedback-blur copy (a blit) must be the last scene-target operation (item 8). **Alternative** (not built): overlay in the scene target, post_final last: gamma darkens the HUD, blur history contains the 2D layer; needs a Vita check that drawing into an MSAA framebuffer after a blit works in vitaGL.
5. **Fades and flashes:** `draw2d::Fade(r, g, b, alpha)` and `Painter::FillRect` through the baked `fx_fade` program; no game logic (when to fade is M4+). `FillRect` also draws Blitz `Rect`'s black rectangle.
6. **Loading screen** (plan 14 as built): black, `gfx/scp.jpg.img` centred (original `DrawImage` idiom, `game.bb:385`), 3 px grey (160) bar at y = GH - 12 from the picture's left edge, width = picture width x progress; shown before the packs load and between loading steps; its own load failure only skips it (no fallback; logged).

**Screen effects**
7. **Vignette** (`scene/vignette.h`, `game.bb:659-668`): camera-child sprite, `fog.jpg`, multiply blend, order -1000 (plan 7.5). **ORIGINAL-BUG(OB-003)** ported: scale 1.0 x 0.8 assuming 800 x 600. **DEVIATION(D-137):** horizontal scale x (960/544)/(800/600) = 1.3235294 for 16:9 (Hor+), vertical as original. The 3.3 debug widening moved into this helper.
8. **Feedback blur** (`dreamfilter.bb`, plan 7.5): 960 x 544 RGBA8 history texture with own framebuffer (no MSAA, black at creation). Per rendered frame: `fx_blur` draws history over the world with alpha = power; then, if `UpdateBlur` was called, scene target → history by `glBlitNamedFramebuffer` (NEAREST); new power taken after the copy, so (as original) it applies next frame. `glCopyTexSubImage2D` rejected: CPU readback in vitaGL. Copy precedes the 2D layer: no text in history (original also copied after `RenderWorld`). API `Scene::UpdateBlur(power)` / `CreateBlurImage()`; snapshot carries `blurCreated`, `blurUpdates`, `blurPower` (initial 1.0, the original's initial alpha). Power >= 1 clamped to 1 in the renderer (`BlurShaderPower`): opaque history, frozen picture, as the original's `EntityAlpha`. **ORIGINAL-BUG(OB-006)** `UpdateBlur(camera)` (`game.bb:4312`) passes an entity handle as power: stored raw in `Scene`, clamped by the renderer → alpha 1 as in the original. Cost: 2,040 KiB texture + 2,040 KiB depth made by vitaGL at the first copy (replaces plan 11's "2 history targets"; row total still about 6 MiB).
9. **Display gamma** (`SetDisplayGamma`): `post_final` raises rgb to `1/gamma`; 1.0 identity (default); clamped 0.5..2.5; debug page can change it; **not saved** (Settings menu is M6).

**Strings, prompts, D-123 option A**
10. **String table** (D-106): `assets/strings/en.txt`, `ru.txt`, UTF-8 `key=value` lines, loose in the VPK under `app0:assets/strings/` (not in the packs); `{enter}` → enter-button symbol at load; errors with line numbers (BOM skipped, duplicate key, bad placeholder, not UTF-8). Keys: `prompt.continue`, `prompt.quit`.
11. **Enter button** read once at boot (`platform/system_settings.cpp`, `sceAppUtilSystemParamGetInt
    ENTER_BUTTON`); failure → Cross, log gives `status`. Not re-read while running (changing it requires leaving the game anyway).
12. **scpdone.jpg** (EN, RU): converter blacks out (56, 344)-(584, 416) of the 640 x 480 picture (multiples of 4: whole DXT blocks); measured text x 96-527, y 362-398 (EN), x 74-559, y 368-399 (RU). `DEVIATION(D-123)`; texture converter version 3. Game draws `Text(GW/2, GH/2+140, True, True)` with `prompt.continue`, where the original line sat (image y 380 + 32 = 272 + 140). Pictures `build/d123/scpdone_{en,ru}_{before,after,diff,screen}.png` (by `python3 tests/d123_report.py`; not committed, `build/` is ignored).
13. **"Press SPACEBAR to quit"** (`game.bb:906-908`, `5502-5504`): `prompt.quit`, centred at x = GW/2 - 12 (original centred `-111 + 198/2` of the 800 px layout), shadow 3 px left, y +21 / +19, as the original's two Text calls. Other English texts ("Press ESC to continue", "Can't pause on this floor") unchanged until the pause screen (M6); only prompts naming a key the Vita lacks change.
14. **Button symbol** (owner picks, `build/d123/symbols_x3.png`): A font's own glyphs (x, o: small; cross is a multiplication sign); **B generated symbols in the HUD atlas, U+E000 (Cross), U+E001 (Circle), 10 px, advance 12 (recommended, implemented)**; C words ("Press Cross to continue"); D coloured symbols (blue cross, pink circle: needs a colour run, not supported by `Text`). B keeps one colour, one call, exact `Text` centring.
15. **HUD font** (`gfx/courier.ttf.f18`): + full Russian alphabet (U+0410-044F, U+0401, U+0451) and the two symbols; 163 glyphs, atlas 128 x 256, 35,424 bytes (was 17,952, 128 x 128); font converter version 2. ASCII metrics and bitmaps byte-identical (tested). Pretext unchanged (only PAUSED / YOU DIED).

**MSAA after a live switch (TODO "MSAA after a live profile switch")**
16. **Finding (static analysis; worker measured nothing):** our vitaGL allocates a framebuffer's MSAA depth buffer lazily at the first scene begun on it (`gxm.c:693`, `init_depth_stencil_buffer`, using the framebuffer's `msaa_mode`); colour texture stays 960 x 544, 1x (`MSAA_DOWNSCALE`). So 4,080 KiB measured right after re-creation cannot include the 4x depth buffer (8,160 KiB); the first target's 10,200 KiB was measured after its first frame. Code path (`glGenFramebuffers` resets the mode, `glFramebufferTexture2DMultisample` sets it) shows no defect; vitaGL has no `GL_SAMPLES` query. Renderer now logs `SCENE: target check` (requested count, measured and estimated KiB) after the **first drawn frame** at start-up and after every switch. Expected 1x about 4,080 KiB, 4x about 10,200 KiB (+4,080 blur history at start-up). **Proposed rule if the 1x number persisted after a 4x switch:** sample count applies from next launch only (Settings menu says so); no second backend, no fallback.

**Debug page** (L + Select over the floor scene, `debug/overlay_test.*`): Cross blur off / 0.4 / 0.7 / 0.93 / 0.97 / 1.0; Circle gamma 1.0 / 0.8 / 1.25 / 1.5; Triangle picture none / intro / scpdone with prompt / loading screen; Square text none / PAUSED / YOU DIED / "Can't pause" and quit prompt; Up fade to black and back (120 ticks); Down white flash (60 ticks); Left / Right English / Russian. One `OVERLAY:` line per change; per-second `RENDER_TEST:
stats` line gains 2D fields. Takes all buttons but Start while open; closing resets blur and gamma.

**Open when proposed:** item 4 order on the console (owner compares with the PC game); blur trails at preset powers; symbol B readability; MSAA memory as item 16 expects.

**Hardware result (2026-12-03, Vita Slim, owner):** overlay page works: PAUSED / YOU DIED, prompts, `scpdone.jpg` with the new prompt in both languages, loading screen, blur presets, fades, flash, gamma. `boot.log`: `SYSTEM: enter button Cross (read from the system, status 0)`, both string files ok, no `FAIL`; 306 one-second samples at 59.9 fps. **MSAA after a live switch verified:** every re-created 4x target 10,200 KiB after its first frame = estimate (colour 2,040 + 4x depth 8,160); 1x targets 4,080 KiB; the 3.4 reading predated vitaGL creating the 4x depth buffer. Owner confirmed pause/resume keeps the profile's MSAA state. Next batch: pause line "Press ESC to continue" (`game.bb:901-903`) looks wrong on the Vita; handled in [D-138](#d-138-floor-signs-the-vita-prompts-and-the-logo-check-m3-step-36) (accepted).
### D-138 Floor signs, the Vita prompts and the logo check (M3 step 3.6)
**Accepted 2026-12-03 (owner)** after the console test (result and choices at the end); proposed by the M3 worker 2026-12-03. Pre-test: syntax-checked with host clang against Vita headers and vitaGL sources; rules host-tested (`tests/test_signs.py`, `tests/test_fonts.py`, `tests/test_draw2d.py`); `canvas_text.cpp` compared with its Python twin by a throwaway C++ harness not in the repo (D-110). Applies D-015, D-101, D-123, D-126, D-127, D-131, D-133, D-135, D-136, D-137; owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#floor-signs-m3-step-36-d-138-accepted). No shader changed (the eight baked programs stay valid; `sign_text` baked in step 3.1): no bake round.

**Floor signs (plan section 10)**
1. **Drawn.** Per floor with a sign (all but 0 and 140, `game.bb:2056`) one cube entity as the game builds it: `CreateCube` (vertex/UV tables of `core/blitz_cube.h`, from `meshutil.cpp:4-33`, compared by the tests), `ScaleEntity 0.25`, position from `PlaceSign` (`game.bb:2113-2117`), not rotated. One shared texture (`gfx/sign.jpg.t9`) and glyph atlas (`gfx/pretext.ttf.f128`).
2. **Plan section 10 corrected (two claims untrue of the original).** (a) *"All six faces show the texture, some mirrored"*: none mirrored; every face runs (u, v) = (0,0), (1,0), (1,1), (0,1), triangles clockwise from outside; faces differ by a quarter turn only (front -Z: u to +x, v down; +X: u to +z; +Z: u to -x; -X: u to -z; +Y: u to +x, v to -z; -Y: u to +x, v to +z). (b) *"Copies it into the texture (mipmapped)"*: canvas is `CreateTexture(512, 512)` flags 0 (`game.bb:2098`), no mip chain (`bbblitz3d.cpp:1987`, `texture.cpp:91-95`; the RGB|MIPMAP default filter is for texture files only, `texture.cpp:21-30, 79-91`).
3. **Sampling.** As the original has no mips, sign texture **and** glyph atlas sample level 0, bilinear, no mip filter (`kSignTextureFlags = 1`, `TexState::mipmapped`; sampler overridden for the draw, restored): distant signs shimmer as in the original. Mips in `sign.jpg.t9` and the atlas stay (other users need them; pack format unchanged), unused for signs. **Option** (not built): trilinear (atlas bleed-free to level 3) if shimmer looks worse on the Vita than on PC.
4. **Text layout.** `Text(256, 256, text, True, True)` as `bbText` (`bbgraphics.cpp:596-601`): origin x = 256 - StringWidth / 2, y = 256 - FontHeight / 2, C integer division; pen advances by glyph advance, ink at pen + xoff, row top + yoff. Tested: "152": width 258, row at (127, 192), pens 127 / 213 / 299, ink x 147..371, y 215..298; "!": width 30, origin (241, 192), ink (242, 235) 29 x 58; "LEFT": width 257, x = 128 (odd width, integer division), glyphs at x 129 / 190 / 255 / 317; "r#Z8": width 260, x = 126. Wider than the canvas (10-character "b hin  y  ", 524 wide): starts left of it, clipped as `CopyRect`; glyphs wholly outside dropped.
5. **Per-floor data.** Fixed-size `draw2d::CanvasText`: max **12** glyphs (longest game text 10 characters; blanks have no glyph), 6-byte header + 12 bytes/glyph, no allocation, owned by the `FloorStack` floor, copied into the snapshot at every `Publish` (`kMaxCanvasTexts = 32` signs per snapshot). Over 12 drawable glyphs: cut, flagged `truncated` (no game text does).
6. **Glyph quads.** Per face with the camera in front (`dot(normal, camera) > 1` in model space: 1 to 3 faces), one quad per glyph **in the face plane**, vertices `v0 + u (v1 - v0) + v (v3 - v0)` with canvas (px / 512, py / 512) as (u, v), i.e. through the cube's own UVs; atlas coordinates follow. All quads of a sign: **one draw call** with `sign_text` right after the cube, opaque pass only (signs are never alpha-blended in the game). **Quad margin:** +1 canvas texel (`kGlyphQuadMargin`), clipped to the canvas, because the original's bilinear sampling of the baked canvas shows the half texel next to the ink; the atlas keeps ≥ 8 empty texels around every glyph (tested), so the margin reads zero coverage.
7. **Colour and fog.** Black text is RGB (0, 0, 16) in Blitz (`gxfont.cpp:34-36`); `sign_text` multiplies it by the sign texel's lit vertex colour and applies `world_ffp`'s linear W-fog; alpha = coverage, SRCALPHA / INVSRCALPHA. Pixel `f * lit * (c * T + (1 - c) * S) + (1 - f) * fog` = the original's baked texel lit and fogged, black **and** white fog (grid-tested, `tests/test_signs.py`). Only difference: DXT1 compression of `sign.jpg` (D-126).
8. **Depth bias.** Coplanar quads would z-fight. Bias **in clip space**: `core::DepthBias` subtracts `bias * w` from the matrix's clip z: normalised depth smaller by `2 * 2^-20` of clip z (`2^-20` of the 0..1 depth, 16 float ulps near 1.0, where near range 0.001 puts everything); `w` (fog eye depth) unchanged. In world units ≈ `0.001 * z^2`: 1 mm at 1 unit, 6 mm at fog end 2.8, 10 cm at far plane 10; invisible at reading ranges. Rejected: `glPolygonOffset` (vitaGL passes integers to `sceGxmSetFrontDepthBias`; GXM units unverified); geometric lift (grows with nothing and z-fights at a distance, or floats off the face up close). Constant `kSignDepthBias` (`scene_renderer.cpp`); **owner checks on the console** that no glyph flickers or vanishes near and far.
9. **Culling and floors (D-136).** Sign is a separate entity (as in the original) following its floor: `Show` / `Hide` / `SetRenderCulled` apply to both, so a hidden or culled floor draws no sign and no glyphs (glyph list rides on the sign entity). Floor world box = room box ∪ sign cube box (centre `PlaceSign`, half side 0.25), so a sign sticking out of the room box is not frustum-culled while visible.
10. **Debug-scene texts** (not the game's; per-floor text with its `Rand` calls is M5): floor + 1 on most floors; floors 3..16: "!", "662", "LEFT", "D AT ", "stop", "CA T ON", "pro l m", "b hin  y  ", "ifrfk", " ", "2347", "r#Z8", "Xy?7", "u!G[" (inner/trailing blanks, one glyph, lone blank, ten characters, random-looking ASCII 33..122 as `Rand(33,122)` would give).

**The Vita prompts (task item 7)**
11. **Strings.** `prompt.resume` / `prompt.restart` in `assets/strings/{en,ru}.txt`: EN "Press {start} to continue" / "Press {start} to restart"; RU "Нажмите {start}, чтобы продолжить" / "Нажмите {start}, чтобы начать заново". `{start}`: new string-table placeholder like `{enter}`, becomes the generated Start symbol.
12. **Buttons.** Pause and restart both **Start**: death and pause loops leave on the same key (`KeyHit(1)`, `game.bb:5521` / `game.bb:952`), which D-105 maps to Start. **Option** not chosen: system enter button for restart (confirms elsewhere); rejected as the original uses one key for both.
13. **Position.** y unchanged (`game.bb:901-903`, `5497-5499`); x centred on the middle of the quit line below (-12 from screen centre), like D-137's "Press SPACEBAR to quit", keeping the three lines aligned. Original middles -17 and -21 (189 and 180 px wide strings starting at -111); new widths differ per language anyway.
14. **Symbol.** U+E002 in the HUD atlas: 14 x 8 outline pill, 16 px advance (Cross, Circle unchanged, tested by hash); `gfx/courier.ttf.f18` converter version 3 (manifest), 164 glyphs; ASCII metrics and bitmaps byte-identical to before (tested). The Vita's Start look; the small triangle is not drawn (unreadable at 8 px high). Owner may prefer another shape.

**The logo check (task item 8) - stopped, nothing shipped**
15. `GFX/scp.jpg` and `GFX/scpdone.jpg` are **not pixel-identical outside the label lines** in either language. Rows 0..343 (above the converter's cover rectangle, `d123_report.py`): EN 23,290 of 220,160 pixels differ, max 10 levels, PSNR 51.0 dB; RU 23,920, max 15 levels, PSNR 49.8 dB. JPEG noise (separate encodes of the same art), only in logo rows (EN 166..311, RU 168..311; black rows above identical; label rows 360..399 differ as expected); `scp.jpg`'s own DXT1 error is 38.7 dB (EN) / 38.6 dB (RU), so the noise is far below the compression error and invisible to the owner, but not zero: per the task **not done** (no logo merged, no converter changed, loading screen keeps the baked "Creating stairwell . . ." label). Pictures (uncommitted, `build/` ignored): `python3 tests/logo_report.py` writes `build/d138/side_en.png`, `side_ru.png` (side by side), `diff_en_x25.png`, `diff_ru_x25.png` (difference x 25), prints these numbers; `tests/test_signs.py` (`TestLogoCheck`) fails the day the originals turn out identical.
16. **Proposal** (D-126 allows, D-127 n/a): accept the noise, ship one logo (`scpdone.jpg`'s, label blacked out, as D-123), draw both labels with the HUD font, bump converter versions, record `DEVIATION(D-123)`; RU label text read from the RU overlay image. Needs one word from the owner; until then `TODO.md` keeps the item with this result.

**The sign view (debug scene, task item 9)**
17. R + Select (free camera stands still). Cross: next test text; Circle: next fog preset (black game 1..2.8, wide 1..15, white 0..4.8, white wide 0..15, ...); Triangle: next face (six); Square: walk away (0.25 to 9 units in about 11 s: distance/minification check); Left / Right: sign floor (1, 2, 41, 59, 60; 70/71, 100, 139 not in the 62-floor layout); Up / Down: closer / farther by 0.25. One `SIGN:` log line per change; per-second `RENDER_TEST: stats` gets `signs drawn`, `glyph_quads`, view state. Pause / death screens (both languages), loading and done screens: 2D page (L + Select, Square / Triangle).

**Hardware result and owner's choices (2026-12-03, Vita Slim, owner):** all works as intended: signs (position, size, centred text, six faces, fog, distance), Start prompts in both languages, loading and done screens, pause/resume. `boot.log`: no `FAIL`, 59.9 fps at 4x MSAA, Performance profile, frame time max 16.7 ms apart from two single 24.8 ms samples. Look judged by eye against the PC game (AGENTS.md maintainer duties: no screenshots). Kept: restart on **Start** (item 12), level-0 sampling (item 3); accepted: clip-space depth bias (item 8). **Logo (items 15-16): owner accepts the JPEG noise**: one shared logo, both labels as text; not built yet, scheduled in `TODO.md` ("Next batch"). **Sign-texture mipmaps**: post-port improvement over the original (plan §21, `TODO.md`), not part of the faithful port.

### D-139 Collisions, picks, EntityVisible and EntityInView (M4 step 4.1)
**Accepted 2026-12-03 (owner)** after the console test (result at the end); proposed by the M4 worker 2026-12-03. Pre-test: syntax-checked with host clang against Vita headers and vitaGL sources; host maths and rules tested (`tests/test_collision.py`, twin `tests/collision_port.py`); real C++ also compiled for the host, run by a throwaway harness not in the repo (D-110): broad phase vs full scan, 0 differences in 20000 random sweeps (item 5), its numbers the host test's goldens. Nothing built for or run on the Vita. Applies D-015, D-116, D-126, D-127, D-134 (item 3), D-135, D-136, D-117; owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#collision-picks-and-the-walker-m4-step-41-d-139-accepted). No shader changed: no bake round.

1. **Ported (`src/engine/collision`, `src/core/b3d_geom.h`).** `Collision` (`collision.cpp` "NEW VERSION": `update`, `sphereCollide`, `edgeTest`, `triangleCollide`); `MeshCollider` (`meshcollider.cpp`: same bounding tree, 16 triangles/leaf, split on longest axis, stable sort by centre, same visiting order, so ties go to the triangle Blitz picks); `World` (`world.cpp`: `Collisions`, `UpdateWorld` with `beginUpdate` / `collide` / `endUpdate`, sweep with slide responses and iteration limit, `LinePick`, `checkLOS`); `EntityType`, `EntityRadius`, `EntityPickMode`, `ResetEntity`, `CountCollisions`, `CollisionX/Y/Z/NX/NY/NZ/Time/Entity`, `EntityCollided`, `PickedX..NZ/Time/Entity/Surface/Triangle`, `EntityVisible`, `EntityInView`. Every Blitz line has its file:line in the code.
2. **Not ported, refused loudly.** Game table (`game.bb:644-652`): methods 1 (sphere), 2 (polygon), responses 2 (slide), 3 (slide in xz) only. Never reached: method 3 (box, `EntityBox`), response 1 (stop), `EntityPick`, `CameraPick`, `CollisionSurface/Triangle`; `World::Collisions` returns false and counts the call (`Stats::rejectedRules`); pick mode 3 skipped and counted. No fallback (D-015).
3. **Collider geometry from RAM (D-134 item 3, amended).** Each collapsed mesh (`loadKind` 0) gets a `MeshCollider` at load from the de-interleaved positions and u16 indices item 3 keeps; it owns the only RAM copy (surfaces' `positions` / `indices` released once built). Copies share it (D-135 item 1; `CopyMesh` shares the mesh). Host-measured from converted data (not Vita): 47 collapsed meshes, 30046 triangles, 5159 tree nodes, 1,501,028 bytes (largest `endingscene.b3d`, 2813 triangles); `COLLIDER:` log line prints the same on the console. Hierarchy meshes (`LoadAnimMesh`: `mental.b3d`, `spider.x`) get none (step 4.2 decides). Run-time meshes (`CreateMesh` / `AddVertex` / `AddTriangle`, `GetMentalRoomMesh`, M5) pass the same two arrays to `MeshCollider::Build`.
4. **UpdateWorld in Blitz's order.** Enabled entities in `enumEnabled` order (orphans in creation order, parent before children, hidden subtree skipped), grouped by type (stable counting sort); per entity: list cleared (`beginUpdate`), swept (`collide`), `prev_tform` and velocity updated (`endUpdate`). Sweep from `prev_tform` (end of last update, or last `ResetEntity` / `EntityType` / `ShowEntity`) to the current position; others at THEIR `prev_tform`, as the original. Kept faithfully: `CreateFloor` sets pick mode and type BEFORE turning/positioning (`game.bb:2046-2054`), so a new floor collides at the origin until its first `UpdateWorld`. Lists carry their update's number: an entity without `beginUpdate` in the latest update reads empty (Blitz would read freed memory).
5. **Broad phase (before the narrow phase, bit-identical).** A mesh is skipped when the sweep box (segment box + radius + 0.05) misses its world-space triangle box, which happens only when Blitz's first test (root box test of `MeshCollider::collide`: `box(local sweep) overlaps root box`, local box = box of the sweep box's 8 corners through the inverse transform) would also reject. Axis-aligned transforms (every floor, door, label: an odd floor's half turn has `sinf(pi)` = 8.7e-8 in its matrix; `AxisAligned` accepts off-axis parts below 1e-4 of a column): both tests compare the same boxes up to rounding, ≤ about 2e-4 for coordinates below 512 (float spacing 3e-5 at 420, a few roundings); the 0.05 margin is 250 times that. Other transforms: never rejected. No triangles: empty root box, nothing overlaps (`geom.h:381-386`), skipped as in Blitz. Survivors keep creation order (ties as Blitz). World box cached per entity, keyed on transform bits; sweep box recomputed after every hit. **Host-measured** vs a full scan written line by line from `world.cpp` (20000 random sweeps, 61 test-layout floors, three radii sets): 0 differences in final position bits and collision count; 3470 sweeps hit; 48,533 meshes to narrow phase, 1,438,281 skipped (about 97%); 190,476 of 1,196,765 leaf triangles reached `triangleCollide`. `test_broad_phase_equals_the_full_scan`: 120 sweeps vs the Python twin. No runtime full-scan switch (D-015); the harness used its own copy of the loop.
6. **Hidden and render-culled floors (D-136).** `HideEntity` (floor window, D-136 layer 1) removes a floor from `enumEnabled`, so from every sweep, pick and line-of-sight test; `SetRenderCulled` (span, frustum, fog) only skips the draw, it still collides (D-136: logic never culled). The window holds every floor reachable in a few ticks: no walking sweep changes. **Possible deviation, for the owner:** a `LinePick` / `EntityVisible` longer than the window (respawn pick `game.bb:5467`: 40 units = 20 floors) cannot hit a hidden floor; the original tests all 210 (in practice the nearest hit is on the player's own floor, always in the window). Option for no difference: picks and LOS also walk hidden floors (second list), one box test per hidden floor; the owner chose it (see 4.1b).
7. **Zero-area triangles (DEVIATION(D-139) in `Collision::TriangleCollide`).** 3020 of the 30046 test-layout triangles (about 10%, every room has some) have zero cross product: `Plane::Plane(v0, v1, v2)` divides 0 by 0, normal NaN. Under IEEE-754 (this build) `NaN >= 0` is false, so `if (p.n.dot(line.d) >= 0) return false` does not reject, giving a "hit" with NaN time, normal and player position (host run: within the first sweeps, floor 43). The shipped game has these triangles and does not do that, so its build must answer true: inferred from behaviour, not read from the executable (only sources are in the repo); likely MSVC's x87 code for `>=`. Port writes `!(x < 0)`: identical for non-NaN, skips the triangle for NaN; same in the twin.
8. **Arithmetic.** 32-bit floats, Blitz's operation order (`-ffp-contract=off` on the collision files and `scene.cpp`; Cortex-A9 VFPv3 has no FMA, the flag only states it). The game's `sqrt(d)` may be C `double` (MSVC `math.h` of the time), making `(-b + sqrt(d)) / (2 * a)` a double expression rounded once; port uses `sqrtf` and float ops (D-126, 32-bit floats). Difference ≤ 1 ulp of a hit time, far below the 0.001 collision epsilon; indistinguishable without the original executable.
9. **Frame limit (`updateWorldEveryNthTick`, hook left for M4 by D-136 item 11).** Walker runs `UpdateWorld` every tick in Performance, every second tick in Battery saver (`game.bb:986-995, 1283`): movement and gravity every tick, collision every N-th, a sweep covering N ticks of motion, as the original at 30 fps. Last update's lists stay readable until the next.
10. **Pools (nothing allocated after construction).** 32 collision rules (game registers 7); 512 records (two per registered hit, ≤ 9 hits per mover and update: 28 movers fit); scene's 1024 entities for enabled and per-type lists and the box cache. `sizeof(World)` 125,480 bytes (131,632 since step 4.1b), on the heap (debug scene owns it via `unique_ptr`). `Stats` logged once a second by the walker; `recordOverflow` must stay 0.
11. **EntityPickMode, `LinePick`, `EntityVisible`.** Mode 2 (polygon, `game.bb:2046`) as Blitz: every enabled entity with a pick mode, creation order, at its CURRENT transform (not `prev_tform`); nearest hit kept; `picked` result (`Picked*`) survives a miss; `EntityVisible` reads the obscurer flag (`EntityPickMode` default `true`); the two end entities excluded.
12. **EntityInView** tests a mesh's rest-pose box (`MeshModel::getBox`: vertices as loaded, NOT the animated pose; plan section 6, `docs/HANDOVER.md`) through `-camWorld * entWorld` against the camera-space frustum; a non-mesh entity's position. Frustum = 4:3 LOGIC frustum (D-117, OB-012), not the wider render one: an object just outside the 4:3 view but inside the widened screen is not in view, as the original.
13. **Debug WALK mode (`debug/walk_mode`, R + Triangle in the render test).** Player collider (`game.bb:489-491`, radii 0.2 / 0.72, type `hit_player`) on the real floors under the real `World`: left stick forward 0.02, back 0.016, sideways 0.012 per tick at full deflection after a 0.2 dead zone (original has keys; stick scales the same speeds linearly), L sprints at 1.7 (`game.bb:1044`), gravity -0.004/tick, `UpdateWorld` per the frame limit, `CollidedFloor` as `game.bb:1221-1225`, fall speed beyond -0.18 reset as `game.bb:1238` (no kill timer). One enemy-like collider (radii 0.2 / 0.5, `game.bb:2025`) reaches the sphere-sphere rule `hit_player, hit_player, 1, 3`. Buttons in `walk_mode.h`, the overlay and the PR.
14. **Not decided here.** Animation, `mental.b3d` colliders (step 4.2), real player and enemy loops (M5).

**Open at proposal:** item 6 (hidden floors, very long rays), item 7 (NaN rule; owner can only confirm by walking along walls and around corners of many rooms with no stuck or lost player), item 8 (float vs double intermediates). First console run to show whether the walker slides along walls and over steps like the original player; any difference in feel is a finding, not a tuning knob.

**Hardware result and owner's choices (2026-12-03, Vita Slim, owner):** all works as intended: walking, sliding along walls, stairs, corners, sprint, the probes, Battery saver, pause/resume. `boot.log`: `COLLIDER: meshes=47 without=2 triangles=30046 nodes=5159 bytes=1501028` (= host numbers), no `FAIL`, no `nan`, `lim=0` throughout; `UpdateWorld` 61-210 us average per tick, max 309 us (measured, Performance). **Item 6: owner chose exactness**: picks and LOS also test window-hidden floors (one box test each), seeing all floors like the original; for the step 4.1 follow-up (`TODO.md`). Items 7 and 8 accepted as proposed. Two debug-walker bugs (not engine) found and traced; handled in the same follow-up.

**Follow-up (step 4.1b, built 2026-12-03; syntax-checked and host-tested, not built for or run on the Vita; the owner tests it).** Stays Accepted.
- **Item 6 as chosen.** `World::SetPickWhenHidden(e, true)` marks a floor entity; `LinePick` / `EntityVisible` test it even while window-hidden (`HideEntity`): box test first, then narrow phase, at its creation-order place (`Scene::EnumAll` walks all entities in `enumEnabled`'s order ignoring enabled flags; the pick keeps entities enabled or marked, and only their children). Unmarked hidden entities (anything the game hides) stay out, as the original. Sweeps (`UpdateWorld`) still use `EnumEnabled` (window, D-136, still limits them); without marks the pick list is exactly `EnumEnabled`. Debug scene marks floors 0..60 (`WalkMode::MarkFloor`). Cost: one box test per pickable mesh, in `Stats` (`pickBoxTests`, `pickHiddenBoxTests`): **61 per pick on the 61 test-layout floors, 51 for hidden floors** (window of 10; host harness averages 61.0 / 51.4 over 3000 random picks), about 210 with all 210 game floors; floor world box cached per transform, so a hidden floor costs one box overlap. **Equal to the full scan** (`tests/test_collision.py`, `test_picks_through_hidden_floors_equal_the_full_scan`): the twin scanning all 61 floors matches the C++ with marks (entity, point, time) bit for bit in six rays starting far outside the window (window alone differs in four); harness, 3000 random picks: 0 differences with marks, 1871 without. Hit-time ties go to the later entity also when it is hidden and marked. `sizeof(World)` now 131,632 bytes.
- **Walker bug 1 (Cross respawn falls through the floor).** Walker started at -1.3 (`game.bb:489`, where the pivot is made); the game at `ColliderDefaultY` = -1.0 (`game.bb:435, 805`). At -1.3 the ellipsoid (y radius 0.72) starts 0.02 inside map0's floor (y = -2.0), and the engine, like Blitz (`collision.cpp:205`), ignores a plane the sphere starts > 0.001 behind: engine right. Walker now respawns at -1.0, resets dropspeed and collider. Host test: -1.3 registers no collision, falls through; -1.0 rests at y = -1.2764 (golden of `test_player_rests_on_floor_0`).
- **Walker bug 2 (floor switch spawns in mid-air): only `map0` has a floor under its start point.** Floor 0 keeps the game's start (-2.5, -1.0, -0.5). Other floors: stair landing at local (0.5, -1.0), `y` = floor base - 1.0, odd floors mapped x -> 8 - x, z -> -7 - z, then settled by the drop-to-floor `LinePick` (40 down, `game.bb:5466`). The landing has a floor at y = -2.0 (local) in 34 of the 36 first-area rooms; `mapnothing` (test-layout floor 38) and `map_elevator_end` (floor 41) have none: the pick hits the floor below (floors 40 and 43), the walker stays at base - 1.0, falls and logs `WALK: respawn floor=<n> room=<name> no floor under the landing (...)`. **DEVIATION(D-139 step 4.1b), debug walker only:** settles at `PickedY + 1.0` (start height above a floor at -2.0), not `PickedY + 0.5` (`game.bb:5468`): +0.5 is 0.22 inside the floor for this ellipsoid and, with the walker's `ResetEntity` (the original's is commented out, `game.bb:5466, 5469`, so it sweeps in from the old position), the engine lets it fall through as at -1.3; host test: -1.5 falls. On the 59 standard floors: same height as without the pick (base - 1.0).
- **Log.** Each respawn: one `WALK: respawn ...` line; per-second `WALK:` line has `at=` (`PlayerFloorAtY` of the collider, `game.bb:1032`) next to `floor=`: on floor n, `at=n+1` (y = -2n - 1.276 rounds to n + 1 in the original's `PlayerFloor`), so `at` ≠ `floor+1` means the collider is off the chosen floor. `LogQueue` lines 160 -> 192 bytes (the line was at 155).
- **Walk mode entry (owner's boot.log, fixed after it).** Passes the ROOM index to `WalkMode::Enter` (`PlayerFloorAtY` of the collider minus 1, clamped 0..60), not `PlayerFloor` (room + 1 on a floor), so entering in room 0 logs `floor=0` and Cross respawns at the game start, not floor 1's landing.

- **Speed-up with identical results (M5 step 5.4, console finding B; owner allows it because slow ticks block playing).** `MeshCollider::Collide` skips a node or triangle whose box overlaps the axis-aligned sweep box but is missed by the line's RAY (minus infinity to its end, as Collision::Update accepts contacts up to 1 mm behind the start) against the box grown by `radius + 1 cm`: a swept sphere touching a triangle has its centre within `radius` of it, so on that ray and in that box; where the ray misses, `TriangleCollide` could only answer false. Remaining test order, ties, times, normals bit-identical. NOT for slivers (twice the area < 5% of the longest edge squared): plane is rounding noise, the original's "hits" can lie anywhere (the test's first version found 17 in 276,000 queries); nodes containing one not rejected either. `MeshCollider::CollideReference` = unchanged traversal, FOR TESTS ONLY. `tests/test_pick_prune_54.py` compares both on the real rooms (47 meshes; translated, y-scaled, rotated, skewed transforms; radii 0 to 1; grazing and axis-parallel sweeps; starts 2 mm behind a surface; nearer hit already kept): 2,760,000 queries (other seeds), 783,000 hits, 44,000 behind the start, 0 differences. Effect (host counts): `TriangleCollide` calls -51%, leaf triangles visited -16%.

### D-140 Animation, GPU skinning, the animation view and the shared logo (M4 step 4.2)
**Accepted 2026-12-03 (owner)** after the console test (result at the end); proposed by the M4 step 4.2 worker 2026-12-03. Before bake and test: syntax-checked with host clang against Vita headers and vitaGL sources; rules host-tested (`tests/test_anim.py`: real `engine/anim` C++ built with the host compiler, run on the real `mental.b3d` entry, compared with single-precision twin `tests/anim_port.py` and double-precision `tests/skin_pose.py`); new shader **never compiled** (owner's Shader Baker does it: one bake round, item 10). Applies D-012, D-015, D-101, D-116, D-126, D-127, D-130, D-133 to D-139 and layering rule 8. Choices the docs left open are below; owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#animation-and-skinned-drawing-m4-step-42-d-140-accepted), [ASSETS.md](ASSETS.md#skinned-mesh-m2-step-5).

**Animation (`engine/anim`, simulation thread, plain C++, built with `-ffp-contract=off`)**
1. **Ported** (Blitz file:line). `LoadAnimMesh` leaves the animator in `animate(1, 0, 0, 0)` (`bbblitz3d.cpp:562-572`, `animator.cpp:156-177`): `_time` 0, pose at 0, mode 0: **nothing advances by itself**. `SetAnimTime` (`bbblitz3d.cpp:1441-1448`, `animator.cpp:137-154`): `_time = fmod(time, frames)` (305), + `frames` if negative, so in `[0, 305)`; `AnimTime` (`bbblitz3d.cpp:1495-1499`) returns that float (-1 without animator). Keys, `Animation::getLinearValue` / `getSlerpValue` (`animation.cpp:22-48`): `next` = first key with frame > `(int)time`; before the first / after the last key, that key's value (no extrapolation; covers time 0 and all of [0, 1) here); else `delta = (time - curr.frame) / (next.frame - curr.frame)` (float time); position/scale `(next - curr) * delta + curr`; rotation `Quat::slerpTo` (`geom.h:221-232`: `d = dot`, `d < 0` negates the second and flips `d`, `d < 1 - 1e-6` uses `acosf` / `sinf`, else plain blend; not normalised), `setLocalRotation` normalises (`entity.cpp:145-148`). Local transform `entity.cpp:75-85`, world = parent * local (`entity.cpp:111-114`), bone = world(object) * inverseBind(object) (`meshmodel.cpp:239-247`; inverse bind stored by the converter from `meshmodel.cpp:198-209`). Not ported (never called, grep of the four `.bb` files): `Animate`, `ExtractAnimSeq`, `AddAnimSeq`, `LoadAnimSeq`, transitions, ping-pong, one-shot. `SetAnimTime` has no sequence argument (only sequence 0; Blitz's `seq > _seqs.size()` off-by-one cannot matter).
2. **AnimTime exact (D-126).** 32-bit float, Blitz order, `fmod` exact. `tests/test_anim.py` runs `Animate2` (the game's, item 13) for the seven `game.bb` call sites (walk 0-14 at `10 * 0.013`, `10 * 0.035`, `10 * 0.0166`; idle 205-299 at 0.08; 32-44 at 0.2; 206-250 at 0.05; 88-94 at 0.018), 600 ticks each and from other start times, real C++ vs Python twin **every tick bit for bit**; plus `SetAnimTime` edge cases (negative, 305, 610.25, -306.25, ±3e5). A new enemy's first tick is a quirk, not a bug (kept; ORIGINAL_BUGS "deliberate quirks"): time 0 is below the idle range start, so the first `Animate2` jumps to `quit` (299), the second to `start`.
3. **Bone matrices in entity space (DEVIATION(D-140), same result).** Blitz skins in world space, entity transform inside every bone matrix, re-skinning every vertex each frame. Here the node-tree root is identity (the game's `PositionEntity`, `RotateEntity`, `ScaleEntity` replace the root's transform, `game.bb:2019`, `4430-4436`), the palette holds `world(object) * inverseBind(object)` below it, the entity transform goes in the draw's model matrix like any model. Same product, one factor moved out: a moving enemy keeps its palette, only a time change rebuilds it. Rounding differs by about 1e-6 from Blitz's order (measured 1.7e-6 absolute vs the double reference over 15 times, 36 objects).
4. **When a pose is built; pools.** Lazily in `Scene::Publish`, only for a drawn skinned model whose time `SetAnimTime` changed since its last pose (an `Animate2` = two or three calls, one pose). Palette kept in the animator, copied into the snapshot (1,728 bytes = 36 objects x 12 floats). **16 animators** (`scene::kMaxAnimInstances` = `kMaxSkinned`, a snapshot's palettes): `CreateEnemy` has 71 call places; the largest event makes four at once (`game.bb:3677-3680`, `3752-3755`, `4086-4089`), others one or two; most enemies are created for `PlayerFloor = i` and freed when the player is below that floor or the event ends (read from the cases, not proven for each), so about 4 to 6 live (estimate, not measured: M5 counts). Overflow: `LoadAnimMesh` returns "no entity", counted by the caller. **Snapshot 115,976 -> 143,632 bytes (+27,656; x3 buffers = +82,968)**, `DrawItem` stays 216 bytes, `Scene` 551,976 -> 588,120 (+36,144; host `sizeof`). One shared `SkinModel` (105,108 bytes: nodes, objects, 1,905 keys of each kind).
5. **spider.x** (`LoadAnimMesh`, `game.bb:4428`): `Scene::LoadAnimMesh(mesh, nullptr)` makes a model without animator (Blitz makes none: `SetAnimTime` would be a runtime error; here it does nothing, `AnimTime` answers -1). Static hierarchy: the converted entry has the nodes (unnamed root, `Root`, `Spider_Armature`, `Spider`); `Mesh::nodeWorld` holds each node's transform below node 0 (the entity); surfaces drawn with `entity * nodeWorld[surface.node]`. Placed as `game.bb:4429-4436` (`PositionEntity`, `RotateEntity 0, 270, 0`, `ScaleEntity 0.001`, then `TranslateEntity 0.1, 0, 0` per tick) in the animation view. **No collider, no pick:** `EntityType` / `EntityPickMode` never set on it (`spider` occurs only at `game.bb:565, 623, 2391, 4426-4436`).
6. **Which entity collides.** `CreateEnemy` (`game.bb:2022-2025`) makes `enemy\collider` a separate `CreatePivot` with `EntityType hit_player`, `EntityRadius 0.2, 0.5`; `enemy\obj` (the model) never gets a type, so no mesh collider and no `collision::World` hook for skinned entities. `MeshGeometry` gives a skinned mesh the rest-pose box (`hasRestBox`), so `EntityInView(enemy\obj)` tests the as-loaded vertex box as Blitz (`bbblitz3d.cpp:1009-1019`, OB-012, HANDOVER pitfalls): logic on the rest box, **not** the posed model.
7. **Culling box (render only).** Blitz culls with the rest box (`meshmodel.cpp:213-217`), which the posed model leaves; the renderer uses a larger box (`Mesh::cullMin` / `cullMax`, D-126 presentation, `DEVIATION(D-140)`) from `anim::ComputeAnimatedBox` at load: rest box ∪ posed boxes at every **half** frame 0, 0.5 .. 304.5 (610 poses; pose box = union of the transformed corners of each object's own-vertex rest box, which contains weighted vertices too), + 0.05 model units per side. **mental.b3d (model units):** rest (-1.5019, 0.0130, -0.7179) to (1.5019, 9.5860, 0.8175); culling (-3.4851, -1.7170, -15.6495) to (4.3037, 20.3233, 13.9101); at entity scale 0.15, 0.52 to 3.05 world units in the worst direction. Whole frames are **not** enough (measured, `tests/skin_pose.py`, exact vertices): 305 whole frames reach y -0.562, x 4.081; half frames y -1.553; 0.1-frame steps (-3.4165, -1.6655, -15.4469) to (4.2601, 20.1917, 13.7483): the model swings out between keys. Half-frame box overshoots the 0.1-step vertices by at most 0.0064 on one side (smallest slack before the margin), so 0.05 holds with room; the test checks 223 further times against exact vertices. Load cost 610 poses, **2.3 ms on the host** (x86, measured; Vita estimate 30 to 60 ms, not measured).

**GPU skinning (`engine/render`)**
8. **`world_skinned`** = `world_skinned.vert` + `world_ffp.frag` (same fragment text: lighting, texture-stage and fog equations cannot differ from `world_ffp`, untouched). Attributes `position` 0 (3 floats), `uv0` 1, `boneIds` 2, `boneWeights` 3 (4 unsigned bytes each, **read normalised**, back to integers by `floor(x * 255 + 0.5)`, exact; no GXM integer-attribute conversion relied on). Branch-free `surface.cpp:127-148`: slot 0 empty (255) = object 0; slot 1 empty = that bone's matrix, weight 1 (not read); else sum over kept slots of `matrix * position * weight`; all four slots evaluated, empty ones weigh 0. mental.b3d uses only the one-bone case (rest for engine reuse). All `float`. Uniforms: `mvp`, `ambient`, `brushColor`, `uvU0`, `uvV0` as `world_ffp`; `boneRows` (`float4 [108]` = 36 objects x 3 rows, **mesh object 0 included**: 35 bones + 1); `tex0`, `stage0Mode`, `stage0Alpha`, `fogColor`, `fogParams`. **Vertex uniform limit:** vitaGL reports `GL_MAX_VERTEX_UNIFORM_VECTORS` = 128 (`third_party/vitaGL/source/get_info.c:682-684`; same file: 2048 components, 512 vectors at 477-479; inconsistent, neither a GPU measurement). Shader uses 116 (108 + mvp 4 + the four others). If refused, `baker.log` says so; cuts: drop object 0 (3 vectors) or pack bones as quaternion + translation.
9. **Vertex format and VRAM.** 28 bytes/vertex (position 12, uv 8, bone numbers 4, weights 4; the pack's own block, uploaded as stored, nothing new on the GPU). mental.b3d: 3,348 vertices = 93,744 bytes + 5,412 u16 triangles = 32,472 bytes of indices = **126,216 bytes of VRAM**, as in M3. Five enemy textures: existing 512 x 512 DXT1 entries (D-118). New RAM: shared skin model, 105,108 bytes; CPU copies of positions and indices of `mental.b3d` and `spider.x` (137 KiB together) freed after loading (unused: neither gets a collider).
10. **Bake round; what refuses before it.** `world_skinned` is in the program table (`shader_programs.h`), the baker's source list (`tools/graphics_probe/CMakeLists.txt`) and `tools/check_shaders.py`'s checks: until the owner's bake is committed, the game's `./build.sh` stops with `[shaders] world_skinned: is in the program table but not in manifest.json: never baked` (D-015, D-133), so no package without the shader. Baked programs stay valid (sources unchanged). `tests/test_shaders.py` allows exactly that one missing (`PENDING_BAKE`); **the maintainer empties that tuple when the bake is committed.** Owner's steps: in the pull request.
11. **A hierarchy gets no CPU copies and no collider** (`BuildCollider` still refuses `loadKind` 1): see item 9.

**The shared logo (the owner's approval of 2026-12-03; DEVIATION(D-123))**
12. Converter blacks out `GFX/scp.jpg`'s "Creating stairwell . . ." line with `scpdone.jpg`'s rectangle (`textures.PROMPT_COVERS`, 56, 344, 584, 416: every inked pixel of both labels, both languages, tested); texture converter version 3 -> 4, pipeline 6 -> 7. Without labels both pictures are one logo (tagline English in the RU overlay too): **one image ships, `gfx/scp.jpg.img`, from the English file, in `game.pak`**; RU `scp.jpg` and both `scpdone.jpg` dropped (`en.pak`, `ru.pak` -2 entries each, `game.pak` +1: 229 entries; VPK about 0.45 MiB smaller). Chosen as largest of the four (45,097 bytes vs 33,651, 27,295, 30,736: least JPEG noise) and shown first. Russian players see the English logo, which differs from the RU one by noise only (max 16 levels, 47.7 dB, `tests/logo_report.py`); owner accepted the noise. Labels: string-table strings, HUD font, active language, at the old label's place: `loading.creating` = "Creating stairwell . . ." and, **read from the RU overlay's picture**, "Генерация лестницы ..." (a space, then three dots); the loading screen loads logo, HUD font and table itself before the resource set (`LoadGameTexture`, `LoadGameFont`); done-screen prompt unchanged (`prompt.continue`). Both centred at y = 380 of the 640 x 480 picture (`GraphicsHeight() / 2 + 140`; old EN label centred near (327, 381), RU near (318, 383), prompt at 380). `TestLogoCheck` (`tests/test_signs.py`) now keeps the facts behind the choice and checks exactly one logo ships.

**Debug view and the game's `Animate2`**
13. `src/game/animate2.h`: `game::Animate2(host, entity, curr, start, quit, speed)` (`game.bb:2186-2190`), template over anything with `SetAnimTime` and `AnimTime` (`scene::Scene` has both), 32-bit float, `start` / `quit` converted to float for the compares. Game code, so in `game/`; M5 calls it from `UpdateEnemies` with the arguments of `game.bb:1968-1971`. `DO_ANIMATION` flag (`game.bb:37`, 3061-3616) is M5's.
14. `debug/anim_view.{h,cpp}` in `render_test` via **L + Triangle** (free before: L + Select = 2D page, R + Select = sign view, R + Triangle = WALK; plain Triangle with L held was "start view", now the combination is checked first). Eight enemies in two rows on floor 0 (floor y -2.0 in map0, measured; model origin 0.1 above, as `UpdateEnemies`), scale 0.15: one per call site plus a second idle one, one frozen at `SetAnimTime 0` (`game.bb:4760`); textures spread over `CreateEnemy`'s five; spider as `game.bb:4428-4436`. Buttons in `anim_view.h` and the overlay. Log: one `ANIM_VIEW:` line per change; every second `ANIM_VIEW: stats instances_drawn= bones_uploaded= skin_us_avg_per_tick= skin_us_max_tick= poses_per_s= frame_ms_avg= ...`.

*Owner (asked at proposal): confirm the 16 animators, the 0.05 culling margin (and that the larger box is wanted), the English logo for both languages and the Russian label text; look at the spider's mirror (ORIGINAL_BUGS, "not logged") on the PC while comparing.*

**Bake and hardware result (2026-12-03, Vita Slim, owner):** first bake failed on `world_skinned` only: `row` is a Vita compiler keyword (`int row` in `SkinSlot`); `step(254.5f, ids)` picked the scalar overload (a real bug: the per-slot empty test). Fixed: local renamed `base`, `float4` edge, new host test rejecting compiler reserved words in shader sources (`tests/test_shaders.py`). Second bake passed every program (`world_skinned.bin` 1,758 bytes; the eight older binaries byte-identical), committed with the step (PR 36, replacing PR 32). Owner verified on the console by eye against the PC game: walk, idle and other cycles, scale, textures, frozen instance, spider, logo screens with text labels in EN and RU. `boot.log`: `SHADER: world_skinned ok`, `SHADERS: OK`, `ANIM_VIEW: ready instances=8 spider=1 animators=8 (pool 16)`, no `FAIL`, 59.9 fps; skinning on the simulation thread about 0.91 ms per tick for 7 animating instances (420 poses/s, about 115 us per pose; measured): candidate for the final optimisation pass.
### D-141 Engine audio on SoLoud: commands, threads, channels and the 3D model (M4 step 4.3)
**Accepted 2026-12-03 (owner)** after the console test (below). Proposed 2026-12-03 by the M4 step 4.3 worker. Pre-build checks: host clang syntax check against hand-written SoLoud declarations (`tests/syntax_stubs/`; package headers not in repo; stub signatures = package's pinned version, checked by maintainer); rules tested on host via Python twin (`tests/test_audio_engine.py`, `tests/audio_engine_port.py`); nothing heard. Maintainer's post-review checks of SoLoud calls and 3D model (items 6, 10, result): facts used as given. Applies D-012, D-015, D-102, D-116, D-126, D-128, layering rule 8. Module, threads: [ARCHITECTURE.md](ARCHITECTURE.md#engine-audio-m4-step-43-d-141-accepted); Blitz-to-SoLoud mapping: [STACK.md](STACK.md#audio--soloud). Worker's choices where docs were open:
1. **Ported and refused.** Ported (Blitz rule + source line at each place): `LoadSound`, `Load3DSound` (`bbaudio.cpp:13-25, 105-109`, `gxaudio.cpp:215-225`), `SoundVolume` (`bbaudio.cpp:45-49`, `gxsound.cpp:41-44`), `LoopSound` (`bbaudio.cpp:33-37`, `gxsound.cpp:32-34`), `PlaySound` (`bbaudio.cpp:57-61`, `gxsound.cpp:22-25`, `gxaudio.cpp:194-198`), `EmitSound` (`bbblitz3d.cpp:1331-1337`, `object.cpp:143-162`, `gxaudio.cpp:200-207`), `StopChannel`, `ChannelPlaying`, `ChannelVolume` (`bbaudio.cpp:71-74, 91-94, 101-103`, `gxaudio.cpp:15-35`), `CreateListener` (`bbblitz3d.cpp:1322-1329`, `listener.cpp:7-34`). Refused, never called in `game.bb`, `server.bb`, `dreamfilter.bb` (grep): `FreeSound`, `SoundPitch`, `SoundPan`, `ChannelPitch`, `ChannelPan`, `PauseChannel`, `ResumeChannel`, `PlayMusic`, `PlayCDTrack` (plan's module row listed `ChannelPan`, `ChannelPitch`; wait for a game call). `blitz3d/emitter.cpp`: dead code (`Emitter` never instantiated; entities use `Object::emitSound`), not ported; its `if( chan=channels[k] )` would return the wrong channel.
2. **Sources and memory.** `pcm`: int16, own `SoLoud::AudioSource` (plan 12.2; S-4 spike proved custom sources). Ogg: compressed in RAM, `WavStream::loadMem` (decoded on mixer thread, no file access in audio callback). **Differs from the step's brief (SoLoud `File` reading the pack):** plan 12.2 and section 14 say "compressed in RAM (`WavStream` from memory)", Ogg total 20.7 MiB, file-backed stream would read SD inside the mixer callback. Owner option: `File` over the pack (about 20 MiB less RAM, an `sceIoRead` on the mixer thread per refill).
   - **Measured (built packs):** English 112 sounds, `pcm` 11.69 MiB (49) + Ogg 20.66 MiB (63) = **32.35 MiB** RAM; Russian 34.05 MiB. Sound table about 30 KiB, command ring 26 KiB, channel records about 16 KiB.
   - **Estimated:** loading about 2.9 s at D-134's 11.8 MB/s + about 0.1 s for 63 Ogg headers; a playing Ogg voice's decoder roughly 50-150 KiB (stb_vorbis state + SoLoud stream buffer), a handful of streams < 1 MiB.
   - Stereo Ogg via `Load3DSound` (11 English, 13 with Russian files) mixed to mono while playing: instance class averages the planes (D-128 owner decision (a)); mono unchanged. Set loaded once, loading screen, before first frame; nothing loaded in play (plan 14).
3. **Channel table and mirror (same-tick `ChannelPlaying`).** Sim thread owns 256 channel records. `PlaySound` takes a free slot, gives it a serial, marks it live **before** queuing: playing in the same tick. Audio thread writes ended (finished or stopped) channels' serials into an atomic mirror; sim thread deems a channel over when the mirror holds its serial or it stopped it itself. Serial written only after that channel's Play was applied (end mark always true); slot reused only when sim thread knows the channel is over, any Stop queued before the new Play. `tests/test_audio_engine.py`: 40 random two-thread interleavings against these invariants. End noticed within 16 ms (audio thread polls every 16 ms); Blitz asks FMOD at once; no gameplay timer depends on sub-tick difference (tick 16.7 ms).
4. **Handles.** `ChannelId`: positive int, 23 bits serial + 8 bits slot; serials not reused for 8,388,607 channels. Blitz: `gxChannel` pool of 4096 reused round robin (`gxaudio.cpp:146-171`), so a long-held handle could name a newer sound; here stale stays stale: `ChannelPlaying` false, `StopChannel`/`ChannelVolume` no-ops, counted (`staleCalls`). `0` (failed load, `PlaySound(0)`, `game.bb:539`) as in Blitz. All 256 slots live: `PlaySound` returns 0, like FMOD with no free channel (`gxaudio.cpp:197`); counted (`noSlot`).
5. **Command queue.** Lock-free SPSC ring, 512 commands x 52 bytes (26 KiB), published once per tick by `Engine::EndTick()`; audio thread applies whole ticks (listener, sources from one tick). Control commands (Play, Stop, Volume, LoopSound, Options) refused only when full: counted overflow, reported (`PlaySound` returns 0). Per-tick position updates (emitter, listener) refused first, at < 128 free slots, counted (`positionsDropped`): cannot starve a Play/Stop. High-water, overflows, drops: sound page + log every second. Tick ≤ about 3 + emitters commands; ring > 6 busy ticks.
6. **3D model** (owner's ear decides; `model3d.h`, tested at sample distances). SoLoud's 3D (`play3d`, listener params, pan law) **not** used: engine computes gains, sets per-voice `setVolume`, `setPanAbsolute`; model = FMOD's as far as documented, host-testable. FMOD 3 not in repo; "FMOD 3.75 API reference" (read by maintainer, quoted as given): `Load3DSound` (`FSOUND_NORMAL | FSOUND_FORCEMONO`, no `FSOUND_HW3D`) = **software 3D**, `LoadSound` (`FSOUND_2D`) = software 2D. Ported as Blitz fixes it: listener pose from listener entity's world matrix; defaults rolloff 1, doppler 1, distance 1; no `FSOUND_Sample_SetMinMaxDistance` call anywhere. Rest:
   - **A1** min distance 1.0, max 1e9 (documented defaults). Confirmed.
   - **A2** full volume inside min, `min / distance` beyond ("volume drops off at mindistance / distance"), constant beyond max. Confirmed for rolloff 1. Engine: `min / (min + rolloff x (d - min))` (that law at rolloff 1); **general rolloff formula undocumented** (game passes 1).
   - **A3** **constant power** pan in FMOD's software engine ("middle: 71% to left, 71% to right ... FMOD uses constant power panning", `FSOUND_SetPan`; added in revision 3.6): `left = cos((s + 1) pi / 4)`, `right = sin((s + 1) pi / 4)`, `s` in -1..1, centre 0.7071 per side (-3 dB). `s` from a 3D direction **undocumented**: engine uses lateral component of direction to source (`right = up x forward`; Blitz, Direct3D left handed), front/back mirrored, no front/back cue: the remaining ear-test assumption. (Was a linear "balance" law; replaced after maintainer's reference check.)
   - **A4** distance factor = units per metre (default 1); min/max in user units, so factor 1 changes nothing. Engine divides distance by it; game passes 1.
   - **A5** FMOD **does** apply doppler to software 3D (default factor 1, 340 m/s, velocities in units **per second**). Blitz passes velocity per `UpdateWorld` (elapsed 1.0, `object.cpp:75-78`), read as per second: 1 unit per tick = 1/340 = 0.3 % (5 cents), tiny. Off here (option accepted, ignored); would also put SoLoud's resampler on every moving voice.
   - **A6** undocumented for software samples. Only documented: `FSOUND_HW3D` sample started with `FSOUND_PlaySound` gets the **listener's** position and velocity; if so for software, a `Load3DSound` sound started with `PlaySound` would sit at the listener (full volume, centred). Port keeps the other reading, **world origin** (0, 0, 0), attenuated by listener's distance to it (`kPlain3dAtOrigin` in `audio.cpp`; false = at listener). Matters at `game.bb:4165, 4863, 4869` (`AmbientSFX(1)`, `(17)`, `(18)`) and `4872` (`loudstepsound`; D-128 counted only this one). M5's ear test decides. Logged as OB-014.
   - **A7** `FSOUND_SetVolume` 0 (silent) to 255 (full), linear. Confirmed. Engine truncates `volume x 255.0f` toward zero (float into int param, `gxaudio.cpp:25`, `gxsound.cpp:43`), clamps 0..255 (`game.bb:3373` passes `25.0 / (dist x dist)`, > 1 near the enemy). Volume-0 channel still playing **undocumented** (inferred from revision notes); engine keeps it advancing (`setInaudibleBehavior(true, false)`; `game.bb:713, 4057`).
   - **A8** undocumented (`FSOUND_Sample_SetMode` on a playing channel): `LoopSound` sets the sample's loop mode; engine also loops its playing channels. `game.bb` always calls it right before `PlaySound`. No un-loop (`bbaudio.cpp`).
   - **A9** confirmed (revision history): samples default to `FSOUND_STEREOPAN`, full volume both speakers in 2D. Plain 2D = 1.0 per channel, 3 dB louder at centre than 3D straight ahead (0.7071 per channel); documented.
   - `FSOUND_FORCEMONO`: "forcing stereo streams and samples to be mono" (loading behaviour); **down-mix (average or sum) undocumented**: converter and engine use (L + R) / 2.
   - 2D-loaded sound given to `EmitSound`: unpositioned (D-128 owner decision).
7. **Pause, LiveArea, sleep.** `Engine::SetSystemPaused` pauses every voice (not the silent keep-alive voice measuring the mixer); `main.cpp` lifecycle calls it on every pause reason (`system-suspend`, `app-deactivated`, `system-ui`) and at resume start before clocks are applied, releasing it when ticking restarts; voices resume in place; voices started while paused start paused. `Engine::SetGamePaused`: same for the game's pause screen (M5 decides when); `SetMasterVolume` for settings (M6). **sceAudio across suspend** (maintainer read the pinned commit's SoLoud Vita backend): one port (`sceAudioOutOpenPort`, BGM, 1024 frames, 44100 Hz, stereo, ping-pong int16 buffers), default-affinity thread, nothing on suspend/resume; so app-side pause + keep-alive pinning is all, nothing re-initialised (D-015). Real sleep untested at proposal: page logs mixer callback counter and longest gap every second (dead mixer = counter stops or gap never closes).
8. **Emitters and listener** keep Blitz's rhythm: emitted channel position refreshed by `SoundScene::RenderWorld` (where the game calls `RenderWorld`, once per rendered frame, plan 5's framelimit-30 rhythm; `object.cpp:87-88, 155-162`, `world.cpp:546-557`) for visible entities only, and by `EntityFreed` just before `FreeEntity` (`object.cpp:22-26`); listener at end of `RenderWorld` (`world.cpp:589-596`), origin pose until then (`listener.cpp:11`). 128 (entity, channel) pairs tracked; finished ones dropped at next update; overflow keeps playing where it started (`untracked`). Second listener refused (Blitz stops in debug mode); `~Listener`'s pose as written (up (0, 1, 1), `listener.cpp:21`).
9. **Threads, debug chord.** Control thread on core 2 (sim thread priority, 128 KiB stack): polls for a published tick every 4 ms, applies it, recomputes positioned channels' gains, reaps finished voices every 16 ms, applies pause and master volume. SoLoud mixer thread moved to core 2 after its first callback (S-4's method), found via the keep-alive voice, whose callbacks also give callback count, longest gap, late callbacks (SoLoud reports no mixer CPU; none shown). **Audio thread allocates:** SoLoud makes one voice instance per play on the control thread (about 100 bytes per `pcm` voice; Ogg also opens its decoder); nothing on the sim thread. Sound page: **L + R + Square**; taken: L + Select (2D page), R + Select (sign view), R + Triangle (WALK), L + Triangle (step 4.2 animation view), Up (fly-through), Start (profile), Select (HUD). Sound page chord read first, consumes its buttons; others off while open.
10. **Build.** `soloud`, `SceAudio_stub` from the VitaSDK package per STACK.md (nothing vendored or installed); `mixer_soloud.cpp` with `-fno-rtti` like the probe (package has no exceptions, RTTI). Package = upstream SoLoud at pinned `7b6cb71` (SOLOUD_VERSION 111, no source patches); maintainer checked every `mixer_soloud.cpp` call against it (before the first build). Code follows:
    - `getBackendString()` NULL on Vita (guarded); backend reports buffer 2048 (frames x channels), log says 1024 frames.
    - `play()` returns error code 7, not 0, when no voice free: a handle failing `isValidVoiceHandle` = failure.
    - `getAudio`, `hasEnded`, instance destructors run under SoLoud's non-recursive audio mutex: no custom `getAudio` calls SoLoud (keep-alive voice calls only platform layer: clock, thread id).
    - Mixer always asks 512 samples per `getAudio`, all written; `setGlobalVolume` not mutex protected (benign float race); `setMaxActiveVoiceCount` accepts 1..1023.
    - **Shutdown:** `deinit()` first (stops voices, ends mixer thread: nothing mixes a source), then sources destroyed while the Soloud object exists (`AudioSource` destructor calls stop on it; `Impl` declares `soloud` before `sources`, so it outlives them).
    - Mono-down-mix stream class derives `WavStreamInstance` (public constructor, virtual `getAudio` called as base). `setInaudibleBehavior(true, false)` on every source (A7).
Max 32 voices mixed (plan 12.2: up from SoLoud's 16); sound page shows the count the game reaches.

**Review, build and hardware result (2026-12-03, Vita Slim, owner):**
- Pre-test, with owner's permission, maintainer checked every SoLoud call against pinned upstream 7b6cb71 (SOLOUD_VERSION 111: all signatures match, old `getAudio(float *, unsigned)` API) and 3D assumptions against FMOD 3.75 API reference (A1, A2, A7, A9 confirmed; A3 changed to constant-power pan; A6, A8, 3D pan curve undocumented).
- First build failed at link (`pthread` before `soloud` in `target_link_libraries`); fixed: `soloud SceAudio_stub pthread SceKernelThreadMgr_stub m`; plus one `-Wformat-truncation` warning (debug page).
- Owner verified by ear on console: loudness vs PC game, circling 3D emitter, loops, music fade, game pause call, silence on PS button, sleep with clean resume, both profiles.
- `boot.log`: `AUDIO: SoLoud 111`, `bank sounds=112 ... read=2971 ms total=4226 ms` (measured: all sounds add about 4.2 s to loading), mixer `pinned_to_core2=1`, `overflows=0` in every sample, no `FAIL`.
- One debug-page-only bug (Circle stopped only the newest copy of a multiply-played sound; engine `StopChannel` correct): fixed in a separate small PR.

### D-142 The run: generation, the main loop, the player, the input layer and the event files (M5 step 5.1)
**Accepted 2026-12-03 (owner)** after two console runs (below). Proposed 2026-12-03 by the M5 worker. Pre-console checks: C++ host-clang syntax check against Vita headers, vitaGL sources, SoLoud stubs; host proofs: generation vs original text (`tests/test_generation.py`, 254 seeds x 3 sections, bit-identical), player loop vs a game.bb transcription (`tests/test_player_loop.py`, thousands of ticks, every call and Rand), stick maths (`tests/test_stick.py`), dispatcher vs `game.bb` (`tests/test_update_floors.py`). Applies D-010, D-012, D-015, D-104, D-105, D-108, D-116, D-117, D-119, D-123, D-126, D-127, D-135 to D-141. Owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#the-run-the-generation-and-the-main-loop-m5-step-51-d-142-accepted).

**1. Facts the compiler settles (corrections to the plan and the porting guide)**
- `For n = 1 To Rand(4)` re-evaluates its bound **before every pass** (`reference/blitz3d/compiler/stmtnode.cpp:329-355`): a floor sign above 70 draws `Rand(4)`, char, `Rand(4)`, char, ... (game.bb:2093).
- Sibling operands **not** left to right: `compiler/codegen_x86/tile.cpp:92-135` runs the right child first when its register need is larger; `exprnode.cpp:83-110` chains call arguments rightwards. Draw orders: `CreateGlimpse(...)` (2177) z, texture, x; ambient `PositionEntity(SoundEmitter, ...)` (1229) y, z, x; `TurnEntity camera, Rnd, Rnd, Rnd` (nine sites) yaw, roll, pitch; the `Or` at 2091 stays left to right. Assumes the `.exe` was built without Blitz3D's debug option.
- `StartX = 7.5`, `EndX = 0.5` in `CreateGlimpses`, `UpdateFloors`: undeclared, so Int: 8 and 0.
- Method: `tests/bb_interp.py`, a small Blitz BASIC interpreter written from the compiler sources (incl. x86 tile model for operand order), runs the original generation functions; the C++ port is compared to it. Validated against an independent hand transcription, not a running Blitz3D (none here): both beliefs rest on the compiler sources. **Open for the owner:** PC maps for one known seed (debug `SeedRnd` build) would settle the evaluation-order model; until then, the source's reading.
- Line numbers: `Or` at 2091, `For` at 2093 (earlier docs: 2090, 2092).

**2. Host, boot.** Boots into the run (upper sector, floor 1, `MilliSecs()` seed, logged). `debug/render_test` stays host (renderer, exchange, statistics, debug views); **L + R + Triangle** toggles run / old test scene (all M3/M4 views, chords unchanged). If the run cannot start (a `GAME: FAIL` line says why): test scene, a debug convenience of this phase, not a product fallback. One renderer, two scenes, one snapshot exchange.

**3. Seeds, sections.** `SeedRnd MilliSecs()` → `Run::MilliSecs()`: ms since boot, like Windows `timeGetTime`. Debug chords force a seed (presets 1, 2, 3, 12345, 87087, 20261203, or random) and start section (upper, lower, second); menu with locked sections is M6. Intro (pictures, voice, 729-801) is step 5.4: runs start as with `skipintro` on; match lights up as original (first 150 ticks, `IntroLight`).

**4. Main loop** = game.bb:852-1865 in order (ARCHITECTURE "Per tick"). Snapshot published at `RenderWorld`'s place (after `UpdateWorld`, blur), before `MouseLook` and camera follow, as the original renders before them. `UpdateWorld` + snapshot every Nth tick (`updateWorldEveryNthTick`, D-108 profile: 1 at 60 fps, 2 at 30 fps); simulation, audio, `EndTick` every tick. `elapsedloops` = run's tick counter (original resets it each wall-time second; only shifts parity).

**5. Input layer** (corrected after the first console run, see "Console findings"). `platform/stick.h` alone reads stick bytes, both sticks, **fixed, not configurable**: inner dead zone **0.12** of travel (radial), outer **0.05** (full output from 0.95), linear between; worker's choice (typical Vita drift a few percent); owner may change both (`constexpr`). Debug scenes' 0.2 dead zones removed.
**Movement-key press threshold 0.40** of dead-zoned magnitude (= 0.452 of raw travel; `kMovePressThreshold`), also fixed. Movement is digital (original reads keys); before, any deflection past 0.12 was a held key, so a stick resting at 0.12 to 0.3 (common drift) walked the player forward on the console. Now: half travel (0.458) and more counts, anything inside 0.45 of travel does not. Look stick keeps its analogue curve, no threshold. `tests/test_stick.py`: 0.13 .. 0.44 of travel in every direction no key; half, three quarters, full give it; eight sectors unchanged.

**6. Digital directions.** Left stick → W A S D in eight 45-degree sectors centred on axes and diagonals (within 22.5 degrees of an axis one key, diagonal two); D-pad too. Expressions at 1042, 1139 use the original's And / Or / Xor on these four booleans (arrow keys 0), so, as on PC, left + right cancel in the sprint test.

**7. Buttons.** Sprint L (L3 on PS TV), interact R or Cross (`MouseDown(1)`, read by events), pause Start, per D-105.

**8. Look.** Right stick = `MouseXSpeed` / `MouseYSpeed`: `16 * s * |s|` counts per tick (signed square: fine aim at centre, 16 at rim; at original sensitivity 0.75: 3.6 degrees per tick, 216 degrees a second at full deflection). Original's five-sample average, factors 0.3 and `Sensitivity`, pitch clamp +-70, `RotateEntity` calls (`MouseLook` in `player_loop.h`). Pointer re-centring (1913-1915) omitted (meaningless for a stick). `Sensitivity` starts 0.75; D-pad left/right in the pause screen exactly like `-` / `=` (steps 0.01, 0.05 extra after 100 passes, 0.1..10); **not saved** before M6 (settings). Invert-Y off. **Open for the owner** (at proposal): 16 and squaring are the worker's choice, judge by hand vs PC (owner kept them, below).

**9. Pause** (887-984). One loop pass per 20 ms (`Delay 20`), world frozen behind the 0.97 blur, `BlurTimer = 250` kept (blur fades after the pause as original), "Can't pause on this floor" for 150 ticks. `PAUSED` and prompts in HUD font; "Press ESC to continue" / "Press SPACEBAR to quit" = Start and enter-button prompts of D-123, D-138; "Press +/- to change mouse sensitivity" → `prompt.sensitivity` ("Press Left/Right to change look sensitivity", Russian too). Deviations:
- `DEVIATION(D-142)`: **quit needs the enter button pressed after the screen opened** (original: Space held); Cross is also interact, so a Cross held at Start would quit by accident.
- Quit sets `QUIT = False`; no main menu yet (M6): host starts the next run (placeholder).
- `DEVIATION(D-142)`: **voices pause during the pause screen** (`Engine::SetGamePaused`, per TODO "M5 hook-up"); original keeps playing them. One call to remove if the owner prefers the original.

**10. Audio hook-up.** `SoundScene::RenderWorld` where the game calls `RenderWorld` (every Nth tick); `Engine::EndTick` once per tick (also paused); `EntityFreed` before each `FreeEntity` of a possibly emitting entity; `SetGamePaused` from the pause loop; `SetSuspended` while the test scene is up. No SoLoud (boot logs why): every command answers 0, game silent.

**11. Generation, scene.** `generation.cpp` (plain C++) makes a `MapPlan`; `Run` builds door, label, floors in the original's creation order (collider; door, label; each floor then its sign; second area; floor 200; glimpses), so collision enumeration order (decides ties) is original. First area from `Firstfloor` (0, 49 or none); second area (140..170) and floor 200 always. Sign texts from the plan, D-138's Pretext glyph list. `DEVIATION(D-142)`: original leaks a new door and label cube per `CreateMap` (a restart); port frees the old pair on debug restart (identical cubes in place change nothing; entity pool finite).

**12. Globals** = one `GameState`, original names and types. `MouseHit1`, `MouseHit2` (bits 16, 32 of the `DirList` code) set only by the launcher's `Button()` in the original, 0 here; nothing in solo reads `DirList` (multiplayer). `Brightness` 80 (options.ini), `InvertMouse` false until settings (M6).

**13. Event files.** `update_floors.cpp` = dispatcher; per event `events/act_<name>.{h,cpp}` with empty `Act<Name>All` / `Act<Name>Player`, state struct in `GameState`; `FloorEnv` carries locals of 2891-2903 and 4386-4394 (`StartX`, `EndX` as Ints); handlers get `GameContext`. Steps 5.3, 5.4 touch only their own files (proposed split in ARCHITECTURE). `UpdateEnemies`, `UpdateGlimpses`, `Kill`: empty stubs for 5.2.

**14. Pools** (fixed): enemies 16, glimpse entries 93, objects 128, floors 256 slots (168 used), scene entities 1024 (at most about 435 live at start), `DirList` 60. No per-tick allocation; `StartRun` and loaders allocate (lookup string buffers).

**15. Debug tools** (RUN mode, Select held; player stands still): floor -1 / +1 (Up = up the stairs, Down = deeper), -10 / +10 (Left = up, Right = deeper) (`TeleportToFloor`), restart, next seed preset, next section, debug lines (seed, section, tick, floor, ACT name and FloorTimer of player's floor, position, stamina) on/off; L + R + Triangle: render test. All in `debug/render_test.h`.

**Owner's decisions of 2026-12-03 on D-142** (after the first console run; D-142 then stayed Proposed as a whole until accepted after the retest):
- **Pause-screen audio: silence, as built** (item 9): the owner's choice; `DEVIATION(D-142)` marker stays.
- **Dead zone and look speed kept as built** (items 5, 8). Movement press threshold (console findings) is separate, then still only proposed.
- **Pause blur build-up stays exactly as original for now** (item 9); owner wants it improved after the port (no build-up while paused): post-port item 4 in `docs/TODO.md` and plan §21 (lines `game.bb:887-934`, `891-892`, `1285-1302`); not built now.

**Console findings (first run on the Vita, 2026-12-03; owner: "I like it a lot")**
- Debug floor jump went the wrong way: now Select + Up = **up the stairs** (floor number -1), Select + Down = **deeper** (+1); Right +10, Left -10 were already right. HUD text, docs, header comment agree.
- Player walked forward by itself: fixed by the press threshold. Nothing else could hold forward: D-pad bits (checked), history `MoveForw` (rebuilt each tick from keys, `player_loop.h` Movement), Select chord. One real gap closed: a D-pad direction held with Select, Select released first, became a walking key until released; now off until released (`ApplyChordMask`, `game_input.h`, tested).
- Diagnostics: debug lines on (Select + Triangle) show `PAD L raw x,y dz x,y mag m  R raw x,y dz x,y moving 0|1`; `boot.log` gets one `INPUT:` line per run start and every 10 s: `INPUT: left raw=<x>,<y> right raw=<x>,<y> left_mag=<m> moving=<0|1>` (left_mag = dead-zoned magnitude), at start also `INPUT: pad sampling mode ANALOG set, status=<n>`.
- Pad set to analogue sampling before the first tick (`InitPad`, now with one blocking read so the first Peek sees real data); never-read stick = centred (128), not 0 (raw 0 = full up-left, -1.0): `ReadPad` starts all four at 128. Not then known whether this was the console cause. `INPUT:` near 128,128 at rest with `moving=0`: threshold enough; rest value far off centre: send the lines.

**What 5.1 is not (to read the console test right):** no enemies; no death screen (fatal fall sets `KillTimer`, screen blurs, player frozen until debug restart); no floor events (each floor a plain stairwell piece with its sign); glimpse sprites stay where made (should vanish when seen); no intro pictures; no menu.

**Expected on the console:** `GAME: run ready ...`, `GAME: run start section=upper seed=<n> (MilliSecs) floors=168 glimpses=<n> ...`, `GAME: acts ...` lines, `RENDER_TEST: stats mode=run ...` every second; black screen 70 ticks, light fades in over 80 (game.bb:870-885); walk, sprint with stamina fading out, head bob, fog breathing, match going out now and then, ambient sounds, section music.

**Hardware result (2026-12-03, Vita Slim, owner):** first run built, booted into the generated run, played well; the two findings above (the forward walk from the first frame). After the fixes above (incl. the press threshold 0.40) the owner verified the second run: no drift, all as intended. Owner's choices on items 5, 8, 9 above; everything else accepted as proposed. Not yet console-tested: 5.2-5.4 (enemies, death and restart, floor events, intro and endings); their call sites are stubs.
### D-143 Enemies, glimpses, death and restart (M5 step 5.2)
**Accepted 2026-12-04 (owner)** after the console test (below). Proposed 2026-12-03 by the M5 step 5.2 worker; at proposal not built or run on a Vita: host-clang syntax check (Vita headers, vitaGL sources, SoLoud stubs), logic proven on the host vs the ORIGINAL text (`tests/test_hunt_loop.py`, `tests/hunt_twin.py`, extended `tests/bb_interp.py`; scope: [ARCHITECTURE.md](ARCHITECTURE.md#enemies-glimpses-death-and-restart-m5-step-52-d-143-accepted)). Applies D-012, D-015, D-104, D-105, D-116, D-123, D-126, D-127, D-138 to D-142, layering (vitaGL only in `engine/render`, only `resources.cpp` reads a `render::Mesh`; SoLoud only in `engine/audio`; no `<psp2/...>` in `game/`). Owner may change any item.

**1. Enemy handles.** `CurrEnemy`, `EnemyMental`, `EnemyRedmist`, `EnemyClothwander` .. `4` = int handles of a `HandlePool<Enemy, 16>` (`game/entities.h`), -1 = Null. Replaces 5.1's `FixedList` (indices shifted on erase, breaking variables pointing into it). Blitz semantics (`bbruntime/basic.cpp`): creation order; deleted object skipped by `Each`, still held by its variables, equal to Null (`_bbObjCompare` compares `fields`); handle = never-reused serial; `Delete` of Null / dead does nothing. `EnemyOf(s, h)` = `If h <> Null`. Events use `CreateEnemy(g, ...)`, `EnemyOf`, `DeleteEnemy` (docs `game/enemies.h`).

**2. Pool size and failure.** 16, as 5.1 (16 scene animators, D-140 item 4). `tests/enemy_pool_report.py` on the original: never-freeing events (`CELL`, `CELL_2`, `TRICK1`, `TRICK2`, `BLUR`) leave ≤ 4 in the worst of 357 generated maps, largest event makes 6 (`ENDING_2`), two more events can run at once: **about 12 alive, estimated from the source, not measured** (global `CurrEnemy` can delete another event's enemy and orphan this one; three events delete every enemy). Full pool or animators: `CreateEnemy` answers Null, logs `GAME: FAIL CreateEnemy ...`, event continues with Null (must test `EnemyOf`). No fallback (D-015). If seen, grow the pool and `kMaxSkinned` together (snapshot size, D-140 item 4).

**3. `CreateEnemy` and the mesh.** `gfx/npc/mental.b3d.h` + skin model, found at start (`BuildGameResources`; missing fails the run, no placeholder). Original creation order: mesh, collider, sound emitter (collision enumeration order decides ties). `SetModelGeometry` with the rest-pose box so `EntityInView(enemy\obj, camera)` tests the PC game's box (HANDOVER pitfall); only the collider pivot has a collision type (`hit_player`, radii 0.2 / 0.5).

**4. `UpdateEnemies` / `UpdateGlimpses` facts** (proof-checked): no short-circuit `And` / `Or`, so `Rand(0,15)` is drawn for **every glimpse inside the floor window every tick**, `Rand(0,2)` for every vanishing glimpse, visible or not; `UpdateEnemies`' only draw is the step sound's `Rand(0,3)`; loops move the player's collider up/down by 1 per enemy (1960-1961, 1989-1990) via the engine's `MoveEntity`; Ints `oldX`, `oldZ`, `playerlastx`, `playerlastz` hold rounded values (**ORIGINAL-BUG OB-017**, as is); a new enemy's first `Animate2` jumps (D-140 quirk). No x86 operand-order decision (no site has two draws).

**5. Death screen = tick state.** Original blocks in `Kill` at KillTimer 241 (`While temp = False`: `Cls`, `RenderWorld`, `UpdateBlur(1.00)`, texts, `Flip`, `Delay 20`). Port: `GameState::DeathScreen`; `Run::Tick` runs only one pass per 20 ms (50/s, first at once, as the pause screen); the pass seeing Start runs `RestartGame`, and that tick finishes the iteration (as `Kill` returns). Frame published in `UpdateBlur` (D-142 item 4). `RunOverlay` draws at the original's positions (5489-5504): `YOU DIED` in Pretext, `prompt.restart` ("Press {start} to restart", D-138 item 11), `prompt.quit`. Grey = `PauseTimer` after the pass (one step ahead of its frame; invisible). **DEVIATION:** `KeyDown(57)` (`End`) = enter button, must have been up once since the screen opened (as D-142 item 9; Cross is also interact); sets `QUIT = False`, host starts the next run (placeholder until the M6 menu).

**6. `RestartGame`** = the original's list only (see ARCHITECTURE): free floors, enemies, glimpses, objects; reset listed Globals; new map and glimpses from the continuing RNG (no reseed, no extra `Rand`: proven by RNG state after `CreateMap` / `CreateGlimpses`, digest of `FloorActions` / `FloorTimer`); player per section, `PlayerFloor`, `MoveEntity 0, 0.1, 0`, `RotateEntity 0, -90, 0`; stop music, voice, chase channels. Player ends 0.2 lower than at first start (pre-run pivot -1.3 vs `ColliderDefaultY` -1.0). What it keeps, the port keeps. 5.1's debug restart (Select + Cross, `StartRun`) stays a NEW run (new seed, full reset); real restart = death (Select + Start kills).
**DEVIATIONS (no visible effect; entity pool is finite):** each enemy's sound emitter pivot is freed (original leaks it: `FreeEntity` of `collider`, `obj` only, in `RestartGame` and every event); old door and label cubes freed before `CreateMap` makes a new pair (D-142 item 11); `MapString` not accumulated across restarts (original appends forever, unread in solo). Index 210 of `FloorActions`: not reset by the original's loop (`0 To flooramount-1`), not written by `CreateMap`: same result.

**7. `Kill`'s multiplayer branch** (`PlayState = GAME_SERVER`, 5453-5478: respawn `Rnd(StartX, EndX)`, `LinePick` result kept at `PickedY + 0.5`, commented-out `ResetEntity`) ported as `Kill<true>`, proven with `PlayState` set, never instantiated (solo `PlayState = GAME_SOLO`, D-104). The task's respawn pick "as in the original" and the HANDOVER note's `PickedY + 0.5` belong to this dead branch, not `RestartGame`. Owner may drop it (~30 lines).

**8. `TeleportToFloor`**: 5.1's, now a template (`death_loop.h`) + wrapper; the debug floor jump uses the wrapper; proven over 52 floors incl. 200.

**9. Proof.** `tests/bb_interp.py` learned `For v.T = Each T`, `Delete` in the loop, deleted object = Null, field of a deleted object stops the program, field-access type from the field's declaration (`varnode.cpp:103-110`); five tests in `tests/test_bb_interp.py`. `tests/hunt_twin.py` runs the original over a model world; `tests/test_hunt_loop.py` runs the real C++ templates with a recording host on the same scripts, traces compared line by line: 12 tests, a few seconds. Not vacuous: short-circuited `Rand(0,2)` and float `KillTimer/2` both fail (by hand, once). Scripts from seeds in the test; nothing stored.

**10. Debug tools** (RUN mode, Select held; 5.1 chords unchanged): Select + L next enemy preset (mental 0.013, mental 0.035, mental 0.0, 173 0.0, 173 0.01, 173 0.035, eyekiller, clothwander, unknown, REMOVE ALL); Select + R spawn 2.5 units ahead at feet level (or remove all); Select + Start kill. **Spawner enemies kill on touch (Distance2 < 0.8 and KillTimer = 0 gives KillTimer = 1), checked after `UpdateFloors` / `UpdateGlimpses`: not original logic** (`UpdateEnemies` never kills; events do, e.g. `game.bb:4896`); debug aid so the owner sees kills before the events exist; goes when 5.3 and 5.4 are in. Debug lines: enemy count, preset, `killtimer`, `restarts`, first six enemies (handle, position, distance, speed, animation time, turning, SEES, `*` = `CurrEnemy`).

**10b. Console findings (owner's first run, via the maintainer).** No `GAME: FAIL`; `entities=` after restarts 340 + glimpses (no leak).
- (1) ~Half the spawned enemies fell through: spawner put the collider at `EntityY(collider) - 0.5`; player collider is 0.724 above the floor, so the enemy ellipsoid (y radius 0.5) started 0.276 inside it, where Blitz's sweep ignores the plane (`collision.cpp:205`). Fixed in the debug spawner only (`CreateEnemy`, `UpdateEnemies` are original): `LinePick` down from `FloorY + 0.5` (`FloorY = -1-(PlayerFloor-1)*2`, game.bb:2893), collider at `PickedY + 0.5 + 0.01` (CreateEnemy adds 0.2), on a miss `FloorY - 0.5` as events do; log names the height.
- (2) One unexplained ~2.8 s simulation stall (`late_ticks=4 dropped_ticks=167`, platform.log); restart path has nothing that costly (entity allocation scans 1024 slots, `FloorStack::Find` linear over 168 floors, one glyph list per floor; no file read or GPU wait on the simulation thread). Added `GAME: restart #n took <ms> ms (free, CreateMap, glimpses, scene)` and, per tick over 50 ms (20 lines per run), `GAME: slow tick <ms> ms at tick <n> (state: alive|dying|death screen|restart, enemies n)`. Unchanged: the original's three `EntityVisible` per enemy per tick (each a pick over all floors); caching = optimisation pass (D-126).

**11. Not done (5.3, 5.4).** No event handler filled, `src/game/events/` untouched. Ready: `CurrEnemy`, `EnemyMental`, ..., `DO_ANIMATION`, `CreateEnemy`, `DeleteEnemy`, `EnemyOf`, `CreateObject`, `TeleportToFloor`.

**Expected boot.log:** 5.1 lines (`GAME: run ready`, `GAME: run start ...`), then `GAME: debug enemy preset: ...`, `GAME: debug spawn <preset> at x y z (enemies n of 16)`, `GAME: debug: n enemies removed`, `GAME: debug kill ...`, `GAME: restart #1 (RestartGame, game.bb:5348) section=upper floors=168 glimpses=<n> entities=<n> player_floor=<n> started=<0|1>` + a `GAME: acts ...` line; on error only `GAME: FAIL CreateEnemy ...`. `entities=` after a restart = that of `GAME: run start` (owner's check). Test steps in the PR.

**Hardware result (2026-12-04, Vita Slim, owner):** merged untested 2026-12-03 at the owner's request; tested in the combined 5.3 + 5.4 build (PR 45): spawn and chase, kills, death screen and restart in each section, fall deaths, glimpses. 10b fixed before (restarts take about 6 ms). All pass; D-143 accepted.

### D-145 The set pieces, the endings and the intro: events as proven templates, blocking loops as sequences (M5 step 5.4)
**Accepted 2026-12-04 (owner)** after the console test (below). Proposed 2026-12-04 by the M5 step 5.4 worker; at proposal not built or run on a Vita: host-clang syntax check (as D-143), logic proven on the host vs the ORIGINAL text (`tests/test_events_54.py`, `tests/events_twin_54.py`; scope: [ARCHITECTURE.md](ARCHITECTURE.md#set-pieces-endings-and-intro-m5-step-54-d-145-accepted)). Applies D-012, D-015, D-104, D-105, D-106, D-116, D-123, D-126, D-127, D-137, D-138, D-140 to D-143, layering. Owner may change any item.

**1. Events = templates over a host (as 5.1, 5.2).** `ELEVATOR_START` (game.bb:2906-3001), `ELEVATOR` (5230-5301), `173_2` (3390-3435, 4612-4672), `BIGSTAIRSROOM` (3451-3500), `TRANSITION` (3590-3673), `ILLUSIONS` / `ILLUSIONS_2` (3674-3822), `ENDING` (3824-4081), `ENDING_2` (4082-4375) in `src/game/events/{elevator,room_events,ending}_loop.h`; `act_<name>.cpp` instantiates with `EventHost` (`events/event_host.h`: scene, audio, RNG, 5.1 / 5.2 enemy and object helpers). Each statement carries its `game.bb` line. No handler for `ELEVATOR_END`, `NOTHING` (rooms only, as original). Original Rand order: three-draw `TurnEntity` sites draw yaw, roll, pitch (PORTING_GUIDE 2b); proof compares every draw.

**2. Proof runs the WHOLE original `UpdateFloors`.** Blitz types a variable at its first use in a function; one copied Case would mistype `angle` (`angle# =` at 3033 makes every later `angle = ...` Float). The twin interprets game.bb:2885-5339 with every `Global`, `Const`, `Dim`, `Type` line of game.bb and solo server.bb; a test asserts the function's locals (undeclared name = silent new local). C++ side links the real `update_floors.cpp` (other 36 handlers empty), so item 3's resume hook is proven too.

**3. Blocking loops → sequences of passes.** Loops blocking in `UpdateFloors`: first ending's white-out (`For j = 0 To 30 : Cls : UpdateWorld : RenderWorld : Delay 20 : Next`, 4012-4017), second's credits (`While QUIT ... Delay 16 ... Wend`, 4294-4357, until `FloorTimer` 9260). Handler starts it (`ActEndingState::whiteout`, `ActEnding2State::credits`) and returns; `UpdateFloors` returns at once (`SequencePending`); `game::Run` runs the passes on the loop's clock, then `UpdateFloors(g, resumeFloor)` resumes at that floor (handler continues after the loop, `resume` set), later floors, part B, then `Run::Impl::AfterFloors`: same iteration, as the original. **Two 5.1-core hooks** (for the maintainer): `UpdateFloors(g, resumeFloor = -1)` (skip earlier floors; early return after a loop-starting case), `Run::Impl::Tick` (`AfterFloors` split out; sequence and intro checked at top). Dispatcher otherwise unchanged.

**4. Loop clock (`game/sequence_clock.h`).** Units 1/3 ms: tick 50, `Delay n` 3n, `Flip` one vblank (50). First pass at once, then the clock owes each pass's cost. White-out: 31 passes of 20 ms = 37 ticks. Credits: one pass per 16 ms (3761 passes, about 60 s) + 16.7 ms per flipping pass (120 passes of `FloorTimer` 5500-5619 about 33 ms: about 3.9 s). **Chosen, not measured:** original iterations also took render time, and Windows `Delay` granularity (15.6 ms) can double a short Delay; owner may change the constants. White-out passes **publish no frame** (no `Flip` in the loop: last flipped frame stays 0.62 s, then the white of the first frame after the loop); credits' world passes publish (their `Flip`s).

**5. Credits' `UpdateBlur(camera)` (OB-006, OB-041).** Blitz handles are never 0, port ids start at 0: `EntityHandle(e)` = `id + 1` (**DEVIATION**, keeps alpha >= 1). Per the source the history copy is taken after `Cls`, i.e. black; host draws an `UpdateBlur` after a `Cls` as a black cover of that alpha (`ScreenState::blackAlpha`, run overlay): first 120 credits passes are black, not frozen. **Reading not verified on a PC; owner compares at the end** (OB-041).

**6. Launcher `area` / `sector` = run `section`.** `GameState::section` (set by `StartRun`) is written by `TRANSITION` (3646, `sector = "Lower"`) and `ENDING` (4040, `area = "The Second"`), read by `RestartGame` (5402, 5410): death after the transition restarts in the lower sector, after the first ending in the second area, as original. `PutINIValue` (3647, 4041) → `PutProgress` (`game/progress.*`): in memory for the process, logged `GAME: progress sector=Lower` / `GAME: progress area=The Second`; no file (saving is M6).

**7. Textures.** Original leaks a `LoadTexture` per call; `EventHost::LoadTexture` shares one per file: `sign.jpg` (file texture with pack flags, not the sign canvas), `white.jpg`, `map\door.jpg`, and a dedicated 2 x 1-scaled `brickwall.jpg` (game.bb:2910-2911, 2966-2967), so restarts don't exhaust the scene's 64 texture slots (`GameResources::signButton`, `elevatorBrick`, two small additive hunks in `resources.*`).

**8. Done screen and intro (game.bb:742-801).** State machine (`intro_loop.h`, proven vs original: Delays 50, 30, 1500, 70, 80, 200, 30, images, both sounds, OB-013), `Run::BeginIntro(playIntro)` right after `StartRun`. Done screen always, waits for the enter button (edge, up once first: DEVIATION, as D-142 item 9); intro only if `playIntro` (host's `skipintro`, upper sector). No menu until M6: debug chord starts it. Pictures from packs (English from the set, Russian from `ru.pak` as the 2D test page, `LoadLanguageTexture`); **voice from the sound bank, English until M6's language switch**. Held-Cross skip (plan 15.5) needs M6 settings: not built. Match light (870-885): 5.1's `IntroLight`, unchanged.

**9. Credits end the run.** `QUIT = False` at `FloorTimer` 9260 (4352): iteration finishes, `Run::QuitRequested` set, host decides (debug: new run, as pause-screen quit; M6: menu).

**10. Null enemies: ONE policy with D-144 item 1 (combined build, PR 45).** 5.3 `Obj(s, h, handle, line)` → `h.NullObject(line)`, 5.4 `Ctx::Need(handle, where)` → `h.NullEnemy(where)`; both hosts log `GAME: event touched a deleted enemy at <where> (the original stops there; the statement is skipped)` once per place (deleted = Null: `s.enemies.Get(handle)` answers nullptr). Pre-merge 5.4 line `GAME: FAIL <where>: an enemy variable is Null` (≤ 12 lines) removed. Proof asserts it never happens.

**11. Debug tools** (RUN mode, Select held; all Select + L/R + face button, no D-pad): **L + Cross** next event preset (ELEVATOR_START, ELEVATOR, ELEVATOR_END, 173_2, BIGSTAIRSROOM, TRANSITION, ILLUSIONS, ILLUSIONS_2, ENDING, ENDING_2, NOTHING); **L + Circle** force it on the floor below (FloorActions / FloorTimer and neighbours as CreateMap writes them, room above replaced as `Select FloorActions(i+1)` builds it, then `TeleportToFloor`; fixed events use floors 50, 92 (+ 126), 127, 163); **L + Square / Triangle** first / second ending; **R + Cross** next milestone of the running event (sets FloorTimer, e.g. 3799 white-out, 5499 credits); **R + Circle** done screen + intro; **R + Square** picture language; **R + Triangle** skip running loop/intro. 5.1 face chords only without L / R; 5.2 shoulder chords (L preset, R spawn) act on **release** if nothing else was pressed (5.3's Select + R + Left / Right / Up count); combined build: 5.1 D-pad floor jumps only without L or R (Select + L + Up / Down unused: owner's PSVShell overlay key). Final table: `src/debug/render_test.h`. `FloorStack::RemoveFloor` leaves an empty slot (scene's glyph lists never move).

**12. Not done.** Skip's two Vita prompts (M6), Russian voice (M6), options saving (M6), removing 5.2's debug touch kills (events kill now: maintainer may drop `DebugTouchKills`), other events (5.3).

**Expected boot.log:** `GAME: run overlay pictures ok, Russian intro ok`; `GAME: debug event preset: ...`, `GAME: debug force <EVENT> on floor <f> (FloorActions .., FloorTimer .., room .. at floor ..)`, `GAME: debug advance <EVENT> on floor <f>: FloorTimer a -> b`; `GAME: sequence begins: white-out on floor 127 (the original's blocking loop of game.bb:4012-4017)`, `GAME: sequence over after 31 passes: ...`; `GAME: sequence begins: credits ...`, `GAME: the credits are over (QUIT = False, game.bb:4352)`; `GAME: intro begins: ...` / `GAME: intro over`; `GAME: progress sector=Lower (kept in memory, saving is M6)`; `GAME: progress area=The Second ...`; on error only `GAME: FAIL ...`. Test steps in the PR.

**Console findings 2 (owner, combined build, 2026-12-04; fixed in PR 45).**
- (A) **Force tool respects area, floor, section** (log had ILLUSIONS, ELEVATOR on floor 2, ENDING_2 in the first area). `EventFloorLegal` (`game/event_floors.cpp`; vs CreateMap over 12,000 maps: 0 differences, every floor used): ELEVATOR, 173_2 52..90; BIGSTAIRSROOM even 52..80; ILLUSIONS / ILLUSIONS_2 149, 151, 157, 159, 161; fixed events their own. Second-area events only in the second section, first-area only outside; else `GAME: debug force NAME refused: why`. First-area event above floor 50 sets section Lower (as 3646). A 5.4 event running elsewhere is ended first (`ACT_173_2 3394` in the log: force reset enemy variables it still read; impossible in normal play via CreateMap's floors, and 173_2 deletes its enemy once passed).
- (B) **ILLUSIONS slow ticks.** `tests/pick_cost_54.py` (host, real rooms): the log case's four wanderers fell through the first-area room (no ground at their second-area coordinates), the camera line crossing more floors each tick (9 candidate floors, 1,700 triangles per call at 52 below, 92 us host; console 4.1 ms per call = 13 floors: host-to-Vita ratio ~40 inferred, an ESTIMATE). Correct case (second area, floors above): 3 to 5 us host before the speed-up, 3 us after (about 1.5 ms per tick estimated for 12 calls, 2.3 ms before). D-139's exact rejection halves triangle tests.
- (C) **Elevator fall-through: our floor window, not the original.** Ride end sweeps the collider from -250.8 to y = -251.3 (`EntityType` resets it); with the floor colliding it rests at -251.276 (surface -252.0). That room's floor (125) was hidden by floor 92's window for the first ticks: fell 2 cm through the void, started inside the floor (sweep ignores it, collision.cpp:205), fell and died (host, real rooms: lands with floor shown, falls with it hidden). Fix: `FloorStack::Follow` shows the window around the collider's floor before every UpdateWorld; snapshot uses the collider's floor, not the tick-start one. Affects every teleport (also TeleportToFloor at 2020 of ENDING_2). Not run on a Vita.
- (D) **ENDING (first).** At 260 (3891) the original makes EnemyMental (0.008) and EnemyRedmist (173, speed 0; 0.1 when within 3.0 of the player, or out of view and on his level, with player x < 8); 300 to 3800 either kills within 0.8 (4063-4077). Survive by keeping the 173 in view and pressing buttons; after button 5 (3500) it can still kill until 3800: kills are original. Milestones: 260 monsters appear, 3500 button 5, 3799 tick before white-out, 4979, 5019; the two after 260 ensure monsters exist and the player can't be killed until the event ends (debug only).
- (E) **ENDING_2.** Forced in the first area it was not the original's state (A). Original post-escape chain is automatic: 300 at the door (0, FloorY-4, 14) starts 1000, counting to 2020, then TeleportToFloor(200), walk 2920..5500, credits. Milestones: 260 (both buttons), the escape (player put at the door, handler's own test fires), 2019, 2919, 5499 (credits), each via the steps the original needs (escape deletes monsters, teleport runs, walk's monsters made); player unkillable during them.

**Hardware result (2026-12-04, Vita Slim, owner):** combined 5.3 + 5.4 build (PR 45, head `bd49443`) after two rounds of console findings (force tool follows CreateMap's floors, parity, section; window around the collider before every `UpdateWorld`, the elevator fall-through was ours; exact pick rejection in `MeshCollider::Collide`, identical results, D-139, keeps ILLUSIONS cheap; ending milestones where the original's sequence lands). Owner verified every set piece, both endings with white-out and credits, the intro; D-145 accepted.

### D-144 The small floor events (M5 step 5.3)
**Accepted 2026-12-04 (owner)** after the console tests (below). Proposed 2026-12-04 by the M5 step 5.3 worker; at proposal not built or run on a Vita: host-clang syntax check (as D-143), logic proven on the host vs the ORIGINAL `UpdateFloors` (`tests/test_events_53.py`, `tests/events_twin_53.py`, `tests/events_harness_53.py`; scope: [ARCHITECTURE.md](ARCHITECTURE.md#the-small-floor-events-m5-step-53-d-144-accepted)). Applies D-012, D-015, D-105, D-106, D-123, D-126, D-127, D-128, D-135 to D-143, layering. Owner may change any item.

**1. Null or deleted enemy: skipped, logged once.** Shared globals (`CurrEnemy`, `EnemyRedmist`, ...) let a handler read a field of an enemy another event deleted or replaced; Blitz stops there. Port skips the statement (`Obj`, `event_common.h`); `small_events_host.cpp` logs `GAME: event touched a deleted enemy at game.bb:<line> (the original stops there; the statement is skipped)` once per source line. Full pool (`CreateEnemy` answers -1, D-143 item 2) ends here too. Not a fallback (nothing replaces the enemy). The line = a path where the PC game would crash; owner sends it. Proof: both sides stop on the same statement (354 of 1,584 injected states, 14 of 24 mixed maps).

**2. One implementation, proven.** Each event = template over state + host in its header (`Act<Name>AllT`, `Act<Name>PlayerT`); `.cpp` instantiates with `SmallEventsHost`, proof with a recording host vs the interpreter on the original. 5.1's 38 files are the only event sites; `update_floors.cpp`, `floor_env.*`, `event_state.h` untouched. Small additive hunks: `CMakeLists.txt` (two sources), `resources.{h,cpp}` (item 5), `run.{h,cpp}`, `run_hud.h`, `run_overlay.cpp`, `debug/render_test.{h,cpp}` (item 8).

**3. Settled by the interpreter** (corrections/confirmations of the docs): `TranslateEntity(collider, Rnd(-0.005,0.005) x3)` (4456, 4997) draws y, z, x like the nine `TurnEntity` sites (PORTING_GUIDE 2b); `Abs(...) < 0.05 And Rand(300) = 1` (CELL 4750, CELL_2 4793) draws `Rand(300)` every tick the enemy exists; `r = FloorTimer(PlayerFloor)/10.0` (LOCK 4848): `r` is an Int, nearest-even rounded; `StartX` / `EndX` are OB-015's Ints, moving every position written with them half a unit out; `Mod 150 < Rand(50)` (STEPS 4546) draws `Rand(50)` = `Rand(50,1)` every tick the player is within 6 of the end.

**4. Original bugs** (D-127, as is). Logged: **OB-020** (`ACT_MENTAL_TRAP` 3077: always-true chained comparison, scare sound has no distance test), **OB-021** (`ACT_WAIT` part A: two increments index the timer by `PlayerFloor`, not `i`). Marked at sites: OB-014 (three plain `PlaySound` of 3D sounds in `ACT_LOCK`, 4863-4872), OB-015 (Int `StartX` / `EndX`), OB-017 (Int `playerlastx` / `playerlastz` in `ACT_ATTENTION`, `ACT_MENTAL_TRAP`, `ACT_WAIT`). OB-012 (`EntityInView`, 4:3 logic frustum) applies to `ACT_BROKENROOM`, `ACT_MAZE`, `ACT_BEHIND`, `ACT_173`.

**5. Three loads → pack entries made at load:** `LoadAnimMesh("GFX\map\spider.x")` (`ACT_SPIDER`, no animator, D-140) → `GameResources::spiderMesh`; `LoadMesh("GFX\map\radio.x")` (`ACT_BROKENROOM`, collider for `EntityType Radio, hit_map`) → `radioMesh` / `radioGeometry`; `brick = LoadTexture("GFX\brickwall.jpg") : ScaleTexture brick,2.5,2` (`ACT_WAIT`) → `brickwallWait` (made once; original makes one per event run, same picture). Missing entry fails run start (D-015, no placeholder). Doors, walls, buttons: `CreateObject()` (128 slots, 5.1); enemies: `CreateEnemy` (D-143).

**6. Unset entity Globals.** `spider`, `Radio`, `door`, `wall` = `kNoEntity` (-1) in `GameState`, 0 in Blitz; the scene ignores both. Read only by events entered at play-impossible states (proof's injected states).

**7. `UpdateBlur(0.95)` in `ACT_LIGHT` (3126)**: called where the original does (inside `UpdateFloors`, before the loop's own `UpdateBlur` that tick); `Scene::UpdateBlur` keeps the last power and counts calls, so the later call decides the frame. Look here if the light going out (floor timer 100-340) differs from the PC game.

**8. Debug tools** (RUN mode, Select held): **Select + R + Left / Right** choose the event; **Select + R + Up** forces it on the floor below and goes there (`event_debug.cpp`: FloorActions / FloorTimer of PlayerFloor + 2 (+ 3 for the event's CreateMap parity, only in its area) as `CreateMap` writes them, room of PlayerFloor + 1 as `CreateMap` picks it for that event, landing floor's own event cleared, `TeleportToFloor(PlayerFloor + 1)`; floors rebuilt like a restart if the room changes). **Change to 5.2's chord:** with R held the D-pad doesn't jump floors; R alone (spawn) acts on release unless a D-pad key was pressed. Spawner touch kill (`Run::Impl::DebugTouchKills`, D-143 item 10) kept: 5.4's events not in yet. Events without fixed room (RADIO2..4, SPIDER, RANDOM_SOUND, FLASH, TURNAROUND, STEPS, BREATH, ROAR, PROCEED) keep the floor's own. Timers 1 (CreateMap: `Rand(150)` for RADIO2 / RADIO3, `Rand(1,3)` for FLASH). `LIGHT` takes `Map2` (CreateMap draws Map2, Map4 or Map13).

**9. Not done.** 5.4's Cases (ELEVATOR_START, ELEVATOR, 173_2, BIGSTAIRSROOM, TRANSITION, ILLUSIONS, ILLUSIONS_2, ENDING, ENDING_2), `ACT_DARKNESS` (multiplayer, never assigned). All 38 events complete: every part A and B ported.

**Console findings of 2026-12-04 (owner ran 37 of the 38 events; fixed in the same PR).**
- (a) Force respects CreateMap parity and area: SPIDER, UNKNOWN, BROKENROOM, GORIGHT, BLUR, HALLWAYTRAP even floors only; TRICK3 odd only; HALLWAYTRAP, TRICK3 second area only (else refused, logged); table checked vs 240 generated maps.
- (b) Chords moved to Select + R + Left / Right / Up (Select + L + D-pad is PSVShell's); 5.2's L chord unchanged; R-release rule as item 8.
- (c) `GAME: slow tick` now includes the tick's picks (EntityVisible and LinePick calls, time, box tests, candidates).
- (d) Host measurements, real rooms (`tests/pick_cost_53.py`; Vita not measured): a wrong-parity eyekiller has no ground (falls forever) but costs 5 us per EntityVisible, 1.5 us per UpdateWorld on the host, so picks and sweep don't explain the 51-57 ms ticks; every fixed-position Case enemy has ground on CreateMap's parity.
- (e) TRICK1 / TRICK2 can fire in the original on both parities but only within 0.11 of the spot: OB-022. TRICK3 reachable (tolerance 0.45) in the second area.
- (f) The two `GAME: event touched a deleted enemy` lines (3521 WAIT, 4525 UNKNOWN) came from forced events overwriting shared `CurrEnemy`; the skip carries `DEVIATION(D-144)`.
- (g) BLUR's `EmitSound` fires once per 26.6 s in normal play (host model `tests/test_blur_audio_53.py` on step 4.3's channel twin: a channel started in tick n reads playing in tick n+1); every-tick plays only after a failed voice, full ring or dead enemy. `GAME: slow tick audio:` logs plays, refusals, failed voices, voices, ring high-water. Logic unchanged.

**Expected boot.log:** 5.1 / 5.2 lines; `GAME: debug event to force: <NAME> (<n> of 38)`, `GAME: debug force <NAME>: <ACT>(<id>) FloorTimer(<f>) = <t>, room of floor <f-1> <old> -> <new> (floors rebuilt | same room), teleport to floor <f-1> (<ms> ms)`, `GAME: debug force <NAME> refused: ...` (no floor below); on error only `GAME: event touched a deleted enemy at game.bb:<line> ...`, `GAME: FAIL gfx/map/spider.x.h ...`.

**Hardware result (2026-12-04, Vita Slim, owner):** 37 of 38 events (TRAP is never assigned by CreateMap), retested in the combined 5.3 + 5.4 build (PR 45) after findings a, b, e (force follows parity and area, chords off PSVShell's Select + L + Up/Down, OB-022 for TRICK1/2's trigger): all pass; D-144 accepted.

### D-146 Developer tools stay in the game, hidden behind a debug menu (owner, 2026-12-04)
**Accepted 2026-12-04 (owner)**, decided and accepted at once; built in M6.
1. **Ship every dev/debug tool**, nothing stripped: M5 run tools (floor jump, seed, section, enemy spawner, event force and milestones for every event, endings, intro), render test, WALK mode, sign view, 2D page, sound page, GPU-skinning view with every enemy model and each of its textures (M4 step 4.2 animation view). Replaces the plan to strip them at release (plan §22 note, D-142 item 15).
2. **Fix the skinning view** (models inside walls): place each on the floor surface (pick down, as the M5 step 5.2 spawner) and clear of walls.
3. **Restore noclip**: free-flying camera in the real run (no collision, no gravity), toggled from the debug menu.
4. **Debug menu** replaces the chords and always-on debug text: one screen toggling overlays (HUD lines, stats, pick and audio counters, input values) and picking tools/modes (noclip, floor jump, event force, enemy spawner, test views). Must beat the current Select chords for convenience.
5. **Hidden by default**; normal players see nothing. **Four-button combination held together** enables debug mode (opens the menu); **two-button combination** disables and hides all. Buttons chosen in M6, shown to the owner; no collision with game controls (D-105), the system (PS button, PSVShell's Select + L + Up/Down and similar overlays) or each other. Debug state not saved by default (fresh launch hidden) unless the owner decides otherwise in M6.
6. **No effect when hidden**: no debug drawing, no logging beyond normal boot and error lines, logic untouched (D-126); tools act only in debug mode.

### D-147 CI, pinned VitaSDK and cloud builds (owner, 2026-12-04)
**Accepted by the owner on 2026-12-04** (asked for it in the maintainer chat; permission to download VitaSDK, rule 11).
- **One SDK pin** for every non-owner build: `tools/ci/install_vitasdk.py` unpacks `/usr/local/vitasdk` of the official
  `vitasdk/vitasdk` Docker Hub image (linux/amd64, pinned by manifest digest, every layer sha256-checked), stdlib only, no
  Docker needed. Pin on 2026-12-04: VitaSDK channel 2026.08, GCC 15.2.0, `sha256:1502c659…` (full digest in the script).
  Change the SDK only by changing that pin. The owner's WSL keeps its own `~/vitasdk`; a CI failure the owner cannot
  reproduce may be an SDK difference.
- **GitHub Actions** (`.github/workflows/build.yml`, ubuntu-24.04): on every pull request, every push to `main` and by hand (`workflow_dispatch`) runs `tools/ci/check.sh`:
  `reference/` checksums, tool tests, asset inventory, `./build.sh --clean`, fails on any warning from `src/`, `tools/`,
  `cmake/` (third-party warnings are ignored), lists the VPK. Uploads `game.vpk` and `game.elf` as artifact `game-vpk`
  (14 days). VitaSDK cached by the installer's hash.
- **Cloud sessions** (Claude Code, environment "Default"): setup script runs `tools/ci/cloud_setup.sh` (VitaSDK into
  `~/vitasdk`, ffmpeg / Pillow / cmake / ninja if missing, vitaGL submodule); hosts `registry-1.docker.io`,
  `auth.docker.io`, `production.cloudflare.docker.com` allowed. Workers and the maintainer **build before they open or merge
  a pull request**; "not built" is no longer acceptable for code changes.
- Measured 2026-12-04 in a cloud container (4 cores): SDK install 32 s, clean game build 2 min 19 s, VPK 43 MB, 0 project
  warnings; tool tests 618 OK (1 skipped) in 391 s.
- Not a second backend (D-015): the same toolchain and `build.sh`; nothing runs on a PC (D-110). Console tests by the
  owner stay the only runtime verification.

### D-148 M6 groundwork: storage, menu font, button symbols, touch, debug combos, gamma (owner, 2026-12-05)
**Accepted by the owner on 2026-12-05** (settled in the maintainer chat before M6 wave 1).
1. **Storage.** Settings and progress go through the system save data API, so they appear in the Vita's saved-data
   manager and its backups (plan §19 as written). D-014 and D-114, which kept settings in a file in
   `ux0:data/DAVG00087/`, were wrong and are corrected. `ux0:data/DAVG00087/` holds only logs and developer files; the
   M1 `options.ini` (`clock_profile`) is retired by step 6.2, the Mode setting replaces it. Write the layout field by
   field (little-endian, explicit offsets), never by copying the C structs of §19, whose fields are not aligned.
2. **Menu font: Liberation Mono** (already in the repository, SIL OFL 1.1, Latin and Cyrillic; D-103), baked at two
   sizes for the menus (plan §16). No other font is downloaded. A different final font may come with the owner's menu
   art later, as its own decision.
3. **Button symbols** for menus and prompts are generated the same way as D-137 option B (one colour, in the font atlas,
   Private Use Area code points after U+E000 Cross and U+E001 Circle): Triangle, Square, Start, Select, L, R and the
   D-pad (and the stick if a prompt needs it). No drawn art needed.
4. **Touch is built into the menu toolkit** (6.1) from the start (D-113): tap to select and confirm in menus and
   sub-menus. Every action also works with buttons alone, on a Vita without touching the screen and on PS TV. No touch
   in gameplay.
5. **Debug menu combinations** (D-146 item 5): the 6.3 worker proposes the four-button and two-button combinations;
   the owner picks them before 6.3 is merged.
6. **Display gamma slider in Settings now** (6.5): 0.8-1.6 in steps of 0.05 (plan §15.3), applied at once through
   `post_final` (D-137 item 9) and saved. The first-launch calibration screen stays post-port (TODO).
7. **Wave 3 details later:** the splash wording, the credits card and the menu placeholders are decided when step 6.6
   starts; the maintainer prompts the owner for them then (HANDOVER, TODO "Boot sequence").

### D-149 Save data: the system API, A/B slots, the writer thread and the damaged-save notice (M6 step 6.2)
**Accepted by the owner on 2026-12-05** after the Vita pass below (proposed by the M6 step 6.2 worker). Applies D-014, D-114, D-148 item 1 (owner), D-108, D-145, D-109, D-126.
Before the pass below nothing here had run on a Vita: the build passed (`tools/ci/check.sh`) and the layout, CRC and slot rules are proven on a host
against an independent Python encoder (`tests/test_save_data.py`); the system calls are written from the headers
(`psp2/apputil.h`, `message_dialog.h`) and are checked only by the owner's test (ARCHITECTURE "Save data"). Owner may change any item.
**Passed on the owner's Vita Slim 2026-12-05 (PR 55):** first launch silent, Battery saver kept across relaunch (333/222/111/111 verified=yes), one damaged slot falls back silently, both damaged -> defaults + one dialog, progress counters kept. Measured write time 160-400 ms per slot (`save.log` `us=`, writer thread, no tick stalls in play).
1. **Calls.** `sceAppUtilInit` once (shared with the enter-button read, `platform/app_util`); `sceAppUtilSaveDataSlotCreate`
   once per process (the "slot exists" status is fine) and `sceAppUtilSaveDataDataSave` for every write, with the slot's
   title ("SCP-087-B Extended Edition"), subtitle ("Settings and progress") and detail; the files are named relative to the
   save directory (`save_a.bin`, `save_b.bin`) and the mount point is "savedata0:"; reads use `sceIoOpen` on
   `savedata0:/...`. Every status is logged to `save.log`. **Unverified guesses** the headers cannot settle: that
   `savedata0:` is readable after `sceAppUtilInit` without a mount call, that a relative file path is right, and that the
   slot needs no icon file (the saved-data manager shows the game's icon and title from `param.sfo`; the slot's own icon
   is not set in this step). The write is read back and compared, so a wrong guess shows up as `verify FAILED` in the
   log, not as a silent loss.
2. **Layout.** 137 bytes: header 32 (magic `S087`, version 1, header size, payload size 105, sequence, CRC-32 of the payload
   (zlib), 12 reserved) + settings 41 + progress 64, little-endian, explicit offsets (ARCHITECTURE table). `sizeof` of the
   plan's C structs would be 108 (padding), the file's payload is 105: the plan's field list is unchanged. A file whose
   CRC is valid but whose values are out of range is sanitized, not rejected; a different version is treated as damaged
   (an upgrade function comes with the first version 2).
3. **Defaults** (a first launch, a damaged save): the shipped `options.ini` of the original (brightness 80, sensitivity 0.75,
   invert off, skip intro off; game.bb:46, 705, 949) and plan 15.3 (Performance, gamma 1.00, volumes 100, language Auto).
4. **A/B.** Write the slot that is not current, on success it becomes current; on failure nothing changes and the same
   slot is tried again (the current slot is never touched, so a power loss cannot leave two bad slots). Load takes the valid
   slot with the higher sequence; one valid slot is enough and says nothing to the player.
5. **Writer thread.** Commit never touches the disk: `core::Save().Commit()` copies the payload and wakes `save_writer`
   (user core 0); newer commits replace one that is still waiting. The simulation thread on core 1 never waits for a
   write. **Measured on the owner's Vita Slim (2026-12-05): 160-400 ms per slot write** (`save.log` prints `us=` for each), on the writer
   thread, no tick stalls in play (the proposal estimated tens of milliseconds for 137 bytes and the slot update). Quit waits for the last write (at most 2 s).
6. **Commit moments** (never per frame): `PutProgress` (the original's `PutINIValue`, game.bb:3647 sector Lower and 4041
   area The Second), the start of a run, a death screen, the end of the ENDING_2 credits (4352), the end of the intro,
   the debug scene's profile switch, quit. Step 6.5 commits when the player leaves Settings.
7. **Progress added to the original's two flags** (port only, no `.bb` line): `endingsSeen` bit 0 when `area = "The Second"`
   is stored (the first area's ending is over), bit 1 when the ENDING_2 credits end; `introSeen` when the intro played
   (not when it is skipped by the setting); `lastSection` and `runsStarted` at the start of a run (including the debug
   section cycle); `deaths` once per death screen; `deepestFloor` = the largest `PlayerFloor` the tick computed (it is
   kept in memory per tick and written with the next commit; the debug tools that teleport count).
8. **The notice.** No valid slot and at least one file present: one system message dialog (OK button) with the text
   `save.damaged` of `en.txt` / `ru.txt` (Russian when the system language is Russian, else English: the player's own
   language setting is unknown then), shown right after the renderer starts and before anything is loaded; the game
   goes on with the defaults and writes them at once (the damaged file is replaced, so the notice is not shown again). A first launch (both files missing) is silent and also writes the defaults at once, which creates the save data.
9. **`options.ini` is retired.** `clock_profile` is gone; the clock profile comes from `powerMode`. Until 6.5 adds the Mode
   row, Start in the debug scene (the existing D-108 switch) stores the new mode in the save.
10. **Developer marker** `ux0:data/DAVG00087/save_test.txt` (`a`, `b`, `ab`): the next launch overwrites those slots with
    garbage through the same API, then deletes the file. Developer files live there by D-014.

### D-150 The app flow and the menu toolkit (M6 step 6.1)
**Accepted by the owner on 2026-12-05** after the Vita pass (PR 56: boot to the main menu, buttons and touch, the test settings page with the Russian switch, Play -> loading -> intro -> run, pause/death/credits back to the menu, the language kept across a relaunch, PS button in every state). Proposed by the M6 step 6.1 worker; owner's notes on the test: the intro skip is step 6.5 and the Russian intro voice step 6.6, as planned. Applies D-105, D-113, D-116, D-119,
D-126, D-131, D-137, D-148 (all seven items; items 2 to 4 are what this entry builds) and D-149 (the save data: nothing here keeps a settings copy of its own). Details and the "how to add a screen" recipe:
[ARCHITECTURE.md](ARCHITECTURE.md#app-flow-and-the-menu-toolkit-m6-step-61-d-150-accepted).
1. **States.** `Boot, MainMenu, Loading, Intro, Run, Pause, Death, Credits` (`app/app_state.h`). **One place owns the transitions:**
   `AppFlow::Impl::Transition` (`app/app_flow.cpp`) is the only code that assigns the state, and it writes one `boot.log` line per
   change: `APP: state main_menu -> loading (Play: section upper)`. Intro, Run, Pause, Death and Credits are what the **run** is doing
   (`game::Run::CurrentPhase`, read after every tick): the app watches the run and never drives it, so its tick order, RNG and timings stay the
   original's (D-126). The first ending's white-out stays inside Run. Flow: boot -> menu; Play -> loading -> intro (Upper) -> run;
   the pause screen's quit, the death screen's quit and the end of the credits (`QUIT = False`, `game.bb:957-959`, `5527`, `4352`) -> menu.
2. **The run's clean way in and out** (no change to the tick): `Run::EndRun` frees the run's entities and stops its channels (exactly what the
   next `StartRun` does first, the debug restart's `TearDown`) and leaves the run idle until the next `StartRun`; `Run::CurrentPhase` and
   `Run::Idle` read flags. The host (`debug/render_test.*`) no longer starts a run at boot: `BeginPlay` (`StartRun` + `BeginIntro`), `EndPlay`,
   `RunPhase`, `TakeQuitToMenu`, `PostLog` and `SetScreenLayer` are its new entry points. **DEVIATION(D-150):** the original starts its main
   loop straight from the launcher; the port's menu sits in front of it. One voice limit: only the five channels of the run's own
   `TearDown` are stopped, so a one-shot sound that is playing when the run ends plays out under the menu (the debug restart has always done
   the same); a stop-all in the audio engine would be a small later addition.
3. **Threads (D-116).** The toolkit runs on the simulation thread (core 1): pages, focus, repeat and touch are updated once per tick and the
   picture of the stack is written into a fixed `ui::DrawList` (200 commands, 6 KiB of text), published with the app's state through a
   triple buffer (`AppView`). The render thread draws the newest list with the menu font through the painter, in the host's overlay hook
   after `post_final` (so the display gamma does not touch menus, D-137 item 4). While a menu or the loading screen fills the display the
   host calls `SceneRenderer::DrawOverlayFrame` (clear to black, the overlay hook, swap; no scene pass, no MSAA: the boot loading screen's way, proven
   on the Vita, instead of a zero-camera frame through the scene pass, which has never run there). The render thread reads the app's view **before** the
   run's snapshot; the simulation thread publishes in the opposite order, so a new state never pairs with an older snapshot.
4. **The toolkit** (`engine/ui/`, plain C++17, no GL or Vita header): **Page** (title, subtitle, items, hint line, button-prompt row) with
   items **Label, Button, Toggle, Slider, Choice**; **Screen** and **ScreenStack**; the **ConfirmScreen** dialog (default focus No, cancel = No).
   A toggle, slider or choice is given a **getter and a setter**, never a stored value, so the one copy of a setting stays where it lives
   (step 6.2's settings): they are read again every tick. A disabled item stays **focusable but inert**, so its hint can say why (plan 15.3's
   disabled language row; the Multiplayer item). Navigation: D-pad and **left stick** (one direction at a time, the dominant axis, past
   the movement keys' press threshold 0.40, `platform/stick.h`), up/down move the focus (wrapping, skipping labels), left/right change a
   slider/choice/toggle; **repeat: first step at once, repeat after 24 ticks (400 ms), then every 6 ticks (10 per second)**; opposite
   directions cancel; a press that changes the stack is not seen again by the new top screen and its held directions stay silent until let go.
   **Confirm and cancel are the enter button and the other one of the pair** (Cross/Circle, D-105), mapped once in `AppFlow::BuildInput`;
   prompts name them with `{enter}` and `{back}`. Lists longer than the screen scroll with the focus (9 rows fit under a title).
5. **Touch (D-113, D-148 item 4), menus only, never required.** The front panel is peeked once per tick while a menu is up (`platform/touch.*`,
   `SceTouch_stub`, a stub of the VitaSDK like `SceCtrl_stub`); never in the run, never the back panel. A tap focuses an item and **activates it
   when the finger comes up on the same item** (a button runs, a toggle flips, a choice goes to the next option); a finger on a slider's
   track sets the value and follows the finger; a tap on a prompt does what its button does (the Back prompt goes back); small arrows in the
   right margin scroll a long list. Every one of these also has a button. On a PS TV (no panel) or if the system refuses the sampling, the
   peek reports no finger and the log says so once: the menus run on the buttons.
6. **Screens register themselves.** A screen's file defines `const app::ScreenRegistrar kRegister("id", &Make);` next to its class and is listed in
   `CMakeLists.txt`; nothing else changes. Ids are unique (two registrations stop the app at boot with a line that names the id;
   `tests/test_ui_screens.py` finds them at build time); the id `main_menu` is the root that the app opens whenever it enters the menu. The
   placeholders: `main_menu` (Play, a disabled Multiplayer item with a hint, Settings, Credits, Manual; no Quit, D-119), `credits` and `manual`
   (empty, with Back), `settings` (**the toolkit's test page**: toggle, slider, choice, language choice that really switches the menus between
   English and Russian, a confirmation dialog, Back; nothing is saved). Steps 6.3 to 6.6 replace or add files, one per screen.
7. **Menu font and symbols (D-148 items 2 and 3).** `gfx/menu.ttf.f30` (titles, items) and `gfx/menu.ttf.f24` (hints, values, prompts):
   Liberation Mono, Latin, Cyrillic, `… — – « » № • ° × ’` and ten generated symbols (U+E000 Cross, E001 Circle, E002 Start unchanged;
   E003 Triangle, E004 Square, E005 Select, E006 L, E007 R, E008 D-pad, E009 left stick), one colour, drawn the D-137-option-B way and scaled
   from the cell height (ink = 55 % of it; Start carries a triangle and Select two bars, L and R a letter cut out of a filled shoulder button).
   **Cell heights 21 and 22 were rejected:** the breve of the Cyrillic Й leaves the line by a pixel and the loader rejects such a glyph
   (`font_entry.cpp`); 30 and 24 pass. The two entries sit in **`menu.pak`** (plan 14: the menu set), which `ResourceSet::Load` now opens
   as a third pack. The HUD font (`courier.ttf.f18`) is byte-identical (its three symbols are pinned by digests in `tests/test_fonts.py`).
   Converter version 3 -> 4 (every pack rebuilds once). No other font, nothing downloaded.
8. **Strings.** New keys start with `ui.` and are drawn with the menu font; the old keys (`prompt.*`, `loading.*`, `pause.*`) with the HUD font. Placeholders:
   `{enter}` (the system's enter button), `{back}` (the other button of the pair), `{cross} {circle} {start} {triangle} {square} {select} {l} {r}
   {dpad} {stick}`. **`tools/check_strings.py` runs in the build** (a CMake custom target before `game.elf`) and in the tool tests: it fails when a key is missing
   in either language (naming it and the file), when the two languages use different placeholders, when a value is empty, or when a character is not baked in
   the font that draws that key. Russian texts are real Russian; the ones the worker is least sure of are listed in the pull request.
9. **Loading.** Play shows the M3 loading screen (the shared logo, the "Creating stairwell" label, the 3 px bar) drawn by the app, for 3 ticks, then
   `Run::StartRun` makes the map on the simulation thread (the debug restart's cost; the boot log's `restart took` lines tell how long). The bar reads 0 while it
   runs and 1 afterwards: honest, but not a progress; step 6.6 does the per-step progress of the boot. The system is not polled during that stretch (as the
   debug restart); suspend and resume are safe in every other state.
10. **Save data (step 6.2, D-149, merged).** The toolkit and the app keep **no settings of their own**; they read and write `core::Save()`. The language of the menus is its
    `Language` setting (`Auto` follows the system language, Russian systems -> ru, every other -> en: the rule the damaged-save notice already uses,
    `platform::SystemLanguageIsRussian`; step 6.6 builds the real switch and the boot on it); the placeholder Settings page's language choice
    writes it and the page **commits when it is left**; Play reads `skipIntro` (the original's `skipintro`, `game.bb:761`; no UI for it until 6.5, the default plays
    the intro); **leaving a run for the menu commits** (the end of a run is one of the commit moments of `core/save_data.h`). The app flow moves nothing of 6.2's boot:
    the load before the first clock change, the damaged-save notice after the renderer starts, the `powerMode` commit in the profile-switch block and `Commit()` + `Flush()`
    at quit stay in `main.cpp` in their order; `AppFlow::Init` runs after all of that, once the resources are loaded. `Run::StartRun`'s run-start statistics are on the
    path Play takes (`BeginPlay`), and `Run::EndRun` writes nothing.
11. **Not in this step.** The debug menu and removing the Select chords (6.3), the real main menu, section selector and the system manual
    (6.4), settings, the pause menu, the intro skip and the "open the pause screen on resume" rule of plan 15.4 (6.5), the language switch and the boot
    sequence (6.6), a click sound for the menus (`Button.ogg` is in `menu.pak`, unused), menu music, a menu background (plain black now).
**Open for the owner:** (a) the two font sizes (30 / 24) and how the symbols look at that size; (b) touch: is activating on release right,
or on touch down? (c) the Russian words `Мультиплеер`, `Авторы`, `Руководство`, `Вкл`/`Выкл`; (d) an honest 0 -> 1 bar for now.

### D-151 The main menu, the section selector, the credits and the manual screen (M6 step 6.4)
**Accepted by the owner on 2026-12-05** after the Vita pass (PR 59: main menu, locked sections and unlocking, endings count, credits, manual text, suspend). Proposed by the M6 step 6.4 worker. Applies D-104, D-105, D-112, D-113, D-119 (no Quit, locked sections), D-120, D-148, D-149 and D-150 (the toolkit
and the app flow: nothing in them changes). Plan 15.1 and 15.2; `game.bb:54-358` (the launcher) is replaced, see `SOURCE_MAP.md`.
1. **Main menu** (`app/screens/main_menu_screen.cpp`, id `main_menu`): **Play, Multiplayer, Settings, Credits, Manual**, in that order, no Quit (D-119: the PS button closes apps). Multiplayer
   is shown, greyed and inert, its hint "Not available in this version." (D-104). The page is the title "SCP-087-B Extended Edition" with the line "PS Vita port by Davilkus Games"
   under it, a thin dark-red rule and the five rows, on plain black: the owner's pre-rendered picture and the music come at the end of development (plan 15.1, TODO).
   Settings opens the screen registered as `settings` (6.5 replaces it); the cancel button does nothing at the root.
2. **Section selector** (`section_select_screen.cpp`, id `section_select`, opened by Play): "The First — Upper sector", "The First — Lower sector", "The Second" (the three starts of plan 15.2).
   A section that was not reached shows as **"???"**, is greyed and cannot be started; it stays focusable and its hint says what unlocks it ("Reach the transition in the Upper sector
   to unlock this." / "Finish the first area to unlock this."). Reached = `core::Save().Progress().reachedLowerSector` / `reachedSecondArea` (set by the run where the original sets `sector` and
   `area`, `game.bb:3646-3647`, `4040-4041`), **or** `Settings().unlockAllSections` (P-06; its row is 6.5's). Upper is always open. The cursor starts on `lastSection` (6.2, written at every run start)
   when that section can be started, else on Upper. A row calls `Services::RequestPlay(section)`; nothing else changed in the flow (menu -> loading -> intro for Upper -> run, the intro rule
   of 6.1 stays: `skipIntro` is read at Play). The selector is built again when it is resumed, keeping the cursor.
3. **Progress shown: one line, "Endings seen: n / 2"**, under the selector's title, and only once the player has seen an ending (`endingsSeen`, 6.2). Nothing else (deaths, deepest floor, runs
   are kept in the save data and not shown).
4. **Credits and licences** (`credits_screen.cpp`): a scrolling column in the menu font (headings large, text small) built from string keys `ui.credits.*`, wrapped to 800 px: the original
   game (Regalis, JackFastGame, SCP-087), this port (Davilkus Games), the music credit, the licences (this port CC BY-SA 4.0 with the repository address, SCP content CC BY-SA 3.0, Blitz3D
   zlib, SoLoud and stb_vorbis, vitaGL and vitaShaRK LGPL with their source addresses, Liberation Mono OFL, VitaSDK) and the legal notice, as in `THIRD_PARTY_NOTICES.md` and the e-manual's
   pages. D-pad or left stick scroll two lines a step (repeating while held), a finger drags the text, a thin bar at the right shows the place, Back leaves. **Left out because the
   repository does not settle them** (`docs/HANDOVER.md` "Licensing"): the exact Creative Commons variants of the original game and the Extended Edition, credits for the tracks "Deep Hell"
   and "Elevator" and for textures, models and other sounds, the Pretext font (used by the owner's decision, no licence), the small libraries that vitaGL links (mathneon, taiHEN stub, SceShaccCgExt),
   and the Russian localisation team (D-112: credited once Russian audio ships, step 6.6). Each goes in when the owner has the text.
5. **Manual: a screen that tells the player where it is, not a system call.** The manual is the system e-manual that the LiveArea opens (`sce_sys/manual`, D-112). The headers and samples of the
   repository have **no documented call that opens it from inside an app** (`sceAppMgrLaunchAppByUri` is documented for launching an app by its Title ID, and "if flags != 0x20000, Livearea is opened"
   without saying which page); the rule of the step is not to guess further, so no `src/platform` file and no `Services` method were added. The screen says: press the PS button to open the LiveArea of this
   game and choose the Manual button, and what the manual contains. **Open for the owner:** whether that sentence matches what the console shows; if a call is found later, it is one `Services::OpenManual`
   at the end of `services.h` and this screen's button.
6. **No menu sound, no menu music.** `Button.ogg` is in `menu.pak` but the menus have no access to the audio engine: it lives in the run's host (`debug/render_test`) and the layering (rule 8) keeps SoLoud out of
   `src/app`; a click would need a small hook in the host and in the audio module, which is more than "cheap". Music is the owner's at the end.
7. **Strings.** Keys `ui.prompt.scroll`, `ui.section.*`, `ui.credits.*` and `ui.manual.text`, English and Russian, checked by the build (`tools/check_strings.py`). The old placeholder
   `StubScreen` is gone; `ui.stub.empty` stays in the tables, unused. **The "PS Vita port by Davilkus Games" subtitle under the title (key `ui.menu.subtitle`) was removed by the owner 2026-12-07.**
8. **Not in this step:** settings rows (6.5), the pause menu, the debug menu (6.3), the language switch of the game assets and the boot (6.6), the menu art and music (owner).
**Open for the owner:** (a) the section names and their Russian ("Первая зона — верхний сектор" ...); (b) whether "???" with a hint is what he wants for a locked row (or hiding the row); (c) the
manual sentence above; (d) the credits that are still missing (item 4).

### D-152 Settings, the pause menu and the intro skip (M6 step 6.5)
**Accepted by the owner on 2026-12-05** after the Vita pass (PR 60: every settings row, the pause menu, the intro skip both ways, suspend into the pause menu), including the choices of its "Open for the owner" list. Proposed by the M6 step 6.5 worker; at proposal built, not run on a Vita. What ran: `tools/ci/check.sh` (clean build, no new warnings; tool tests including `tests/test_settings_65.py`: the skip machine on a host build, the real `IntroStep` skipped from every place, the sound groups against every path of `sounds.cpp`, text checks of the Vita-only wiring). What is NOT known: how any of it looks, feels or sounds on the console; no performance number was measured. Applies D-105, D-108, D-113, D-126, D-137 (item 9), D-141 (item 7), D-142 (items 8, 9), D-145 (item 8), D-148 (items 4, 6), D-149 (items 3, 6), D-150. Owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#settings-the-pause-menu-and-the-intro-skip-m6-step-65-d-152-accepted).
1. **One screen, one copy.** `settings_screen.cpp` (id `settings`, opened by the main menu and by the pause menu) is a `Page` of rows with getters and setters on `core::Save().Settings()`; it keeps no value, edits a copy and stores it with `SetSettings` (sanitized), and **commits when it is left** (Back, the back button; D-149 item 6; quit commits too). Nothing applies a value inside the screen: `AppFlow::ApplySettings` runs **every tick** (a few compares, on the simulation thread) and hands what changed to its user, so a row has the same effect whoever changed it and a later screen (6.3's debug menu) cannot forget to apply one. `Services` gained `InGame`, `ResumeGame`, `QuitToMenu` (end of `services.h`).
2. **The rows** (plan 15.3, every one applied at once): **Brightness** 10-150 step 5 (default 80), **Display gamma** 0.80-1.60 step 0.05 (default 1.00), **Mode** Performance / Battery saver, **Look sensitivity** 0.1-10 step 0.05 (default 0.75), **Invert look Y**, **Master / Music / Effects volume** 0-100 step 5, **Skip intro**, **Unlock all sections** (6.4's selector reads `unlockAllSections`), **Language** Automatic / English / Русский. The ranges are inside what `Sanitize` keeps (checked by the test). In the pause menu the Language row is shown **disabled** with the hint of plan 15.3, shortened to one line of the menu font: "Change it in the main menu: the game is already loaded." (the toolkit's hint is one centred line; the plan's sentence is about 95 characters, a line holds about 58). **The owner's addition:** the last line of the list, below Back, is a dim `Label` (smallest menu font, not selectable) with how to open the debug menu of step 6.3 / D-153: "Debug menu: hold {l} + {dpad} Down + {triangle} + {square}. Off: {select} + {start}" (`ui.settings.debug`, EN and RU). **Shown in both** the main-menu Settings and the pause menu's Settings, since a player in a run looks for it in the second; the combination itself is 6.3's, this step only prints it.
3. **Brightness semantics (D-126).** The original's `Brightness` (`game.bb:46`, a launcher slider of one step per pixel, `AmbientLight Brightness+34` at 486, 877, 1118, 1726, 2941, 2995, 3108, 3129, 3164, 3167 and the events) is `PlayerSettings::Brightness` of the run, which `Run::SetPlayerSettings` replaces at once; **no game logic changed**. **When a change made in the pause menu shows:** wherever the game sets the light from `Brightness` next: the match relight (`MatchTimer = -340`, `game.bb:1118`, 26,000 to 60,000 ticks apart: 7 to 17 minutes), every event that sets the ambient light (the dark floors, the elevator, the lights events), the respawn after a death, and at once in the next run (`StartRun` and the intro's `IntroLight`). So it is not immediate in the middle of a stairwell, and the hint says so ("In a run it shows at the next light change or next run."). **Option for the owner (not built):** shift the current `AmbientLight` by the difference at once; it would also move the dark events by the wrong factor, so it changes what the original does.
4. **Display gamma** (D-148 item 6): `RenderTest::SetDisplayGamma` stores an atomic that the render thread reads each frame and gives to `SceneRenderer::SetDisplayGamma` (post_final, D-137 item 9); the debug 2D page's preset multiplies it (1.0 in the run, so the page cannot hide the setting). The menus are drawn after post_final, so gamma never touches them (D-137 item 4); over the pause screen the frozen world beside the dark panel shows the effect. The first-launch calibration screen stays post-port.
5. **Mode** (D-108): `AppFlow::ApplySettings` asks `RenderTest::RequestProfile` every tick until the profile in force is the saved one (it answers false while a switch runs, so a request refused during a switch is made again); the switch itself is the debug scene's existing path (`TakeClockRequest` in `main.cpp`, clocks, vsync interval, MSAA target, ~8 black frames), which also writes `powerMode` and commits; **the debug scene's Start switch keeps working** until 6.3 moves it. `RenderTest::ClocksApplied` now also updates the run's `UpdateWorld` every Nth tick, so a switch in the middle of a run follows the profile (D-136 item 11).
6. **Volumes.** `engine/audio` gained `sound_group.h`: a sound belongs to **Music** if its normalised pack entry name starts with `sfx/music/` or `music/` (the original's `SFX\Music\` folder: the five section tracks, the elevator, the ending and escape tracks; a menu track of 6.4 goes under `music/`), else to **Effects**. `Engine::SetGroupVolume(group, 0..1)` multiplies into the channel's own volume (`Play` and `ApplyGains`) and the control thread re-applies it to every playing channel when it changes, **also when no tick is published** (the menus send none); **Master** is the existing `SetMasterVolume` (SoLoud's global volume, D-141 item 7). SoLoud is not touched outside the module (hard rule 8). The radio music (`SFX\Radio\radioMusic.ogg`) is a positioned prop of the stairwell, so it is Effects.
7. **Look sensitivity.** The D-pad change of the pause screen (D-142 item 9, `game.bb:936-947`) and its "Sensitivity:" text are gone (**DEVIATION(D-152)**); the row replaces them, with the original's range (`game.bb:949`). The original moved the value by 0.01 and by 0.05 after a long press; the toolkit's repeat is 10 steps per second after 400 ms, so the row steps by 0.05 (0.75 is on it) and a full run through the range takes about 20 s. `GameInput::sensitivityDown/Up` are still filled by `main.cpp` and read by nothing (kept for `tests/test_stick.py`; a cleanup can remove them). `Sensitivity` stays what `ResetState` keeps across runs.
8. **The pause menu** (plan 15.4): the original's frozen, blurred frame and its "PAUSED" with the grey ramp (`game.bb:887-934`, M5; the blur build-up stays as it was, post-port TODO) with a vertical menu **Resume / Settings / Controls / Quit to main menu** (confirmation dialog, default No) drawn over it by the toolkit (`Opaque() == false`). The app state `Pause` is **read from the run** as before (`Phase::Paused`); entering it opens the menu as the root of the stack, leaving it closes the stack. **Start opens and closes it** (Start in the menu is `events.start`; the back button closes it too, an addition). Resume is `Run::RequestResume`, which latches the same `KeyHit(1)` that the pause loop reads at `game.bb:952`; Quit is `Run::RequestQuit`, read by the loop's next pass where the original reads `KeyDown(57)` (`957-960`); both take effect within one 20 ms pass. **DEVIATION(D-152)**: the original's three prompt lines (`898-912`) and the sensitivity text are not drawn (`prompt.resume`, `prompt.sensitivity`, `pause.sensitivity` stay in the string files, unused), and the enter button no longer quits (D-142 item 9's `quitArmed` rule is gone: the enter button is the menu's confirm). The simulation does not tick while paused (the loop only freezes and blurs). While Settings or Controls is open "PAUSED" is hidden (`Run::SetPauseTitleShown`), and a Cross that confirmed a menu item is not the game's "interact" until it has been up once (`AppFlow::crossMask`). "Can't pause on this floor" is untouched.
9. **Suspend and resume** (plan 15.4): `AppFlow::OnResume` calls `Run::OpenPauseIfAllowed` when the state is the game (`Run`; not the intro, the death screen or the endings): it applies the **same rule as the Esc block** (`game.bb:963-984`: `KillTimer = 0`, not `FloorTimer(PlayerFloor) > 1 And GameStarted`; a test compares the two expressions) and opens the pause screen; when pausing is not allowed there the run goes on and **no "Can't pause" text** is shown (no key was pressed). The suspend itself is unchanged (the tick clock does not advance, D-141 item 7 holds the voices).
10. **Controls screen** (id `controls`): the D-105 map as read-only labels with the button symbols, EN and RU, following the language setting and the system's enter button.
11. **The intro skip** (plan 15.5, owner 2026-12-04): hold the enter button 1 s (a bar fills) **or** press it three times (the prompt counts down: "2 more", "once more"). `game/intro_skip.h` is the whole machine. **Decided where the docs were silent:** a press counts when the button goes **down** (the prompt and the bar start at once); the count starts again after **2 s (120 ticks) with the button up** (a held button does not run the timeout); the button must have been **up once** since the intro proper began, so the press that dismissed the "SCP done" screen does not count; a hold let go early stays one press. Offered only **while the intro proper runs** (`pc >= 4`, not on the done screen) and only if the save data's `introSeen` is set (the first time cannot be skipped); with **Skip intro** on, Play skips the intro entirely as before (the done screen still waits for the enter button). **Skipping ends the sequence where the original ends it:** `Run::Impl::SkipIntro` sets `intro.pc = 99`, the state `IntroStep` reaches by itself after the second voice (`game.bb:795-799`) and the state of 5.4's debug skip; **proof** (`tests/test_settings_65.py`): the real `IntroStep` is compiled with a recording host and set to `pc = 99` after every pass from the intro proper on; each time the next call ends the sequence with `done = 1` and **no host call at all**, and the Host has no `Rand`, so the `Rand` order is the original's whatever pass it is skipped from. Two things beyond that state: the intro voice stops (`StopChannel(SoundChannel)`; a natural end has none playing, the debug skip lets it run on) and the intro's clock starts again so the ending pass runs on the next tick instead of after the Delay the skipped pass still owed. `MarkIntroSeen` and the commit happen at the end as for a played intro.
12. **Strings** (EN and RU, real Russian; 44 new keys): menu keys `ui.settings.*`, `ui.pause.*`, `ui.controls.*`, `ui.prompt.resume`, and the two HUD-font keys `intro.skip.1/2` drawn by the run. Labels are kept to about 20 characters (sliders) and hints to about 58 (the toolkit has one hint line); `tools/check_strings.py` checks the glyphs and placeholders, not the width. **Russian the worker is least sure of:** `Экономия заряда` (battery saver), `Гамма экрана`, `Инверсия вида по Y`, `Пропуск вступления` and `вступление` for "intro", `секции` for "sections" (the original says "sector" and "area"), `Управление` (controls), `Открыть все секции`, the plural in `ещё 2 раза` / `ещё раз`, `Автоматически` for Automatic.
13. **Not in this step:** the main menu and the selector (6.4), the debug menu and the Select chords (6.3), the language asset swap and boot (6.6), the first-launch gamma screen and the blur build-up fix (post-port).
**Open for the owner:** (a) Brightness mid-run is not immediate (item 3): acceptable, or shift the current light at once? (b) Sensitivity in steps of 0.05 (item 7) or the original's 0.01 with a faster step after a long hold (a small toolkit change)? (c) the skip's two-second timeout and a press that counts on the way down (item 11); (d) the back button closing the pause menu (item 8); (e) Settings over the frozen world with a dark panel (item 8) or on black; (f) the Mode switch in the middle of a run shows ~8 black frames (D-136) and, in the main menu, the last frame of a finished run behind the menu for those frames; (g) the shortened Language hint (item 2).
**Expected `boot.log`:** `APP: settings applied: mode performance, gamma 1.00, brightness 80, sensitivity 0.75, invert 0, volumes 100/100/100` once at start and after each Mode change; `UI: push settings (depth n)` / `UI: pop settings`; `UI: language setting is now ...`; `PROFILE: switch requested performance -> battery saver (the Mode setting)`, `PROFILE: clocks applied profile=battery saver verified=yes`, `PROFILE: render switch done: msaa=1x vsync_interval=2`; `APP: state run -> pause (...)` with `UI: push pause_menu (depth 1)`, `APP: state pause -> run (the pause screen closed)`; Quit: `GAME: the run asks to end ...`, `APP: state pause -> main_menu (...)`; after a suspend in the game: `APP: resumed in state run`, then `GAME: resumed from suspend on floor <n>: the pause screen is open (plan 15.4)` and `APP: state run -> pause (resumed from suspend ...)`, or `... pausing is not allowed here ...`; the skip: `GAME: the intro was skipped by the player (hold 60 ticks or 3 presses of the enter button, plan 15.5)` then `GAME: intro over: the first tick of the run follows`; `save.log` shows a write after leaving Settings (`SAVE: write slot=... ok=1`).

### D-153 The debug menu: hidden debug mode, the two combinations, the tools, noclip and the animation view (M6 step 6.3)
**Accepted by the owner on 2026-12-06** after the Vita pass (PR 61, the merged wave 2 build: hidden by default, both combinations, every menu page, noclip, the animation view on the floor, debug over pause). The owner chose the two combinations on 2026-12-05 (D-148 item 5). Proposed by the M6 step 6.3 worker. Applies D-146 (all six items), D-148 item 5, D-105,
D-126, D-139 / D-140 (WALK, the animation view), D-142 to D-145 (the run's debug tools), D-149 (nothing here is saved) and D-150 (the menu toolkit). Details and the map of the menu:
[ARCHITECTURE.md](ARCHITECTURE.md#the-debug-menu-m6-step-63-d-153-accepted).
1. **The two combinations** (**the owner's choice, 2026-12-05**; one constant each in `src/debug/debug_combo.h`; a change is one line): **enable and open = L + D-pad Down + Triangle + Square held together**, **disable and hide = Select + Start held together** (read only while debug mode is on; that Start is swallowed).
   Reasons: the game (D-105) uses L, R, Cross, Start, the sticks and the D-pad for movement, never Triangle or Square, and never both together, so play cannot form the enable hold; the menus use the D-pad, the left stick, Cross / Circle and Start;
   the two sets share no button; Select appears nowhere else. System and overlays: PS button (not delivered to the app); PSVShell's Select + L + Up / Down (owner, D-146); found on the web (not tested on a console): Vita JP Overlay L + R and Select + R, PSV VSH Menu
   L + R + Start (or Select), reVita Start + Square. None of those is a subset of either combination. **Alternatives that were offered and not chosen:** (B) enable = L + R + Triangle + Square (the classic four-finger hold; contains L + R, which the Vita JP Overlay
   and PSV VSH Menu plugins use if installed); (C) disable = Select + Circle (no Start, so no pause to avoid; Circle is back / enter, so on a system whose enter is Circle it also quits a pause screen that is open).
   Edge detection: an event fires on the tick that completes a combination, never for a part of it, never repeating while held; disable is read only while debug mode is on (`ComboWatcher`, tested by `tests/test_debug_menu.py`).
   With debug mode on, a Start press waits 4 ticks (67 ms) for a Select that turns it into the "off" combination, so the pause screen does not open when the two buttons arrive a tick apart; with it off Start is the pause at once.
   Likewise a press of Triangle, Square or D-pad Down waits 8 ticks (133 ms) and is dropped if the hold forms (two of its four buttons held, or all four), so putting the hold together does not act on the test scene's views (they read those buttons: the start view, the place, the zoom).
2. **Hidden by default, no effect when hidden (D-146 items 5 and 6).** With debug mode off: nothing is drawn (the run's debug lines, the marker, the overlays); nothing is measured; the game logic is untouched; the only lines in `boot.log` are the normal boot and error
   lines, the `APP:` state lines and the run's one-off `GAME:` lines. **Written only while debug mode is on:** the per-second `RENDER_TEST: stats ...` line, the `INPUT: left raw=...` line every 10 s, the per-second `ANIM_VIEW:` and `SOUNDTEST:` lines (they also need their view),
   `DEBUG:` lines. The `tick event=sample` line of `platform.log` (M1, `main.cpp`) is unchanged and is still written every few seconds: it is the tick clock's evidence, in the other log. The state (enabled, overlays) is not saved; a launch starts hidden. While debug mode is on a small
   marker (`DEBUG`, `NOCLIP`, and the "off" combination) sits in the bottom right corner.
3. **The menu** is a stack of its own (`AppFlow::Impl::debugStack`), opened by the enable hold in the main menu and in every state that shows the world (not in the boot or loading screens). While it is open **the run does not tick** (`Run::SetSuspended`: the voices pause too) and the world is dimmed behind it; closing it (the back button
   at the root, *Close the menu*) goes on. Pages: Overlays, Player, Run, Enemies, Events, Test views (ARCHITECTURE has the table). Every tool of M5's chord table is an entry: floor jumps (a slider and +-1 / +-10), restart, seed, section, the HUD lines, the enemy preset, spawn and kill, the small events (38) choose and force,
   the set pieces (11) choose and force, the two endings, the next milestone, the done screen and intro, the language of the pictures, skip; and the render test scene's views (free camera and fly-through, sign view, WALK, animation view, 2D page, sound page) and the D-108 profile switch. The chords and `ApplyChordMask` are removed (the test of it with them).
   A button that changes the world closes the menu; toggles, choices, sliders and the floor steps stay. The run tools are grey (with a hint) when no run is going; the test scene's views are grey outside it.
4. **Overlays (D-146 item 4a), five toggles, all off at the start:** HUD lines (the run's lines of M5; in the test scene its text, which is on while the scene is up); frame and tick stats (fps, frame ms average and worst, tick ms, draws, triangles, floors; **measured**, once a second); pick and audio counters
   (LinePick and EntityVisible per second and their time, UpdateWorld and hits, voices, live channels, plays, refused, ring high-water); input values (raw and dead-zoned sticks, the buttons held); performance (kernel CDRAM and RAM free, vitaGL's pools, profile, MSAA, vsync; **GPU time is not available**: neither vitaGL nor the SDK
   exposes a timer for it, the line says so).
5. **Noclip** (`Run::DebugSetNoclip`; port only, the original has none): collider type 0, moved along the look direction by the stick or D-pad (on / off like the walk, D-105) at 0.05 per tick, 0.25 with L held; no gravity; `KillTimer` is held at 0 (the flying player cannot die, as during the debug milestones);
   enemies, floors, events and glimpses keep running as the collider's position says (an event that the flight triggers runs). **Leaving puts the collider back where it was when noclip began**, facing the same way, at rest, through `hit_map` as `TeleportToFloor` does, so the player never ends inside geometry. Not allowed in the intro, an ending, the pause or the death screen.
6. **The animation view** (D-146 item 2): the models are placed in the start room of floor 0 (two columns of four, 3 x 3 units), each moved 0.4 clear of any wall with four sideways `LinePick`s and stood on the floor surface with a `LinePick` down (origin = `PickedY` + 0.1, as `CreateEnemy` gives
   an enemy; the spider too). The old grid (x -0.6 and 0.4, z -1.6 to 0.8) had the second column and the outer rows inside the corridor's walls. Each placement is logged (`ANIM_VIEW: instance n placed ...`).
7. **Texts.** The developer menu stays English: its texts are literals in the screens, which the toolkit draws as they are, so there is no key in `en.txt` / `ru.txt` to add and `tools/check_strings.py` has nothing new to check; the screens use ASCII only (the menu font bakes it), which `tests/test_debug_menu.py` checks
   and that no `ui.` key is named. If a Russian debug menu is ever wanted, the literals become keys in one pass.
8. **With steps 6.4 and 6.5 (merged into this branch):** the menu's profile entry is the **Mode setting itself** (D-152 item 5): its choice reads and writes `core::Save().Settings().powerMode` (and commits) and `AppFlow::ApplySettings` puts the clocks in force, exactly as the Settings row does, so the saved Mode and the profile in force never differ (the old Start switch of the test scene, which asked the clocks directly, is gone); it works anywhere, not only in the test scene.
   The pause menu layer (state `Pause`) and the debug menu are independent stacks. `TickDebug` takes the tick first: while the debug menu is open nothing of the pause menu ticks (the run is held, so no pause can begin), Select + Start (debug on) never opens the pause menu, and a suspend and resume under the open debug menu does not open the pause menu (`AppFlow::OnResume`). The debug menu opened over the pause menu covers it; closing it shows it again. 6.5's behaviour is otherwise as it was: `ApplySettings` every tick, `RequestProfile`, `SetDisplayGamma` (the player's gamma multiplies the 2D page's preset in the test scene), the intro skip, the volume groups, no D-pad sensitivity in the pause screen. The Settings screen's hint line about the debug menu is 6.5's.
9. **Not changed:** game logic (the Run's tick order, RNG, timers); `main.cpp`; D-150's, D-151's and D-152's pages and flows.
**Pitfall found while building this (not caused by it):** `vita-elf-create` fails with "Cannot allocate N bytes for SCE data at end of segment 0; segment 1 overlaps" when the text segment of `game.elf` ends less than 3.9 KB before a 64 KiB boundary (the data segment starts on one); any change of the code size
moves the end (this step's first build landed 488 bytes before 0x81120000). Not an error of the source: change the size or build again after the next edit.
**Open for the owner:** (a) whether the buttons that change the world should keep the menu open instead of closing it; (b) whether noclip should return to where it began (as built) or stay where the flight ended when that is on a floor surface;
(c) the `tick event=sample` line of `platform.log` stays.

### D-154 The boot sequence, the intro video, the boot image and the language switch (M6 step 6.6)
**Accepted by the owner on 2026-12-07 after the Vita pass (PR 63); proposed by the M6 step 6.6 worker**, from the owner's decisions of 2026-12-06; first Vita test 2026-12-07 (the video did not start: item 10(a), fixed and not yet re-tested; the boot timings of item 10(b) are measured). Everything else about sound, smoothness and the changes of item 10 is not yet observed.** Applies D-101, D-105, D-106, D-109, D-112, D-122, D-126, D-128, D-141, D-148 item 7, D-149 and D-150-D-153; D-015 and hard rules 6, 7 and 8 hold (the owner's wording is quoted where it decides).
1. **Order** (`main.cpp`, `app/boot_sequence.h`): (1) the system shows `sce_sys/pic0.png`; the game's FIRST frame is the same picture, drawn as soon as vitaGL and the baked 2D programs are up (`boot_screens::PresentLogo`: `gfx/scplogo.png.img`, 960 x 540, centred on 960 x 544); target under 1 s, logged as `BOOT: first frame submitted at N ms after the process was created`. (2) The save and the clocks (as before, after the first frame), then the **prerequisite checks** (`app/boot_checks.h`): the baked programs (`SHADERS` and the boot triangle; before the first frame, because it needs them), the four packs open and valid, both string tables, the intro video file, and `ux0:data/DAVG00087/` writable (a probe file); the save (a damaged one is still the one notice that does not stop the boot, D-149). A failure shows a **system message dialog in the console's language** (texts compiled in: the string files may be what is missing) and exits cleanly (`platform::ExitApp`). A resource load that fails and a host that does not initialise end the same way (they used to leave a red screen). (3) **Splash 1**, the video. (4) **Splash 2**, the credits card. (5) The **loading screen** only if loading the menu set outlasts the splashes (it normally does not). (6) The main menu. **The game set is NOT loaded at boot** (item 11).
2. **Loading runs during the splashes; the frames keep coming** (since item 11 the boot loads the menu set only; the same read pump now serves the first Play's loading screen). The loaders run on the main thread (it owns vitaGL), so `platform::SetReadPump` makes `FileReader::ReadAt` call the sequence's `Frame()` after every kernel request (at most 1 MiB, about 85 ms at D-134's 11.8 MB/s) and the progress hooks call it between entries; `Frame()` polls the pad and the video, advances the timeline and presents (not more often than every 8 ms). The longest gap between two presented frames and every gap over 100 ms are logged (`BOOT: N ms between two frames during ...`); the goal "no stall over about 100 ms" is **to be measured**: what no pump can break up is a single entry's decode and upload (the meshes' collision trees) and the two host initialisations (`RenderTest::Init`, `AppFlow::Init`, logged as one `BOOT:` line). The sound of the video does not depend on that: a small feeder thread (core 1, idle while booting) moves the decoded PCM to the mixer every 4 ms. The screen does not dim: the simulation thread already calls `KeepScreenAwake` every tick from before the loading. **Suspend / resume at every step:** `Frame()` waits while the system has the app paused, pauses the player and the video's voice, and the timeline counts only the time the app runs.
3. **Splash 1 = `assets/video/davilkus_intro.mp4`, hardware decoded** through `sceAvPlayer` (`platform/video_player.*`, the only `<psp2/avplayer.h>`; no software decoder, hard rule 6). Memory exactly as the vitaGL sample `video_playback` (`third_party/vitaGL/samples/`): heap through `memalign`, decoded frames in physically contiguous blocks (1 MiB aligned, `SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW`, mapped for the GPU), 5 frame buffers. **vitaGL therefore starts with an EMPTY physically contiguous pool** (`vglInitWithCustomThreshold` with a huge phycont threshold instead of `vglInitExtended`, which gives vitaGL all of it; that pool is its third place after VRAM and RAM, `IMPLEMENTATION_PLAN` section 11) and gets it back with `vglPhycontMemLazyInit` when the video is closed (vitaGL's own provision "for when SceAvPlayer is used only for an intro video"). **Picture:** no new shader (D-101): the frames are GXM planar textures (`SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC1`, BT.709, the way the vitaGL sample does it) whose descriptors are pointed at the decoder's memory through vitaGL's public `vglSetupTexture` (zero copy; the data pointer is cleared so vitaGL never frees memory it does not own), and `ui_2d` samples them as RGB. **Sound:** the decoded PCM goes into one more SoLoud voice (`Mixer::StreamStart/Push`, a lock-free ring, SoLoud resamples 48 to 44.1 kHz): one audio output (D-015), not a second `sceAudioOut` port. **Volume: Master and the EFFECTS group** (the clip is a logo sound, not a music track): the saved volumes are applied before the video starts. **Behaviour:** a short fade in, the full 6 s, a short fade out; the enter button skips it at any moment, also on the very first launch (a press that skips the video does not also skip the card). A video that does not start (no first frame in 3 s, or no end reported by 8.5 s) is given up with a `BOOT:` line and the sequence goes on to the card: the splash is optional, it is not a second backend. **Encoding** (`tools/video/encode_intro.sh`, changed only in the colour tags): the pixels of the maintainer's file are BT.709 (checked against the source), but the stream said BT.470bg; the file now says BT.709 everywhere (matrix, primaries, transfer, range tv), same size and pixels. Contract in code: AAC-LC **48 kHz stereo** (a block of another format is dropped and counted).
4. **Splash 2 = the credits card** (`boot_screens::PresentCard`, strings `ui.boot.credit.1-3`): "SCP-087-B by Regalis" / "Extended Edition by JackFastGame" / "SCP Foundation, CC BY-SA 3.0" (the owner's wording) in the menu font under a **small SCP emblem** (128 x 128, menu pack `gfx/scp_emblem.png.img`). The Russian lines (the worker's translation, **confirmed by the owner 2026-12-07**): "SCP-087-B — Regalis", "Расширенное издание — JackFastGame", "SCP Foundation, CC BY-SA 3.0". 2 s in all: 0.5 s in, 1 s held, 0.5 s out; skippable (0.25 s fade). **The emblem is the owner's SVG, in white** (owner, 2026-12-07, replacing the first version, a crop of the original's logo: "not the emblem crop, use this logo, but make it white"): `tools/art_sources/scp_foundation_emblem.svg` (the Wikimedia Commons file "SCP_Foundation_(emblem).svg", uploaded to the session by the owner under its original name; the session itself could not download from Wikimedia Commons, the proxy refused the host), drawn by the existing asset pipeline (`tools/assets/port_images.py`: a small Pillow renderer for exactly the shapes of that file, 8x supersampled, all shapes white on black, area-averaged to 128 x 128, opaque DXT1; offline, no SVG library, no runtime decoder). Licence: see `THIRD_PARTY_NOTICES.md` (the SVG's own author and licence are not in the file; licence **CC BY-SA 3.0, confirmed by the owner 2026-12-07**: the official emblem of the SCP community).
5. **The boot image** (`sce_sys/pic0.png`, owner's order): the original's `scplogo.png` (the ending credits' picture, `game.bb:389-390, 4302, 4320`; the shared logo, D-140 item 12) area-averaged to 960 x 540 and centred on black 960 x 544, 8-bit palette (256 colours, median cut; the previous file was the same format), 257 KB. `tools/make_boot_image.py` makes it (Pillow; `make_art.py` no longer touches `pic0.png`); `--check` verifies size, mode and file size. The LiveArea background and everything else of `sce_sys/livearea` is unchanged. **To be confirmed on the Vita:** that the system accepts this palette PNG as `pic0` (the format of the old file), and that the hand-over is seamless.
6. **The language switch** (plan 14, 16; TODO "Engine audio follow-ups: Russian"). The language that is set (`app/language.h`: Auto follows the system) decides which language pack the first Play loads, and the loading label. When the setting changes in the main menu the menus follow at once (as before); if the game set is already resident its language assets change at the **next Play**, behind the loading screen (`app/game_set.*`): the render thread replaces the six language pictures **in place** (`ResourceSet::SwitchLanguage`: every pointer the scene, the overlay and the meshes hold stays valid) and the sound bank replaces its 22 language sounds **in place** (`SoundBank::ReloadPack`, `Mixer::ReplaceSource`: every `SoundId` and the loop / volume the game set stay valid; the names of the two packs must match, checked before anything changes). This fixes the Russian intro voice staying English (6.1's test). The pause screen keeps the row disabled (D-152). A failed switch is logged and the game plays with what is loaded (no fallback implementation). `RunOverlay` no longer loads the Russian intro pictures a second time; the debug page's "Pictures in Russian" therefore only changes the prompts now. While the switch runs (about a second, only after a change) the loading screen holds still.
7. **First-playthrough control hints** (D-105, TODO): when the first run ever (`controlHintsShown` 0, D-149) leaves the intro and starts playing, a translucent panel shows the Controls page's five rows (move, look, sprint on L or L3, interact on R or Cross, pause on Start) with the button symbols, EN or RU, for 5 s (300 ticks counted in the Run state, fade in 1/3 s, out 2/3 s); then `controlHintsShown` is set and committed. Leaving to the menu before they end does not count as shown.
8. **Targets to measure on the Vita** (log lines `BOOT:`; the owner's numbers go in D-108 and here): time to the first game frame (`BOOT: first frame submitted`), time to the main menu cold and on a second start (`BOOT: first frame of the app flow`), the longest gap between frames and each gap over 100 ms, and the lowest free memory seen while booting (user, cdram, phycont; sampled every 250 ms). Status: **to be measured.**
9. **Not changed:** game logic; the save format; D-150-D-153's screens (only `AppFlow` gained the language request, the hints and the poll that runs the switch). Not in this step: the first-launch gamma calibration screen and saving between floors (post-port), menu art and music (owner, end of development).
10. **After the first Vita test (owner, 2026-12-07), fixes:** (a) **The video did not play:** `boot.log` said `VIDEO: FAIL sceAvPlayerInit returned 0x815FD160`. That is not an error: `sceAvPlayerInit` returns a *handle that is a pointer* into user memory (0x81xxxxxx, a "negative" int); the player's own error codes are 0x806Axxxx. `platform::VideoPlayer` now treats only 0 and 0x806A0000-0x806AFFFF as failure, keeps its own `open_` flag instead of testing `handle_ < 0` / `>= 0` anywhere, and logs the handle in hex. The other `sceAvPlayer*` results are read as the header says (AddSource: 0 or negative error; IsActive, GetVideoData, GetAudioData: SceBool). (b) **Boot timings measured** (owner's `boot.log`): vitaGL ready at 3,244 ms, first frame at 3,474 ms (target under 1,000), main menu at 13,072 ms, frame gaps of 100-202 ms while loading, graphics 2,620 ms and then sounds 4,891 ms one after the other. Honest reading: `vglInit` itself is not new (the empty phycont pool makes it do less, not more; the system shows `pic0.png` until the first frame, so the player sees the same picture meanwhile). `boot_renderer::Init` now logs how long `vglInit` took and the size of each vitaGL pool (`BOOT: vglInit took N ms; vitaGL pools (MiB) ...`), together with the `main() entered` line that is the data to separate process start-up from `vglInit`; **the cause of the 2.8 s is not found yet and is NOT changed blind** (the suspect is vitaGL mapping its whole RAM and CDRAM pools for the GPU; a smaller RAM pool is the experiment, to be tried with the numbers in hand). (c) **Loading is faster and smoother (estimated, not measured; since item 11 this is the first Play's load):** the sounds now load on a worker thread on core 2 **beside** the graphics (D-116; the two read different files and their decode / upload work overlaps the other's reads: estimated saving 2-3 s of the 7.5 s, the SD card's bandwidth being the limit), the thread that has the read pump reads in 256 KiB requests (about 20-40 ms each instead of 85-160 ms; other threads keep D-134's 1 MiB), and the pump presents at most one frame per 30 ms (a frame costs a vsync wait, so more only slowed the loading). The loading bar is the weighted sum of the two. Gaps are still logged; whether they stay under 100 ms is **to be measured**. (d) **Start (pause) during the intro is ignored** (**DEVIATION(D-154)**, owner): Blitz's `KeyHit(1)` counts the presses since its last call and the original's done screen and intro never call it, so the original WOULD pause the run right after the intro; the run now clears the latch on every intro tick (`Run::Impl::Tick`). (e) **The "PS Vita port by Davilkus Games" line under the main menu's title is gone** (D-151 item 7). (f) The intro skip question was answered: item 12.
11. **Menu set at boot, game set at Play (owner, 2026-12-07; plan 14 "fast menu, full preload on Play", which the first build did not follow: the owner saw "Creating stairwell . . ." before the main menu).** **Boot** loads ONLY `menu.pak` (`ResourceSet::LoadMenu`: the menu fonts and the card emblem), the string tables and the loading screen's own pictures (`scp.jpg`, the HUD font, kept resident), starts the scene renderer (`RenderTest::InitRenderer`: enough for `Frame()` to draw the menus and the loading screen, no world) and shows the main menu after the splashes. NOT loaded at boot: `game.pak`, the language pack, meshes and colliders, the sound bank, the run, the render-test floors, WALK, the animation view, the sound test, the 2D test page (all of that is `RenderTest::InitGame`). **The first Play** (`app/game_set.*`, asked by the Loading state, done by the render thread behind the original's loading screen: scp.jpg, "Creating stairwell . . .", a bar that is a real fraction of the bytes): sounds on a worker thread (core 2) beside the graphics, `ResourceSet::LoadGame` (game.pak + the language pack), `RenderTest::InitGame`; then the map is generated as before. **The set stays resident:** later Plays only regenerate the map; when the Language setting changed since, the next Play replaces the language pictures and sounds in place (item 6), so nothing else is unloaded. A load that fails is logged and the flow returns to the main menu (no fallback, D-015; the checks of item 1 make it exceptional). **The debug menu** cannot be opened in the main menu until the game set is loaded (the first Play): its tools need `InitGame`; during a run it opens as before (the hold does nothing before then; stated, not greyed). **Honest estimate (not measured):** the first Play loads what the boot used to load (the owner's log: graphics 2.6 s, sounds 4.9 s one after the other, now beside each other, est. 5-6 s), builds the host's game part (the scene with the test floors is still built: a candidate to drop, not changed here) and generates the map, so **a first gameplay frame under 5 s (plan 14) is not expected yet: est. 6-8 s**; the second Play only regenerates the map (est. 1-2 s). `GAMESET:` lines of `boot.log` give the real numbers (graphics and sounds loaded at, host init, longest loading-frame gap, free memory). Boot target: under 3 s after the splashes (est.: the menu set is 0.3 MB; `BOOT:` lines).
12. **Owner's change to D-152's intro skip (2026-12-07):** the game intro is **always skippable**, also on the very first play: the "seen it once" condition (`introSeen`) is gone; `introSeen` is still recorded. Both ways (hold 1 s, press three times) and everything else of the skip are unchanged (`Run::Impl::Tick`, `tests/test_settings_65.py`).
13. **Control hints, redone (owner, 2026-12-07: "far too big"):** the small menu font (24 px) only, top-left, 24 px from the edges, no title; one row per action: the button symbols in a left column of fixed width (the widest group), 16 px gap, the action word to the right (Move, Look (right stick), Sprint (L3 on PS TV), Interact, Pause; Russian: Движение, Обзор (правый стик), Бег (L3 на PS TV), Действие, Пауза), rows 4 px apart, on a light translucent backing (alpha 90, 10 px padding) about 390 x 160 px; fade in 1/3 s, out 2/3 s; same 5 s, first run only. Strings `ui.hints.sym.*` / `ui.hints.act.*`.
14. **Follow-up after the second Vita test (owner, 2026-12-07: "finally stable"; new pull request on top of main).** (a) **Control hints stay 12.5 s** (750 ticks; the fades are unchanged), 2.5 times the first 5 s. (b) **The intro video ran 3-5 times too fast** (measured: "finished after 1885 ms of playing, 87 frames shown" of a 6.0 s, 144-frame file; `AUDIO: video stream stopped: pushed 289792 frames, played 73728, dropped 216064, underruns 73`). Cause: `sceAvPlayer` runs its clock on the audio that is TAKEN from it; the feeder took the whole 6 s of audio in under 2 s, the ring dropped what it could not hold, and the clip, pictures included, ran at that speed. **Fix:** the feeder pulls the next block only while the ring holds fewer than 6,144 frames (about 130 ms), so SoLoud's real consumption paces the player; a block the ring cannot take whole is kept and offered again (`Mixer::StreamPush` returns what it took; nothing is ever dropped); with no audio output a block is "played" by waiting its duration. The picture side takes every frame that is due (up to 3 per step) and shows the newest. The BOOT line at the release now carries the numbers: **expected after the fix (not yet observed): about 6000 ms of playing, about 144 frames shown, 0 dropped audio frames, few or no underruns, about 288,000 audio frames pulled**. (c) **The 423 ms stall in the card** was `vglPhycontMemLazyInit` (26 MiB, about 16 ms per MiB: the kernel clears a new memory block and maps it). It is now called at the START of the first Play, behind the loading screen (`GameSet::Load`), where it is hidden; the video's release shows a black frame first, so a skipped video no longer leaves its last bright frame frozen meanwhile. If the game never plays, vitaGL simply has no phycont pool (it is the last resort of its allocator). (d) **`vglInit took 2318 ms; vram 96, ram 97 MiB` (measured): would a smaller RAM pool cut it? Yes, by the same arithmetic:** `vgl_mem_init` allocates the CDRAM and RAM pools as kernel memory blocks and maps them (`sceKernelAllocMemBlock`, `sceGxmMapMemory`); the phycont call above shows about 16 ms per MiB (the 2.3 s for 193 MiB is about 12 ms per MiB). The game uses about 35 MiB of the RAM pool (`MEM` lines: 61,900 KiB free after loading). **Proposal, NOT applied (needs the owner's evidence run): a RAM pool of 56 MiB (35 MiB used + 21 MiB margin), saving about 41 MiB x 12 ms = about 0.5 s (estimated) of the 2.3 s**; set through `vglInitWithCustomSizes` (the RAM size instead of the 16 MiB threshold). The CDRAM pool (96 MiB) is the other half of the time: what the game needs there is not in the logs (`vram` free after loading is the number to read); until it is, it stays. To get the evidence: log `vglMemFree` of each pool at the main menu and after the first Play (the `GAMESET:` line has the system's free memory; a per-pool line is a one-line addition when the owner wants the run).
15. **Follow-up: the video LOOKED like 5-10 fps (owner, 2026-12-07; the length and the sound were right: 5872 ms, 143 frames "shown", audio pushed = played = 289,792, dropped 0, underruns 28).** Cause found in the code: item 14(b) took up to 3 frames per step and drew only the newest, but `videoFrames_` counted every frame taken, so the log said 143 while the screen showed about every third frame (24 / 3 = 8 fps). The player hands frames out as they are decoded; it is not known to be gated by its clock. **Fix** (`BootSequence::PollVideo`): ONE frame is taken per step and HELD until its decoder timestamp is due on the sequence's own clock (the time since the first frame); then it is drawn and stays until the next is due; behind schedule it catches up one frame per step (60 a second), it never skips. **Logging that proves it** (the "video finished" line and the first 12 "video frame N drawn" lines): distinct frames drawn (not frames polled) of 144, frames presented and presents per second during the video, the interval between consecutive NEW frames on screen (avg / max, target 41.7 ms), the decoder timestamp deltas (avg / max), the latest a frame was drawn after its due time, and the player's own time (`sceAvPlayerCurrentTime`). **Expected (not yet observed):** about 144 distinct frames drawn, about 60 presents a second, intervals averaging about 41.7 ms with a max of a few frames at worst. If the decoder timestamps turn out to be useless (all equal), the log shows it at once. The 28 audio underruns are logged as before and not changed here.

## Proposed

None at the moment (2026-12-07).

## Open — owner decides

None at the moment (2026-12-03).

## Inconsistencies to settle

Found while compressing this file (2026-12-04); kept as written in the entries. The maintainer checks each against the
code and fixes the entry, or asks the owner where only the owner knows. Remove a line when settled.

- D-106 "35 Russian media files ... ship" (incl. launcher textures) vs D-122 "`ru.pak` has 28 entries, not 35" (7 launcher images dropped).
- D-111 "confirm this in Vita3K with the first vitaGL build": no record that the Vita3K check ran (hardware check passed, D-101).
- D-112 placeholders for LiveArea captures and art: still placeholders?
- D-129 asks the owner to confirm the spider hierarchy (1); the acceptance names only the surface order.
- D-130 rest-pose culling "worth a decision when the engine is written": settled by D-140? (HANDOVER pitfall says the port uses the rest-pose box.)
- D-133 "Programs (8)" vs "baked all ten programs" (probably plus `probe.bin` and `texture.bin`; not stated).
- D-133 owner reported pause/resume worked, the copied `platform.log` shows no pause event for that run.
- D-132 "VPK 43 MB" vs 44,513,679 bytes (42.45 MiB).
- D-134 item 2 "front faces are clockwise ... `glFrontFace(GL_CW)`" vs D-135 item 4 "CCW front faces (... `glFrontFace(GL_CW)`)".
- D-134 GPU memory "measured 18,960,784" vs "85,896 -> 67,380 KiB" (= 18,960,384 bytes; KiB rounding?).
- D-135 item 11 "(D-108 stays Open)" vs D-108 accepted 2026-12-02.
- D-108 "not yet verified on hardware", "frame budgets remain open" under the acceptance and later measurements.
- D-123 "not yet run on the Vita" / "until decided, step 2 converts `scpdone.jpg` unchanged" vs D-137 accepted with the new prompt verified in both languages.
- D-137 opening sentence truncated in the source ("...after the gamma pass." then "against the Vita headers ...").
- D-138 logo "stopped, nothing shipped", "scheduled in TODO.md" and "`scpdone.jpg` with the label blacked out" vs D-140 item 12 shipping `gfx/scp.jpg.img` from `scp.jpg`.
- D-138 item 17 "62-floor layout" vs D-139 "61 floors of the test layout".
- D-139 walker bug 2: `mapnothing` floor 38 / `map_elevator_end` floor 41, but the pick hits "floors 40 and 43": check against the source.
- D-139 step 4.1b: no console result recorded.
- D-140 `PENDING_BAKE` "emptied when the bake is committed": bake committed (PR 36), emptying not recorded.
- D-140 owner questions (16 animators, 0.05 culling margin, English logo for both languages, Russian label text) not explicitly answered.
- D-141 A6 "M5's ear test decides": no outcome recorded (OB-014 is the reference).
- D-142 item 1 still holds an "Open for the owner" question (compare the PC maps for one known seed) inside an Accepted entry.
- D-142 item 5 threshold "0.452 of the raw travel" vs "inside 0.45 of the travel".
- D-142 console finding: which fix removed the drift is not recorded.
- D-143 item 10 / D-144 item 8 / D-145 item 12: was the debug touch kill (`DebugTouchKills`) removed? No outcome recorded.
- D-145 item 11 "none uses the D-pad" holds for 5.4's chords only (5.3 uses Select + R + D-pad).
- D-145 item 2 "the other 36 handlers empty": count not verified against D-144's 38.
