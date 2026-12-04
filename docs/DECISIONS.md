# Decisions

Status values: **Accepted** (in force), **Proposed** (recommended, owner has not confirmed),
**Open** (owner to decide; do not implement a choice). Agents may add Proposed entries and
options; only the owner moves an entry to Accepted.

When code deliberately differs from the original game, it references an entry here with
`// DEVIATION(D-xxx): …`.

The resulting stack is summarised in [STACK.md](STACK.md).

## Accepted

### D-001 Package identity
Title ID `DAVG00087`, owner UUID in `cmake/Game.cmake`, version `00.01` until the first public
release. Never change the Title ID or owner UUID for updates (the deploy tool's ownership check
depends on them). Titles: see D-112.

### D-002 Toolchain and build
VitaSDK (GCC, `arm-vita-eabi`), CMake ≥ 3.21 with presets, Ninja, C++17 (C11 for C files),
WSL2 Ubuntu as the development host. Build only through `./build.sh` / presets. No new
toolchain, no global replacement of SDK packages without asking.
The VitaSDK CMake macros were checked against vita-toolchain `ae84811` (2026-11-23):
`vita_create_vpk` passes the param.sfo name as one argument (spaces OK) and passes every
`FILE` path through a flag string, so packaged paths must not contain spaces.
**Correction (2026-12-01):** the installed `$VITASDK/share/vita.cmake` (line 406) runs
`separate_arguments(VITA_MKSFOEX_FLAGS)` without a mode, so the flags are split on every space
and quotes are not interpreted. The earlier note ("shell quoting rules") was wrong: the Russian
title was cut into pieces, `издание` became the output file name and `game.vpk_param.sfo` was
never written (found by the owner's first hardware-test build). The root `CMakeLists.txt` now
writes spaces inside values as `%20` and runs `vita-mksfoex` through a generated wrapper that
turns them back into spaces. It also drops the cached copy of `VITA_MKSFOEX_FLAGS` before
setting it, because the macro caches that variable and every reconfigure appended the entries
again.

### D-003 Deployment
VitaShell USB mode (SD2Vita as `ux0`) via `tools/deploy.py`, with ownership checks and
transactional replacement. No FTP, no kernel plugins. See [DEPLOYMENT.md](DEPLOYMENT.md).

### D-004 Starting point: black canvas
`src/main.cpp` shows a black 960×544 framebuffer through `sceDisplaySetFrameBuf` and links no
renderer or audio library. It is replaced by vitaGL initialisation when rendering work starts.

### D-005 Reference material and authority
`reference/` is read-only. Behaviour authority: original `.bb` source > Blitz3D engine source >
web port (hints only). See [reference/README.md](../reference/README.md).

### D-012 Blitz-compatible engine layer
Port onto a thin runtime that mirrors the Blitz3D concepts the game uses (entities with
parent/child transforms, camera with fog, ellipsoid-vs-mesh sliding collisions, 3D sound
emitters, Blitz RNG, 2D text/images), so `game.bb` logic translates almost line by line. The
engine holds no SCP-087-B code so it can later serve the SCP – Containment Breach port.
Collision, animation, math and RNG behaviour are ported from `reference/blitz3d/` (zlib).

### D-013 Offline asset conversion
Original media are converted on the PC (WSL) by tools in `tools/`; the console loads only
converted files. See D-107 and [ASSETS.md](ASSETS.md).

### D-014 Settings storage
`options.ini` equivalents live in `ux0:data/DAVG00087/` (never in `app0:` or `ux0:app/`).
Save games do not: they use the system save data API (D-114).

### D-015 One implementation per subsystem — no fallbacks
Each area uses exactly one library or approach. No alternative backends, no runtime
detection that switches implementations, no "try A, else B" code. If a choice fails, it is
replaced through a new decision.

### D-101 Renderer: vitaGL
vitaGL, built by us from a pinned source commit with `NO_DEBUG=1 NO_SPLASHSCREEN=1`
(the current CMake build also passes `HAVE_ACCURATE_MSAA=1`, needed for the S-1 multisampled
render-to-texture path, and `HAVE_SHARK_LOG=1`, which no decision requires: drop it or record why):
**no vitaGL splash screen**, ever (the VitaSDK package is prebuilt without that flag, so it is not
linked). vitaGL's own dependencies (vitaShaRK, mathneon, SceShaccCgExt, taihen) come from the
VitaSDK packages. All GL calls live in one engine renderer module; own small shader set; no
immediate mode in the frame loop. Native GXM is not used. Details:
[STACK.md](STACK.md#graphics--vitagl).

**Precompiled shaders only (no runtime shader compilation).** The game loads every shader as a
precompiled binary with `glProgramBinary`. It never calls `glCompileShader` and never uses
vitaGL's fixed-function emulation (which compiles shaders on demand). The binaries are produced
on the developer's console by `tools/shader_baker/` (`glGetProgramBinary`) and committed. As a
result `libshacccg.suprx` is **not** required on players' consoles; only the developer needs it
to bake shaders. vitaGL tries to load the compiler at start-up but continues without it
(`start_shader_compiler()` in `source/gxm.c`); its built-in clear/blit shaders are precompiled.
Verify on hardware by temporarily renaming `ur0:data/libshacccg.suprx`.

**Compiler diagnostics.** Shader Baker uses a vitaGL archive built with `HAVE_SHARK_LOG=1`
because `glGetShaderInfoLog` only returns compiler messages with that flag. The game and
Graphics Probe link the archive built with `HAVE_SHARK_LOG=0`. Both archives use the same
vitaGL pin and rendering flags.

**Hardware result (2026-12-01):** S-5 passed on the owner's PS Vita Slim (latest SoC
revision, as reported). Shader Baker turned red with `libshacccg.suprx` renamed and green
with it in place. Graphics Probe drew the moving triangle with the compiler renamed (S-5).
The right history pane froze and resumed as expected, and the 4× MSAA triangle was visibly
smoother than the 1× control at native pixel scale (S-1). For both DXT1 and DXT5, the 960×540
panels matched the 1024×512 controls, including the DXT5 alpha stripe (S-2). These visual
checks cover base-level nearest sampling. Frame cost, linear filtering and mipmaps were not measured.
The owner also confirmed that the game VPK from commit [`edcfdc7`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/edcfdc748f42ad32e41cedbfc3e5e289ad4b22f0) drew its stationary cyan triangle
with the shader compiler unavailable.

### D-102 Audio: SoLoud
VitaSDK `soloud` package (native Vita audio backend). Covers mixing, 3D positioning
(inverse-distance attenuation), Ogg Vorbis decoding and music streaming. OpenAL Soft was
considered and rejected (old 1.19.1 package, separate decoder and streaming needed).
Mapping from Blitz sound commands: [STACK.md](STACK.md#audio--soloud). Checked against SCP – Containment
Breach's audio use as well: [STACK.md](STACK.md#notes-for-the-future-scp--containment-breach-port).

**S-4 hardware result (2026-12-01):** The owner reported PASS in the Platform Probe log on a
PS Vita Slim (latest SoC revision, as reported). The signed 16-bit SoLoud source played both
stereo test tones. The supplied log records five completed voices at 44.1 kHz stereo, each
with affinity mask `0x00040000` and callback CPU 2.

### D-103 Text rendering: baked bitmap fonts
An offline tool rasterises TTF fonts into atlases + metrics at the sizes the game uses; the
console draws them as textured quads. No runtime font library. `Courier.ttf` (missing from the
original, see ASSETS.md) is replaced by **Liberation Mono** (SIL OFL 1.1, Latin and Cyrillic),
approved by the owner on 2026-12-01 as the closest match to the original's Courier-style text
(launcher screenshot reviewed). It is baked antialiased, so it looks softer than the original's
hard GDI glyphs. The source font and its licence are in `tools/font_sources/liberation_mono/`.
Refined by D-131 (Accepted): the two baked fonts, their sizes (Blitz 128 and 18 are GDI cell heights: em 100 and 15) and the entry format.

### D-107 Asset formats
Textures: DXT1 (opaque) / DXT5 (alpha) with mipmaps. Meshes: own binary format (with skinning
and animation for `mental.b3d`), keeping Blitz3D axes and winding. Audio: original Ogg Vorbis
files, renamed to lowercase space-free paths; re-encode only if measurements require it.
Refined by D-121: sounds of 5 s or less are decoded offline to 16-bit PCM (not re-encoded).

### D-109 System services: direct Vita APIs
Controls, power/clock, time, file paths and logging use `<psp2/...>` APIs inside
`src/platform/`. No SDL.

### D-110 No PC build
The game is built for PS Vita only. No desktop/debug build, no SDL/OpenGL desktop path.
Revisit only through a new decision.

### D-111 Testing in Vita3K and on hardware
Day-to-day testing in the Vita3K emulator; acceptance (performance, audio, controls) on a real
console. A result seen only in Vita3K is reported as such. With precompiled shaders (D-101) the
game needs no `libshacccg.suprx`; confirm this in Vita3K with the first vitaGL build.

### D-112 Titles, localisation of metadata and LiveArea
- `TITLE` "SCP-087-B Extended Edition"; `STITLE` (under the bubble) "SCP-087-B".
- Russian: `TITLE_08` "SCP-087-B Расширенное издание", `STITLE_08` "SCP-087-B"
  (8 = `SCE_SYSTEM_PARAM_LANG_RUSSIAN`). Defined in `cmake/Game.cmake`, written by
  `CMakeLists.txt` through `VITA_MKSFOEX_FLAGS`.
- LiveArea uses the `a5` style: Start gate top right, six 480×68 rows on the left (frames 1–6)
  and a 360×210 frame under the gate (frame7). English and Russian liveitems where content
  differs:
  - frames 1–2: the logo, split into two images (`logo_en_1/2.png`, `logo_ru_1/2.png`) between
    the title and the subtitle, so a seam between frames never cuts a letter;
  - frame3: intentionally empty, as space between the logo and the text;
  - frame4: credits (original game: Regalis (Joonas Rikkonen), 2012; Extended Edition:
    JackFastGame);
  - frame5: "PS Vita port: Davilkus Games";
  - frame6: "Based on SCP-087 from the SCP Wiki · CC BY-SA 3.0 / Unofficial fan project";
    tapping opens the SCP-087 article;
  - frame7 (under the gate): screenshots `screenshot_0..2.png` at the gate's size (280×158),
    centred so their edges line up with the gate; cycling every 5 s
    (`multi="o"`, `autoflip="5"`). Placeholders until real captures exist. Vita3K reads
    `autoflip` as seconds; confirm the timing on the console.
  Text lines are broken by hand to fit the 480×68 rows. All text has `margin-left="24"` and the
  logo images are indented by the same 24 px (`LEFT_MARGIN` in `tools/make_art.py`), so logo and
  text share one left edge instead of touching the frame edge.
- Art is generated by `tools/make_art.py` (placeholders until real art exists).
- Manual (LiveArea "Manual" book): `sce_sys/manual/001.png…` (English, also the default for
  other languages) and `sce_sys/manual/08/…` (Russian), 960×544, rendered by
  `tools/make_manual.py` from `tools/manual/en.txt` / `ru.txt`. Pages: cover, health and
  safety, playing safely, controls, how to play, credits, licences, legal. The controls page
  follows D-105 and must be updated when D-105 changes.
- Update history: `sce_sys/changeinfo/changeinfo.xml` and `changeinfo_08.xml` (Russian), one
  `<changes app_ver="NN.NN">` entry per released version.
- `param.sfo` `ATTRIBUTE` is `0x208000`: the packaging tool's default `0x8000` (no
  communication zone) plus `0x200000` (health warning). What the system shows for the
  health-warning flag must be checked on the console.
- `param.sfo` has no fields for developer, publisher, year or description; those live in
  LiveArea, README and (later) the release listing.
- The Russian voice-over credit is added to LiveArea only when Russian audio ships (D-106).

### D-113 Touchscreen: main menu only, optional
Touch input may be added to the main menu (and its sub-menus) as a convenience. Every action
must also work with buttons; touch is never required. No touch in gameplay. (PS TV has no
touchscreen.)

### D-114 Save games through the system save data API
Save games use the Vita save data API instead of plain files, so they appear in the system's
saved-data management and Content Manager backups with the game's icon and title. Settings stay
as a file in `ux0:data/DAVG00087/` (D-014). Implemented together with the save system.

### D-105 Controls
Approved by the owner on 2026-12-01 (plan §17, P-08):

| Action | Vita control |
|---|---|
| Move | Left stick (and D-pad); speed never scales with tilt |
| Look | Right stick |
| Sprint (hold) | **L**; on PS TV also **L3** |
| Interact / press world buttons (hold) | **R** or **Cross** |
| Pause | Start |
| Confirm / skip | The system's enter button (Cross, or Circle if the system is set that way) |

The Vita handheld has no L3/R3: the sticks do not click and the rear touchpad is not a button.
The SDK's L3/R3 bits only arrive on PS TV with a DualShock 4, so L3 is an extra binding of the
same input, not a second implementation. Rear touch and motion are not used. The first playthrough
shows short control hints for the first seconds only (flag in the save data); see TODO.md.
The manual's controls page follows this table.

### D-106 Russian game content
Decided by the owner on 2026-12-01 (plan §16, P-07): **one build contains English and Russian**.
The 35 Russian media files (voice, intro, launcher and sign textures) ship in the same package (the 7 launcher images are dropped, D-122).
Language follows the system language (Russian or English) and can be changed in Settings.
In-game text stays English in both, as in the original Russian release.

### D-116 Threads and cores
Approved on 2026-12-01 (P-01): render on core 0, 60 Hz simulation on core 1, audio mixer and
jobs on core 2, with snapshot hand-off and one frame of extra input latency. Details:
[IMPLEMENTATION_PLAN.md §4](IMPLEMENTATION_PLAN.md#4-using-all-three-cores). The audio pin on
core 2 was verified on hardware (S-4).

### D-117 Widescreen field of view
Approved on 2026-12-01 (P-02): the render keeps the original 4:3 vertical FOV and widens it
horizontally for 16:9; the logic frustum (`EntityInView`) stays 4:3. Details:
[IMPLEMENTATION_PLAN.md §7.4](IMPLEMENTATION_PLAN.md#74-field-of-view-and-aspect-ratio).

### D-118 NPC texture size
Approved on 2026-12-01 (P-04): the 567×567 NPC textures are converted offline to 512×512 and
stored that way in the game's asset directory (Blitz stretched them up to 1024). Nothing is
resized at run time.

### D-119 Main menu and sections
Approved on 2026-12-01 (P-05, P-06): the main menu has no Quit item (the PS button closes apps).
Sections the player has not reached are locked, and Settings has an **Unlock all sections**
option. The owner supplies the main-menu music and background image at the end of development
(TODO.md).

### D-120 Project licence and third-party notices
Decided by the owner on 2026-12-02: the port's own code, tools, tests and documents are licensed
under **Creative Commons Attribution-ShareAlike 4.0 International** (`LICENSE`), (c) Davilkus
Games. Third-party material keeps its own licence and is listed with its full texts in
`THIRD_PARTY_NOTICES.md` and `licenses/`: Blitz3D (zlib/libpng), vitaGL and vitaShaRK (LGPL-3.0),
SoLoud (zlib/libpng) with stb_vorbis (public domain), Liberation Mono (SIL OFL 1.1), vita-headers
and libvita2d (MIT), VitaSDK samples (CC0). The Windows executable and `fmod.dll` of the original
game are not distributed.

**Owner statements and decisions (2026-12-02):**
- The original game is under Creative Commons (confirmed by Regalis to the community). The
  Extended Edition is under Creative Commons as a work made on it, and this port is under
  CC BY-SA 4.0 as a work made on both. Recorded as the owner's statement; the exact variants and a
  link to the authors' statements are still to be added to `THIRD_PARTY_NOTICES.md`.
- Attribution is required for this work (CC BY-SA 4.0): "Davilkus Games". The project is
  non-commercial. The owner knows Creative Commons advises against its licences for software.
- Kevin MacLeod ("Gathering Darkness", "Ice Demon", CC BY 3.0) is credited in the e-manual.
- `Pretext.TTF` (metadata: (c) 1997 enStep, all rights reserved) is used without a separate
  licence, by the owner's decision: the company is gone and the owner states it is a digitisation
  of an older public-domain face. This is the owner's acceptance of the risk, not a licence.

Still open: authorship of the remaining textures, models and sounds, and the music tracks tagged
differently ("Deep Hell", "Elevator").

### D-121 Asset pipeline: host tools, audio split and output location
Decided by the owner on 2026-12-02 for M2:
- **Pillow** may be used by the texture and font converters, only to decode JPG/PNG and to
  rasterise TTF glyphs. Resizing to power of two, mipmaps and DXT1/DXT5 compression are our own
  Python code, so the output is deterministic and does not depend on the Pillow version.
- **Short sound effects are decoded offline** to 16-bit PCM in our own container (plan §12.2),
  which refines D-107: sounds of 5 s or less are decoded with the host `ffmpeg` command
  (installed in WSL with `apt`); downmixing (mono for sounds loaded with `Load3DSound`) and
  resampling (48 kHz and 22.05 kHz to 44.1 kHz) are our own Python code. Longer sounds and music
  stay the original Ogg bytes, renamed only. Vorbis is never re-encoded.
- **Converted assets are generated, not committed.** `build.sh` runs the converters into the
  build directory with a cache keyed on input file hashes and tool versions; the packs are added
  to the VPK from there. Nothing converted from `reference/` is committed to `assets/`.

### D-122 Pack layout, manifest and pack assignment (M2 step 1)
Proposed by the M2 worker and accepted by the owner on 2026-12-02; format in [ASSETS.md](ASSETS.md#packs-and-manifest).
- Four uncompressed packs with a sorted table of contents, 4 KiB-aligned entries and a CRC-32
  per entry. The pack TOC is the runtime lookup; `manifest.json` is the host-side record
  (Blitz path, sizes, SHA-256 of the source, tool versions) and is not needed at run time.
- Runtime names are the normalised Blitz path (lowercase, `/`, spaces to `_`); the game applies
  the same function to the strings it ports, so `"GFX\pretext.ttf"` finds `Pretext.TTF`.
- Assignment: `menu.pak` = `SFX/Button.ogg` only (the one language-neutral asset the original
  loads before play; menu art, font and music are new and arrive later). `en.pak`/`ru.pak` hold
  every shipped path that exists in the Russian overlay (the English file in `en.pak`, the
  overlay file in `ru.pak`), including `GFX/scp.jpg` (the loading screen), so the language pack
  must be mounted before Play. `game.pak` holds the rest.
- The 7 `GFX/launcher*` images are not shipped in either language (owner, 2026-12-02): the main
  menu replaces the launcher (plan §13). This supersedes the launcher entries in D-106's list of
  Russian files, so `ru.pak` has 28 entries, not 35.
- `GFX/npc/player.jpg` (multiplayer avatar, `game.bb:1596`) is also not shipped, as in §13.

### D-124 Texture and image conversion: where it differs from Blitz3D (M2 step 2)
Proposed by the M2 worker and accepted by the owner on 2026-12-02; rules and evidence in
[ASSETS.md](ASSETS.md#textures-and-images-m2-step-2). The converter reproduces what the Blitz3D
source does: every texture is loaded with RGB|MIPMAP added to its flags, the alpha rules
(`ddutil.cpp:494-509`), the nearest-neighbour stretch to the next power of two, and the mip chain
(floor of the 2x2 mean on the stored 8-bit values, so averaging is in the encoded colour space,
not linear light). `LoadImage` ignores the file's alpha, and so do we. The deliberate differences,
each marked `DEVIATION(D-124)` where it is coded:
1. **No black colour key on 2D images.** `DrawImage` treats RGB (0,0,0) as transparent
   (`gxcanvas.cpp:114, :454-460`). Every `DrawImage` of a loaded image in `game.bb` follows a `Cls`
   (`ClsColor` is only ever set to black, `game.bb:59, 380`): 384-385, 745-747, 768-769, 780-781,
   4301-4302, 4319-4320. The one other draw is `sign.jpg` (2103-2104), which has no black pixel. So
   the keyed pixels would show black anyway. The images
   are stored as opaque DXT1, which keeps the blocks next to black at full quality. The converter can
   bake the key into DXT1 1-bit alpha for an image (tested), if the port ever draws one over
   something that is not black.
2. **Area average for every shrink**: the 567x567 NPC textures to 512x512 (D-118; Blitz stretched
   them up to 1024) and `intro1-5`, `scplogo` to 960x540 (the original scales them at run time
   with bilinear filtering to the window size).
3. Blitz's limits that depend on the PC graphics card (square only, aspect ratio, maximum size in
   `adjustTexSize`) are not reproduced; power of two, at most 1024.
4. DXT is lossy where Blitz kept 16 or 32 bit surfaces. PSNR of the DXT step: median 40.7 dB,
   worst 29.5 dB (`map/door.jpg`). Measured on the host against the pixels that were compressed;
   nobody has looked at the textures on a Vita yet.

**`npc/glimpse4.png` at 512x512 (owner, 2026-12-02), an extension of D-118:** the 434x529 image
is stored as 512x512 instead of Blitz's 512x1024. Texture coordinates are normalised, so the shape
on screen does not change; only 17 rows of vertical detail are merged. **Implemented in M2 step 3**
(grey alpha on the source pixels, nearest stretch of the width 434 to 512, exact area average of the
height 529 to 512, then the 10-level mip chain and DXT5; `textures.fit`, marked `DEVIATION(D-124)`):
`gfx/npc/glimpse4.png.t11` is 349,568 bytes (0.33 MiB, not the 0.17 MiB first written here: that
was a DXT1 figure; the 512x1024 entry was 0.67 MiB). RGB PSNR of the DXT step 30.83 dB (was 33.22 dB
at 512x1024), alpha 43.70 dB (was 46.29 dB).

### D-125 Texture entry format and names (M2 step 2)
Proposed by the M2 worker and accepted by the owner on 2026-12-02; layout in [ASSETS.md](ASSETS.md#output). One entry type
`texture` (1) for JPG and PNG. A 16-byte header (format DXT1 / DXT1 with 1-bit alpha / DXT5, mip
count, effective Blitz flags with `0x8000` for 2D images, source size) is followed by every mip
level down to 1x1; the TOC carries width and height. Names are the normalised original path plus
`.t<effective flags>` (3D textures, e.g. `gfx/npc/173.jpg.t9`) or `.img` (2D images); a file used
with different flag sets (or as texture and as image, like `sign.jpg`) gets one entry per set. The
engine derives the name from the `LoadTexture` flags with the rule in `uses.effective_flags`.
Clamp flags are part of the name although they only select a sampler state, so two uses that
differ only in wrapping would store the pixels twice; no such pair exists today.

### D-128 Audio conversion and entry format (M2 step 3)
Proposed by the M2 worker and accepted by the owner on 2026-12-02; rules, measurements and the Blitz/FMOD
evidence in [ASSETS.md](ASSETS.md#audio-m2-step-3). It applies D-121 (5 s split, ffmpeg decode, own
downmix and resampler, Ogg bytes unchanged above 5 s) and D-107. Choices it adds:
1. **Names.** Every sound entry is `<normalised path>.2d` (`LoadSound`) or `.3d` (`Load3DSound`),
   one entry per distinct use of a file, `pcm` and `ogg` alike. The load command decides, as in
   `gxaudio.cpp:217`; the play command (`PlaySound` or `EmitSound`) does not. The suffix is not
   cosmetic: the same path is `pcm` in one language and `ogg` in the other for `radio2.ogg` and
   `goright.ogg`, so a plain name would force the engine to try two.
2. **Entry type 2 `pcm`**: 16-byte header (rate, frames, channels, sample format, source channels,
   source rate) and interleaved little-endian int16. TOC `meta0` frame count, `meta1` rate.
3. **Short means 5.0 s or less of frames decoded by ffmpeg** (`frames <= 5 x rate`). For all 130 shipped
   files this equals the granule position written in the Ogg stream (tested), so the line is
   the encoder's own length.
4. **Resampler**: Kaiser-windowed sinc (beta 9, 128 taps, stop band starting at the lower Nyquist
   frequency, exact unity DC per phase, taps on a 2^-32 grid, `math.fsum`). Stereo to mono is the
   plain (L+R)/2; int16 is `round(x x 32768)` half to even with clipping, no dither.
5. **Report groups** `short` / `medium` / `music` (music: longer than 20 s, which reproduces the
   plan's "17 tracks, 19.3 min"). The groups label the report only; they change no byte.

Deliberate differences from the original, each marked `DEVIATION(D-128)` where it is coded:
- Blitz loads every sound through FMOD 3 and resamples to the mixer's 44.1 kHz at play time; we
  decode and resample offline (D-121). The samples are not bit-identical to FMOD's own decode.
- A 3D sound is mixed to mono at load by FMOD (`FSOUND_FORCEMONO`); that FMOD takes the plain
  average is **not verified** (no FMOD in `reference/`). 3D sounds that stay Ogg (26 entries, 13 of
  them stereo) are not down-mixed by the converter: the engine must play them as mono.
- 3D-loaded copies the game never plays (`dontlook*.ogg.3d`) ship because the inventory marks the
  files as used (0.16 MiB English, 0.30 MiB Russian). The owner may drop them.

**Owner decisions (2026-12-02):**
- The 13 stereo 3D Ogg entries stay Ogg; the engine audio module mixes them to mono while playing
  (option (a); option (b), mono `pcm` for the ambients, would cost about 6.7 MiB more RAM).
- Sounds loaded with `LoadSound` but played with `EmitSound` are ported as the original behaves:
  the load command decides, so they play without 3D positioning (FMOD 3 leaves `FSOUND_2D`
  samples out of 3D processing; from FMOD's documentation, not tested).
- The never-played 3D copies of `dontlook*.ogg` keep shipping: they are logged as OB-011, a bug
  of the original to be fixed at the end by playing them where they were most likely intended.

### D-126 Fidelity: logic exact, assets optimised for the Vita
Decided by the owner on 2026-12-02. The port must be faithful, but optimised for the Vita:
- **Logic is critical** and stays the same as the original: tick order, `Rand` call order,
  timers, collision response, rounding, every value that changes gameplay (refines D-011).
- **Assets and presentation are not critical.** A change the player would not notice is allowed
  and kept: storing images opaque when they need no alpha, area-average shrinking, ignoring PC
  graphics card texture limits, lossy DXT compression, smaller textures as in D-118. Each one is
  still recorded in a decision and marked `DEVIATION(D-xxx)` in the code.
- **Logic optimisation comes last.** Rewrites of logic for speed on the Vita that leave the result
  mathematically the same (SIMD, restructured loops) are done in a pass at the end (M7), after the
  port behaves like the original, not while porting.

### D-127 Bugs of the original game
Decided by the owner on 2026-12-02. The goal is the game the developer intended, not the broken
original. When porting reveals an obvious bug that was clearly not intended (a variable name one
character off, a feature whose code was commented out or never called), the block is ported
**as it is** for now, marked `// ORIGINAL-BUG(OB-xxx)`, and logged in
[ORIGINAL_BUGS.md](ORIGINAL_BUGS.md) with the evidence and the proposed fix. At the end of the
port the bugs are fixed in one pass and the owner tests each fix for faithfulness. Deliberate
quirks of the original (D-011) are not bugs and are not logged.

### D-115 Verification of Blitz primitives on Vita

[M1](IMPLEMENTATION_PLAN.md#22-milestones) and [§23](IMPLEMENTATION_PLAN.md#23-verification)
call for tests of Blitz RNG, conversions, maths and strings. D-110 limits the port to a Vita
build. The host can prepare expected results, and the Vita can exercise the compiled primitives.

**Source of expected behaviour**

- [`bbruntime/bbmath.cpp`, `rnd`, `bbRnd`, `bbRand`, `bbSeedRnd`, `bbRndSeed`](../reference/blitz3d/bbruntime/bbmath.cpp#L28-L51)
  defines seed masking, the Park–Miller step, the low 16-bit midpoint used for each float draw,
  and inclusive integer bounds with reversed bounds swapped. `bbRand` truncates its scaled
  draw inside the runtime. Include zero and negative seeds, equal and reversed bounds, and
  interleaved `Rand`/`Rnd` calls that verify the shared RNG state after each call.
- [`compiler/exprnode.cpp`, `FloatConstNode::intValue`](../reference/blitz3d/compiler/exprnode.cpp#L237-L247)
  folds constants with `_RC_NEAR` and x87 `fistp`. At runtime, [`CastNode::translate`](../reference/blitz3d/compiler/exprnode.cpp#L41-L50)
  emits `IR_CAST`, [`Codegen_x86::munchReg`](../reference/blitz3d/compiler/codegen_x86/codegen_x86.cpp#L347-L397)
  lowers it to `fistp`, and [`Runtime::execute`](../reference/blitz3d/bbruntime_dll/bbruntime_dll.cpp#L92-L115)
  selects `_RC_NEAR` and 24-bit precision. For representable integer results, test nearest-even
  with positive and negative half ties and the adjacent binary32 values on either side.
- [`bbSin`, `bbCos`, `bbATan2`, `bbFloor` and `bbCeil`](../reference/blitz3d/bbruntime/bbmath.cpp#L11-L26)
  and [`pitchMatrix`, `yawMatrix` and `rollMatrix`](../reference/blitz3d/blitz3d/geom.h#L450-L460)
  supply maths cases. Use exact comparisons where defined, and explicit tolerances for
  non-exact transcendental results.
- [`bbMid` and `bbInstr`](../reference/blitz3d/bbruntime/bbstring.cpp#L35-L48)
  specify one-based indexing and the missing-match result. [`_bbStrToInt`, `_bbStrToFloat`,
  `_bbStrFromInt` and `_bbStrFromFloat`](../reference/blitz3d/bbruntime/basic.cpp#L145-L161)
  specify conversion entry points, including the runtime's [`ftoa`](../reference/blitz3d/stdutil/stdutil.cpp#L187-L247).
  Include empty strings, index boundaries and representative numeric strings. Compare output
  bytes for string formatting cases.

| Option | What it proves | Cost | Owner run on Vita |
|---|---|---|---|
| A. Python vectors and a separate Vita self-test | A standard-library generator in `tools/` emits independently derived vectors and is checked against hand-verified or captured Blitz cases. A probe VPK links the same primitive sources as the game and compares integer outputs, RNG state, selected float bit patterns and string bytes. It can catch compiler and runtime differences on the target. | Add a generator, fixed fixture and small probe target. Regenerate or extend vectors when new primitives are covered. | Build and run the probe once per relevant Vita toolchain or primitive change. Read its pass count and any first mismatch in its log. |
| B. Host generator tests and a game debug log | Unit tests verify the Python model and fixture stability. A Vita debug build prints a small set of primitive outputs and, when generation is available, the fixed-seed `FloorActions`, `FloorTimer` and sign texts from §23. Comparing the log proves those cases through the game path. Coverage is limited to what the debug run executes. | Reuse the game build and debug logging. Fewer probe files, with more manual log comparison and dependence on game startup. | Build and launch the debug VPK, run the documented fixed-seed scenario, and compare the log with the Python output. |

**Accepted by the owner on 2026-12-01: Option A**, Python-generated vectors and a separate Vita
self-test app. Option B is not used. Implementation follows in three separate pull requests (vector
generator with host tests, the primitives in `src/core/`, and the self-test probe).

### D-129 Static mesh conversion and entry format (M2 step 4)
Proposed by the M2 worker and accepted by the owner on 2026-12-02 (including the fixed surface order and the case-insensitive `.x` template names); rules, Blitz3D evidence and measurements in
[ASSETS.md](ASSETS.md#static-meshes-m2-step-4). Every shipped `.x` and the static
`endingScene.b3d` (48 files; `mental.b3d` is step 5) becomes one entry of type `mesh` (4) in
`game.pak`, built by porting `loader_x.cpp`, `loader_b3d.cpp`, `meshloader.cpp`, `collapseMesh` and
`MeshModel::add` / `transform` with IEEE single precision after every operation. Choices it adds:
1. **Names and kinds.** `<normalised path>.m` is what `LoadMesh` returns (all the nodes merged in
   `collapseMesh` order, world transforms applied); `<path>.h` is what `LoadAnimMesh` returns
   (hierarchy kept, vertices in the node's space, per node position, scale and rotation
   quaternion as `Entity` holds them). Only `spider.x` is `.h` among these 48: it has frames but no
   `AnimationSet`, so it is static (`mental.b3d` is `.h` too, with a skin section: D-130). Which command loads which file is derived from the call
   sites; a model file reached any other way stops the build.
2. **Entry layout:** header, node table, surface table, strings, then per surface the vertex block
   (f32 position, f32 UV0, optional RGBA8, optional f32 UV1) and the u16 index block, all in Blitz
   order and count (nothing welded, reordered or dropped). The brush holds RGBA8 colour, the
   effective blend and fx and up to two texture references by packed entry name with the flags of
   D-125 plus the texture's blend and `TEX_COORDS2`. TOC `meta0` / `meta1` = vertex and triangle
   count. The collision triangles are built by the engine from the same surfaces in
   `getCollider` order (surfaces, then triangles); no second copy.
3. **Surface order.** The original orders the surfaces of a loaded mesh by `memcmp` of the brush,
   which contains the heap address of the texture canvas, so for the shipped files (all brushes
   white, differing only in texture) it is not a function of the files. The converter uses the
   order of the materials in the file (the canvas pointer is replaced by its creation rank;
   everything else compared as the original does). It changes draw order and tie-breaking in
   collision queries at most.
4. **Stops the build (D-015):** a texture entry that does not exist (a model brush needs the
   `.t9` entry), a surface above 65,535 vertices, shininess on a brush, a texture matrix, bones,
   animation keys, a `.x` `AnimationSet`, a reference to a missing or ambiguous material, a
   triangle index out of range, a model file reached by a command other than `LoadMesh` or
   `LoadAnimMesh`.

Deliberate differences from the original, each marked `DEVIATION(D-129)` where it is coded:
- Surface order as in 3 (the original's is unspecified).
- No normals are stored: the game has no lights (no `CreateLight` anywhere in the source, only
  `AmbientLight`), no specular, no sphere or cube mapping.
- Brush colour and alpha as RGBA8 (all shipped values are 1.0); vertex colours and UV set 1 only
  where used (none, and `endingScene.b3d`).
- Decimal text of a `.x` is rounded double then single; DXFile's own conversion is not in
  `reference/`.
- `.x` type names are matched case-insensitively (`TextureFileName` is the D3DRM
  `TextureFilename`): an assumption, supported only by the game showing textured walls.
Please confirm the surface-order rule (3) and the hierarchy kept for the spider (1).

### D-130 Skinned mesh conversion and entry format (M2 step 5)
Proposed by the M2 worker and accepted by the owner on 2026-12-02 (u8 weights summing to 255, unknown `.b3d` chunks stop the build, mesh entry version 2); rules, Blitz3D evidence (file:line) and measurements in
[ASSETS.md](ASSETS.md#skinned-mesh-m2-step-5). It extends D-129 to `GFX/npc/mental.b3d`, the one
skinned model, built by porting the bone, key and `ANIM` parts of `loader_b3d.cpp`,
`MeshLoader::addBone` / `endMesh`, `MeshModel::createBones` and the key storage of
`animation.cpp`. Choices it adds:
1. **Entry.** `gfx/npc/mental.b3d.h` (what `LoadAnimMesh` returns), mesh entry **version 2** (all 49
   entries: the static ones differ from version 1 only in the version field and the now-used
   last header field). A vertex flag adds `u8 bone[4]` and `u8 weight[4]` per vertex; a **skin
   section** holds the animator objects (the mesh, then every `BONE` node in file order), each with
   the inverse bind transform exactly as Blitz computes it at load, and the key tracks.
2. **Keys are what Blitz holds after loading**: all `KEYS` chunks of a node merged into one sorted
   map per kind (position, scale, rotation), a later key at the same frame replacing the earlier,
   rotation keys not normalised, no resampling, reduction or baking. The `ANIM` chunk's flags,
   frame count (305) and fps are stored; Blitz uses only the frame count. `SEQS` chunks, which
   Blitz skips, are only noted in the manifest.
3. **Bones per vertex.** Blitz's rule (at most 4, sorted by weight, an equal weight behind the older
   one, a smaller fifth one dropped, the rest renormalised to sum 1) is ported exactly. **In
   `mental.b3d` it never fires: every one of the 3,348 vertices has exactly one bone with
   weight 1.0**, which Blitz skins without reading the weight.
4. **Weights are u8, sum 255** (plan 12.3): `floor(w*255)` with the missing units to the largest
   fractional parts. Error below 1/255 per weight, **0 for this file**. *Owner: confirm, or ask for f32
   (12 bytes more per vertex, 40 KB here; entry version 3).*
5. **Texture.** The brush texture `mental.png` does not exist, so as in Blitz the surface has no
   texture (the `.b3d` brush colour 0.8 is kept, stored as 204). The game then gives every
   instance one of five textures with `EntityTexture` (`game.bb:2037`): `mental`, `173`,
   `clothwander`, `eyekiller`, `unknown`, all `.jpg.t9` entries. The engine applies it per
   instance; the entry names none.
6. **Stops the build (D-015):** a `BONE` / `KEYS` / `ANIM` on a file loaded with `LoadMesh`, a
   skinned mesh that is not the root, an `ANIM` without a skinned mesh, `KEYS` on a node that is
   not a bone, `KEYS` flags other than 1, 2, 4, a chunk the original skips (anything but `SEQS`),
   a `BONE` that names a vertex that does not exist, a non-finite weight, a vertex whose weights
   sum to 0 or less, more than 254 bones, a missing `ANIM` frame count, a texture file that
   exists but has no entry.

Deliberate differences, each marked `DEVIATION(D-130)` where it is coded:
- Weights as u8 (4 above); normals dropped (D-129); brush colour as RGBA8.
- **Unused bone slots and weights are read as 255 and 0.0.** The original leaves them uninitialised
  (`surface.h:19-22`, `loader_b3d.cpp:155`), see ASSETS.md "Findings". Nothing else is possible.
Not changed and worth a decision when the engine is written: Blitz culls the skinned mesh by the box
of the rest-pose vertices, which the animation leaves (plan 9).

### D-131 Font conversion and entry format (M2 step 6)
Proposed by the M2 worker and accepted by the owner on 2026-12-02 (the `font` entry and its format). The three GDI rules marked ASSUMPTION stay unconfirmed by the owner's choice: the optional Windows check program is not run; revisit only if text placement looks wrong in game. Rules, Blitz3D evidence (file:line) and measurements in
[ASSETS.md](ASSETS.md#fonts-m2-step-6). It applies D-103 (baked bitmap fonts, Liberation Mono for
the missing `Courier.ttf`), D-121 (Pillow rasterises glyphs only) and D-126 (logic exact, assets
free). Choices:
1. **Two fonts only:** `GFX\pretext.ttf` at Blitz size 128 and `GFX\Courier.ttf` at 18 (Liberation
   Mono), entries `gfx/pretext.ttf.f128` and `gfx/courier.ttf.f18` (`<normalised path>.f<size>`).
   The launcher fonts (`game.bb:38-39`) and the future menu font are not baked.
2. **The Blitz size is a GDI cell height** (`CreateFont` with a positive height,
   `gxgraphics.cpp:255-259`), so the em size is found from the font tables: Pretext **em 100**
   (cell 128 = ascent 104 + descent 24, from its VDMX table), Liberation Mono **em 15** (cell
   18 = 13 + 5). `FontHeight()`, `StringWidth` and `Text`'s centring use these numbers, with
   Blitz's widening of cells for negative bearings (80 of 91 Pretext characters), taken from the
   tables, never from Pillow's layout.
3. **Assumptions to confirm (no Windows in the repository):** (a) ascent and descent without a
   VDMX table are the ceilings of `usWinAscent` / `usWinDescent` (Pretext's VDMX agrees in all 248
   rows); (b) an advance that is exactly half a pixel rounds up (every Pretext digit is 85.5 px
   and becomes 86; Pillow's FreeType agrees); (c) GDI's ABC widths are the floor and ceiling of
   the glyph box. If one is wrong, a width is off by a pixel (b, c) or Liberation Mono's em size
   changes (a). *Owner, optional, needs Blitz3D on a Windows PC: with `Pretext.TTF` in a `GFX`
   folder next to the program, this prints the numbers to compare; the expected output is
   `128 412 258`. If a number differs, tell me which one.*

   ```blitzbasic
   Graphics 640,480
   f = LoadFont("GFX\Pretext.ttf",128)
   SetFont f
   Print FontHeight() + " " + StringWidth("PAUSED") + " " + StringWidth("152")
   WaitKey
   ```
4. **Pretext is baked aliased** (1-bit coverage as 0 / 255, matching font smoothing off,
   `gxgraphics.cpp:250-253`) into a 1024 x 1024 A8 atlas with the full mip chain (11 levels, 1.335
   MiB), one atlas texel per sign texel. Every glyph has an 8 px margin on an 8 px grid, so mips 0-3
   do not bleed (the format records this; M = 4 does not fit 1024 x 1024). **Liberation Mono is
   antialiased** (D-103), 128 x 128, no mips, 17,952 bytes.
5. **Entry type 5 `font`:** 48-byte header (atlas size, mip count, bleed-free levels, em size,
   cell height, ascent, descent, internal and external leading, default character, glyph count),
   16-byte glyph records (code, atlas rectangle, drawing offset from the pen and the line top,
   advance), then the A8 levels. Packed in `game.pak`; TOC `meta0` / `meta1` are the atlas width
   and height. `GFX\Courier.ttf` moves from `missing` to a new manifest list `substituted`.
6. **Characters** come from `game.bb`: Pretext 32-122 (91, the random sign characters
   `Chr(Rand(33,122))`, the sign literals, `PAUSED`, `YOU DIED`), Liberation Mono 32-126 (95). A text
   that needs another character stops the build. A character that is not in an entry draws as the
   default character (32), as Blitz does for a character outside the font.
7. **Colour for the engine:** Blitz draws black text as RGB (0, 0, 16) (`gxfont.cpp:34-36`), the
   floor signs included. The `sign_text` and `ui_text` shaders have to use it.
8. **HUD font shader:** because Liberation Mono is baked antialiased, `ui_text` is alpha-blended for
   it (plan 8 said alpha-tested for every original text); only Pretext is alpha-tested.

Deliberate differences, each marked `DEVIATION(D-131)` where it is coded: FreeType glyph bitmaps
instead of GDI's (shapes may differ by a pixel); ink is not clipped to the Blitz cell (9 Pretext
glyphs keep one pixel column); only the used characters are baked; Liberation Mono instead of the
unknown substitute font Windows used; bleed-free mips to level 3 only. Not a bug of the original:
the credits (`game.bb:4336`, `4348`) are drawn with the HUD font, not Pretext.


### D-010 Fixed 60 Hz simulation
Accepted by the owner on 2026-12-02 (implemented and tested in M1).
The original advances all game state once per loop at 60 loops/s (`CreateTimer(60)`), with no
delta time. Proposal: fixed 60 Hz tick; never scale per-tick constants. Rendering may skip
frames under load but the simulation does not slow down (unlike the original, which did).

### D-011 Behaviour fidelity over code fidelity
Accepted by the owner on 2026-12-02 (refined by D-126).
Reproduce what the player sees and hears, including gameplay-relevant quirks of the original
(RNG call order, float rounding, collision response). Restructure the code freely.

### D-104 Scope
Accepted by the owner on 2026-12-02. The main menu shows a **Multiplayer** item that is visible but disabled
for now (multiplayer options: plan §21).
Single-player only at first. Multiplayer (`server.bb`), the Windows launcher, the auto-updater
and debug features are not ported; the launcher's Area/Sector choice moves to a Vita-native
start menu.

### D-132 Build integration, cache key, pack reader and boot check (M2 step 7)
Proposed by the M2 worker and accepted by the owner on 2026-12-02 after a pass on the Vita Slim (below). It applies D-121 (cache, output location),
D-122 (pack format), D-015, D-110 and layering rule 8. Details in
[ASSETS.md](ASSETS.md#build-integration-m2-step-7). The docs left these open, so the worker chose:
1. **CMake runs the pipeline**, as the custom target `game_assets` (not part of ALL). The game VPK
   depends on it, so every game build runs `python3 tools/assets build --out build/<preset>/assets`
   first. `build.sh` only checks the prerequisites (Pillow, ffmpeg, ffprobe) and only for the game
   target, so the probe targets never touch the pipeline. `--clean` removes the build folder and so
   rebuilds the assets.
2. **Cache key** (`tools/assets/cache.py`): SHA-256 over every file under the game and overlay
   folders (not only the shipped ones, so no list can go stale), the substitute font file, the tool
   versions of `manifest.tool_versions()`, **and the pipeline's own source files**. The last part is
   beyond D-121's list: it only adds misses (a converter edited without bumping its version still
   rebuilds). A hit also needs the four packs on disk to match the size and SHA-256 the manifest
   records. A miss rebuilds everything; there is no per-file reuse. `manifest.json` is deleted
   when a rebuild starts and written last, so a stopped build can never look finished.
   `manifest_version` is 2 (new `cache` record); the pack bytes did not change.
3. **Packaging:** the four packs go in as `app0:assets/menu.pak`, `game.pak`, `en.pak`, `ru.pak`.
   `manifest.json` is not packaged.
4. **Reader** (`src/engine/assets/pack.{h,cpp}`): plain C++17 over `std::FILE`, status codes, no
   exceptions. `Open` applies the format's rules and a few the writer's own Python reader does not
   (flags 0, header padding 0, pack id equals the expected one, TOC after the header, the path
   alphabet, file under 2 GiB). It does not CRC at open: that would read the whole 58 MiB at every
   start. CRC-32 is computed on demand (`assets::Crc32`, checked against the zlib test vector at
   compile time). One heap block per open pack (32 bytes per entry plus the path strings).
5. **Boot check** in `src/main.cpp`, temporary: the first and last entry of every pack plus
   `sfx/button.ogg.2d`, `gfx/pretext.ttf.f128` and `gfx/npc/mental.b3d.h`, read into one static
   1,597,440-byte buffer (the largest sample rounded up to 4 KiB). A failure is logged and the
   game boots anyway.
6. **Proof without a console:** the reader cannot run on a host (D-110), so
   `tests/pack_reader_port.py` repeats its rules in Python, rule for rule, and the tests run that
   port on the real packs and on damaged copies; other tests keep the two texts in step.

**Hardware result (2026-12-02, Vita Slim, SD2Vita, owner):** `./build.sh --clean` converted the
assets in 32.0 s; the next `./build.sh` printed `[OK] assets up to date` and did not repack. VPK
43 MB (the VitaSDK packer deflates; 44,513,679 bytes), four packs and no `manifest.json` inside.
The owner's packs are byte-identical to the maintainer's rebuild of the same commit (different
Pillow and ffmpeg builds). `boot.log`: all four `header+toc=ok`, ten `sample ... ok`, `ASSETS: OK`,
triangle submitted. Measured: **10 samples (5.2 MB) read and checked in 2019 ms** (about 2.6 MB/s
from `app0:` on SD2Vita with `fread`; see TODO "Asset loading speed"). `platform.log`: Performance
clocks verified at start and after both resumes (LiveArea: `pause reason=system-ui`, then
`resume`; sleep: `resume` only, because the process is frozen before it can poll, as in M1), no
late or dropped ticks.

### D-133 Shader set, Shader Baker and the stale-binary check (M3 step 3.1)
Proposed by the M3 worker and accepted by the owner on 2026-12-02 after the hardware pass below. Implements plan §8 and D-101; nothing here has run on a Vita yet (the shaders
were read against the probe sources and vitaGL's own Cg in `third_party/vitaGL/source/shaders/`, not
compiled). Where the plan leaves a choice, the choice is below.

**1. Programs (8).** `world_ffp`, `world_ffp_lm`, `sign_text`, `ui_2d`, `ui_text`, `fx_blur`, `fx_fade`,
`post_final`; `world_skinned` is M4. Sources in `src/engine/render/shaders/` (`<program>.vert/.frag`; `ui_text` uses
`ui_2d.vert`, `fx_blur` and `post_final` use `fullscreen.vert`). The table in
`src/engine/render/shader_programs.h` is the one list the baker, the game registry and `tools/check_shaders.py`
share (the checker reads its `{"name", "vert", "frag",` lines).

**2. World variants: two, from the data.** `tools/shader_variants.py` sorts every surface of the 49 mesh
entries (run on the real pipeline output by `tests/test_shaders.py`): **115 surfaces** have one texture on UV set 0
(`world_ffp`), **17** (all of `endingScene.b3d`) have two textures, the second on UV set 1 with the lightmap
(`world_ffp_lm`), 1 is the skinned `mental.b3d` (no texture in the file, `EntityTexture` per instance,
`game.bb:2037`: `world_skinned`, M4). Sprites, cubes, enemies and the vignette are one-texture surfaces drawn by
`world_ffp` (`bbCreateSprite` is full-bright, `bbblitz3d.cpp:1108-1113`). A variant is a separate program only where a
uniform would change what the GPU compiles: the texture count (a second fetch is real cost), and the UV set of
stage 1 (an attribute). Everything else is a uniform: texture blend (a one-hot `stageNMode`: alpha 1, multiply 2,
add 3, multiply x2 5, branch-free), the texture's alpha flag (`stageNAlpha`), `ScaleTexture` and the other
texture-matrix commands (two `float3` rows per stage), ambient (white for `EntityFX 1`), brush colour and alpha,
fog on or off (`EntityFX 8` is `fogParams = (1, 0)`).

**Not baked, because no data needs it** (each is a test failure in `test_shaders.py` the day the data changes, and a
new variant costs one bake): zero textures; **alpha test** (no texture has the mask flag 4, `brush.cpp:158` is the only
way `FX_ALPHATEST` is set, and a `discard` would turn off early depth rejection for every pixel of the program);
vertex colours and `EntityFX 2` (`COLORVERTEX`; no stored surface has vertex colours, `EntityFX` is only called with 1
and 8); flat shading (`EntityFX 4`); sphere and cube mapping; specular (no lights, D-129). Entity blend, culling,
depth and double-sided drawing (`EntityFX 16`) are GL state, not shader code.

**3. Interface.** Attribute locations are baked: `position` 0 (3 floats in `world_ffp`, `world_ffp_lm`, `sign_text`; 2
in the 2D and full-screen programs), `uv0` 1, `uv1` 2. Uniform names and the program each belongs to are in the table;
all are used (the compiler drops unused ones, which the baker reports). `mvp` is projection x view x world, uploaded
with `glUniformMatrix4fv(..., GL_FALSE, column-major GL array)` (the convention of vitaGL's `skybox_env_map` sample) and its
clip `w` must be the eye-space depth, which any perspective projection gives. Samplers are `tex0 : TEXUNIT0`,
`tex1 : TEXUNIT1`. `ambient` and `fogColor` are the 0..1 values of Blitz's 8-bit `int(x*255)` packing
(`gxscene.cpp:249-252, 308-315, 353-357`), computed by the engine. 2D positions are pixels, origin top left;
`screen = (2/w, -2/h, -1, 1)`. Font atlases are read from the `.a` channel (the engine uploads them as `GL_ALPHA`).
`ui_text`'s `textEdge = (1, 128/255)` for the 1-bit Pretext and `(0, x)` for the antialiased HUD font; a tint whose
rgb is exactly 0 becomes (0, 0, 16/255) (`gxfont.cpp:34-36`, D-131 item 7). `fullscreen.vert`'s `uvMap` is (1, 1, 0, 0)
for an OpenGL-oriented render target and (1, -1, 0, 1) for an image; M3 step 3.5 chooses after the render-to-texture
check.

**4. Equations (file:line in the shader comments).** Ambient-only lighting: colour = clamp(ambient x brush colour),
alpha = brush alpha (`gxscene.cpp:36-41, 249-252, 405-417, 455-457`); texture stages BLENDTEXTUREALPHA / MODULATE / ADD /
MODULATE2X with ARG1 = texture and ARG2 = current, alpha op MODULATE or SELECTARG2 by the texture's alpha flag
(`gxscene.cpp:80-83, 186-204`); texture matrix `u' = u c sx + v s sx + tx`, `v' = -u s sy + v c sy + ty`
(`texture.cpp:169-180`, `gxscene.cpp:175-181`); linear W-fog per pixel `f = clamp((end - z)/(end - start))`, rgb =
mix(fog, rgb, f) (`gxscene.cpp:63-65, 254-257, 353-364`), passed as `fogParams = (end/(end-start), 1/(end-start))`.
`sign_text` colours the glyph with the **lit** (0, 0, 16) because the original text is a texel of the sign texture
(plan §10 left the lighting out). `fx_blur` has **no fog**: the blur sprite belongs to a second camera whose fog mode
is the default `FOG_NONE` (`dreamfilter.bb:8-28`, `camera.cpp:16`).

**5. Deliberate differences** (`DEVIATION(D-133)` in the sources): the texture stages compute in float and round
once, D3D 7 hardware used 8 bits per stage; `ui_text` makes the alpha test a blend factor of 0 or 1 instead of a
`discard`.

**6. Files.** Baked programs and the manifest live in `tools/shader_baker/baked/` next to `probe.bin`
(`<program>.bin`, `manifest.json`); the game package gets `app0:assets/shaders/<program>.bin`. The baker writes to
`ux0:data/DAVG00087-shaders/` (`baker.log` too). It still exports the graphics probe's `probe.bin` and `texture.bin`
in the same all-or-nothing transaction; they are not in the manifest and the boot triangle keeps its own
`probe.json` record. The manifest format is in `tools/shader_baker/README.md`.

**7. Stale check.** `tools/check_shaders.py`, run by the game's build before packaging (CMake custom command with
every source, the table, the manifest and the binaries as dependencies), stops with a message naming the program when
a table program is not in the manifest or has no binary (and the reverse), a source's SHA-256 differs from the
manifest, a source is missing or unused, the manifest's vitaGL commit differs from `third_party/vitaGL`'s HEAD, a
binary's size or SHA-256 differs from the manifest or its envelope is invalid. No fallback, no override (D-015).
**Consequence: the game package cannot be built until the first bake is committed**; the probe VPKs are not affected.

**8. Game side.** `engine/render/shader_registry` loads the programs of the **table** (it does not parse the manifest
in the game; the build check guarantees the packaged files are the manifest's), checks link status, attribute
locations and every uniform, logs one line per program and `SHADERS: OK` or `SHADERS: FAIL <program>: <reason>`, and
never stops the boot. A uniform missing from a baked program is a failure; an extra parameter the compiler added is not.

**Open points handed to later steps:** fog with `start == end` (`game.bb:881` calls `CameraFogRange camera, 0.1, 0.1`):
D3D's result is undefined, the engine decides what `fogParams` it passes (3.3); the engine must reproduce Blitz's
8-bit packing of ambient and fog colour, which does not clamp (`gxscene.cpp:308-310, 353-354`; `game.bb:5434` and `5445`
pass `255-KillTimer` and `150-KillTimer`) (3.3); the `uvMap` orientation (3.5); the A8 upload format (3.2).
*Owner: confirm the two world variants and the "no alpha test, no vertex colour" choice, or ask for them.*

**Hardware result (2026-12-02, Vita Slim, owner):** Shader Baker baked all ten programs (`PASS: wrote
every program and manifest.json`, vitaGL `a226645`); its `probe.bin` came out byte-identical to the
committed one. With that bake committed, the game logged `SHADER: <name> ok` for all eight programs
and `SHADERS: OK`, then drew the triangle. The owner reports the run was made with
`ur0:data/libshacccg.suprx` renamed and that pause/resume worked (the copied `platform.log` shows no
pause event for that run). Sizes in `boot.log` are 12 bytes below the baked files: the staged envelope
header.

### D-134 GPU resources from the packs, the read path and the debug screens (M3 step 3.2)
Proposed by the M3 worker and accepted by the owner on 2026-12-02 after the hardware pass below. When proposed, nothing had run on a Vita: the code was only syntax-checked against the VitaSDK
headers and vitaGL sources, and its rules were proven in Python (`tests/loader_port.py`). It applies D-015, D-101,
D-122, D-125, D-129 to D-131, D-133 and layering rule 8; where the docs left a choice, the choice is below.
Details: [ASSETS.md](ASSETS.md#runtime-loading-m3-step-32), [ARCHITECTURE.md](ARCHITECTURE.md#gpu-resources-m3-step-32).

**1. Sampler state.** 3D textures: trilinear (`LINEAR_MIPMAP_LINEAR` with a stored chain, `LINEAR` for one level),
magnification `LINEAR`, wrap `REPEAT` except `CLAMP_TO_EDGE` on S for flag 16 and on T for flag 32 (Blitz clamp u /
clamp v). The state is set before the first level goes up, because vitaGL decides from the minification filter
whether the chain is used. 2D images (`0x8000`, one level): **`NEAREST`, `CLAMP_TO_EDGE`**. Blitz `DrawImage` is an
unfiltered copy of the surface; the project's earlier hardware test S-2 showed that nearest on the Vita matches it,
and bilinear would blur every 1:1 image. Scaling a 2D image (the loading screens) is not done by the original.

**2. Mesh buffers: one vertex buffer and one index buffer per surface.** The alternative, one pair per mesh with
offsets, saves GL objects (a mesh has 1 to 17 surfaces) but needs a base offset on every draw and ties all
surfaces' lifetime together. The renderer draws per surface anyway (one brush = one program, textures, blend), a
per-surface buffer needs no offset arithmetic, and the packed meshes are small (the largest English mesh entry is
230,272 bytes), so the cost of the extra objects is small. The stored vertex block is uploaded as it is
(interleaved, so vitaGL takes its packed draw path): position at 0, UV set 0 at 12, then optional colours, UV set 1
and skin data. Attribute indices are those of `shader_programs.h`: 0 position, 1 UV0, 2 UV1. Front faces are
clockwise (Blitz / D3D), so the screens use `glFrontFace(GL_CW)` with back-face culling.

**3. RAM copies kept (for M4 collision and skinning).** Per surface the positions (3 floats per vertex,
de-interleaved) and the u16 index list, exactly the triangles of the original's collision order (D-129). The
mental.b3d skin section stays in RAM byte for byte, unused until M4. Nothing else of a vertex block stays in RAM.
English set: 992,828 bytes for the 49 meshes (891,000 bytes of positions and indices, 101,828 bytes of skin
section), 3,072 bytes of glyph tables for the 2 fonts; no copy of any texture.

**4. Fonts.** The A8 atlas is a `GL_ALPHA` texture (`ui_text.frag` reads `.a`). vitaGL generates the mip chain of
an A8 texture itself (`glGenerateMipmap`) and ignores stored levels, so level 0 is uploaded and the chain is
generated when the entry stores one. Magnification `NEAREST` (text is drawn 1:1 and the 1-bit Pretext font must
stay hard), minification `LINEAR_MIPMAP_LINEAR`. The glyph table and the metrics (the first 48 + 16 x glyphs
bytes of the entry) are copied to RAM; `StringWidth` is the sum of the advances (`gxFont::getWidth`), a missing code
gives the default character.

**5. Read path: one implementation (D-015).** Proposal: **`sceIoOpen` / `sceIoRead` in requests of 1 MiB**
(`platform::FileReader`, used by `assets::Pack` for its header, table and entries). The owner measured plain
`fread` at about 2.6 MB/s from SD2Vita (D-132); whether large direct reads are faster is the open question, so the
debug module `src/debug/read_compare` reads the same 82 texture, mesh and font entries of `game.pak` (15,495,309 bytes) by
every method below, in this order, checks each entry's CRC-32 against the table of contents and logs one
`READCMP:` line per method. The owner's run fills in the table:

| Method | MB/s (owner, Vita + card) |
|---|---|
| stdio `fread`, default buffer (what M2 had) | |
| stdio, `setvbuf` 1 MiB | |
| sceIo, 64 KiB requests | |
| sceIo, 256 KiB requests | |
| sceIo, 1 MiB requests (the product default) | |
| sceIo, 4 MiB requests | |
| stdio, default buffer, again (shows the spread between two identical runs) | |

How the owner's numbers decide it, and which code goes **in the same pull request that records them**:
* **sceIo is clearly faster** (more than the spread of the two stdio runs): delete `src/debug/read_compare.{h,cpp}`
  (every `ViaStdio` line and the `<cstdio>` use go with it), their two lines in `GAME_SOURCES` in `CMakeLists.txt`,
  the `debug/read_compare.h` include and the `RunReadComparison` call in `src/main.cpp`. Set
  `FileReader::kDefaultRequestBytes` to the fastest size of the table and remove the `requestBytes` parameter of
  `ReadAt`. `platform/file_reader` and `assets::Pack` stay as they are.
* **No clear difference or stdio faster:** the product goes back to stdio. Delete `src/platform/file_reader.{h,cpp}`
  and their line in `GAME_SOURCES`, `SceIofilemgr_stub` in `target_link_libraries`, and the `ViaFileReader` /
  sceIo lines of `read_compare` together with the whole module as above; `assets::Pack` returns to `<cstdio>`
  (`fopen`, `fseek`, `fread`; the version before this change is in the git history, `src/engine/assets/pack.{h,cpp}`)
  with `setvbuf` at the best size of the table if it helps; `tests/test_pack_reader.py::test_reader_layering` allows
  `<cstdio>` again. `memory_info` and everything else stays.
Either way exactly one read path stays. The numbers also go into D-108 and the TODO entry "Asset loading speed".

**6. Other choices the docs left open.**
* A malformed or missing entry, a name in both packs, or a mesh texture link without a texture entry stops loading
  with one `RESOURCES: FAIL <pack> <entry>: <reason>` line; everything created is freed. The game keeps running (a
  red screen) so the log can be read. There is no placeholder resource.
* No CRC-32 at load time (it would cost CPU on every start; the decoders check every structural rule). The read
  comparison does check CRC-32.
* One read buffer, sized at load time from the largest entry of the three types (1,400,832 bytes).
* A frame is presented every 2 MiB of stored bytes and three more after the last upload, so that vitaGL frees its
  temporary upload memory (it does that when a frame is swapped). The simulation thread starts before loading, so
  pause, resume and quit keep working while files are read; the loading frames wait while the app is paused.
* The M2 boot check is removed (it amends D-132 item 5); D-132 item 4 (the reader over `std::FILE`) is amended by
  item 5 above once the owner has decided. The pack reader's rules did not change.
* Surfaces with two textures use `world_ffp_lm`, all others `world_ffp`; no new or changed shader was needed (the
  8 baked programs only).
* The debug screens (`src/debug/resource_screen`, `engine/render/painter`) are a viewer, not the renderer of 3.3:
  one draw per call, white ambient, fog off, no texture matrices, 2D quads from vitaGL client arrays.

**7. What the owner's test must settle** (nothing below is known): whether textures are upright and not garbled;
whether the DXT5 glimpse is transparent; whether the room is textured and not inside-out (Triangle toggles
culling); whether the mip strip (page a/6) is clean down to the smallest quad (the 2 x 2 and 1 x 1 tail levels of a
DXT chain hand `sceGxmTransferCopy` a width of 0; if the strip shows noise, stop uploading at 4 x 4); the measured
GPU memory against the estimate (`gpu_est` against `gpu_measured`, the 960 x 540 images sit in 1024 x 1024 boxes,
ASSETS.md); the read numbers above; and that the PS button and back keeps both screens intact (vitaGL has no suspend
code and keeps no shadow copy, so this relies on the system keeping the app's memory, as for the M1 triangle).

**Hardware result (2026-12-02, Vita Slim, SD2Vita, owner):** read comparison over the same 82 entries
(15,495,309 bytes, every entry CRC-checked): stdio default 3.0 MB/s (twice), stdio with a 1 MiB
`setvbuf` 11.5, sceIo 64 KiB 11.1, 256 KiB 11.7, **1 MiB 11.8**, 4 MiB 11.7 MB/s. Loading the
English set (39 textures, 49 meshes, 2 fonts; 16.5 MiB on disk) took **1631 ms** at 11.4 MB/s
(textures 1279 ms, meshes 185 ms, fonts 136 ms). GPU memory: estimated 18,957,392 bytes, measured
18,960,784 (vitaGL VRAM free 85,896 -> 67,380 KiB); RAM copies 995,900 bytes. `RESOURCES: OK`. The
owner reports all textures, models and the `endingScene` lightmaps correct and sharp, and
pause/resume working (LiveArea and sleep, both in `platform.log`). The logged run did not open pages
a/4-a/6; the owner checked every page in an earlier run of the same build and confirmed them: the
Pretext atlas, the HUD text and the mip strip, **clean at every mip level down to 1x1** (so the 2x2
and 1x1 DXT tail levels work on hardware).
**Read path:** sceIo in 1 MiB requests stays (it is already the product path under `assets::Pack`);
stdio is not used. The debug comparison (`src/debug/read_compare.*`) is removed in M3 step 3.3, built
and tested there.

### D-135 Blitz scene graph, camera, render states and the renderer frame (M3 step 3.3)
Proposed by the M3 worker and **accepted by the owner on 2026-12-02** after the hardware pass below. When proposed, nothing of it had run on a Vita: the code is syntax-checked against the
VitaSDK headers and vitaGL sources, and its maths are checked by a Python port (`tests/b3d_math_port.py`,
`tests/test_b3d_math.py`) against first-principles values and against numbers printed by the real C++ compiled on the
build machine by a throwaway harness (not in the repository; D-110). It applies D-015, D-101, D-116, D-117, D-126,
D-127 and D-133. Where the docs left a choice, the choice is below, so that the owner can change any of them.
Details: [ARCHITECTURE.md](ARCHITECTURE.md#scene-graph-camera-and-renderer-m3-step-33-d-135-accepted).

1. **Meshes are shared.** `CopyMesh`, `CopyEntity` and `LoadMesh` of a loaded mesh point at the same GPU buffers; no
   vertex data is copied. The game never edits a mesh's vertices after copying it (it only moves, turns, scales and
   textures the copy), which is the one thing that would need a real copy.
2. **A surface's stored blend counts as explicit.** The pack stores the brush blend of each surface (D-129). It is
   combined like `Brush::Brush(a, b)` with the entity brush, so an entity's `EntityBlend` wins (brush.cpp:58-80).
3. **Untextured surfaces and sprites draw with a 1 x 1 white texture** and multiply stage mode, so the brush colour
   alone shows, which is the Direct3D result with no texture bound.
4. **Culling.** CCW front faces (Blitz meshes are clockwise from the front: `glFrontFace(GL_CW)`), back faces culled,
   culling off for EntityFX 16. A negative scale does **not** flip the winding: the plan text for this step said it
   would, but `gxscene.cpp` flips the cull mode only for `Mirror` (and `ScaleEntity` does not call it). This follows
   the source; it corrects the step text. The test row shows a mirrored cube.
5. **Fog `start == end`** (`CameraFogRange camera, 0.1, 0.1`, game.bb:881): Direct3D's formula divides by zero. The
   span is limited to 1e-6, giving a step at `end` (lit before, fog colour after). Whether a real D3D7 driver does
   the same is **not known** (the Blitz source and help do not say). In the game it is only used with ambient 0 and
   black fog, where all readings are black. Owner: compare on the PC if it matters.
6. **Ties.** Two models of equal `EntityOrder`, or equal origin distance in the transparent queue, are drawn in
   traversal order (`World::enumVisible`). Blitz's `std::multimap` / priority queue leaves that order unspecified.
7. **Fixed pools** (no allocation after start; overflow is dropped and counted in the stats line): entities 1024,
   textures 64, snapshot items 512, cameras 2, sprite quads per frame 64, queued transparent surfaces 1024. The debug
   scene uses about 50 entities; the whole game about 400 (to be measured in M4).
8. **Two texture slots per brush** (the world programs have two stages). A texture in slot 2..7 is rejected when set.
9. **EntityFX bits** 2, 4, 32, 0x4000, 0x8000 and mask (alpha-test) textures are not implemented by the baked
   programs; they are ignored and logged once (`SCENE: fx bits ...`). The game uses 1 and 8 only and ships no mask texture.
10. **Logic frustum constants.** The 800 x 600 viewport of `options.ini` is hard-coded (`kLogicViewportWidth/Height`),
    since it is what `EntityInView` must reproduce (D-117, OB-012). The render frustum keeps the same height and widens
    to 960 x 544.
11. **MSAA is a parameter** of `SceneRenderer::Init` (1, 2 or 4), not tied to a clock profile. The test scene uses 4.
    The frame time with it is not known until measured on the Vita (D-108 stays Open).
12. **Thread hand-off** as D-116 says, no deviation: a lock-free triple buffer of snapshots, one frame latency. The
    HUD numbers use a second triple buffer and the simulation thread's log lines a 64-slot ring (`debug/log_queue.h`).
13. **`kSceneUvMap` is unverified.** The scene target is rendered through an FBO, and vitaGL flips an FBO's
    viewport; from its source (`misc.c`, `framebuffers.c`) the texture is in OpenGL orientation, so `post_final` is
    given `uvMap = (1, 1, 0, 0)`. If the owner sees the image upside down, the one constant to change is
    `kSceneUvMap` (`(1, -1, 0, 1)`).
14. **Vignette in the test scene** is scaled wider by `(960/544) / (800/600)` so that it still reaches the sides of the
    wider render frustum. This is presentation (D-126) and applies to the debug scene; the game port decides the
    final value. `// DEVIATION(D-135)` marks it.
15. **Test scene presets.** Default Brightness is 80 (the shipped `options.ini`; game.bb:46 clamps 10..150). The
    camera of the ending-scene preset is the middle of the mesh's bounding box, not a game position (the game places
    its camera by gameplay code of M4).
16. **Transcendentals.** `sinf` / `cosf` / `atan2f` on the Vita may differ from the PC's by an ulp. The port does not
    emulate x87 precision (D-126 note); angles are compared in the tests to 2e-5 degrees.
17. **Depth range.** The game's camera has near 0.001 and far 10 (game.bb:474). With a depth buffer of limited
    precision this can fight; the port keeps the numbers. If the owner sees z-fighting at distance, say where, and the
    near value (a presentation setting) can be revisited.
18. **Removed** with this step: `debug/read_compare.*` (D-134 item 5, 1 MiB reads stay; measured 11.8 MB/s),
    `debug/resource_screen.*` and the 3D parts of `engine/render/painter` (BeginFrame/Present too).

**Hardware result (2026-12-02, Vita Slim, owner):** after a console restart (see TODO "Launch error C1-2755-9
after reinstall") the build ran: `SHADERS: OK`, `RESOURCES: OK` (1605 ms, 11.8 MB/s), `SCENE: ok target=960x544
msaa=4x`. The owner reports the start view 1:1 with the PC original, all fog and brightness presets, all nine test
objects, `endingScene` with its lightmaps, movement, culling and pause/resume correct. Measured over 387 one-second
samples with 4x MSAA: 59.9 fps, 16.68 ms average frame, floor 0 at 11-18 draws and about 650-750 triangles,
`endingScene` at 18 draws and 2,815 triangles; worst second 54.9 fps (114 ms max frame) apart from one sample of
6 fps (2.7 s frame), most likely the suspend in the run. No dropped snapshot items. Evidence for D-108, not a target.
The one visible difference the owner noticed, blurry textures at grazing angles, is the original's filtering
(D3D 7 trilinear, no anisotropic filtering: `gxscene.cpp` stage defaults); kept, listed in plan §21.

### D-123 "Press SPACEBAR" prompts
The Vita has no Space key, but the original asks for it in two places:
- `GFX/scpdone.jpg` (EN and RU overlay, 640×480) has "Press SPACEBAR to continue" baked into the
  picture. It is shown after loading and waits for `KeyHit(57)` (`game.bb:746-755`). `scp.jpg`
  shows "Creating stairwell . . ." and needs no change.
- "Press SPACEBAR to quit" is drawn as text at run time (`game.bb:906-908`, `5502-5504`).

Options for the image (the original files in `reference/` stay untouched in every case):
- A. The converter covers the prompt line with black (fixed rectangle, both languages) and the
  game draws a Vita prompt with the baked font, e.g. "Press ✕ to continue" (the enter button per
  D-105, Circle when the system uses it), in English or Russian.
- B. The converter covers the line, and no prompt is drawn; any button continues.
- C. Hand-made replacement images (EN and RU) committed under `assets/` and used instead.
The run-time text follows the same choice of wording. Until decided, step 2 converts
`scpdone.jpg` unchanged.

**Decided by the owner on 2026-12-02: option A.** The asset converter covers the "Press SPACEBAR to continue"
line of `GFX/scpdone.jpg` (EN and RU, the original files in `reference/` untouched) with black, and the game
draws a Vita prompt with the baked font in the active language, naming the system's enter button (Cross, or
Circle when the system uses it; D-105). The run-time "Press SPACEBAR to quit" texts (`game.bb:906-908`,
`5502-5504`) get the same wording rule. `DEVIATION(D-123)` where coded. Implemented in M3 step 3.5 (D-137 Proposed): converter rectangle, string table and prompts; not yet run on the Vita.

### D-108 Performance targets
**Accepted by the owner on 2026-12-02:** the targets are the two clock profiles of the owner's direction
below. **Performance** (default): ARM 444 / BUS 222 / GPU 222 / XBAR 166 MHz, 60 fps, 4x MSAA. **Battery
saver** (setting): ARM 333 / BUS 222 / GPU 111 / XBAR 111 MHz, 30 fps, no MSAA. The simulation always runs at
60 ticks a second (D-010); every profile is applied explicitly, read back and re-applied after resume. Tuning
rule (plan §3): in M7 a mode's clocks may be lowered to the lowest step that still holds its target with at
least 20 % headroom; clocks are never raised above stock. Render resolution 960x544. Measurements keep being
recorded here (M3 step 3.3: 59.9 fps at 4x MSAA in the test room, D-135; M3 step 3.4: 59.9 fps at 4x MSAA over
floors 0-60 with up to 5,436 triangles, Battery saver 30.0 fps, D-136).

Target frame rate (60 vs 30 render with 60 Hz tick), CPU clock policy (default vs
`scePowerSetArmClockFrequency(444)`), render resolution. Measure on hardware first; record
measurements here.

**Owner direction (2026-12-01), accepted 2026-12-02 (above):** Battery saver applies ARM 333 /
BUS 222 / GPU 111 / XBAR 111 MHz, renders without MSAA and is locked to 30 fps; Performance
applies the stock maximum (ARM 444 / BUS 222 / GPU 222 / XBAR 166 MHz) at 60 fps. The owner
described 111 MHz as the system default and 222 MHz as the stock maximum. The Platform Probe log
shows a 41 MHz GPU clock at launch (log excerpt in the S-3 result below, from commit [`e173d6a`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/e173d6a6fc33f831d18bc2dde666fd0ba04d63fe)). The owner's
reading is that the system lowers the GPU clock while load is very low (a single triangle), so
the game must not leave the GPU clock to the system: it applies exactly the Battery saver
(111 MHz) or Performance (222 MHz) profile, reads it back and logs it, and re-applies it after
resume. This explanation is not yet verified on hardware. Frame budgets and the final clock
values still need hardware measurements.

**S-3 hardware result (2026-12-01):** The owner reported that Platform Probe passed the clock
profiles and verified restoration of the starting values on the same Vita Slim. When Cross
started the test, the owner observed a brief flicker with black horizontal lines before the
left panel turned green. The cause was not isolated. This probe updates a single framebuffer
in place. Check presentation during a profile change with the double-buffered game renderer
before choosing when to apply clock changes. The production clock policy and frame budgets
remain open.

**Evidence from `platform.log`, 2026-12-01.** The lines below are from the first test cycle
(the explicit profile names are shown above each readback). The log contains six successful
restores to the captured pre-test values.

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
Proposed by the M3 worker and accepted by the owner on 2026-12-03 after the hardware pass below. When proposed, nothing of it had run: the code is syntax-checked against the Vita headers and vitaGL sources,
and its rules are checked on the host by `tests/test_floors.py` (a Python twin plus counts printed by the real C++ compiled
on the build machine by a throwaway harness that is not in the repository, D-110). It applies D-010, D-012, D-015, D-101,
D-108 (accepted), D-116, D-117, D-126, D-127 and D-135. The owner may change any item.
Details: [ARCHITECTURE.md](ARCHITECTURE.md#stacked-floors-culling-and-the-render-profiles-m3-step-34-d-136-accepted).

1. **Placement is game code** (`game/floor_placement`), a function of the floor number and the room mesh with no random
   numbers; engine code knows no floors (D-012). It is ported with game.bb line numbers; M5 calls it unchanged.
2. **The sign cube is placement data only** (`PlaceSign`); its texture and glyph quads are step 3.6. Floors 0 and 140 have none.
3. **Test layout** (`debug/test_layout.h`): floor 0 `map0`, floors 1-6 `map`, floors 7-60 the 35 other first-area meshes in
   `LoadMesh` order then repeating, floor 200 `endingScene`. The `FloorTestMode` branches are not ported. `mapnothing` is an
   empty mesh and is included. Floor 200 is reused from 3.3.
4. **Active window 3 above / 6 below the player floor, one floor of hysteresis** as the plan says, but the window is a
   *minimum*: a floor outside it is kept while the camera frustum can reach it ("kept by reach"). The first update has no
   slack; growth is immediate, shrinking waits until the floor is one past the wanted edge.
5. **The vertical reach test uses the real y extent of the frustum's corners**, not plan 9's `camY +- far`. For a camera that
   looks up or down the frustum's corners lie farther from `camY` than `far` vertically only when tilted, but a symmetric
   band is not exact either way; the corner extent is exact for the frustum and costs the same two compares.
6. **Fog-distance culling conditions** (all must hold): linear fog, `end > start`, fog colour == clear colour in 8 bits, one
   camera that clears colour and depth, `fog end + 0.5` strictly inside the camera range. Entities with `EntityOrder` != 0 and
   entities or meshes with any `EntityFX 8` surface are excluded. `start == end` is excluded because what Direct3D does there
   is unknown (D-135). The margin 0.5 is plan 9's, the test is exact in eye depth (a frustum plane at that depth).
7. **`Scene::SetRenderCulled`** (render-only skip) next to `HideEntity`. A floor outside the window is hidden
   (`HideEntity`, so M4 can also drop it from collision); a floor merely off screen is only render-culled so its collision
   and logic stay on.
8. **Profile switch order and settling.** Clocks first (simulation thread, which owns `platform.log`; also stored so a
   resume re-applies the current profile), then the render thread frees the old scene target, logs memory, presents
   `kSettleFrames = 8` black frames (vitaGL frees GPU objects a few swaps later; the number is a guess, the memory lines
   show whether it was enough), creates the new target, sets `eglSwapInterval`, logs memory. During the switch the screen is
   black for about 8 frames. If the new target cannot be created the renderer stops with a red frame (D-015: no fallback).
   `ApplyClockProfileWithRetry` moved from `main.cpp` to `platform/clock_profile` for this.
9. **Debug controls.** Start switches the profile (ignored while a switch or a fly-through is running); Up starts or
   cancels the fly-through (R + Up = 4x); the 3.3 vignette toggle was dropped to free Up. Free camera: left stick squared,
   up to 0.12 per tick; L / R ramp from 0.025 to 0.2 per tick over 1.5 s (6 floors/s). The player floor of the debug camera
   is `PlayerFloorAtY(camY - 0.58)`.
10. **Fly-through.** Down an assumed stair centreline of `map.x` from the start view to the corridor of floor 40 and back
    (about 1084 units), at the original's walking speed (0.02 per tick), 4x on request; it resets fog, ambient, zoom and range
    to the game's defaults first; Start is ignored during a run. About 15 minutes at 1x. Not verified against the
    meshes of rooms other than `map`.
11. **`updateWorldEveryNthTick`** (1 at 60 fps, 2 at 30 fps; game.bb:986-995) is a documented hook in
    `render/render_profile.h` that nothing reads. M4 decides how collisions use it. *(M4 step 4.1, D-139 item 9: the debug
    walker reads it; the real game loop will in M5.)*
12. **Measurements** are averages per second and per run on the render thread; black frames of a switch are not counted.
    Frame time is the time between two `Frame()` calls, so it includes the vsync wait. Numbers in plan 9 stay estimates.
13. **Deploy fix** (`tools/deploy.py`): with `--drive` a PowerShell check of the drive's `app\VITASHELL\eboot.bin` and `data`
    runs before any `sudo mount`; a missing drive gives the same clean error as discovery; a failed mount is a `DeployError`
    naming the drive. Ownership checks and what is written where are unchanged.

**Open about this proposal:** whether 8 settle frames suffice and whether the black frames are acceptable (the owner sees
it); whether the flicker noted in S-3 occurs during a switch; frame times in both profiles (none measured yet).

**Hardware result (2026-12-03, Vita Slim, owner):** floors 0-60 and 200 placed and stable, nothing pops, door and
label cubes in place; the test layout ends at floor 60 (expected: room choice and the transition and ending floors
are M5). Both profiles, the live switch in both directions (four times) and pause/resume in both profiles work;
`platform.log` shows every `profile-switch` and `resume` with `verified=yes`. The deploy check gives the clean
"Vita USB storage not found" message with the Vita disconnected. Measured: Performance (4x MSAA, vsync 1) 59.9 fps in
99 of 105 one-second samples while flying through the floors, up to 24 draws and 5,436 triangles with at most about
9 floors drawn, worst second 53.9 fps (one 6.4 fps sample is the suspend); Battery saver (no MSAA, vsync 2) 30.0 fps
in all 16 samples. The fly-through path was not run (no `FLY:` lines); the owner flew by hand.
**Open finding:** the `MEM profile switch` lines suggest that MSAA does not come back after a live switch from Battery
saver to Performance: the first 4x scene target took about 10,200 KiB of vitaGL VRAM, but every re-created "4x" target
takes the same 4,080 KiB as the 1x target (TODO "MSAA after a live profile switch"). Start-up in Performance is not
affected.

### D-137 The 2D layer, screen effects and the Vita prompts (M3 step 3.5)
Proposed by the M3 worker and **accepted by the owner on 2026-12-03** after the hardware pass below, including
button-symbol option B (generated symbols in the HUD atlas) and the 2D layer drawn after the gamma pass.
against the Vita headers and the vitaGL sources, and its rules are checked on the host by `tests/test_draw2d.py`,
`tests/test_fonts.py`, `tests/test_textures.py`, `tests/test_loader_port.py` and a throwaway C++ harness that is not in
the repository (D-110). It applies D-010, D-012, D-015, D-101, D-105, D-106, D-116, D-123 (accepted, option A), D-126,
D-127, D-131, D-133 and D-135. The owner may change any item. Details:
[ARCHITECTURE.md](ARCHITECTURE.md#the-2d-layer-and-screen-effects-m3-step-35-d-137-accepted).

**2D coordinates and drawing**
1. **Coordinate rule.** The 2D layer is a 960 x 544 pixel grid, origin top left, y down: `GraphicsWidth()` is 960 and
   `GraphicsHeight()` is 544 (the original used the options.ini size, 800 x 600). Positions are integer pixels. Game code
   writes the original expressions (`GraphicsWidth()/2 - 197` with C integer division) and they land where the
   original's did, relative to the screen centre, not to the corner. `engine/draw2d/layout.h` holds the arithmetic.
   Examples (hand values from `game.bb`, tested): `Text GW/2-197, GH/2-115` for PAUSED (`game.bb:895`), YOU DIED at
   `GW/2-227` (`game.bb:5491`), "Can't pause" at `(GW/2-151, GH-150)` (`game.bb:1846`), the scpdone prompt at
   `(GW/2, GH/2+140)`.
2. **Blitz semantics kept** (`engine/render/draw2d.*`, every function carries its Blitz file:line): `Text` centring with
   C int division (`bbgraphics.cpp:596-601`); `DrawImage` subtracts the handle (`806-810`, `MidHandle` `877-881`), 1:1,
   NEAREST, black colour key; `Color` packs `(r<<16)|(g<<8)|b` without clamping, so an out-of-range value overflows
   into the next channel exactly as in Blitz (`547-549`); `Rect` solid or outline (`gxcanvas.cpp:365-390`); `Cls` uses
   the `ClsColor` (`576`); black text is drawn as RGB(0,0,16) by `ui_text.frag` (already D-133).
3. **Text is UTF-8.** `core/utf8.h` decodes; an invalid byte is one character with the byte value; a code point above
   U+FFFF is the font's default character. ASCII strings measure and draw byte-identically to before (tested).
4. **The 2D layer is drawn on the display after `post_final`**, not inside the scene target before it. The task order
   "2D overlay -> post_final" was not followed literally, for two reasons: the display gamma then does not touch text,
   fades and pictures, and the feedback-blur copy (a blit) must be the last operation on the scene target (see 8).
   **Alternative** (overlay in the scene target, post_final last): gamma would also darken the HUD and the blur
   history would contain the 2D layer; needs a Vita check whether drawing into an MSAA framebuffer after a blit
   works in vitaGL. Not built.
5. **Fades and flashes** are `draw2d::Fade(r, g, b, alpha)` and `Painter::FillRect` through the baked `fx_fade`
   program; no game logic (when to fade is M4+). `FillRect` is also the black rectangle of the Blitz `Rect`.
6. **Loading screen** (plan 14 as built): black, `gfx/scp.jpg.img` centred (original `DrawImage` idiom, `game.bb:385`),
   a 3 px grey (160) bar at y = GH - 12 from the picture's left edge, width = picture width x progress; shown before the
   packs load and between the loading steps; its own load failure only skips it (no fallback: the log says so).

**Screen effects**
7. **Vignette** (`scene/vignette.h`, `game.bb:659-668`): a camera-child sprite, `fog.jpg`, multiply blend, order -1000,
   as the plan 7.5 says. **ORIGINAL-BUG(OB-003)** ported as is: scale 1.0 x 0.8 with the 800 x 600 aspect assumed.
   **DEVIATION(D-137):** the horizontal scale is widened by (960/544)/(800/600) = 1.3235294 for the 16:9 screen
   (Hor+); the vertical scale is the original's. The 3.3 debug widening moved from the debug screen into the helper.
8. **Feedback blur** (`dreamfilter.bb`, plan 7.5): a 960 x 544 RGBA8 history texture behind its own framebuffer
   (no MSAA, black at creation). Per rendered frame: `fx_blur` draws the history over the world with alpha =
   power; then, if `UpdateBlur` was called, the scene target is copied into the history with
   `glBlitNamedFramebuffer` (NEAREST); the new power is taken after the copy, so as in the original it applies
   to the next frame. `glCopyTexSubImage2D` was rejected: in vitaGL it is a CPU readback. The copy is made before the 2D
   layer is drawn, so the history never contains text (the original copied after `RenderWorld` too).
   `Scene::UpdateBlur(power)` / `CreateBlurImage()` are the API; the snapshot carries `blurCreated`, `blurUpdates`
   and `blurPower` (initial 1.0, as the original's initial alpha). Power >= 1 is clamped to 1 in the renderer
   (`BlurShaderPower`): fully opaque history, a frozen picture, as the original's `EntityAlpha`. **ORIGINAL-BUG(OB-006)**
   `UpdateBlur(camera)` (`game.bb:4312`) passes an entity handle as the power: the value is stored raw in `Scene`
   and the renderer clamps it, so the call behaves as in the original (alpha 1). Cost: 2,040 KiB texture + 2,040 KiB
   depth made by vitaGL at the first copy (the plan 11 estimate "2 history targets" is replaced; the row total stays
   about 6 MiB).
9. **Display gamma** (`SetDisplayGamma`): `post_final` raises rgb to `1/gamma`; 1.0 is the identity (default); clamped
   to 0.5..2.5; the debug page can change it; **not saved** (the Settings menu is M6).

**Strings, prompts, D-123 option A**
10. **String table** (D-106): `assets/strings/en.txt` and `ru.txt`, UTF-8 `key=value` lines (loose files in the VPK
   under `app0:assets/strings/`, not in the packs), `{enter}` is replaced by the enter-button symbol at load; errors
   are reported with line numbers (BOM skipped, duplicate key, bad placeholder, not UTF-8). Keys so far:
   `prompt.continue`, `prompt.quit`.
11. **Enter button** is read once at boot in `platform/system_settings.cpp` (`sceAppUtilSystemParamGetInt
    ENTER_BUTTON`); on failure Cross, and the log says `status`. It is not re-read while running (changing it
    requires leaving the game anyway).
12. **scpdone.jpg** (EN and RU): the converter covers a black rectangle at (56, 344)-(584, 416) of the 640 x 480
    picture (a multiple of 4 so whole DXT blocks change); the measured text is x 96-527, y 362-398 (EN) and x 74-559,
    y 368-399 (RU). `DEVIATION(D-123)`; the texture converter version is 3. The game draws
    `Text(GW/2, GH/2+140, True, True)` with `prompt.continue`, which is where the original line sat (image y 380 + 32 =
    272 + 140). Pictures: `build/d123/scpdone_{en,ru}_{before,after,diff,screen}.png` (made by
    `python3 tests/d123_report.py`; not committed, `build/` is ignored).
13. **"Press SPACEBAR to quit"** (`game.bb:906-908`, `5502-5504`): same wording rule (`prompt.quit`). The line is
    centred at x = GW/2 - 12 (the original centred `-111 + 198/2` of the 800 px layout), shadow 3 px left of it,
    y +21 / +19, as the original's pair of Text calls. The other English texts ("Press ESC to continue",
    "Can't pause on this floor") stay as they are until the pause screen (M6); only the prompts that name a key
    that the Vita does not have change.
14. **Button symbol** (owner picks, `build/d123/symbols_x3.png`): A the font's own glyphs (x, o: small and the cross is
    a multiplication sign); **B generated symbols baked into the HUD atlas as U+E000 (Cross) and U+E001 (Circle),
    10 px, advance 12 (recommended, implemented)**; C words ("Press Cross to continue"); D coloured symbols (blue cross,
    pink circle: needs a colour run, not supported by `Text`). B keeps one colour, one call and the exact `Text`
    centring.
15. **HUD font** (`gfx/courier.ttf.f18`): the full Russian alphabet (U+0410-044F, U+0401, U+0451) and the two symbols
    added; 163 glyphs, atlas 128 x 256, 35,424 bytes (was 17,952, 128 x 128); the font converter version is 2. ASCII
    metrics and bitmaps are byte-identical to before (tested). Pretext is unchanged (only the PAUSED / YOU DIED text).

**MSAA after a live switch (TODO "MSAA after a live profile switch")**
16. **Finding (static analysis, nothing measured by me):** in our vitaGL build the multisampled depth buffer of a
    framebuffer is allocated lazily at the first scene begun on that framebuffer (`gxm.c:693`,
    `init_depth_stencil_buffer`, which uses the framebuffer's `msaa_mode`); the colour texture stays 960 x 544 and 1x
    (`MSAA_DOWNSCALE`). So the memory the owner measured immediately after the re-creation (4,080 KiB) cannot contain
    the 4x depth buffer (8,160 KiB), the first target's 10,200 KiB was measured after its first frame. The code path
    (`glGenFramebuffers` resets the mode, `glFramebufferTexture2DMultisample` sets it) shows no defect. vitaGL has no
    `GL_SAMPLES` query. The renderer now logs `SCENE: target check` with the requested count, the measured and the
    estimated KiB after the **first drawn frame** at start-up and after every switch.
    Expected: 1x about 4,080 KiB, 4x about 10,200 KiB (+4,080 for the blur history at start-up).
    **Proposed rule if the log still shows the 1x number after a 4x switch:** the sample count is applied at the next
    launch only (the Settings menu says so); no second backend and no fallback.

**Debug page** (L + Select over the floor scene, `debug/overlay_test.*`): Cross blur presets off / 0.4 / 0.7 / 0.93 /
0.97 / 1.0; Circle gamma 1.0 / 0.8 / 1.25 / 1.5; Triangle picture none / intro / scpdone with prompt / loading screen;
Square text none / PAUSED / YOU DIED / "Can't pause" and the quit prompt; Up fade to black and back (120 ticks); Down
white flash (60 ticks); Left / Right English / Russian. One `OVERLAY:` log line per change; the per-second `RENDER_TEST:
stats` line gets the 2D fields. While the page is open it takes every button except Start. Closing it resets blur and
gamma.

**Open about this proposal:** whether the order of item 4 looks right on the console (the owner compares with the PC
game); the look of the blur trails at the preset powers; whether the symbol B is readable; whether the MSAA memory
numbers are as item 16 expects.

**Hardware result (2026-12-03, Vita Slim, owner):** the overlay page works: PAUSED / YOU DIED, the prompts,
`scpdone.jpg` with the new prompt in both languages, the loading screen, the blur presets, fades, flash and gamma.
`boot.log`: `SYSTEM: enter button Cross (read from the system, status 0)`, both string files ok, no `FAIL`;
306 one-second samples at 59.9 fps. **MSAA after a live switch is verified:** every re-created 4x target
measured 10,200 KiB after its first frame, equal to the estimate (colour 2,040 + 4x depth 8,160); 1x targets
4,080 KiB. The 3.4 reading was taken before vitaGL made the 4x depth buffer. The owner also confirmed that
pause/resume keeps the profile's MSAA state. Noted for the next batch: the pause line "Press ESC to continue"
(`game.bb:901-903`) looks wrong on the Vita; handled in [D-138](#d-138-floor-signs-the-vita-prompts-and-the-logo-check-m3-step-36) (accepted).

### D-138 Floor signs, the Vita prompts and the logo check (M3 step 3.6)
**Accepted by the owner on 2026-12-03** after the console test (result at the end of this entry); the owner's choices on
the options are listed there. Proposed by the M3 worker on 2026-12-03. As proposed, before the test: the code is syntax-checked against the
Vita headers and the vitaGL sources with the host clang, the rules are tested on the host (`tests/test_signs.py`,
`tests/test_fonts.py`, `tests/test_draw2d.py`) and `canvas_text.cpp` was compared with its Python twin by a throwaway C++
harness that is not in the repository (D-110). It applies D-015, D-101, D-123, D-126, D-127, D-131, D-133, D-135, D-136 and
D-137. The owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#floor-signs-m3-step-36-d-138-accepted).
No shader changed (the eight baked programs stay valid: `sign_text` was baked in step 3.1), so this step costs no bake round.

**Floor signs (plan section 10)**
1. **What is drawn.** Per floor with a sign (all except 0 and 140, `game.bb:2056`) one cube entity exactly as the game builds
   it: `CreateCube` (the vertex and UV tables of `core/blitz_cube.h`, read from `meshutil.cpp:4-33` and compared with it by
   the tests), `ScaleEntity 0.25`, position from `PlaceSign` (`game.bb:2113-2117`), not rotated. One shared texture
   (`gfx/sign.jpg.t9`) and one glyph atlas (`gfx/pretext.ttf.f128`) for all signs.
2. **The plan said two things that are not true of the original.** (a) *"All six faces show the texture, some mirrored."*
   None is mirrored: every face's four vertices run (u, v) = (0,0), (1,0), (1,1), (0,1) and every triangle is clockwise
   seen from outside, so the six faces differ by a quarter turn only (front face -Z: u to +x, v down; +X face: u to +z;
   +Z face: u to -x; -X face: u to -z; +Y face: u to +x, v to -z; -Y face: u to +x, v to +z). (b) *"Copies it into the
   texture (mipmapped)".* The canvas is `CreateTexture(512, 512)` with flags 0 (`game.bb:2098`): no mip chain
   (`bbblitz3d.cpp:1987`, `texture.cpp:91-95`; the RGB|MIPMAP default filter applies to texture files only,
   `texture.cpp:21-30, 79-91`). Plan section 10 is corrected.
3. **Sampling and distance.** Because the original has no mips, the port samples the sign texture **and** the glyph atlas
   at level 0 with bilinear filtering and no mip filter (`kSignTextureFlags = 1`, `TexState::mipmapped`; the sampler is
   overridden for the draw and restored). At a distance the sign minifies without averaging, so it shimmers exactly as
   the original's did; the mips in `sign.jpg.t9` and in the atlas are not used for signs (they stay: other users of
   the file need them, and the pack format is unchanged). **Option for the owner:** allow trilinear sampling (the
   atlas is bleed-free to level 3) if the shimmer looks worse on the Vita screen than on the PC; not built.
4. **Text layout.** `Text(256, 256, text, True, True)` as `bbText` does it (`bbgraphics.cpp:596-601`): origin x = 256 -
   StringWidth / 2, y = 256 - FontHeight / 2, C integer division; the pen advances by each glyph's advance, ink at pen +
   xoff, row top + yoff. Worked values (tested): "152": width 258, row starts at (127, 192), pens 127 / 213 / 299, ink
   x 147..371, y 215..298; "!": width 30, origin (241, 192), ink (242, 235) 29 x 58; "LEFT": width 257, x = 128 (odd
   width, integer division), glyphs at x 129 / 190 / 255 / 317; "r#Z8": width 260, x = 126.
   A text wider than the canvas (the 10-character "b hin  y  " is 524 wide) starts left of it and is clipped like
   `CopyRect` clips; glyphs wholly outside are dropped.
5. **Per-floor data.** A fixed-size `draw2d::CanvasText`: at most **12** glyphs (the longest game text has 10 characters;
   blanks have no glyph), 6 bytes of header and 12 bytes per glyph, no allocation, owned by the `FloorStack` floor (the
   scene copies the list into the snapshot at every `Publish`, `kMaxCanvasTexts = 32` signs per snapshot). A text with
   more than 12 drawable glyphs is cut and flagged (`truncated`); no game text does that.
6. **Glyph quads.** For each face whose plane has the camera in front of it (`dot(normal, camera) > 1` in model space,
   so 1 to 3 faces) one quad per glyph is built in the cube's model space **in the plane of the face**, with vertices
   `v0 + u (v1 - v0) + v (v3 - v0)` of the face and the canvas coordinate (px / 512, py / 512) as (u, v), i.e. mapped
   through the cube's own UVs; the atlas coordinates move with it. All quads of a sign are drawn in **one draw call**
   with `sign_text`, right after the cube, in the opaque pass only (a sign is never alpha-blended in the game).
   **Quad margin:** each quad is grown by 1 canvas texel (`kGlyphQuadMargin`) and clipped to the canvas, because the
   original samples a baked canvas with bilinear filtering and so shows the half texel next to the ink; the atlas keeps
   at least 8 empty texels around every glyph (tested), so the grown quad reads zero coverage there.
7. **Colour and fog.** Black text is RGB (0, 0, 16) in Blitz (`gxfont.cpp:34-36`); `sign_text` multiplies it by the same
   lit vertex colour as the sign texel and fogs it with the same linear W-fog as `world_ffp`; alpha = coverage with
   SRCALPHA / INVSRCALPHA. The pixel is `f * lit * (c * T + (1 - c) * S) + (1 - f) * fog`, the original's baked texel lit
   and fogged, for black **and** white fog (tested on a grid, `tests/test_signs.py`). Sampling differs only by the DXT1
   compression of `sign.jpg` (D-126).
8. **Depth bias (the way, and why).** The quads lie exactly in the plane of the face, so they would z-fight. The bias is
   applied **in clip space**: `core::DepthBias` subtracts `bias * w` from the clip z of the matrix, so the normalised depth
   is smaller by `2 * 2^-20` of clip z (`2^-20` of the 0..1 depth, 16 float ulps near 1.0, where a camera with near range
   0.001 puts everything) and `w` (the eye depth the fog uses) is unchanged. In world units that is about `0.001 * z^2`:
   1 mm at 1 unit, 6 mm at the fog end of 2.8, 10 cm at the far plane of 10; at the ranges a sign is read at, that is
   invisible. Not chosen: `glPolygonOffset` (vitaGL passes integers to `sceGxmSetFrontDepthBias`; its units on the GXM
   are not verified), and a geometric lift of the quads (it grows with nothing and z-fights at a distance, or floats off the
   face when close). The constant is `kSignDepthBias` in `scene_renderer.cpp`; **the owner checks on the console**
   that no glyph flickers or vanishes close up and far away.
9. **Culling and floors (D-136).** The sign is a separate entity (as in the original) and follows its floor: `Show` /
   `Hide` / `SetRenderCulled` are applied to both, so a hidden or culled floor draws no sign and no glyphs (the glyph list
   rides on the sign entity). The floor's world box is the room's box united with the sign's cube box (centre `PlaceSign`,
   half side 0.25), so a sign that sticks out of the room's box is not frustum-culled while visible.
10. **Texts of the debug scene** (not the game's; which text a floor shows, with its `Rand` calls, is M5): floor + 1
    on most floors; floors 3..16 show "!", "662", "LEFT", "D AT ", "stop", "CA T ON", "pro l m", "b hin  y  ", "ifrfk",
    " ", "2347", "r#Z8", "Xy?7", "u!G[" (blanks inside and at the end, one glyph, a lone blank, ten characters,
    random-looking ASCII 33..122 as `Rand(33,122)` would give).

**The Vita prompts (task item 7)**
11. **Strings.** `prompt.resume` and `prompt.restart` in `assets/strings/{en,ru}.txt`: EN "Press {start} to continue" /
    "Press {start} to restart"; RU "Нажмите {start}, чтобы продолжить" / "Нажмите {start}, чтобы начать заново".
    `{start}` is a new placeholder of the string table like `{enter}`; it becomes the generated Start symbol.
12. **Buttons.** Pause and restart both use **Start**: the death loop leaves on the same key as the pause loop
    (`KeyHit(1)` at `game.bb:5521`; the pause loop leaves with `KeyHit(1)` at `game.bb:952`) and D-105 maps that key to Start. **Option:** the system's
    enter button for restart (it already confirms elsewhere); not chosen, because the original uses one key for both.
13. **Position.** y unchanged (`game.bb:901-903`, `5497-5499`); x: the line is centred on the middle of the quit line
    below it (-12 from the screen centre), as the "Press SPACEBAR to quit" prompt of D-137, so the three lines stay aligned.
    Original middles were -17 and -21 (189 and 180 px wide strings starting at -111); the new lines have other widths in
    each language anyway.
14. **The symbol.** U+E002 in the HUD atlas, a 14 x 8 outline pill with a 16 px advance (Cross and Circle are
    unchanged, tested by hash); the converter version of `gfx/courier.ttf.f18` is 3 (manifest), 164 glyphs. The ASCII glyph
    metrics and bitmaps are byte-identical to before (tested). It is the Start look of the Vita (a pill with a small
    triangle is not drawn: at 8 px high it is unreadable). The owner may prefer another shape.

**The logo check (task item 8) - stopped, nothing shipped**
15. `GFX/scp.jpg` and `GFX/scpdone.jpg` are **not pixel-identical outside the label lines** in either language. In rows
    0..343 (above the rectangle the converter covers, `d123_report.py`): English 23,290 of 220,160 pixels differ, at most 10
    levels, PSNR 51.0 dB; Russian 23,920 pixels, at most 15 levels, PSNR 49.8 dB. The differences are JPEG noise (the two
    files are separate JPEG encodes of the same art), only in the rows of the logo itself (EN rows 166..311, RU 168..311;
    the black rows above are identical; the label rows 360..399 differ as expected). The DXT1 error of `scp.jpg` itself is
    38.7 dB (EN) / 38.6 dB (RU), i.e. the noise is far below the compression error and the owner would not see it, but it
    is not zero, so per the task this step is **not done**: no logo was merged, no converter changed, the loading screen
    still shows the baked "Creating stairwell . . ." label. Pictures (not committed, `build/` is ignored):
    `python3 tests/logo_report.py` writes `build/d138/side_en.png`, `side_ru.png` (the two logos next to each other) and
    `diff_en_x25.png`, `diff_ru_x25.png` (the difference x 25) and prints these numbers; `tests/test_signs.py`
    (`TestLogoCheck`) fails the day the originals turn out identical.
16. **Proposal for the owner** (D-126 allows it, D-127 does not apply): decide that the noise does not matter, then ship
    one logo (`scpdone.jpg`'s with the label blacked out, as D-123), draw both labels with the HUD font, bump the converter
    versions and record the `DEVIATION(D-123)`. The Russian label text would be read from the RU overlay image. Needs one word from
    the owner; until then `TODO.md` keeps the item with this result.

**The sign view (debug scene, task item 9)**
17. R + Select opens it (the free camera stands still): Cross next test text of this sign, Circle next fog preset (black game
    1..2.8, wide 1..15, white 0..4.8, white wide 0..15, ...), Triangle next face (six), Square walk away (the camera backs
    off from 0.25 to 9 units in about 11 s: the distance / minification check), Left / Right sign floor (1, 2, 41, 59, 60;
    70/71, 100 and 139 are not in the 62-floor layout), Up / Down closer / farther by 0.25. One `SIGN:` log line per change;
    the per-second `RENDER_TEST: stats` line gets `signs drawn`, `glyph_quads` and the view state. The pause / death screens
    in both languages, the loading screen and the done screen are on the 2D page (L + Select, Square / Triangle).

**Hardware result and owner's choices (2026-12-03, Vita Slim, owner):** everything verified and works as intended: the
signs (position, size, centred text, all six faces, fog, distance), the Start prompts in both languages, the loading and
done screens, pause/resume. `boot.log`: no `FAIL`, 59.9 fps at 4x MSAA in the Performance profile, frame time max 16.7 ms
apart from two single 24.8 ms samples. The owner judges the look by eye against the PC game (see AGENTS.md, maintainer
duties: no screenshots). Choices: restart on **Start** (item 12) and level-0 sampling like the original (item 3) are
kept, the clip-space depth bias (item 8) is accepted. **Logo (items 15-16): the owner accepts the JPEG noise**: ship one
shared logo and draw both labels as text; not built yet, scheduled in `TODO.md` ("Next batch"). **Mipmaps for the sign
texture** are a post-port improvement over the original (plan §21, `TODO.md`), not part of the faithful port.

### D-139 Collisions, picks, EntityVisible and EntityInView (M4 step 4.1)
**Accepted by the owner on 2026-12-03** after the console test (result at the end of this entry). Proposed by the M4 worker
on 2026-12-03. As proposed, before the console test: the
code is syntax-checked against the Vita headers and the vitaGL sources with the host clang, and the host maths and rules are
tested (`tests/test_collision.py`, twin `tests/collision_port.py`); the real C++ was also compiled for the host and run by a
throwaway harness that is not in the repository (D-110): 20000 random sweeps on the rooms of the test layout gave 0
differences between the broad phase and a full scan, and its numbers are the golden values of the host test. Nothing was
built for the Vita and nothing ran on it. It applies D-015, D-116, D-126, D-127, D-134 (item 3), D-135, D-136 and D-117. The
owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#collision-picks-and-the-walker-m4-step-41-d-139-accepted).
No shader changed, so this step costs no bake round.

1. **What is ported (`src/engine/collision`, `src/core/b3d_geom.h`).** `Collision` (`collision.cpp` "NEW VERSION":
   `update`, `sphereCollide`, `edgeTest`, `triangleCollide`), `MeshCollider` (`meshcollider.cpp`: the same bounding tree, 16
   triangles per leaf, split on the longest axis, stable sort by centre, the same visiting order, so the triangle that wins a tie
   is the one Blitz picks), `World` (`world.cpp`: `Collisions`, `UpdateWorld` with `beginUpdate` / `collide` / `endUpdate`, the
   sweep with its slide responses and iteration limit, `LinePick`, `checkLOS`), `EntityType`, `EntityRadius`, `EntityPickMode`,
   `ResetEntity`, `CountCollisions`, `CollisionX/Y/Z/NX/NY/NZ/Time/Entity`, `EntityCollided`, `PickedX..NZ/Time/Entity/Surface/
   Triangle`, `EntityVisible`, `EntityInView`. Every Blitz line carries its file:line in the code.
2. **What is not ported, and refused loudly.** The game's table (`game.bb:644-652`) uses methods 1 (sphere) and 2 (polygon)
   with responses 2 (slide) and 3 (slide in xz) only. Method 3 (box, `EntityBox`), response 1 (stop), `EntityPick`,
   `CameraPick`, `CollisionSurface/Triangle` are never reached by the game. `World::Collisions` returns false and counts the
   call (`Stats::rejectedRules`) for them; pick mode 3 is skipped and counted. Nothing falls back to anything (D-015).
3. **Collider geometry from RAM (D-134 item 3, amended).** Each collapsed mesh (`loadKind` 0) gets a `MeshCollider` at load,
   built from the de-interleaved positions and the u16 indices that item 3 keeps. The collider owns the only RAM copy: the
   surfaces' own `positions` / `indices` vectors are released once it is built, so the geometry is not held twice. Copies of a
   mesh share the collider (D-135 item 1; `CopyMesh` shares the mesh). Measured on the host from the converted data (not on the
   Vita): the 47 collapsed meshes have 30046 triangles, 5159 tree nodes and 1,501,028 bytes of collider (the largest mesh,
   `endingscene.b3d`, has 2813 triangles); the log line `COLLIDER:` prints the same numbers from the console. A mesh that keeps
   its hierarchy (`LoadAnimMesh`: `mental.b3d`, `spider.x`) gets no collider; step 4.2 decides what it needs. Run-time meshes
   (`CreateMesh` / `AddVertex` / `AddTriangle`, `GetMentalRoomMesh`, M5) hand the same two arrays to `MeshCollider::Build`.
4. **UpdateWorld, in Blitz's order.** Enabled entities in `enumEnabled` order (orphans in creation order, a parent before its
   children, a hidden subtree skipped), grouped by type with a stable counting sort, then per entity in that order: its
   collision list is cleared (`beginUpdate`), it is swept (`collide`), `prev_tform` and the velocity are updated
   (`endUpdate`). A sweep starts at the entity's `prev_tform` (where it was at the end of the last update, or at the last
   `ResetEntity` / `EntityType` / `ShowEntity`) and ends at its current position; other entities are tested at THEIR
   `prev_tform`, as in the original. A consequence kept faithfully: `CreateFloor` sets the pick mode and the type BEFORE it turns
   and positions the floor (`game.bb:2046-2054`), so until its first `UpdateWorld` a new floor is still at the origin for
   collisions. The collision lists carry the number of the update that made them: an entity that did not run `beginUpdate`
   in the latest update reads as empty (Blitz would read freed memory).
5. **Broad phase (in front of the narrow phase, bit-identical results).** For every candidate mesh the sweep box (the
   segment's box widened by the radius and 0.05) is tested against the box of the mesh's triangles in world space; a mesh is
   skipped only when Blitz's own first test, the root box test of `MeshCollider::collide`, would also reject it. Written
   argument: that test is `box(local sweep) overlaps root box` where the local sweep box is the box of the 8 corners of the
   sweep box taken through the mesh's inverse transform. For a transform whose three columns point along world axes (every
   floor, door, label: the half turn of an odd floor has `sinf(pi)` = 8.7e-8 in its matrix; `AxisAligned` accepts an
   off-axis part below 1e-4 of a column) the local test and the world test compare the same two boxes up to the rounding of
   the transform, at most about 2e-4 for coordinates below 512 (float spacing 3e-5 at 420, a few roundings), and the 0.05
   margin is 250 times that, so the broad phase never rejects what Blitz would test. A transform that is not axis aligned is
   never rejected. A mesh without triangles has an empty root box, which nothing overlaps (`geom.h:381-386`), so it is
   skipped as Blitz skips it. The survivors go to the narrow phase in their original creation order, so every tie resolves as
   in Blitz. The box of a mesh in world space is cached per entity and keyed on the bits of the transform. The sweep box is
   recomputed after every hit of a sweep (the line moves). **Measured on the host** (random sweeps on the 61 floors of the test
   layout, three radii sets, 20000 sweeps): 0 differences in the final position bits and in the number of collisions
   against a full scan written line by line from `world.cpp`; 3470 sweeps had hits; 48,533 meshes went to the narrow phase and
   1,438,281 were left out (about 97%); 190,476 triangles reached `triangleCollide` of 1,196,765 in the leaves. The test
   `test_broad_phase_equals_the_full_scan` repeats it with 120 sweeps against the Python twin. There is no runtime switch to
   the full scan (D-015): the harness compared against its own copy of the loop.
6. **Hidden floors and render-culled floors (D-136).** `HideEntity` (the floor window, D-136 layer 1) takes a floor out of
   `enumEnabled` and so out of every sweep, pick and line-of-sight test; `SetRenderCulled` (span, frustum, fog) only keeps it
   out of the draw, it still collides (D-136: logic is never culled). The window keeps every floor the player can reach in a
   few ticks, so no sweep of a walking player is changed. **Possible deviation, for the owner:** a `LinePick` or
   `EntityVisible` longer than the window (the respawn pick of `game.bb:5467` is 40 units = 20 floors long) cannot hit a
   floor that the window hides; the original tests all 210. In practice the nearest hit is on the player's own floor, which
   is always in the window. Option if the owner wants no difference at all: picks and line-of-sight tests also walk the
   hidden floors (a second list), at a cost of one box test per hidden floor.
7. **Zero-area triangles (DEVIATION(D-139) in `Collision::TriangleCollide`).** 3020 of the 30046 triangles of the test layout
   (about 10%, every room has some) have a zero cross product, so `Plane::Plane(v0, v1, v2)` divides 0 by 0 and its normal is
   NaN. Run with IEEE-754 (this build), `NaN >= 0` is false, the test `if (p.n.dot(line.d) >= 0) return false` does not
   reject, and the NaN goes on to a "hit" with a NaN time and normal and a NaN player position; the host run found it within
   the first sweeps (floor 43). The shipped game has the same triangles and does not do that, so its build must answer that
   comparison with true. This is an inference from the way the game behaves, not something read from the executable (only the
   sources are in the repository); MSVC's x87 code for `>=` is the likely reason. The port writes the test as `!(x < 0)`:
   identical for every non-NaN value, a skipped triangle for NaN. The twin has the same line.
8. **Arithmetic.** 32-bit floats and the Blitz operation order (`-ffp-contract=off` on the collision files and `scene.cpp`; the
   Cortex-A9's VFPv3 has no fused multiply-add, the flag only states it). The game's `sqrt(d)` may be the C `double` function
   (MSVC's `math.h` of the time), which would make `(-b + sqrt(d)) / (2 * a)` a double expression rounded once; the port uses
   `sqrtf` and float operations (D-126, 32-bit floats). The two differ by at most one unit in the last place of a hit time,
   far below the 0.001 collision epsilon; they cannot be told apart without the original executable.
9. **Frame limit (`updateWorldEveryNthTick`).** D-136 item 11 left the hook for M4. The debug walker calls `UpdateWorld` on
   every tick in Performance and on every second tick in Battery saver (`game.bb:986-995, 1283`): movement and gravity run
   every tick, the collision pass every N-th, so a sweep covers N ticks of motion, as in the original at 30 fps. The collision
   lists of the last update stay readable until the next one.
10. **Pools (nothing allocated after construction).** 32 collision rules (the game registers 7), 512 collision records (two
    per registered hit, at most 9 hits per mover and update: 28 movers fit), the scene's 1024 entities for the enabled and
    per-type lists and for the box cache. `sizeof(World)` was 125,480 bytes (131,632 since step 4.1b), on the heap (the debug scene owns it with
    `unique_ptr`). Counters (`Stats`) are logged once a second by the walker; `recordOverflow` must stay 0.
11. **EntityPickMode, `LinePick`, `EntityVisible`.** Mode 2 (polygon, `game.bb:2046`) as Blitz: every enabled entity with a pick
    mode, in creation order, tested at its CURRENT transform (not `prev_tform`); a hit keeps the nearest, the `picked` result
    (`Picked*`) survives a miss; the obscurer flag (the default of `EntityPickMode`, `true`) is what `EntityVisible` reads; the
    two end entities are excluded.
12. **EntityInView** tests the rest-pose box of a mesh (`MeshModel::getBox`: every vertex as loaded, NOT the animated pose, plan
    section 6 and `docs/HANDOVER.md`) through `-camWorld * entWorld` against the camera-space frustum, and the position of an
    entity that is not a mesh. The frustum is the 4:3 LOGIC frustum (D-117, OB-012): not the wider render frustum, so an
    object just outside the 4:3 view but inside the widened screen counts as not in view, as in the original.
13. **Debug WALK mode (`debug/walk_mode`, R + Triangle in the render test).** The player's collider (`game.bb:489-491`, radii
    0.2 / 0.72, type `hit_player`) walks on the real floors under the real `World`: left stick forward 0.02, back 0.016,
    sideways 0.012 per tick at full deflection after a 0.2 dead zone (the original has keys; the analogue stick scales the
    same speeds linearly), L sprints at 1.7 (`game.bb:1044`), gravity -0.004 per tick, `UpdateWorld` per the frame limit,
    `CollidedFloor` as `game.bb:1221-1225`, a fall speed beyond -0.18 reset as `game.bb:1238` (no kill timer). It also holds
    one enemy-like collider (radii 0.2 / 0.5, `game.bb:2025`) to reach the sphere-against-sphere rule `hit_player, hit_player,
    1, 3`. All buttons are listed in `walk_mode.h`, in the overlay and in the PR.
14. **Not decided here.** Animation, `mental.b3d` colliders (step 4.2) and the real player and enemy loops (M5).

**Open about this proposal:** item 6 (hidden floors and very long rays), item 7 (the NaN rule: the owner can only confirm it by
walking along walls and around corners of many rooms and seeing no stuck or lost player), item 8 (float versus double
intermediates). The first console run should tell whether the walker slides along walls and over steps like the original
player: any difference to the original's feel is a finding, not a tuning knob.

**Hardware result and owner's choices (2026-12-03, Vita Slim, owner):** everything verified and works as intended: walking,
sliding along walls, stairs, corners, sprint, the probes, Battery saver, pause/resume. `boot.log`: `COLLIDER: meshes=47
without=2 triangles=30046 nodes=5159 bytes=1501028` (as the host numbers), no `FAIL`, no `nan`, `lim=0` throughout;
`UpdateWorld` 61-210 us average per tick, at most 309 us (measured, Performance). **Item 6: the owner chose exactness**:
picks and line-of-sight tests also test the floors the window hides (one box test each), so they see all floors as the
original does; to be built in the step 4.1 follow-up (`TODO.md`). Items 7 (zero-area triangles) and 8 (float arithmetic)
are accepted as proposed. Two bugs of the debug walker (not of the engine) were found and traced; they are in the same
follow-up.

**Follow-up (step 4.1b, built 2026-12-03; syntax-checked and host-tested, not built for the Vita, not run on it; the owner
tests it).** Stays Accepted.
- **Item 6 as the owner chose it.** `World::SetPickWhenHidden(e, true)` marks a floor entity; `LinePick` and `EntityVisible`
  then test it even while the floor window has hidden it (`HideEntity`), with the box test first and the narrow phase as
  usual, at its place in the creation order (`Scene::EnumAll` walks every entity in `enumEnabled`'s order, ignoring the
  enabled flags; the pick keeps an entity that is enabled or marked, and the children of such entities only). A hidden
  entity that is NOT marked (anything the game hides itself) stays out, as in the original. Sweeps (`UpdateWorld`) still use
  `EnumEnabled`, so the floor window (D-136) keeps limiting them. Without marks the pick list is exactly `EnumEnabled`.
  The debug scene marks floors 0..60 (`WalkMode::MarkFloor`). Cost: one box test per pickable mesh, counted in `Stats`
  (`pickBoxTests`, `pickHiddenBoxTests`): **61 per pick on the 61 floors of the test layout, 51 of them for hidden floors**
  (window of 10; measured by the host harness, an average of 61.0 and 51.4 over 3000 random picks), about 210 with all
  210 floors of the game; a floor's world box is cached per transform, so a hidden floor costs one box overlap.
  **Equality with the full scan** (`tests/test_collision.py`, `test_picks_through_hidden_floors_equal_the_full_scan`): the
  twin's scan over all 61 floors gives the entity, the point and the time that the real C++ gave with the floors marked,
  bit for bit, in six rays that start far outside the window (the window alone gives another answer in four of them); the
  throwaway harness repeated it on 3000 random picks: 0 differences with the marks, 1871 without them. Ties of hit time
  resolve to the later entity also when it is a hidden marked one. `sizeof(World)` is now 131,632 bytes.
- **Walker bug 1 (Cross respawn falls through the floor): the walker started at -1.3 (`game.bb:489`, where the pivot is
  made), the game starts at `ColliderDefaultY` = -1.0 (`game.bb:435, 805`).** At -1.3 the ellipsoid (y radius 0.72) starts
  0.02 inside map0's floor (y = -2.0) and the engine, like Blitz (`collision.cpp:205`), ignores a plane the sphere starts more
  than 0.001 behind. The engine was right. The walker now respawns at -1.0 and resets dropspeed and the collider. Host
  test: -1.3 registers no collision and falls through, -1.0 rests at y = -1.2764 (the golden of `test_player_rests_on_floor_0`).
- **Walker bug 2 (floor switch spawns in mid-air): only `map0` has a floor under its start point.** Floor 0 keeps the game's
  start (-2.5, -1.0, -0.5). Every other floor respawns on the stair landing at local (0.5, -1.0), `y` = floor base - 1.0, odd
  floors mapped x -> 8 - x, z -> -7 - z, then settles by the drop-to-floor `LinePick` (40 down, `game.bb:5466`) on the
  floor found under it. The landing has a floor at y = -2.0 (local) in 34 of the 36 first-area rooms; `mapnothing` (floor 38
  of the test layout) and `map_elevator_end` (floor 41) are empty there: the pick falls on the floor below (floors 40 and 43),
  the walker stays at base - 1.0, falls, and logs `WALK: respawn floor=<n> room=<name> no floor under the landing (...)`.
  **DEVIATION(D-139 step 4.1b), debug walker only:** the settle puts the collider 1.0 above the picked floor
  (`PickedY + 1.0`, the start's height above a floor at -2.0), not `PickedY + 0.5` (`game.bb:5468`): +0.5 is 0.22 inside the
  floor for this ellipsoid and the walker's `ResetEntity` (the original's is commented out, `game.bb:5466, 5469`, so it
  sweeps in from the old position) makes the engine let it fall through, as at -1.3; the host test shows -1.5 falls. On the 59
  standard floors the result is the same height as without the pick (base - 1.0).
- **Log.** Every respawn pushes one `WALK: respawn ...` line; the per-second `WALK:` line has `at=` (`PlayerFloorAtY` of the
  collider, `game.bb:1032`) next to `floor=`: a walker standing on floor n shows `at=n+1` (y = -2n - 1.276 rounds to
  n + 1 in the original's `PlayerFloor`), so `at` differing from `floor+1` means the collider is not on the chosen floor.
  `LogQueue` lines grew from 160 to 192 bytes (the line was at 155).
- **Walk mode entry (owner's boot.log, fixed after it).** Entering walk mode passes the ROOM index to `WalkMode::Enter`
  (`PlayerFloorAtY` of the collider minus 1, clamped to 0..60), not `PlayerFloor` (room + 1 on a floor), so entering in room
  0 logs `floor=0` and Cross respawns at the game start instead of floor 1's landing.

- **Speed-up with identical results (M5 step 5.4, console finding B; the owner allows it because the slow ticks block playing).**
  `MeshCollider::Collide` skips a node or a triangle whose box overlaps the axis-aligned sweep box but is missed by the sweep
  itself: the RAY of the line (from minus infinity to its end, because Collision::Update accepts a contact up to 1 mm behind
  the start) against the box grown by `radius + 1 cm`. A swept sphere that touches a triangle has its centre within `radius`
  of it, so on that ray and inside that box; where the ray misses, `TriangleCollide` could only have answered false. The
  order of the remaining tests, the ties, the times and the normals are the same bit for bit. NOT applied to slivers (twice
  the area under 5% of the square of the longest edge): their plane is rounding noise and the original's "hits" of them can
  lie anywhere (the first version of the test found 17 in 276,000 queries); a node with one is not rejected either.
  `MeshCollider::CollideReference` is the unchanged traversal, FOR TESTS ONLY. `tests/test_pick_prune_54.py` compares the two
  over the real rooms (47 meshes, translated, y-scaled, rotated and skewed transforms, radii 0 to 1, grazing and axis-parallel
  sweeps, starts 2 mm behind a surface, a nearer hit already kept): 2,760,000 queries with other seeds, 783,000 hits, 44,000
  of them behind the start, 0 differences. Effect (host counts): `TriangleCollide` calls -51%, leaf triangles visited -16%.

### D-140 Animation, GPU skinning, the animation view and the shared logo (M4 step 4.2)
**Accepted by the owner on 2026-12-03** after the console test (result at the end of this entry). Proposed by the M4 step
4.2 worker on 2026-12-03. As proposed, before the bake and the console test: syntax-checked with the host clang against
the Vita headers and the vitaGL sources; the rules are tested on the host (`tests/test_anim.py`: the real `engine/anim` C++
compiled with the host compiler, run on the real `mental.b3d` entry and compared with the single-precision twin
`tests/anim_port.py` and the double-precision `tests/skin_pose.py`). The new shader has **never been compiled**: the owner's Shader
Baker does that (one bake round, item 10). It applies D-012, D-015, D-101, D-116, D-126, D-127, D-130, D-133 to D-139 and layering
rule 8. Where the docs left a choice, the choice is below; the owner may change any item. Details:
[ARCHITECTURE.md](ARCHITECTURE.md#animation-and-skinned-drawing-m4-step-42-d-140-accepted), [ASSETS.md](ASSETS.md#skinned-mesh-m2-step-5).

**Animation (`engine/anim`, simulation thread, plain C++, built with `-ffp-contract=off`)**
1. **What is ported** (Blitz source, file:line): `LoadAnimMesh` leaves the animator in `animate(1, 0, 0, 0)` (`bbblitz3d.cpp:562-572`,
   `animator.cpp:156-177`): `_time` 0, the pose at time 0, the mode back to 0, so **nothing advances by itself**. `SetAnimTime`
   (`bbblitz3d.cpp:1441-1448`, `animator.cpp:137-154`) stores `_time = fmod(time, frames)` (305), plus `frames` if that is negative, so the
   stored time is always in `[0, 305)`; `AnimTime` (`bbblitz3d.cpp:1495-1499`) returns exactly that float (-1 for an entity without an
   animator). Key sampling `Animation::getLinearValue` / `getSlerpValue` (`animation.cpp:22-48`): `next` = first key with frame >
   `(int)time`; before the first key the first key's value (no extrapolation, also for time 0 and everything in [0, 1) here), after the
   last key the last key's value, else `delta = (time - curr.frame) / (next.frame - curr.frame)` with the float time; position and scale
   `(next - curr) * delta + curr`; rotation `Quat::slerpTo` (`geom.h:221-232`: `d = dot`, `d < 0` negates the second and flips `d`, `d < 1 - 1e-6`
   takes `acosf` / `sinf`, else a plain blend; the result is not normalised) and `setLocalRotation` normalises (`entity.cpp:145-148`). Local
   transform `entity.cpp:75-85`, world = parent * local (`entity.cpp:111-114`), bone matrix = world(object) * inverseBind(object)
   (`meshmodel.cpp:239-247`, inverse bind stored by the converter from `meshmodel.cpp:198-209`). Not ported: `Animate`, `ExtractAnimSeq`,
   `AddAnimSeq`, `LoadAnimSeq`, transitions, ping-pong and one-shot modes (never called, grep over the four `.bb` files). `SetAnimTime`
   takes no sequence argument (only sequence 0 exists; Blitz's `seq > _seqs.size()` off-by-one cannot matter).
2. **AnimTime is exact (D-126).** 32-bit float, Blitz's order, `fmod` is exact. `tests/test_anim.py` runs `Animate2` (the game's, item 13) for the
   seven call sites of `game.bb` (walk 0-14 at `10 * 0.013`, `10 * 0.035`, `10 * 0.0166`; idle 205-299 at 0.08; 32-44 at 0.2; 206-250 at 0.05; 88-94
   at 0.018), 600 ticks each and from other start times, through the real C++ and compares **every tick bit for bit** with the Python twin; also
   `SetAnimTime` edge cases (negative, 305, 610.25, -306.25, ±3e5). The new enemy's first tick is a quirk, not a bug (kept; it is in ORIGINAL_BUGS "deliberate
   quirks"): time 0 is below the idle range's start, so the first `Animate2` jumps to `quit` (299), the second to `start`.
3. **Bone matrices are in the entity's space (DEVIATION(D-140), same result).** Blitz skins in world space with the entity's transform inside every
   bone matrix and re-skins every vertex each frame. Here the root of the node tree is the identity (the game's `PositionEntity`, `RotateEntity` and
   `ScaleEntity` replace the root's own transform, `game.bb:2019`, `4430-4436`), the palette holds `world(object) * inverseBind(object)` below it, and
   the entity transform is in the model matrix of the draw like every other model's. It is the same product with one factor moved out: an
   enemy that moves does not rebuild its palette, only one that changes time does. Float rounding differs by about 1e-6 from Blitz's order (measured
   1.7e-6 absolute against the double reference over 15 times and 36 objects).
4. **When a pose is built, and the pools.** Lazily, in `Scene::Publish`, only for a skinned model that is drawn and only if `SetAnimTime` changed
   the time since its last pose (an `Animate2` makes two or three calls, one pose). The palette stays in the animator and is copied into the
   snapshot (1,728 bytes = 36 objects x 12 floats). **16 animators** (`scene::kMaxAnimInstances` = `kMaxSkinned`, the palettes of a snapshot):
   `CreateEnemy` is called from 71 places; the largest event makes four at once (`game.bb:3677-3680`, `3752-3755`, `4086-4089`), the others
   one or two, most enemies are created for `PlayerFloor = i` and freed when the player is below that floor or the event ends (read from the cases,
   not proven for every one), so the live count is about 4 to 6 (an estimate, not measured: M5 counts). Overflow: `LoadAnimMesh` returns "no entity" and is counted by the caller. **Snapshot size
   115,976 -> 143,632 bytes (+27,656; x3 buffers = +82,968)**, `DrawItem` stays 216 bytes, `Scene` 551,976 -> 588,120 (+36,144, host measured with
   `sizeof`). One `SkinModel` (105,108 bytes: nodes, objects, 1,905 keys of each kind) is shared by every instance.
5. **spider.x** (`LoadAnimMesh`, `game.bb:4428`): `Scene::LoadAnimMesh(mesh, nullptr)` makes a model without animator (Blitz makes none: `SetAnimTime`
   would raise a runtime error there, here it does nothing, `AnimTime` answers -1). It is drawn as a static hierarchy: the converted entry has the nodes
   (unnamed root, `Root`, `Spider_Armature`, `Spider`); `Mesh::nodeWorld` holds each node's transform below node 0 (the entity), and the renderer draws
   a surface with `entity * nodeWorld[surface.node]`. Placed as `game.bb:4429-4436` (`PositionEntity`, `RotateEntity 0, 270, 0`, `ScaleEntity 0.001`, then
   `TranslateEntity 0.1, 0, 0` per tick) in the animation view. **No collider and no pick:** `EntityType` and `EntityPickMode` are never set on it (the word
   `spider` occurs only at `game.bb:565, 623, 2391, 4426-4436`).
6. **Which entity has a collider.** `CreateEnemy` (`game.bb:2022-2025`) makes `enemy\collider` a separate `CreatePivot` with `EntityType hit_player`
   and `EntityRadius 0.2, 0.5`; `enemy\obj` (the model) never gets a type, so the mesh has no collider and `collision::World` needs no hook for skinned
   entities. `MeshGeometry` gives a skinned mesh the rest-pose box, `hasRestBox`, so that `EntityInView(enemy\obj)` tests the box of the vertices as loaded, as
   Blitz does (`bbblitz3d.cpp:1009-1019`, OB-012, HANDOVER pitfalls): logic stays on the rest box, **not** on the posed model.
7. **The culling box (render only).** Blitz culls with the rest box (`meshmodel.cpp:213-217`), which the posed model leaves; the renderer culls with a larger box
   (`Mesh::cullMin` / `cullMax`, D-126 presentation, `DEVIATION(D-140)`). `anim::ComputeAnimatedBox` computes it at load: the rest box united with the posed box at
   every **half** frame 0, 0.5 .. 304.5 (610 poses; the box of a pose is the union of the transformed corners of the rest box of each object's own vertices, which
   contains a weighted vertex too), plus a margin of 0.05 model units on every side. **Model units, for mental.b3d:** rest box (-1.5019, 0.0130, -0.7179) to
   (1.5019, 9.5860, 0.8175); culling box (-3.4851, -1.7170, -15.6495) to (4.3037, 20.3233, 13.9101); at entity scale 0.15 that is 0.52 to 3.05 world units in the
   worst direction. Whole frames are **not** enough (measured with `tests/skin_pose.py`, exact vertices): the union over the 305 whole frames reaches y -0.562,
   x 4.081, but at half frames y goes down to -1.553, and at 0.1-frame steps it is (-3.4165, -1.6655, -15.4469) to (4.2601, 20.1917, 13.7483): the model swings out of
   the box between keys. The half-frame box overshoots the 0.1-step vertices by at most 0.0064 on one side (smallest slack before the margin), so 0.05 holds with
   room; the test checks 223 further times against exact vertices. Cost at load: 610 poses, **2.3 ms on the host** (x86, measured; the Vita will be slower, an
   estimate of 30 to 60 ms, not measured).

**GPU skinning (`engine/render`)**
8. **`world_skinned`** = `world_skinned.vert` + `world_ffp.frag` (the same fragment program text, so the lighting, texture-stage and fog equations cannot differ from
   `world_ffp`, which is untouched). Attributes `position` 0 (3 floats), `uv0` 1, `boneIds` 2 and `boneWeights` 3 (each 4 unsigned bytes **read normalised** and turned back into
   integers with `floor(x * 255 + 0.5)`, exact, so no integer-attribute conversion of GXM is relied on). Branch-free `surface.cpp:127-148`: slot 0 empty (255) = object 0, slot 1
   empty = that bone's matrix with weight 1 (the weight is not read), else the sum over the kept slots of `matrix * position * weight`; all four slots are evaluated and the
   empty ones weigh 0. mental.b3d only uses the one-bone case; the rest is for the engine's reuse. Everything is `float`. Uniforms: `mvp`, `ambient`, `brushColor`, `uvU0`, `uvV0`
   as `world_ffp`, `boneRows` (`float4 [108]` = 36 objects x 3 rows, **the mesh object 0 is included**: 35 bones plus 1), `tex0`, `stage0Mode`, `stage0Alpha`, `fogColor`, `fogParams`.
   **Vertex uniform limit:** vitaGL reports `GL_MAX_VERTEX_UNIFORM_VECTORS` = 128 (`third_party/vitaGL/source/get_info.c:682-684`; the same file says 2048
   components, 512 vectors, at 477-479, so its numbers do not agree with each other and neither is a measurement of the GPU). The shader uses 116: 108 + mvp 4 + the four
   others. If the compiler refuses it, the baker's `baker.log` says so; the cut would be to leave out object 0 (3 vectors) or to pack the bones as quaternion + translation.
9. **Vertex format and VRAM.** 28 bytes per vertex (position 12, uv 8, bone numbers 4, weights 4; the pack's own block, uploaded as stored, so nothing new on the GPU).
   mental.b3d: 3,348 vertices = 93,744 bytes + 5,412 triangles of u16 = 32,472 bytes of indices = **126,216 bytes of VRAM**, as in M3. The five enemy textures are the
   existing 512 x 512 DXT1 entries (D-118). New RAM: the shared skin model, 105,108 bytes; the CPU copies of the positions and indices of `mental.b3d` and `spider.x`
   (137 KiB together) are freed after loading (they had no use: neither gets a collider).
10. **The bake round, and what refuses to run before it.** `world_skinned` is in the program table (`shader_programs.h`), in the baker's source list
    (`tools/graphics_probe/CMakeLists.txt`) and in `tools/check_shaders.py`'s checks like every program: until the owner's bake is committed, `./build.sh` of the
    game stops with `[shaders] world_skinned: is in the program table but not in manifest.json: never baked` (D-015, D-133), so a game without the shader cannot be
    packaged. The programs already baked stay valid (their sources did not change). `tests/test_shaders.py` allows exactly that one program to be missing
    (`PENDING_BAKE`); **the maintainer empties that tuple when the bake is committed.** The owner's steps are in the pull request.
11. **A hierarchy gets no CPU copies and no collider** (`BuildCollider` still refuses `loadKind` 1): see item 9.

**The shared logo (the owner's approval of 2026-12-03; DEVIATION(D-123))**
12. The converter covers the "Creating stairwell . . ." line of `GFX/scp.jpg` with black, the same rectangle as `scpdone.jpg` (`textures.PROMPT_COVERS`, 56, 344, 584, 416: it
    holds every inked pixel of both labels in both languages, tested), texture converter version 3 -> 4, pipeline version 6 -> 7. With both labels gone the two pictures are the same
    logo (the tagline is English in the Russian overlay too) and **one image ships: `gfx/scp.jpg.img`, from the English file, in `game.pak`**; the Russian overlay's `scp.jpg`
    and both `scpdone.jpg` are not shipped (`en.pak` and `ru.pak` lose two entries each, `game.pak` gains one: 229 entries, about 0.45 MiB less in the VPK). Why that file: it is the
    largest of the four (45,097 bytes against 33,651, 27,295 and 30,736, so the least JPEG noise) and the game shows it first. The Russian player now sees the English logo,
    which differs from the Russian overlay's by noise only (at most 16 levels, 47.7 dB, `tests/logo_report.py`); the owner accepted the noise. The labels are strings of the
    string table, drawn with the HUD font in the active language at the old label's place: `loading.creating` = "Creating stairwell . . ." and, **read from the Russian
    overlay's picture**, "Генерация лестницы ..." (a space, then three dots); the loading screen loads the logo, the HUD font and the table on their own before the
    resource set (`LoadGameTexture`, `LoadGameFont`), the done screen's prompt is unchanged (`prompt.continue`). Both labels are centred at y = 380 of the 640 x 480
    picture (`GraphicsHeight() / 2 + 140`; the English label was centred near (327, 381), the Russian near (318, 383), the prompt at 380). `TestLogoCheck` in
    `tests/test_signs.py` now keeps the facts behind the choice and checks that exactly one logo ships.

**Debug view and the game's `Animate2`**
13. `src/game/animate2.h`: `game::Animate2(host, entity, curr, start, quit, speed)` (`game.bb:2186-2190`), a template over anything with `SetAnimTime` and `AnimTime`
    (`scene::Scene` has both), 32-bit float, `start` and `quit` converted to float for the compares. It is the game's code, so it is in `game/`; M5 calls it from
    `UpdateEnemies` with the arguments of `game.bb:1968-1971`. The `DO_ANIMATION` flag (`game.bb:37`, 3061-3616) is M5's.
14. `debug/anim_view.{h,cpp}`, integrated in `render_test` by **L + Triangle** (free before: L + Select is the 2D page, R + Select the sign view, R + Triangle WALK; plain
    Triangle with L held was "start view", now the combination is taken first). Eight enemies in two rows on floor 0 (floor y -2.0 in map0, measured, the model's origin 0.1 above it as in
    `UpdateEnemies`), at scale 0.15, one per call site plus a second idle one, one frozen at `SetAnimTime 0` (`game.bb:4760`); textures spread over the five of `CreateEnemy`; the spider
    as `game.bb:4428-4436`. Buttons in `anim_view.h` and the overlay. Log: one `ANIM_VIEW:` line per change and every second `ANIM_VIEW: stats instances_drawn= bones_uploaded=
    skin_us_avg_per_tick= skin_us_max_tick= poses_per_s= frame_ms_avg= ...`.

*Owner: confirm the 16 animators, the 0.05 culling margin (and that the larger box is wanted), the English logo for both languages and the Russian label text; and look at the
spider's mirror (ORIGINAL_BUGS, "not logged") on the PC while you compare.*

**Bake and hardware result (2026-12-03, Vita Slim, owner):** the first bake failed on `world_skinned` only: `row` is a
keyword of the Vita compiler (`int row` in `SkinSlot`), and `step(254.5f, ids)` picked the scalar overload (a real bug:
the per-slot empty test). The worker renamed the local to `base`, used a `float4` edge, and added a host test that rejects
reserved words of the compiler in shader sources (`tests/test_shaders.py`). The second bake passed every program
(`world_skinned.bin` 1,758 bytes; the eight older binaries byte-identical) and was committed with the step (PR 36, which
replaced PR 32). On the console everything was verified by the owner by eye against the PC game: the walk, idle and the
other cycles, scale and textures, the frozen instance, the spider, the logo screens with the text labels in EN and RU.
`boot.log`: `SHADER: world_skinned ok`, `SHADERS: OK`, `ANIM_VIEW: ready instances=8 spider=1 animators=8 (pool 16)`, no
`FAIL`, 59.9 fps; skinning on the simulation thread about 0.91 ms per tick for 7 animating instances (420 poses/s, about
115 us per pose; measured), a candidate for the optimisation pass at the end.

### D-141 Engine audio on SoLoud: commands, threads, channels and the 3D model (M4 step 4.3)
**Accepted by the owner on 2026-12-03** after the console test (result at the end of this entry). Proposed by the M4 step
4.3 worker (2026-12-03). As proposed, before the build and the console test: the code is syntax-checked with the host clang
against hand-written SoLoud declarations (`tests/syntax_stubs/`, the package headers are not in the repository; the stub
signatures are those of the package's pinned version as the maintainer checked them), the rules are tested on the host
through a Python twin (`tests/test_audio_engine.py`, `tests/audio_engine_port.py`), nothing was heard. After review, the
maintainer checked the SoLoud calls against the package's pinned commit and the 3D model against the "FMOD 3.75 API reference"
(items 6 and 10); the facts are used as given. It applies D-012,
D-015, D-102, D-116, D-126, D-128 and layering rule 8. Module and threads: [ARCHITECTURE.md](ARCHITECTURE.md#engine-audio-m4-step-43-d-141-accepted);
the Blitz-to-SoLoud mapping: [STACK.md](STACK.md#audio--soloud). The docs left these open, so the worker chose:
1. **Ported and refused.** Ported, with the Blitz rule and its source line at each place: `LoadSound`, `Load3DSound`
   (`bbaudio.cpp:13-25, 105-109`, `gxaudio.cpp:215-225`), `SoundVolume` (`bbaudio.cpp:45-49`, `gxsound.cpp:41-44`), `LoopSound`
   (`bbaudio.cpp:33-37`, `gxsound.cpp:32-34`), `PlaySound` (`bbaudio.cpp:57-61`, `gxsound.cpp:22-25`, `gxaudio.cpp:194-198`),
   `EmitSound` (`bbblitz3d.cpp:1331-1337`, `object.cpp:143-162`, `gxaudio.cpp:200-207`), `StopChannel`, `ChannelPlaying`,
   `ChannelVolume` (`bbaudio.cpp:71-74, 91-94, 101-103`, `gxaudio.cpp:15-35`), `CreateListener` (`bbblitz3d.cpp:1322-1329`,
   `listener.cpp:7-34`). Refused, because `game.bb`, `server.bb` and `dreamfilter.bb` never call them (grep): `FreeSound`,
   `SoundPitch`, `SoundPan`, `ChannelPitch`, `ChannelPan`, `PauseChannel`, `ResumeChannel`, `PlayMusic`, `PlayCDTrack`
   (the plan's module row listed `ChannelPan` and `ChannelPitch`; not ported until a game call needs them). `blitz3d/emitter.cpp`
   is dead code in the reference (the `Emitter` class is never instantiated; entities use `Object::emitSound`) and is not ported:
   its `if( chan=channels[k] )` would return the wrong channel.
2. **Sources and memory.** `pcm` entries are kept as int16 and played by our own `SoLoud::AudioSource` (plan 12.2; the S-4 spike
   proved the custom-source path); Ogg entries stay compressed in RAM and are opened with `WavStream::loadMem` (decoded on the
   mixer thread, no file access in the audio callback). **This differs from the step's brief, which asked for a SoLoud `File`
   reading from the pack:** plan 12.2 and section 14 say "compressed in RAM (`WavStream` from memory)", the Ogg total is
   20.7 MiB, and a file-backed stream would read the SD card from inside the mixer callback. Option for the owner: a `File`
   over the pack (about 20 MiB less RAM, an `sceIoRead` on the mixer thread per refill). **Measured (from the built packs):**
   English set 112 sounds, `pcm` 11.69 MiB (49) + Ogg 20.66 MiB (63) = **32.35 MiB** of RAM; Russian set 34.05 MiB. Sound table
   about 30 KiB, command ring 26 KiB, channel records about 16 KiB. **Estimated, not measured:** loading about 2.9 s at the
   11.8 MB/s of D-134 plus about 0.1 s for the 63 Ogg headers; a playing Ogg voice holds a decoder of roughly 50-150 KiB
   (stb_vorbis state and SoLoud's stream buffer), so a handful of concurrent streams is under 1 MiB. A stereo Ogg loaded with
   `Load3DSound` (11 in the English set, 13 with the Russian files) is mixed to mono while it plays: the stream's instance
   class averages the two planes (D-128 owner decision (a)); a mono one is unchanged. The game set is loaded once, on the
   loading screen, before the first frame; nothing is loaded while playing (plan 14).
3. **Channel table and mirror (the same-tick `ChannelPlaying`).** The simulation thread owns 256 channel records. `PlaySound`
   takes a free slot, gives it a serial number and marks it live **before** the command is queued, so a channel started in this
   tick reads as playing in this tick. The audio thread writes the serial of a channel that ended (finished or stopped) into
   an atomic mirror; the simulation thread calls a channel over when the mirror holds its serial or when it stopped it itself.
   The audio thread can write a serial only after it has applied that channel's Play, so an end mark is always true, and a
   slot is reused only when the simulation thread knows its channel is over, with the Stop (if any) queued before the new
   Play. `tests/test_audio_engine.py` runs 40 random interleavings of the two threads against these invariants.
   A finished voice is noticed within 16 ms (the audio thread looks every 16 ms); Blitz asks FMOD at once. No gameplay timer
   depends on a sub-tick difference (a tick is 16.7 ms).
4. **Handles.** A `ChannelId` is a positive int: 23 bits of serial, 8 bits of slot. Serials are not reused for 8,388,607
   channels. Blitz hands out `gxChannel` pointers from a pool of 4096 that is reused round robin (`gxaudio.cpp:146-171`), so a
   handle held for a very long run could name a newer sound there; here a stale handle is always stale: `ChannelPlaying` false,
   `StopChannel` and `ChannelVolume` do nothing and are counted (`staleCalls`). `0` (a failed load, `PlaySound(0)`,
   `game.bb:539`) behaves as in Blitz. When all 256 slots are live `PlaySound` returns 0, as when FMOD has no free channel
   (`gxaudio.cpp:197`); it is counted (`noSlot`).
5. **Command queue.** One lock-free single-producer single-consumer ring, 512 commands of 52 bytes (26 KiB), published once per
   tick by `Engine::EndTick()`; the audio thread applies whole ticks (listener and sources are from the same tick). A control
   command (Play, Stop, Volume, LoopSound, Options) is refused only when the ring is full and then counted as an overflow and
   reported to the caller (`PlaySound` returns 0). Position updates (emitter and listener, repeated every tick) are refused
   first, when fewer than 128 slots are free, and counted (`positionsDropped`), so a burst of positions cannot starve a Play or
   Stop. High-water mark, overflows and drops are on the sound page and in the log every second. A full tick needs at most
   about 3 + emitters commands; the ring holds more than 6 busy ticks.
6. **The 3D model** (the owner's ear decides; `model3d.h`, tested at sample distances). SoLoud's own 3D (`play3d`, listener
   parameters, its pan law) is **not** used: the engine computes the gains and gives SoLoud per-voice volumes
   (`setVolume`, `setPanAbsolute`), so that the model is FMOD's as far as it is documented and is testable on a host. FMOD 3 itself
   is not in the repository; the "FMOD 3.75 API reference" (read by the maintainer, quoted here as given) says that `Load3DSound`
   (`FSOUND_NORMAL | FSOUND_FORCEMONO`, no `FSOUND_HW3D`) is a **software 3D** sample and `LoadSound` (`FSOUND_2D`) a software 2D one.
   What Blitz fixes (listener pose from the listener entity's world matrix, defaults rolloff 1, doppler 1, distance 1, no
   `FSOUND_Sample_SetMinMaxDistance` call anywhere) is ported. For the rest:
   - **A1** minimum distance 1.0, maximum 1e9: the documented defaults. Confirmed.
   - **A2** full volume inside the minimum distance, `min / distance` beyond it ("volume drops off at mindistance / distance"),
     constant beyond the maximum. Confirmed for rolloff 1. The engine uses `min / (min + rolloff x (d - min))`, which is that law at
     rolloff 1; **the general rolloff formula is not documented** (the game passes 1).
   - **A3** panning is **constant power** in FMOD's software engine ("middle: 71% to left, 71% to right ... FMOD uses constant power
     panning", `FSOUND_SetPan`; added to the software engine in revision 3.6): `left = cos((s + 1) pi / 4)`, `right = sin((s + 1) pi / 4)`,
     `s` in -1..1, so the centre is 0.7071 on each side (-3 dB). How FMOD derives `s` from a 3D direction is **not documented**: the
     engine takes the lateral component of the direction to the source (`right = up x forward`, Blitz and Direct3D are left handed),
     front and back mirrored, no front / back cue. That curve is the remaining assumption for the ear test. (An earlier version of
     this item used a linear "balance" law; the maintainer's check of the reference replaced it.)
   - **A4** the distance factor is units per metre (default 1); minimum and maximum distance are in user units, so with factor 1
     nothing changes. The engine divides the distance by it; the game passes 1.
   - **A5** doppler **is** applied by FMOD to software 3D channels (default factor 1, 340 m/s, velocities in units **per second**).
     Blitz passes the velocity per `UpdateWorld` (elapsed 1.0, `object.cpp:75-78`), which FMOD reads as per second, so even 1 unit
     per tick shifts the pitch by 1/340 = 0.3 % (5 cents): the shift stays tiny. Doppler is left off here (the option is accepted and
     ignored); applying it would also put SoLoud's resampler on every moving voice.
   - **A6** not documented for software samples. The only documented case is an `FSOUND_HW3D` sample started with `FSOUND_PlaySound`,
     which gets the **listener's** position and velocity. If FMOD did the same for a software 3D sample, a `Load3DSound` sound started
     with `PlaySound` would sit at the listener: full volume and centred. This port keeps the other reading, **the world origin**
     (0, 0, 0), so those sounds are attenuated by the listener's distance to it (`kPlain3dAtOrigin` in `audio.cpp`; false places them at
     the listener). It matters at `game.bb:4165, 4863, 4869` (`AmbientSFX(1)`, `(17)`, `(18)`) and `4872` (`loudstepsound`; D-128
     counted only this one). M5's ear test decides. Logged as OB-014.
   - **A7** `FSOUND_SetVolume` is 0 (silent) to 255 (full), linear. Confirmed. The engine truncates `volume x 255.0f` toward zero (the
     float goes into an int parameter, `gxaudio.cpp:25`, `gxsound.cpp:43`) and clamps to 0..255 (`game.bb:3373` passes
     `25.0 / (dist x dist)`, above 1 near the enemy). That a channel at volume 0 keeps playing is **not documented** (inferred from
     the revision notes); the engine keeps such a voice advancing (`setInaudibleBehavior(true, false)`; `game.bb:713, 4057`).
   - **A8** not documented (`FSOUND_Sample_SetMode` on a channel that is playing): `LoopSound` changes the loop mode of the sample and
     the engine also loops channels of it that are already playing. `game.bb` always calls it right before `PlaySound`. A loop
     cannot be undone (`bbaudio.cpp` has no un-loop).
   - **A9** confirmed by the revision history: samples default to `FSOUND_STEREOPAN`, full volume on both speakers, for 2D playback. A
     plain 2D sound is therefore played at 1.0 on both channels, which is 3 dB louder at the centre than the same sound as a 3D
     sound straight ahead (0.7071 per channel). That is the documented behaviour.
   - `FSOUND_FORCEMONO` is "forcing stereo streams and samples to be mono", listed under loading behaviour; **the down-mix method
     (average or sum) is not documented**: the converter and the engine's mono stream use (L + R) / 2.
   - A 2D-loaded sound given to `EmitSound` plays without positioning (D-128 owner decision).
7. **Pause, LiveArea and sleep.** `Engine::SetSystemPaused` pauses every voice (not the silent keep-alive voice that measures the
   mixer) and the lifecycle in `main.cpp` calls it on every pause reason (`system-suspend`, `app-deactivated`, `system-ui`) and
   again at the start of a resume, before the clocks are applied, releasing it when ticking restarts; voices resume where they
   were. A voice started while paused starts paused. `Engine::SetGamePaused` is the same for the game's own pause screen
   (M5 decides when); a master volume (`SetMasterVolume`) is there for the settings screen (M6). **sceAudio across suspend:** the
   maintainer checked the SoLoud Vita backend of the pinned commit: it opens one audio port (`sceAudioOutOpenPort`, BGM, 1024 frames,
   44100 Hz, stereo, ping-pong int16 buffers), creates its thread with the default affinity and does nothing on suspend or resume.
   So the app-side pause and the pinning from the keep-alive voice are the whole handling; nothing is re-initialised (D-015). What
   the port does after a real sleep is still untested: the page logs the mixer's callback counter and longest gap every second, so a
   mixer that did not survive shows as a counter that stops or a gap that does not close.
8. **Emitters and the listener** keep Blitz's rhythm: an emitted channel's position is refreshed by `SoundScene::RenderWorld`
   (where the game calls `RenderWorld`, once per rendered frame, with the framelimit-30 rhythm of plan 5; `object.cpp:87-88,
   155-162`, `world.cpp:546-557`) for visible entities only, and by `EntityFreed` just before `FreeEntity` (`object.cpp:22-26`);
   the listener is refreshed at the end of `RenderWorld` (`world.cpp:589-596`) and starts at the origin pose until the first one
   (`listener.cpp:11`). 128 (entity, channel) pairs are followed at once; a finished channel is forgotten at the next update; one
   that does not fit keeps playing where it started (counted as `untracked`). A second listener is refused (Blitz stops in debug
   mode); `~Listener`'s pose is reproduced as written (up (0, 1, 1), `listener.cpp:21`).
9. **Threads and the debug chord.** A control thread on core 2 (priority of the simulation thread, 128 KiB stack) looks for a
   published tick every 4 ms, applies it, recomputes the gains of every positioned channel, reaps finished voices every 16 ms
   and applies pause and master volume. SoLoud's mixer thread is moved to core 2 after its first callback (S-4's method), found
   through a silent keep-alive voice whose callbacks also give the callback count, the longest gap and the number of late
   callbacks (SoLoud reports no mixer CPU; none is shown). **The audio thread does allocate:** SoLoud makes one voice instance per
   play on the control thread (about 100 bytes for a `pcm` voice; an Ogg voice also opens its decoder); nothing is allocated on
   the simulation thread. The sound page opens with **L + R + Square**; chords already taken: L + Select (2D page), R + Select
   (sign view), R + Triangle (WALK), L + Triangle (the animation view of step 4.2), Up (fly-through), Start (profile), Select (HUD). The
    sound page's chord is read first and consumes its buttons; while the page is open the other chords are off.
10. **Build.** `soloud` and `SceAudio_stub` from the VitaSDK package as STACK.md says (nothing vendored, no package installed);
    `mixer_soloud.cpp` is compiled with `-fno-rtti` like the probe (the package is built without exceptions and RTTI). The package
    builds upstream SoLoud at one pinned commit (`7b6cb71`, SOLOUD_VERSION 111, no source patches). **Every call in
    `mixer_soloud.cpp` was checked by the maintainer against that version; not yet built.** Points from that check that the code
    follows: `getBackendString()` is NULL on the Vita backend (guarded); the backend reports its buffer as 2048 (frames x channels),
    the log says 1024 frames; `play()` returns the error code 7, not 0, when no voice is free, so the engine treats a handle that is
    not valid (`isValidVoiceHandle`) as a failure; `getAudio`, `hasEnded` and instance destructors run with SoLoud's non-recursive
    audio mutex held, so no custom `getAudio` calls SoLoud (the keep-alive voice calls only the platform layer: the clock and the
    thread id); the mixer always asks for 512 samples per `getAudio` and every sample is written; `setGlobalVolume` is not mutex
    protected (a benign float race); `setMaxActiveVoiceCount` accepts 1..1023. **Shutdown order:** `deinit()` first (it stops every
    voice and ends the mixer thread, so nothing mixes a source), then the sources are destroyed while the Soloud object still exists
    (an `AudioSource` destructor calls stop on it; `Impl` declares `soloud` before `sources`, so it also outlives them). The
    mono-down-mix stream class derives `WavStreamInstance` (public constructor, virtual `getAudio` called as the base).
    `setInaudibleBehavior(true, false)` on every source keeps a voice at volume 0 advancing.
Maximum 32 voices are mixed (plan 12.2: raised from SoLoud's 16); the sound page shows the count the game's events actually reach.

**Review, build and hardware result (2026-12-03, Vita Slim, owner):** before the test the maintainer checked, with the
owner's permission, every SoLoud call against the package's pinned upstream commit (7b6cb71, SOLOUD_VERSION 111: all
signatures match, old `getAudio(float *, unsigned)` API) and the 3D assumptions against the FMOD 3.75 API reference (A1, A2,
A7, A9 confirmed; A3 changed to FMOD's constant-power pan; A6, A8 and the 3D pan curve not documented). The first build
failed at the link (`pthread` listed before `soloud` in `target_link_libraries`); fixed by the order `soloud SceAudio_stub
pthread SceKernelThreadMgr_stub m`, plus one `-Wformat-truncation` warning in the debug page. On the console everything
was verified by the owner by ear: loudness against the PC game, the circling 3D emitter, loops, the music fade, the game
pause call, silence on the PS button and sleep with a clean resume, both profiles. `boot.log`: `AUDIO: SoLoud 111`, `bank
sounds=112 ... read=2971 ms total=4226 ms` (measured: loading all sounds adds about 4.2 s), mixer `pinned_to_core2=1`,
`overflows=0` in every sample, no `FAIL`. One finding of the debug page only (Circle stopped only the newest copy of a
sound played several times; the engine's `StopChannel` is right): fixed in a separate small pull request.

### D-142 The run: generation, the main loop, the player, the input layer and the event files (M5 step 5.1)
**Accepted by the owner on 2026-12-03** after two console runs (result at the end of this entry). Proposed by the M5 worker on
2026-12-03. As proposed, before the console runs: the C++ is syntax-checked with the host clang against the
Vita headers, the vitaGL sources and the SoLoud stubs; the logic that can be proven on the host is: generation against the original text
(`tests/test_generation.py`, 254 seeds x 3 sections, bit-identical), the player's loop against a transcription of game.bb
(`tests/test_player_loop.py`, thousands of ticks, every call and every Rand), the stick maths (`tests/test_stick.py`), the dispatcher
against `game.bb` (`tests/test_update_floors.py`). It applies D-010, D-012, D-015, D-104, D-105, D-108, D-116, D-117, D-119, D-123,
D-126, D-127, D-135 to D-141. The owner may change any item. Details: [ARCHITECTURE.md](ARCHITECTURE.md#the-run-the-generation-and-the-main-loop-m5-step-51-d-142-accepted).

**1. Facts the compiler settles (corrections to the plan and the porting guide)**
- `For n = 1 To Rand(4)` evaluates its bound **before every pass** (`reference/blitz3d/compiler/stmtnode.cpp:329-355`), not once.
  The sign text of a floor above 70 therefore draws `Rand(4)`, a character, `Rand(4)`, a character, ... (game.bb:2093).
- Sibling operands are **not** evaluated left to right: `compiler/codegen_x86/tile.cpp:92-135` runs the right child first when its
  register need is larger and `exprnode.cpp:83-110` chains a call's arguments to the right. For `CreateGlimpse(...)` (2177) the draws
  are z, texture, x; for the ambient sound's `PositionEntity(SoundEmitter, ...)` (1229) y, z, x; for `TurnEntity camera, Rnd, Rnd, Rnd`
  (nine sites) yaw, roll, pitch; the two sides of the `Or` at 2091 stay left to right. Assumes the original `.exe` was built without
  Blitz3D's debug option.
- `StartX = 7.5` and `EndX = 0.5` in `CreateGlimpses` and `UpdateFloors` are undeclared, hence Int variables: 8 and 0.
- Method: `tests/bb_interp.py`, a small Blitz BASIC interpreter written from the compiler sources (with a port of the x86 tile model for
  the order of operands), runs the original text of the generation functions; the C++ port is compared with it. The interpreter was
  validated against an independent hand transcription of the same functions, not against a running Blitz3D (none exists here), so the
  two beliefs above rest on the compiler sources. **Open for the owner:** if the PC game's maps can be compared for one known seed
  (a debug `SeedRnd` build), that would settle the evaluation-order model; until then it is the source's reading.
- Line numbers: the `Or` is at 2091 and the `For` at 2093 (earlier docs said 2090 and 2092).

**2. The host and the boot.** The game boots into its run (upper sector, floor 1, a `MilliSecs()` seed, logged). `debug/render_test` stays the
host (renderer, exchange, statistics, debug views) with two modes; **L + R + Triangle** switches between the run and the old test scene (every
M3/M4 view and chord is unchanged there). If the run cannot start (a `GAME: FAIL` line says why) the test scene is shown instead: a debug
convenience of this phase, not a product fallback. One renderer, two scenes, one snapshot exchange.

**3. Seeds and sections.** `SeedRnd MilliSecs()` becomes `Run::MilliSecs()`: the system clock in ms since boot, as `timeGetTime` is on Windows.
Debug chords force a seed (presets 1, 2, 3, 12345, 87087, 20261203, or random) and choose the start section (upper, lower, second);
the menu with locked sections is M6. The intro (pictures and voice, 729-801) is step 5.4: a run starts as with `skipintro` on, and the
match lights up as in the original (the first 150 ticks, `IntroLight`).

**4. The main loop** follows game.bb:852-1865 in order (ARCHITECTURE "Per tick"). The snapshot is published at the place of `RenderWorld`
(after `UpdateWorld` and the blur), before `MouseLook` and the camera follow, as the original renders before them. `UpdateWorld` and the
snapshot run every Nth tick (`updateWorldEveryNthTick` of the D-108 profile: 1 at 60 fps, 2 at 30 fps); the simulation, the audio and
`EndTick` run every tick. `elapsedloops` is the run's tick counter (the original resets it once a second of wall time, which only shifts
the parity).

**5. Input layer.** (Corrected after the first console run, see "Console findings" below.) One place reads the stick bytes: `platform/stick.h`, for both sticks, **fixed and not configurable**: inner dead zone
**0.12** of the travel (radial), outer **0.05** (full output from 0.95), linear between. Chosen by me: typical Vita drift is a few
percent; the owner may change the two numbers (they are `constexpr`). The debug scenes' own 0.2 dead zones are removed.
**Press threshold of the movement keys: 0.40** of the dead-zoned magnitude (= 0.452 of the raw travel; `kMovePressThreshold`).
Movement is digital (the original reads keys), and without a threshold any deflection past 0.12 became a held key: a stick resting
at 0.12 to 0.3 (common drift) walked the player forward by itself on the console. A direction now counts only from 0.40; half travel
(0.458) and more do, anything the stick does inside 0.45 of the travel does not. Fixed, not configurable, like the dead zone. The look
stick keeps its analogue curve and does not use it. Tested on the host in `tests/test_stick.py` (0.13 .. 0.44 of the travel in every
direction gives no key; half, three quarters and full give the key; the eight sectors are unchanged).

**6. Digital directions.** The left stick gives W A S D in eight sectors of 45 degrees centred on the axes and diagonals (within 22.5
degrees of an axis one key, in a diagonal two); the D-pad also gives them. The expressions at 1042 and 1139 are evaluated with the
original's And / Or / Xor rules on those four booleans (the arrow keys are 0), so, as on the PC, left plus right cancel in the sprint
test.

**7. Buttons.** Sprint L (L3 on a PS TV), interact R or Cross (`MouseDown(1)`, read by events), pause Start, as D-105.

**8. Look.** The right stick is `MouseXSpeed` / `MouseYSpeed`: `16 * s * |s|` counts per tick (a signed square: fine aim near the centre,
16 at the rim; at the original's sensitivity 0.75 that is 3.6 degrees per tick, 216 degrees a second at full deflection). The five-sample
average, the factors 0.3 and `Sensitivity`, the pitch clamp at +-70 and the `RotateEntity` calls are the original's (`MouseLook`
in `player_loop.h`). The pointer re-centring (1913-1915) has no meaning for a stick and is omitted. `Sensitivity` starts at the
original's 0.75 and changes with D-pad left / right in the pause screen exactly like `-` / `=` (steps 0.01, 0.05 extra after 100 passes, 0.1..10); it is
**not saved** before M6 (settings). Invert-Y is off. **Open for the owner:** the 16 and the squaring are my choice; judge by hand against
the PC game.

**9. Pause** (887-984). One pass of the loop every 20 ms (`Delay 20`), the world frozen behind the 0.97 blur, `BlurTimer = 250` kept so
the blur fades out after the pause as in the original, "Can't pause on this floor" for 150 ticks. Texts: `PAUSED` and the prompts in the
HUD font; "Press ESC to continue" and "Press SPACEBAR to quit" are the Start and enter-button prompts of D-123 and D-138; "Press +/- to change
mouse sensitivity" becomes `prompt.sensitivity` ("Press Left/Right to change look sensitivity", Russian too). Deviations:
- `DEVIATION(D-142)`: **the quit needs the enter button pressed after the screen opened** (the original: Space held). Cross is also the
  interact button, so a Cross still held when Start is pressed would quit by accident.
- Quit sets `QUIT = False`; the main menu does not exist yet (M6), so the host starts the next run instead (placeholder).
- `DEVIATION(D-142)`: **the voices pause while the pause screen is up** (`Engine::SetGamePaused`, as TODO "M5 hook-up" says); the original
  keeps playing them. One call to remove if the owner prefers the original.

**10. Audio hook-up.** `SoundScene::RenderWorld` where the game calls `RenderWorld` (every Nth tick), `Engine::EndTick` once per tick (also
while paused), `EntityFreed` before every `FreeEntity` of an entity that may emit, `SetGamePaused` from the pause loop, `SetSuspended`
when the test scene is up. Without SoLoud (the boot logged why) every command answers 0 and the game runs silent.

**11. Generation and the scene.** `generation.cpp` (plain C++) makes a `MapPlan`; `Run` builds the door, the label and the floors from it
in the original's creation order (the collider, then the door and label, then each floor followed by its sign, the second area, floor 200,
the glimpses), so the collision enumeration order, which decides ties, is the original's. The first area is built from `Firstfloor` (0, 49
or none), the second area (140..170) and floor 200 always. Sign texts are the plan's, drawn with the Pretext glyph list of D-138.
`DEVIATION(D-142)`: the original leaks a new door and label cube at every `CreateMap` (a restart); the port frees the old pair at a debug
restart (identical cubes in the same place change nothing, and the entity pool is finite).

**12. The Globals** are one `GameState` with the original's names and types. `MouseHit1` and `MouseHit2` (bits 16 and 32 of the
`DirList` code) are set only by the launcher's `Button()` in the original and are 0 here; nothing in solo reads `DirList` (it is
multiplayer's). `Brightness` is 80 (options.ini) and `InvertMouse` false until the settings exist (M6).

**13. The event files.** `update_floors.cpp` is the dispatcher; every event has a pair `events/act_<name>.{h,cpp}` with empty
`Act<Name>All` / `Act<Name>Player` and a state struct embedded in `GameState`; `FloorEnv` carries the locals of 2891-2903 and 4386-4394
(`StartX`, `EndX` as Ints); handlers get `GameContext`. The steps 5.3 and 5.4 touch only their own files (a proposed split is in
ARCHITECTURE). `UpdateEnemies`, `UpdateGlimpses` and `Kill` are empty stubs for 5.2.

**14. Pools** (all fixed): enemies 16, glimpse entries 93, objects 128, floors 256 slots (168 used), scene entities 1024 (at most about
435 live at the start), `DirList` 60. Allocation: none per tick; `StartRun` and the loaders allocate (string buffers of the lookups).

**15. Debug tools** (RUN mode, Select held; the player stands still): floor -1 / +1 (Up = up the stairs, Down = deeper) and -10 / +10 (Left = up, Right = deeper) (`TeleportToFloor`), restart, next seed preset,
next section, the debug lines (seed, section, tick, floor, ACT name and FloorTimer of the player's floor, position, stamina) on or off;
L + R + Triangle: the render test. All listed in `debug/render_test.h`.

**Owner's decisions of 2026-12-03 on D-142 (after the first console run; D-142 stays Proposed as a whole until the owner accepts it after the retest)**
- **Audio during the pause screen: silence, as built** (item 9). The deviation from the original, whose sounds keep playing, is the owner's
  choice; the `DEVIATION(D-142)` marker stays.
- **Stick dead zone and look speed are kept as built:** inner 0.12, outer 0.05 (item 5), and the right stick as `16 * s * |s|` counts per tick,
  216 degrees a second at sensitivity 0.75 (item 8). The movement press threshold of the console findings below is separate from the dead
  zone and is still only proposed.
- **The blur that builds up during the pause stays exactly as in the original for now** (the port copies it, item 9). The owner wants it
  improved after the port: it should not build up while paused. Recorded as post-port item 4 in `docs/TODO.md` and in plan §21 (lines
  `game.bb:887-934`, `891-892`, `1285-1302`); not built now.

**Console findings (first run on the Vita, 2026-12-03; the owner: "I like it a lot")**
- The debug floor jump went the wrong way: Select + Up now goes **up the stairs** (floor number -1) and Select + Down **deeper** (+1);
  Right is +10 (deeper) and Left -10 (up), which were already so. HUD text, docs and header comment name them the same.
- The player walked forward by itself: the press threshold above. Nothing else could hold forward: the D-pad bits (checked), the
  history `MoveForw` (rebuilt every tick from the keys, `player_loop.h` Movement) and the Select chord. One real gap was closed there:
  a D-pad direction held with Select, when Select is let go first, used to become a walking key until it was released; it now stays
  off until released (`ApplyChordMask`, `game_input.h`, tested).
- Diagnostics for the next run: with the debug lines on (Select + Triangle) a line `PAD L raw x,y dz x,y mag m  R raw x,y dz x,y
  moving 0|1`; in `boot.log` one `INPUT:` line at the start of every run and every 10 s: `INPUT: left raw=<x>,<y> right raw=<x>,<y>
  left_mag=<m> moving=<0|1>` (left_mag is the dead-zoned magnitude) and, at start, `INPUT: pad sampling mode ANALOG set, status=<n>`.
- The pad is set to analogue sampling before the first tick (`InitPad`, which now also does one blocking read so the first Peek sees real
  data), and a stick that was never read is centred (128), not 0 (raw 0 is full up-left, -1.0): `ReadPad` starts from 128 for all four.
  Not seen yet: whether this was the cause on the console. If `INPUT:` shows values near 128,128 at rest and `moving=0`, the
  threshold is enough; if it shows a rest value far off the centre, send the lines.

**What 5.1 is not (so the console test is read right):** no enemies, no death screen (a fall that kills sets `KillTimer`, the screen blurs and
the player is frozen until a debug restart), no floor events (every floor is a plain stairwell piece with its sign), the glimpse sprites stay
where they were made (they should vanish when seen), no intro pictures, no menu.

**Expected on the console:** `GAME: run ready ...`, `GAME: run start section=upper seed=<n> (MilliSecs) floors=168 glimpses=<n> ...`,
`GAME: acts ...` lines, `RENDER_TEST: stats mode=run ...` every second; a black screen for 70 ticks, then the light fades in over 80
(game.bb:870-885); the walk, sprint with the stamina fading out, the head bob, the fog breathing, the match going out now and then,
ambient sounds, the music of the section.

**Hardware result (2026-12-03, Vita Slim, owner):** the first run built, booted into the generated run and played well ("I like
it a lot"); it showed two findings (the debug floor jump went the wrong way; the player walked forward by itself from the
first frame). After the fixes above (floor jump direction, the movement press threshold 0.40, a never-read stick counted as
centred, the Select-chord D-pad latch, the `INPUT:` diagnostics) the owner verified the second run: no drift, everything as
intended. The owner's choices on items 5, 8 and 9 are recorded above; everything else is accepted as proposed. Not yet tested
on the console: anything of 5.2-5.4 (enemies, death and restart, floor events, intro and endings), whose call sites are stubs.

### D-143 Enemies, glimpses, death and restart (M5 step 5.2)
**Accepted by the owner on 2026-12-04** after the console test (result at the end of this entry). Proposed by the M5 step 5.2 worker on 2026-12-03. As proposed, before the console test: Not built and not run on a Vita. The C++ is syntax-checked with the host clang
against the Vita headers, the vitaGL sources and the SoLoud stubs, and its logic is proven on the host against the ORIGINAL text of the same
functions (`tests/test_hunt_loop.py`, `tests/hunt_twin.py`, the extended `tests/bb_interp.py`; what is and is not proven is in
[ARCHITECTURE.md](ARCHITECTURE.md#enemies-glimpses-death-and-restart-m5-step-52-d-143-accepted)). It applies D-012, D-015, D-104, D-105, D-116, D-123,
D-126, D-127, D-138 to D-142 and the layering rule: no vitaGL outside `engine/render` (only `resources.cpp` reads a `render::Mesh`), no SoLoud
outside `engine/audio`, no `<psp2/...>` in `game/`. The owner may change any item.

**1. Enemy handles.** `CurrEnemy`, `EnemyMental`, `EnemyRedmist`, `EnemyClothwander` .. `4` are int handles of a `HandlePool<Enemy, 16>`
(`game/entities.h`), -1 = Null. 5.1's `FixedList` shifted its indices when an element was erased, which would have broken every variable
that points into it. The pool keeps Blitz's semantics (read from `bbruntime/basic.cpp`): creation order, a deleted object skipped by `Each` but
still held by the variables that name it, equal to Null (`_bbObjCompare` compares `fields`), never handed out again while a variable can still
point at it (a handle is a serial number that is never reused), `Delete` of Null or of a dead object does nothing. `EnemyOf(s, h)` is
`If h <> Null`. The events must use `CreateEnemy(g, ...)`, `EnemyOf` and `DeleteEnemy` (docs in `game/enemies.h`).

**2. Pool size and failure.** 16 enemies, as 5.1 (the 16 animators of the scene, D-140 item 4). Counted from the original with
`tests/enemy_pool_report.py`: the events that never free their enemies (`CELL`, `CELL_2`, `TRICK1`, `TRICK2`, `BLUR`) leave at most 4 in the worst of
357 generated maps, the largest event makes 6 (`ENDING_2`), two more events can run at once: **about 12 alive at once, an estimate from the
source, not measured** (the global `CurrEnemy` can delete another event's enemy and orphan this one; three events delete every enemy). If the
pool or the animators are full `CreateEnemy` answers Null and logs `GAME: FAIL CreateEnemy ...`; the event then goes on with Null (it must
test `EnemyOf`). No fallback (D-015). If the owner sees that line, the pool and `kMaxSkinned` must grow together (snapshot size, D-140 item 4).

**3. `CreateEnemy` and the mesh.** The mesh is `gfx/npc/mental.b3d.h` with its skin model (found at start, `BuildGameResources`: a missing one fails
the run, no placeholder). Entities are made in the original's order, mesh, collider, sound emitter (the collision enumeration order decides ties).
The model also gets `SetModelGeometry` with the rest-pose box, so that `EntityInView(enemy\obj, camera)` in the events tests the box the PC game
tests (HANDOVER pitfall); the collider pivot is the only thing with a collision type (`hit_player`, radii 0.2 / 0.5).

**4. `UpdateEnemies` and `UpdateGlimpses` facts** (checked by the proof): `And` / `Or` do not short-circuit, so `Rand(0,15)` is drawn for **every
glimpse inside the floor window on every tick**, and `Rand(0,2)` for every glimpse that vanishes, whether or not it is visible; the only draw
in `UpdateEnemies` is the step sound's `Rand(0,3)`; the loops move the player's collider up and down by 1 for each enemy (1960-1961, 1989-1990) with
the engine's `MoveEntity`; the Ints `oldX`, `oldZ`, `playerlastx`, `playerlastz` hold rounded values (**ORIGINAL-BUG OB-017**, ported as is); the first
`Animate2` of a new enemy jumps (D-140 quirk, unchanged). No operand-order decision of the x86 model is involved (no site has two draws).

**5. The death screen is a state of the tick.** The original blocks the iteration inside `Kill` at KillTimer 241 in `While temp = False`
(`Cls`, `RenderWorld`, `UpdateBlur(1.00)`, the texts, `Flip`, `Delay 20`). Here `GameState::DeathScreen` is set at that point; `Run::Tick` then runs
one pass per 20 ms (50 per second, the first at once, like the pause screen) and nothing else; the pass that sees Start runs `RestartGame`
and the same tick goes on with the rest of the iteration, as the original returns from `Kill`. The frame of a pass is published inside `UpdateBlur`
(the main loop's convention, D-142 item 4). The text is drawn by `RunOverlay` from the state at the original's positions (5489-5504):
`YOU DIED` in Pretext, `prompt.restart` ("Press {start} to restart", D-138 item 11) and `prompt.quit`. The grey is `PauseTimer` after the pass
(one step ahead of the frame it belongs to; invisible). **DEVIATION:** `KeyDown(57)` (`End`) is the enter button and needs to have been up
once since the screen opened (the same rule as the pause screen's quit, D-142 item 9, because Cross is also interact); it sets `QUIT = False`, and
the host starts the next run (placeholder until the main menu, M6).

**6. `RestartGame`** is the original's list and nothing else (see ARCHITECTURE): it frees the floors, enemies, glimpses and objects, resets the listed
Globals, draws the new map and glimpses from the RNG that goes on (not reseeded, no extra `Rand`: proven by the RNG state after `CreateMap` and
`CreateGlimpses` and the digest of `FloorActions` / `FloorTimer`), places the player per section, `PlayerFloor`, `MoveEntity 0, 0.1, 0`,
`RotateEntity 0, -90, 0`, stops the music, voice and chase channels. The player ends 0.2 lower than at a first start (the original's pre-run
pivot at -1.3 against `ColliderDefaultY` -1.0). What it keeps, the port keeps. The debug restart of 5.1 (Select + Cross, `StartRun`) stays a
NEW run with a new seed and a full reset; the real restart is the death (Select + Start kills).
**DEVIATIONS (no visible effect):** the sound emitter pivot of every enemy is freed (the original leaks it: `FreeEntity` of `collider` and
`obj` only, in `RestartGame` and in every event), and the old door and label cubes are freed before `CreateMap` makes a new pair (D-142 item 11), because the
entity pool is finite; `MapString` is not accumulated across restarts (the original appends to it forever and nothing reads it in solo). Index 210 of
`FloorActions` is not reset by the original's loop (`0 To flooramount-1`) and not written by `CreateMap`: same result.

**7. `Kill`'s multiplayer branch.** `PlayState = GAME_SERVER` (5453-5478: the respawn with `Rnd(StartX, EndX)`, the `LinePick` whose result is
kept at `PickedY + 0.5`, the commented-out `ResetEntity`) is ported as `Kill<true>`, proven against the original text with `PlayState` set, and
never instantiated by the game (the solo run has `PlayState = GAME_SOLO`, D-104). The task asked for the respawn pick "as in the original"; it is not
in `RestartGame`, it is in this dead branch, and the HANDOVER note's `PickedY + 0.5` belongs to it. The owner may drop it (about 30 lines).

**8. `TeleportToFloor`** is the same function as 5.1's, now a template (`death_loop.h`) with a wrapper; the debug floor jump calls the wrapper, so it is the
real one, proven over 52 floors including 200.

**9. The proof method.** `tests/bb_interp.py` learned `For v.T = Each T`, `Delete` inside the loop, the deleted object equal to Null, a field of a
deleted object stopping the program, and the type of a field access taken from the field's declaration (`varnode.cpp:103-110`); five tests in
`tests/test_bb_interp.py`. `tests/hunt_twin.py` runs the original text of the functions over a model world; `tests/test_hunt_loop.py` runs the real C++ templates with a
recording host on the same scripts and compares the traces line by line: 12 tests, a few seconds. The comparison is not vacuous: a short-circuited
`Rand(0,2)` and a float `KillTimer/2` both fail it (done by hand once). The scripts are generated from seeds in the test; nothing is stored.

**10. Debug tools** (RUN mode, Select held; 5.1's chords are unchanged): Select + L the next enemy preset (mental 0.013, mental 0.035, mental
0.0, 173 0.0, 173 0.01, 173 0.035, eyekiller, clothwander, unknown, REMOVE ALL), Select + R spawns it 2.5 units ahead at the level of the feet (or
removes every enemy), Select + Start kills the player. **An enemy of the spawner kills the player on touch (Distance2 < 0.8 and KillTimer = 0 gives
KillTimer = 1), checked right after `UpdateFloors` / `UpdateGlimpses` where the events run: not original logic** (nothing in `UpdateEnemies` kills; the events do, e.g.
`game.bb:4896`), a debug aid so that the owner sees the kill before the events exist; it goes when 5.3 and 5.4 are in. The debug lines show the enemy count, the preset, `killtimer`, `restarts` and the first six
enemies (handle, position, distance, speed, animation time, turning, SEES, `*` for `CurrEnemy`).

**10b. Console findings (owner's first run, relayed by the maintainer).** The run was mostly fine: no `GAME: FAIL`, `entities=` after the restarts
340 + glimpses (no leak). (1) About half of the spawned enemies fell through the floor: the spawner placed the collider at `EntityY(collider) - 0.5`,
and the player's collider stands 0.724 above the floor, so the enemy's ellipsoid (y radius 0.5) started 0.276 inside it, where Blitz's sweep ignores the
plane (`collision.cpp:205`). Fixed in the debug spawner only (`CreateEnemy` and `UpdateEnemies` are the original's): a `LinePick` straight down from
`FloorY + 0.5` (`FloorY = -1-(PlayerFloor-1)*2`, game.bb:2893) over the spawn point, collider at `PickedY + 0.5 + 0.01` (CreateEnemy adds 0.2 itself), on a
miss `FloorY - 0.5` as the events use; the log line names the height used. (2) One simulation stall of about 2.8 s (`late_ticks=4 dropped_ticks=167` in
platform.log) is not explained: the code of the restart path has nothing that costs seconds (the entity allocation scans 1024 slots, `FloorStack::Find` is
linear over 168 floors, the sign layout is one glyph list per floor; no file read and no GPU wait on the simulation thread). Timing diagnostics were added so the
next run shows it: `GAME: restart #n took <ms> ms (free, CreateMap, glimpses, scene)` and `GAME: slow tick <ms> ms at tick <n> (state: alive|dying|death
screen|restart, enemies n)` for every tick over 50 ms (20 lines per run). Not changed: the three `EntityVisible` calls per enemy per tick are the original's
(each is a pick over all floors); caching them is a logic speed-up for the optimisation pass (D-126).

**11. Not done here (steps 5.3 and 5.4).** No event handler file was filled; `src/game/events/` is untouched. The enemy variables the events need
(`CurrEnemy`, `EnemyMental`, ..., `DO_ANIMATION`) and `CreateEnemy`, `DeleteEnemy`, `EnemyOf`, `CreateObject`, `TeleportToFloor` are ready.

**Expected on the console (boot.log):** the 5.1 lines (`GAME: run ready`, `GAME: run start ...`) and then, per action, `GAME: debug enemy preset: ...`,
`GAME: debug spawn <preset> at x y z (enemies n of 16)`, `GAME: debug: n enemies removed`, `GAME: debug kill ...`,
`GAME: restart #1 (RestartGame, game.bb:5348) section=upper floors=168 glimpses=<n> entities=<n> player_floor=<n> started=<0|1>` followed by a `GAME: acts ...`
line, and, only if something is wrong, `GAME: FAIL CreateEnemy ...`. `entities=` after a restart should equal the `entities=` of `GAME: run start`
(the owner's check; the port frees everything the restart replaces). Owner's test steps are in the pull request.

**Hardware result (2026-12-04, Vita Slim, owner):** merged untested on 2026-12-03 at the owner's request, then tested in the
combined build of steps 5.3 + 5.4 (PR 45): enemies spawn and chase, the kills, the death screen and restart in each section, fall
deaths, glimpses. The console findings were fixed before (the debug spawn height, the restart and slow-tick timing logs: restarts
take about 6 ms). The owner reported that everything passes and accepted D-143.

### D-145 The set pieces, the endings and the intro: events as proven templates, blocking loops as sequences (M5 step 5.4)
**Accepted by the owner on 2026-12-04** after the console test (result at the end of this entry). Proposed by the M5 step 5.4 worker on 2026-12-04. As proposed, before the console test: Not built and not run on a Vita. The C++ is syntax-checked with the host clang against the
Vita headers, the vitaGL sources and the SoLoud stubs, and its logic is proven on the host against the ORIGINAL text of the same code
(`tests/test_events_54.py`, `tests/events_twin_54.py`; what is and is not proven is in [ARCHITECTURE.md](ARCHITECTURE.md#set-pieces-endings-and-intro-m5-step-54-d-145-accepted)).
It applies D-012, D-015, D-104, D-105, D-106, D-116, D-123, D-126, D-127, D-137, D-138, D-140 to D-143 and the layering rule. The owner may change any item.

**1. The events are templates over a host, like 5.1 and 5.2.** `ELEVATOR_START` (game.bb:2906-3001), `ELEVATOR` (5230-5301), `173_2` (3390-3435, 4612-4672),
`BIGSTAIRSROOM` (3451-3500), `TRANSITION` (3590-3673), `ILLUSIONS` / `ILLUSIONS_2` (3674-3822), `ENDING` (3824-4081) and `ENDING_2` (4082-4375) are function
templates in `src/game/events/{elevator,room_events,ending}_loop.h`; `act_<name>.cpp` instantiates them with `EventHost` (`events/event_host.h`: the scene, the audio, the
RNG, the enemy and object helpers of 5.1 / 5.2). Every statement carries its `game.bb` line. `ELEVATOR_END` and `NOTHING` have no handler (rooms only, as the
original). The Rand order is the original's: the three-draw `TurnEntity` sites draw yaw, roll, pitch (PORTING_GUIDE 2b) and the proof compares every draw.

**2. The proof runs the WHOLE original `UpdateFloors`.** A Blitz variable's type is fixed by its first use in the function, so a copy of one Case would type `angle` wrongly
(`angle# =` at 3033 makes it a Float for every later `angle = ...`). The twin therefore interprets all of game.bb:2885-5339 (every event of it) with every `Global`, `Const`, `Dim`
and `Type` line of game.bb and the solo part of server.bb, and a test asserts the locals the interpreter gave the function (an undeclared name is silently a new local). The C++ side
links the real `update_floors.cpp` (with the other 36 handlers empty) so the resume hook of item 3 is under the proof as well.

**3. Blocking loops are sequences of passes.** Two loops of the original block inside `UpdateFloors`: the white-out of the first ending (`For j = 0 To 30 : Cls : UpdateWorld :
RenderWorld : Delay 20 : Next`, 4012-4017) and the credits of the second (`While QUIT ... Delay 16 ... Wend`, 4294-4357, until `FloorTimer` 9260). The handler starts the loop
(`ActEndingState::whiteout`, `ActEnding2State::credits`) and returns; `UpdateFloors` returns at once (`SequencePending`); `game::Run` runs the passes on the loop's clock and then calls
`UpdateFloors(g, resumeFloor)`, which goes on from the floor whose handler started the loop (the handler continues after the loop, `resume` set), over the floors after it and part
B, and the rest of the iteration follows (`Run::Impl::AfterFloors`). The original returns from the loop into the same iteration; so does the port. **The two hooks in the 5.1 core**
(named for the maintainer): `UpdateFloors(g, resumeFloor = -1)` (a skip of the floors before it, and an early return after a case that began a loop) and `Run::Impl::Tick`
(`AfterFloors` split out, the sequence and the intro checked at the top). Nothing else of the dispatcher changed.

**4. The clock of a loop (`game/sequence_clock.h`).** Units of 1/3 ms: a tick is 50, `Delay n` costs 3n, a `Flip` costs one vertical blank (50). The first pass runs at once; after a pass the
clock owes its cost. White-out: 31 passes of 20 ms = 37 ticks; credits: one pass per 16 ms (3761 passes, about 60 s), plus 16.7 ms for each pass that flips (the 120 passes of
`FloorTimer` 5500-5619 about 33 ms: about 3.9 s). **Chosen, not measured:** the original's iteration also took its render time and, on Windows, `Delay`'s timer granularity (15.6 ms) can double a
short Delay; the owner may change the constants. The white-out passes **publish no frame** (the original has no `Flip` in the loop, so its screen shows the last flipped frame: the screen
freezes for 0.62 s, then the white of the first frame after the loop); the credits' world passes publish (their `Flip`s show them).

**5. `UpdateBlur(camera)` of the credits (OB-006, OB-041).** Blitz entity handles are never 0, the port's ids start at 0, so `EntityHandle(e)` is `id + 1` (**DEVIATION**, keeps the
alpha >= 1 the original has). By the source the history copy is taken after `Cls`, so it is black; the host marks a `UpdateBlur` after a `Cls` as a black cover of that alpha
(`ScreenState::blackAlpha`, drawn by the run overlay): the credits' first 120 passes are black, not a frozen picture. **This reading of the source is not verified on a PC; the owner compares
at the end** (OB-041).

**6. The launcher's `area` / `sector` are the run's `section`.** `GameState::section` (set by `StartRun`) is what `TRANSITION` (3646, `sector = "Lower"`) and `ENDING` (4040, `area =
"The Second"`) write and what `RestartGame` reads (5402, 5410): a death after the transition restarts in the lower sector, after the first ending in the second area, as the original does.
The two `PutINIValue` lines (3647, 4041) call `PutProgress` (`game/progress.*`): kept in memory for the process and logged as `GAME: progress sector=Lower` / `GAME: progress area=The Second`;
nothing is written to a file (saving is M6).

**7. Textures.** The original leaks a `LoadTexture` per call. `EventHost::LoadTexture` returns one shared texture per file: `sign.jpg` (a file texture with the pack's flags, not the sign canvas),
`white.jpg`, `map\door.jpg`, and for `brickwall.jpg` a dedicated texture scaled 2 x 1 (game.bb:2910-2911, 2966-2967), so the 64 texture slots of the scene are not used up by restarts
(`GameResources::signButton`, `elevatorBrick`, two small additive hunks in `resources.*`).

**8. The done screen and the intro (game.bb:742-801).** A state machine (`intro_loop.h`, proven against the original text: the Delays 50, 30, 1500, 70, 80, 200, 30, the images, both sounds, OB-013)
driven by `Run::BeginIntro(playIntro)` right after `StartRun`: the done screen is always shown and waits for the enter button (an edge, after the button was up once: DEVIATION, as D-142 item 9); the
intro only if `playIntro` (the host's `skipintro` and the upper sector). Not wired to a menu (M6): the debug chord starts it. The pictures are the packs' (English from the set, Russian loaded from
`ru.pak` as the 2D test page does, `LoadLanguageTexture`); **the voice is the sound bank's, English until M6's language switch**, so Russian pictures with the English voice is what the chord shows.
The skip by a held Cross (plan 15.5) needs the settings of M6 and is not built. The match light (870-885) was ported in 5.1 (`IntroLight`) and is unchanged.

**9. The credits end the run.** `QUIT = False` at `FloorTimer` 9260 (4352): the iteration finishes, `Run::QuitRequested` is set and the host decides (debug host: a new run, as for the pause screen's quit; M6: the menu).

**10. Null enemies (the combined build of PR 45: ONE policy with D-144 item 1).** A field of a Null or deleted enemy stops the original; both steps skip that statement and log it once per place: 5.3's `Obj(s, h, handle, line)` calls `h.NullObject(line)`, 5.4's `Ctx::Need(handle, where)` calls `h.NullEnemy(where)`, and both hosts write `GAME: event touched a deleted enemy at <where> (the original stops there; the statement is skipped)` (a deleted enemy reads as Null in both: `s.enemies.Get(handle)` answers nullptr). Before the merge 5.4 wrote `GAME: FAIL <where>: an enemy variable is Null` (12 lines at most); that line is gone. The proof asserts it never
happens in its scenarios.

**11. Debug tools** (RUN mode, Select held; every chord is Select + L or R + a face button, none uses the D-pad): **+ L + Cross** the next event preset (ELEVATOR_START, ELEVATOR, ELEVATOR_END, 173_2,
BIGSTAIRSROOM, TRANSITION, ILLUSIONS, ILLUSIONS_2, ENDING, ENDING_2, NOTHING), **+ L + Circle** force it on the floor below the player (its FloorActions / FloorTimer and neighbours as CreateMap writes them, its
room replaced at the floor above as `Select FloorActions(i+1)` builds it, then `TeleportToFloor`; the fixed events use their own floors 50, 92 (+ 126), 127, 163), **+ L + Square** / **+ L + Triangle** jump to the first /
second ending, **+ R + Cross** the next milestone of the running event (sets its FloorTimer, e.g. 3799 for the white-out, 5499 for the credits), **+ R + Circle** the done screen and the intro, **+ R + Square** the
language of the pictures, **+ R + Triangle** skip the loop or intro that runs. To keep the chords apart: the face-button chords of 5.1 now act only without L / R, and the shoulder chords of 5.2 (Select + L preset,
Select + R spawn) act when the shoulder is **let go**, if nothing else was pressed while it was held (5.3's own chords, Select + R + Left / Right / Up, count as pressed, so they never also spawn). In the combined build 5.1's D-pad floor jumps act only without L or R (nothing uses Select + L + Up / Down, the owner's PSVShell overlay key); the final table is in `src/debug/render_test.h`. `FloorStack::RemoveFloor` leaves an empty slot (the glyph lists the scene points at never move).

**12. Not done here.** The two Vita prompts of the skip (M6), the Russian voice (M6), the options saving (M6), the removal of 5.2's debug touch kills (the events kill now: the maintainer may drop `DebugTouchKills`), the other events (5.3).

**Expected on the console (boot.log):** `GAME: run overlay pictures ok, Russian intro ok`; per chord `GAME: debug event preset: ...`, `GAME: debug force <EVENT> on floor <f> (FloorActions .., FloorTimer .., room .. at floor ..)`,
`GAME: debug advance <EVENT> on floor <f>: FloorTimer a -> b`; for a loop `GAME: sequence begins: white-out on floor 127 (the original's blocking loop of game.bb:4012-4017)` and `GAME: sequence over after 31 passes: ...`, the credits
`GAME: sequence begins: credits ...` and `GAME: the credits are over (QUIT = False, game.bb:4352)`; `GAME: intro begins: ...` / `GAME: intro over`; `GAME: progress sector=Lower (kept in memory, saving is M6)`; `GAME: progress area=The Second ...`; and only if
something is wrong `GAME: FAIL ...`. Owner's test steps are in the pull request.

**Console findings 2 (owner's run of the combined build, 2026-12-04; fixes in PR 45).**
(A) **The force tool respects area, floor and section.** The log showed ILLUSIONS on floor 2, ELEVATOR on floor 2, ENDING_2 in the first area. `EventFloorLegal` (`game/event_floors.cpp`, compared with CreateMap over 12,000 maps: 0 differences, every floor used) gives ELEVATOR and 173_2 floors 52..90, BIGSTAIRSROOM an even floor of 52..80, ILLUSIONS / ILLUSIONS_2 the floors 149, 151, 157, 159, 161, the fixed events their own floors. A second-area event is forced only in the second section and a first-area event only outside it; otherwise `GAME: debug force NAME refused: why`. A first-area event above floor 50 sets the section to Lower, as the transition does (3646). A step-5.4 event still running on another floor is ended first (`ACT_173_2 3394` in the log: the force reset the enemy variables that floor's event still read; in normal play CreateMap's floors keep it from happening, and 173_2 deletes its enemy when the player passes it).
(B) **ILLUSIONS slow ticks.** `tests/pick_cost_54.py` (host, real rooms): the four wanderers of the log's case fell through the first-area room (no ground at their second-area coordinates) and the line to the camera crossed more floors every tick (9 candidate floors and 1,700 triangles per call at 52 below, 92 us on the host; the console's 4.1 ms per call is 13 floors: the ratio host to Vita of about 40 follows from that line, an ESTIMATE). In the right case (second area, the floors above) a call costs 3 to 5 us on the host before the speed-up and 3 us after it (about 1.5 ms per tick estimated for 12 calls, 2.3 ms before). The exact rejection of D-139 (above) halves the triangle tests.
(C) **The fall through the elevator's floor was the floor window, not the original.** The ride's end puts the collider at y = -251.3 by a sweep from -250.8 (`EntityType` resets it): it lands at the rest height (-251.276, surface -252.0) when the floor under it collides. The floor of that room (125) was hidden by the window of floor 92 for the first ticks, so the collider fell 2 cm through the void and started inside the floor, which Blitz's sweep ignores (collision.cpp:205): it fell on and died of the fall (host, real rooms: it lands with the floor shown and falls with it hidden). `FloorStack::Follow` now shows the window around the collider's floor before every UpdateWorld, and the snapshot uses the collider's floor, not the one computed at the start of the tick. Affects every teleport (TeleportToFloor at 2020 of ENDING_2 too). Not run on a Vita.
(D) **ENDING (first).** At 260 (3891) the original creates EnemyMental (0.008) and EnemyRedmist (the 173, speed 0, 0.1 when it is within 3.0 of the player, or out of view and on his level, with the player at x < 8); from 300 to 3800 either within 0.8 kills (4063-4077). A player survives by keeping the 173 in view and pressing the buttons; after button 5 (3500) it can still kill until 3800. So the kills are the original's. The milestones are now: 260 the monsters appear, 3500 button 5 pressed, 3799 the tick before the white-out, 4979, 5019; the two after 260 make sure the monsters exist and the player cannot be killed until the event ends (debug only).
(E) **ENDING_2.** Forced in the first area it was not the original's state (A). The original's chain after the escape is automatic: 300 at the door (0, FloorY-4, 14) starts 1000, which counts to 2020 by itself, then TeleportToFloor(200), the walk 2920..5500, the credits. The milestones now are 260 (both buttons), the escape (the player put at the door, the handler's own test fires), 2019, 2919 and 5499 (credits), each through the steps the original needs (monsters deleted by the escape, the teleport run, the walk's monsters made); the player cannot be killed during them.

**Hardware result (2026-12-04, Vita Slim, owner):** tested in the combined build of steps 5.3 + 5.4 (PR 45, head `bd49443`) after
two rounds of console findings: the debug force tool now follows CreateMap's floors, parity and section; the floor window shows
the floors around the collider before every `UpdateWorld` (the elevator fall-through was ours); the exact pick rejection in
`MeshCollider::Collide` (identical results, D-139) keeps ILLUSIONS cheap; the ending milestones land where the original's sequence
does. The owner verified every set piece, both endings with the white-out and the credits, and the intro, and accepted D-145.

### D-144 The small floor events (M5 step 5.3)
**Accepted by the owner on 2026-12-04** after the console tests (result at the end of this entry). Proposed by the M5 step 5.3 worker on 2026-12-04. As proposed, before the console test: Not built and not run on a Vita. The C++ is syntax-checked with the host clang against the Vita headers, the
vitaGL sources and the SoLoud stubs, and its logic is proven on the host against the ORIGINAL text of `UpdateFloors` (`tests/test_events_53.py`, `tests/events_twin_53.py`,
`tests/events_harness_53.py`; what is and is not proven is in [ARCHITECTURE.md](ARCHITECTURE.md#the-small-floor-events-m5-step-53-d-144-accepted)). It applies D-012, D-015, D-105, D-106, D-123, D-126,
D-127, D-128, D-135 to D-143 and the layering rule. The owner may change any item.

**1. A Null or deleted enemy is skipped, logged once.** Several events write the same globals (`CurrEnemy`, `EnemyRedmist`, ...), so a handler can read a field of an enemy that another event deleted
or replaced; Blitz stops the program there. The port skips that statement and goes on (`Obj`, `event_common.h`), and `small_events_host.cpp` writes `GAME: event touched a deleted enemy at
game.bb:<line> (the original stops there; the statement is skipped)` once per source line. A full enemy pool (`CreateEnemy` answers -1, D-143 item 2) ends in the same place. Not a fallback: nothing
replaces the missing enemy. If the owner sees the line, that is a path where the PC game would have crashed; send the line. In the proof both sides stop on the same statement (354 of 1,584 injected states,
14 of 24 mixed maps).

**2. One implementation, proven.** Every event is a template over the state and a host in its header (`Act<Name>AllT`, `Act<Name>PlayerT`); the `.cpp` instantiates it with `SmallEventsHost`; the proof instantiates it with a
recording host and compares the trace with the interpreter running the original text. The 38 files of step 5.1 are the only places of the events; `update_floors.cpp`, `floor_env.*`, `event_state.h` are untouched. Shared
files changed by small additive hunks: `CMakeLists.txt` (two sources), `resources.{h,cpp}` (item 5), `run.{h,cpp}`, `run_hud.h`, `run_overlay.cpp`, `debug/render_test.{h,cpp}` (item 8).

**3. Facts the interpreter settled** (corrections or confirmations of the docs): the draws of `TranslateEntity(collider, Rnd(-0.005,0.005) x3)` (4456, 4997) go y, z, x like the nine `TurnEntity` sites (PORTING_GUIDE 2b); `Abs(...) < 0.05 And Rand(300) = 1`
(CELL 4750, CELL_2 4793) draws `Rand(300)` on every tick the enemy exists (no short circuit); `r = FloorTimer(PlayerFloor)/10.0` (LOCK 4848) is an Int, so `r` is rounded to nearest even; `StartX` / `EndX` are the Ints of OB-015, which moves
every position written with them half a unit out; `Mod 150 < Rand(50)` (STEPS 4546) draws `Rand(50)` = `Rand(50,1)` every tick the player is within 6 of the end.

**4. Original bugs.** Logged and ported as they are (D-127): **OB-020** (`ACT_MENTAL_TRAP` 3077: a chained comparison that is always true, so the scare sound has no distance test) and **OB-021** (`ACT_WAIT` part A: two increments index the timer by
`PlayerFloor`, not `i`). Marked at their sites: OB-014 (the three plain `PlaySound` of 3D sounds in `ACT_LOCK`, 4863-4872), OB-015 (the Int `StartX` / `EndX`), OB-017 (the Int `playerlastx` / `playerlastz` of `ACT_ATTENTION`, `ACT_MENTAL_TRAP`, `ACT_WAIT`). OB-012
(`EntityInView` with the 4:3 logic frustum) applies to `ACT_BROKENROOM`, `ACT_MAZE`, `ACT_BEHIND`, `ACT_173`.

**5. Three loads.** `LoadAnimMesh("GFX\map\spider.x")` (`ACT_SPIDER`, no animator, D-140), `LoadMesh("GFX\map\radio.x")` (`ACT_BROKENROOM`, with its collider for `EntityType Radio, hit_map`) and
`brick = LoadTexture("GFX\brickwall.jpg") : ScaleTexture brick,2.5,2` (`ACT_WAIT`) use pack entries made at load: `GameResources::spiderMesh`, `radioMesh` / `radioGeometry`, `brickwallWait`
(the scaled texture is made once; the original makes a new one per run of the event, the picture is the same). A missing entry fails the run start like the other resources (D-015: no placeholder). Doors,
walls and buttons are `CreateObject()` (128 slots, 5.1), the enemies `CreateEnemy` (D-143).

**6. Entity Globals nobody set.** `spider`, `Radio`, `door`, `wall` are `kNoEntity` (-1) in `GameState`, Blitz's 0 in the original; the scene ignores both. Only an event entered at a state it cannot have in play reads them (the proof's injected states).

**7. `UpdateBlur(0.95)` in `ACT_LIGHT` (3126)** is called where the original calls it, inside `UpdateFloors`, before the loop's own `UpdateBlur` of the same tick; the engine's `Scene::UpdateBlur` keeps the last power and counts the calls, so the later call decides the frame. If
the owner sees a difference from the PC game around the light that goes out (floor timer 100-340), this is the place to look.

**8. Debug tools** (RUN mode, Select held): **Select + R + Left / Right** choose the event, **Select + R + Up** forces it on the floor below and goes there (`event_debug.cpp`: FloorActions / FloorTimer of PlayerFloor + 2 (+ 3 for the parity CreateMap gives the event, and only in its area) as `CreateMap` writes them, the room of PlayerFloor + 1 as `CreateMap` picks it for that event, the
landing floor's own event cleared, `TeleportToFloor(PlayerFloor + 1)`; the floors are rebuilt, as a restart does, when the room changes). **A change to 5.2's chord:** with R held the D-pad does not jump floors and R alone (the enemy spawn) acts when R is let go
unless a D-pad key was pressed while it was held. The spawner's touch kill (`Run::Impl::DebugTouchKills`, D-143 item 10) is not removed: step 5.4's events are not in yet. Events with no fixed room (RADIO2..4, SPIDER, RANDOM_SOUND, FLASH, TURNAROUND, STEPS, BREATH, ROAR, PROCEED) keep the floor's own. Timers are 1
(CreateMap uses `Rand(150)` for RADIO2 / RADIO3 and `Rand(1,3)` for FLASH). `LIGHT` takes `Map2` (CreateMap draws Map2, Map4 or Map13).

**9. Not done here.** The Cases of step 5.4 (ELEVATOR_START, ELEVATOR, 173_2, BIGSTAIRSROOM, TRANSITION, ILLUSIONS, ILLUSIONS_2, ENDING, ENDING_2), `ACT_DARKNESS` (multiplayer, never assigned). Nothing of the 38 events is left out: every part A and part B of the list is ported.

**Console findings of 2026-12-04 (owner's run of 37 of the 38 events; fixes in the same pull request).** (a) The debug force respects CreateMap's parity and area: SPIDER, UNKNOWN, BROKENROOM, GORIGHT, BLUR and HALLWAYTRAP only on even floors, TRICK3 only on odd, HALLWAYTRAP and TRICK3 only in the second area (refused with a log line otherwise); the table is checked against 240 generated maps. (b) The chords moved to Select + R + Left / Right / Up (Select + L + D-pad is PSVShell's); 5.2's L chord is as it was, and R alone (the spawn) acts when R is let go unless a D-pad key was pressed. (c) `GAME: slow tick` now carries the picks of the tick (EntityVisible and LinePick calls, their time, box tests, candidates). (d) Host measurements with the real rooms (`tests/pick_cost_53.py`, host numbers, Vita not measured): an eyekiller on the wrong parity has no ground under it (it falls forever) but costs 5 us per EntityVisible and 1.5 us per UpdateWorld on the host, so the picks and the sweep do not explain the 51-57 ms ticks; every enemy a Case creates at a fixed position has ground under it on CreateMap's parity. (e) TRICK1 / TRICK2 can fire in the original on both parities but only within 0.11 of the spot: OB-022. TRICK3 is reachable (tolerance 0.45) in the second area. (f) The two `GAME: event touched a deleted enemy` lines (3521 WAIT, 4525 UNKNOWN) came from forced events overwriting the shared `CurrEnemy`; the skip carries `DEVIATION(D-144)`. (g) BLUR's `EmitSound` is called once per 26.6 s in normal play (host model `tests/test_blur_audio_53.py` over step 4.3's channel twin: a channel started in tick n reads playing in tick n+1); every-tick plays only follow from a failed voice, a full ring or a dead enemy. `GAME: slow tick audio:` logs the plays, refusals, failed voices, voices and ring high-water of the slow tick. Logic unchanged.

**Expected on the console (boot.log):** the 5.1 / 5.2 lines, and per chord `GAME: debug event to force: <NAME> (<n> of 38)`, `GAME: debug force <NAME>: <ACT>(<id>) FloorTimer(<f>) = <t>, room of floor <f-1> <old> -> <new> (floors rebuilt | same room), teleport to floor <f-1> (<ms> ms)`,
`GAME: debug force <NAME> refused: ...` where there is no floor below; and only if something is wrong `GAME: event touched a deleted enemy at game.bb:<line> ...`, `GAME: FAIL gfx/map/spider.x.h ...`.

**Hardware result (2026-12-04, Vita Slim, owner):** 37 of the 38 events tested on the console (TRAP is never assigned by
CreateMap), then retested in the combined build of steps 5.3 + 5.4 (PR 45) after the console findings (the debug force follows
the event's parity and area, the chords moved off PSVShell's Select + L + Up/Down, OB-022 for TRICK1/2's trigger): everything
passes. The owner accepted D-144.

### D-146 Developer tools stay in the game, hidden behind a debug menu (owner, 2026-12-04)
**Accepted by the owner on 2026-12-04** (decided and accepted at once; built in M6).
1. **Keep every development and debug tool in the shipped game**, nothing stripped at release: the run's debug tools of M5
   (floor jump, seed, section, enemy spawner, event force and milestones for every event, endings, intro), the render test,
   WALK mode, the sign view, the 2D page, the sound page, and the GPU-skinning view that places every enemy model with each of
   its textures (the M4 step 4.2 animation view). This replaces the earlier plan to remove the debug tools at release
   (plan §22 note, D-142 item 15).
2. **Fix the skinning view**: it placed models inside the walls. Place each model on the floor surface (pick down, as the
   M5 step 5.2 spawner does) and clear of walls.
3. **Restore noclip**: a free-flying camera mode inside the real run (no collision, no gravity), toggled from the debug menu.
4. **A debug menu** replaces the current chord system and the always-on debug text: one screen to switch overlays on and
   off (the HUD lines, stats, pick and audio counters, input values) and to pick the tool or mode needed (noclip, floor
   jump, event force, enemy spawner, the test views). It must be more convenient than the current Select chords.
5. **Hidden by default.** A normal player sees nothing of it. A **four-button combination held together** enables debug
   mode (and opens the menu); a **two-button combination** disables it again and hides everything. The exact buttons are
   chosen in M6 and shown to the owner; they must not collide with the game's controls (D-105), the system (PS button,
   PSVShell's Select + L + Up/Down and similar overlays) or each other. Debug state is not saved by default (a fresh launch
   starts hidden), unless the owner decides otherwise in M6.
6. **No effect on the game when hidden**: no debug drawing, no extra logging beyond the normal boot and error lines, and the
   game logic untouched (D-126); the tools only act when debug mode is on.

## Proposed

None at the moment (2026-12-04).

## Open — owner decides

None at the moment (2026-12-03).
