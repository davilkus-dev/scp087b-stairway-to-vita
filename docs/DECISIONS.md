# Decisions

Status values: **Accepted** (in force), **Proposed** (recommended, owner has not confirmed),
**Open** (owner to decide; do not implement a choice). Agents may add Proposed entries and
options; only the owner moves an entry to Accepted.

When code deliberately differs from the original game, it references an entry here with
`// DEVIATION(D-xxx): …`.

## Accepted

### D-001 Package identity
Title ID `DAVG00087`, owner UUID in `cmake/Game.cmake`, app name "SCP-087-B Extended Edition",
version `00.01` until the first public release. Never change the Title ID or owner UUID for
updates (the deploy tool's ownership check depends on them).

### D-002 Toolchain and build
VitaSDK (GCC, `arm-vita-eabi`), CMake ≥ 3.21 with presets, Ninja, C++17 (C11 for C files),
WSL2 Ubuntu as the development host. Build only through `./build.sh` / presets. No new
toolchain, no global replacement of SDK packages without asking.
The VitaSDK CMake macros were checked against vita-toolchain `ae84811` (2026-11-23):
`vita_create_vpk` passes the param.sfo name as one argument (spaces OK), but every `FILE`
path goes through a flag string, so packaged paths must not contain spaces.

### D-003 Deployment
VitaShell USB mode (SD2Vita as `ux0`) via `tools/deploy.py`, with ownership checks and
transactional replacement. No FTP, no kernel plugins. See [DEPLOYMENT.md](DEPLOYMENT.md).

### D-004 Starting point: black canvas
`src/main.cpp` shows a black 960×544 framebuffer through `sceDisplaySetFrameBuf` and links no
renderer or audio library. This is a placeholder until D-101/D-102 are decided.

### D-005 Reference material and authority
`reference/` is read-only. Behaviour authority: original `.bb` source > Blitz3D engine source >
web port (hints only). See [reference/README.md](../reference/README.md).

## Proposed

### D-010 Fixed 60 Hz simulation
The original advances all game state once per loop at 60 loops/s (`CreateTimer(60)`), with no
delta time. Proposal: fixed 60 Hz tick; never scale per-tick constants. Rendering may skip
frames under load but the simulation does not slow down (unlike the original, which did).

### D-011 Behaviour fidelity over code fidelity
Reproduce what the player sees and hears, including gameplay-relevant quirks of the original
(RNG call order, float rounding, collision response). Restructure the code freely.

### D-012 Blitz-compatible engine layer
Port onto a thin layer that mirrors the Blitz3D concepts the game uses (entities with
parent/child transforms, camera with fog, ellipsoid-vs-mesh sliding collisions, 3D sound
emitters, Blitz RNG, 2D text/images) so `game.bb` logic translates almost line by line.
See [ARCHITECTURE.md](ARCHITECTURE.md). Alternative: rewrite gameplay directly against the
renderer — faster code, much harder to verify against the original.

### D-013 Offline asset conversion
Convert original media on the PC at build time into Vita-friendly formats (pre-baked meshes,
GPU textures, normalised lowercase paths without spaces) instead of parsing `.x`/`.jpg` on the
console. Formats depend on D-101/D-102. See [ASSETS.md](ASSETS.md).

### D-014 Settings storage
`options.ini` equivalents live in `ux0:data/DAVG00087/` (never in `app0:` or `ux0:app/`).

## Open — owner decides

### D-101 Renderer
| Option | For | Against |
|---|---|---|
| **vitaGL** (`reference/vita/vitaGL`) | OpenGL-style API incl. fixed-function emulation: fog, ambient light, blending and EntityFX-like states map closely to Blitz3D (DX7 fixed function). Fastest route to a faithful image. | Requires `libshacccg.suprx` extracted on every console (vitaGL README). Library-managed memory/GC; tuning via many build flags; splash screen unless `NO_SPLASHSCREEN=1`. |
| **Native GXM** (`reference/vita/gxmfun`, `libvita2d` for setup patterns) | Full control of memory, command buffers and shaders; no runtime dependency if shaders are precompiled. | Much more code. Shaders must be precompiled `.gxp` (Sony `psp2cgc`, not part of VitaSDK) or compiled at runtime with vitaShaRK, which needs `libshacccg.suprx` too. Fog/lighting/blend states written by hand. |

Facts to weigh: the original uses only fixed-function features (vertex/ambient light, linear
fog, alpha/multiply blending, sprites, one skinned mesh, a feedback blur). The scene is small
(a few rooms near the player, far plane 10 units).

### D-102 Audio
Needs: Ogg Vorbis decoding (112 files, some long music to stream), 2D and 3D positional
sounds attached to entities, per-channel volume / playing / stop, a listener on the camera.
Candidates: SoLoud (`reference/vita/samples/soloud`), OpenAL Soft, SDL2/SDL3 audio + a Vorbis
decoder, or `sceAudioOut` with a small mixer + stb_vorbis/libvorbis. Check availability in the
installed VitaSDK packages (`vdpm`) before choosing.

### D-103 Text rendering
Original draws TTF text (`Pretext.TTF`, missing `Courier.ttf` → default font). Options: runtime
TTF rasteriser (FreeType / stb_truetype) or pre-baked bitmap fonts from the asset pipeline.
Depends on D-101.

### D-104 Scope
Multiplayer (`server.bb`), Windows launcher (area/sector/brightness selection), auto-updater,
and debug features. Proposal: single-player only at first; replace the launcher with a
Vita-native start menu offering the same Area/Sector choices.

### D-105 Controls
Proposed mapping in [PORTING_GUIDE.md §8](PORTING_GUIDE.md#8-input-mapping-proposal--confirm-in-decisionsmd-before-implementing).

### D-106 Russian version
The Russian build differs only in 35 media files (voice, intro/launcher/sign textures); game
text is English in both. Options: separate RU build, or one build with a language setting and
both media sets.

### D-107 Asset formats
Mesh, texture and audio formats on the console. Depends on D-101/D-102.

### D-108 Performance targets
Target frame rate (60 vs 30 render with 60 Hz tick), CPU clock policy (default vs
`scePowerSetArmClockFrequency(444)`), resolution (native 960×544 vs lower render target).
Measure on hardware first; record measurements here.
