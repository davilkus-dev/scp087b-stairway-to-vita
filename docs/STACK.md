# Technology stack

**Status: approved by the owner (2026-12-01).** One library or approach per area. **No
fallbacks**: no second backend, no runtime switch between implementations, no "if this fails
try that" code paths. If a choice turns out wrong, it is replaced through a new decision in
[DECISIONS.md](DECISIONS.md), not by adding an alternative next to it.

The runtime is written so it can later carry **SCP – Containment Breach** (also Blitz3D), the
long-term target. SCP-087-B is the first game on it.

## Summary

| Area | Choice | Source |
|---|---|---|
| Platform | PS Vita only (no PC build) | — |
| Toolchain / build | VitaSDK GCC, CMake ≥ 3.21 presets, Ninja, `build.sh` | D-002 |
| Language | C++17 (C11 only for third-party C) | D-002 |
| Graphics | **vitaGL** | D-101 |
| Audio (mixing, 3D, decoding, streaming) | **SoLoud** | D-102 |
| System services | Direct Vita APIs (`<psp2/...>`) | D-109 |
| Text | Bitmap fonts baked from TTF by an offline tool | D-103 |
| Textures | DXT1 (opaque) / DXT5 (alpha), converted offline | D-107 |
| Meshes / animation | Own binary format, converted offline | D-107 |
| Engine behaviour | Ported from Blitz3D source (collisions, animation, math, RNG) | D-012 |
| Settings / saves | System save data API (saved-data manager, backups); logs in `ux0:data/DAVG00087/` | D-014, D-114, D-148 |
| Testing | Vita3K emulator day to day, hardware for acceptance | D-111 |
| Deployment | VitaShell USB (`deploy.sh`), or install the VPK in Vita3K | D-003, D-111 |

## Graphics — vitaGL

- vitaGL (OpenGL-style API over GXM), **built by us** from a pinned commit with
  `NO_DEBUG=1 NO_SPLASHSCREEN=1` (plus `HAVE_ACCURATE_MSAA=1` for multisampled render-to-texture;
  the build currently also sets `HAVE_SHARK_LOG=1`, see D-101). Reference copy: `reference/vita/vitaGL/`.
- Why: Blitz3D renders with Direct3D 7 fixed-function features (vertex and ambient light,
  linear fog, alpha/multiply/add blending, sprites, one skinned mesh, a feedback blur). vitaGL
  maps these directly; SCP – Containment Breach adds lightmaps and particles, also covered.
- How we use it:
  - One renderer module inside the engine owns all vitaGL calls; game code never calls GL.
  - Static geometry in persistent vertex/index buffers (VBO/IBO); no immediate mode
    (`glBegin`) in the frame loop.
  - A small fixed set of our own shaders (vertex-lit + fog, lightmapped + fog, sprite/2D,
    blur), **precompiled**: baked on the developer's console by `tools/shader_baker/` and loaded
    with `glProgramBinary`. No `glCompileShader` and no fixed-function emulation (`glBegin`,
    built-in lighting/fog/texenv) in shipped code: both trigger runtime compilation.
  - Render at 960×544; draw only rooms near the player (far plane is 10 units in 087-B).
- Build: **no vitaGL splash screen.** The splash is compiled in unless vitaGL is built with
  `NO_SPLASHSCREEN=1` (there is no runtime switch), and the VitaSDK package is prebuilt with
  `NO_DEBUG=1` only. So vitaGL is added as a git submodule pinned to one commit and built by our
  CMake into `build/` with `NO_DEBUG=1 NO_SPLASHSCREEN=1`; the package is not linked. The game's
  own boot image (docs/TODO.md) replaces the splash. Set up when vitaGL is first linked.
- Link libraries (from the official vitaGL samples, `third_party/vitaGL/samples/camera/Makefile` in the pinned submodule):
  `vitaGL stdc++ SceLibKernel_stub SceAppMgr_stub SceAppUtil_stub mathneon c
  SceCommonDialog_stub m SceGxm_stub SceDisplay_stub SceSysmodule_stub vitashark
  SceShaccCg_stub SceKernelDmacMgr_stub SceCtrl_stub toloader SceShaccCgExt taihen_stub`.
- **One project-local import** (D-172): `sceGxmTextureSetAnisoMode` (NID `0xE719CBD4`) is a libSceGxm export that VitaSDK's `libSceGxm_stub.a` lacks. `cmake/gxm_aniso_imports.yml` + `cmake/GxmAnisoImport.cmake` build a one-function stub archive with the pinned VitaSDK's own `vita-libs-gen` (nothing installed into the global SDK, no package, no download) and `game.elf` links it as `gxm_aniso_import`.
- **No `libshacccg.suprx` for players.** Because all shaders are precompiled, players do not need
  the runtime shader compiler. Only the developer needs it, to run `tools/shader_baker/`.

## Audio — SoLoud

- VitaSDK package `soloud` (built with `--with-vita-homebrew-only`: native Vita audio backend,
  `soloud_vita_homebrew.cpp`). Official sample: `reference/vita/samples/soloud/`. Links with
  `soloud` and `SceAudio_stub`.
- Why SoLoud and not OpenAL Soft: one library covers mixing, 3D positioning, Ogg Vorbis
  decoding (built-in stb_vorbis) and streaming (`WavStream`), with an official VitaSDK sample.
  The packaged OpenAL Soft is 1.19.1 (2018) plus an out-of-tree Vita patch and would still need
  a separate Vorbis decoder and our own streaming.
- Mapping of the Blitz/FMOD 3 features the game uses (as built in M4 step 4.3, D-141 accepted, passed on the Vita):

| Blitz3D | SoLoud / engine |
|---|---|
| `LoadSound(f)` | entry `<path>.2d` of the packs; `pcm` entries are our own int16 `AudioSource`, Ogg entries `SoLoud::WavStream::loadMem` (compressed in RAM) |
| `Load3DSound(f)` (FMOD forces mono, `gxruntime/gxaudio.cpp:217`) | entry `<path>.3d`; positioned by the engine's own model (`engine/audio/model3d.h`: inverse-distance gain, constant-power pan); a stereo Ogg is averaged to mono while it plays |
| Long music | `WavStream` from memory, `LoopSound` loops it as in the original |
| `PlaySound` → channel | `play` (created paused, gains set, released) → voice; the game gets an engine channel handle, never a SoLoud handle |
| `EmitSound snd, entity` | `play` with gains computed from the entity position and the listener (SoLoud's `play3d` is not used); position refreshed once per `RenderWorld` |
| `CreateListener(camera)` (rolloff 1, doppler 1, distance 1) | the listener pose is sent once per `RenderWorld`; rolloff and distance feed the engine's model, doppler is ignored (D-141 A5) |
| `ChannelVolume ch, v` | `setVolume(voice, v x distance gain)`; `v x 255.0f` is truncated as FMOD's int parameter |
| `ChannelPlaying(ch)` | the simulation thread's channel table and the mirror the audio thread writes (never SoLoud's `isValidVoiceHandle` from the simulation thread) |
| `StopChannel ch` | `stop(voice)` |

- The engine sound API mirrors the Blitz calls above; game code never includes SoLoud headers.
- The active-voice limit is raised with `setMaxActiveVoiceCount` to 32 plus the engine's silent keep-alive voice (ambient,
  steps, events, music); the sound page shows the count; measure on hardware.
- Original Ogg files can be loaded as they are. Re-encoding is only done if measurements demand
  it (D-107).

### Notes for the future SCP – Containment Breach port

Measured on the CB source (https://github.com/Regalis11/scpcb, commit `edb8fe0`, 2018-09-01:
~52k lines of Blitz, 893 Ogg files, 110 MiB). Conclusion: SoLoud covers everything CB does; the
risks are memory, CPU and load stutter, which no other library would remove.

**How CB uses audio.** No 3D audio at all: the listener is commented out (`Main.bb:7883`), and
there is no `Load3DSound` or `EmitSound`. "Positional" sounds are plain 2D sounds with volume
and pan computed by CB (`PlaySound2`/`LoopSound2`/`UpdateSoundOrigin`, `Main.bb:8923–9330`):
`volume * (1 - distance/range)` and pan `Sin(-DeltaYaw(cam, entity))`. Music and some long
sounds bypass Blitz and call FMOD directly through `fmod.decls` (`StreamSound_Strict` and
friends in `StrictLoads.bb`).

| CB needs (≈ call sites) | SoLoud |
|---|---|
| Play with volume + pan (`PlaySound2` 181, `LoopSound2` 50, `UpdateSoundOrigin` 23) | `play(snd, volume, pan)`, `setVolume`, `setPan` |
| `ChannelPlaying` 133, `StopChannel` 60, `PauseChannel`/`ResumeChannel` | `isValidVoiceHandle`, `stop`, `setPause` |
| `ChannelPitch` with an absolute rate in Hz (2; values 20000–30000) | `setSamplerate(handle, hz)` (not relative speed) |
| FMOD streams: music, intercom, SCP-096, SCP-079 speech, ending siren; up to ~4 at once | `WavStream` + `setLooping`, volume, pan, pause |
| 64 channels (`FSOUND_Init(44100, 64, 0)` in `FMod.bb`) | `setMaxActiveVoiceCount(64)` (SoLoud default is 16) |

**Risks and how to handle them (all within SoLoud, D-015):**

1. **Memory.** SoLoud keeps loaded sounds decoded as 32-bit float (`float *mData`,
   `soloud_wav.h`). All CB audio decoded would be ~2.4 GiB (float) / ~1.2 GiB (16-bit), against
   512 MiB of RAM. Largest groups as float: Music ~630 MiB (already streamed), Room ~560 MiB,
   SCP ~480 MiB. CB already loads sound effects on first play and frees them 5 s after they stop
   ("sfx release", on by default), so the per-zone working set is what must be measured.
   - Asset pipeline: 761 of 893 files are stereo although CB pans them itself → convert sounds
     that are only played through the panning functions to mono. Resample the 96/48 kHz files
     to 44.1 kHz (the Vita backend outputs 44.1 kHz stereo).
   - Stream every long sound (music, radio chatter, long ambiences) with `WavStream`.
   - Only if measurements still require it: a small custom SoLoud `AudioSource` that keeps
     samples as 16-bit (halves memory again). This extends SoLoud; it is not a second library.
2. **CPU.** SoLoud's SIMD mixing path is x86-only (`SOLOUD_SSE_INTRINSICS`), so on the Vita
   it mixes with scalar code. 64 voices plus up to ~4 Vorbis streams on a Cortex-A9 at
   333–444 MHz must be benchmarked on hardware before CB content is built on it.
3. **Load stutter.** CB loads a sound on its first play during gameplay (`PlaySound_Strict`).
   Decoding Ogg at that moment would hitch on the Vita: load each zone's sounds during
   room/zone loading or on a loader thread instead.
4. **Semantics to verify by ear:** pan law (CB passes −1…1 to FMOD 3's pan; SoLoud's `setPan`
   law may differ) and absolute-Hz pitch.

## System services — direct Vita APIs (D-109)

`platform/` wraps only what the game needs: controls (`SceCtrl`), power/clock (`ScePower`),
time, file paths (`app0:` read-only, `ux0:data/DAVG00087/` writable), logging. No SDL.

## Content pipeline (offline, in WSL)

Python tools under `tools/`, reading `reference/original/` and writing converted files into the
build directory, run by `build.sh` with an input-hash cache (D-121). Host dependencies: Python
standard library, Pillow (image decoding, glyph rasterising) and `ffmpeg` (decoding short sounds).

| Input | Output |
|---|---|
| `.x`, `.b3d`, `.3ds` | Own binary mesh (+ skin/animation for `mental.b3d`), axes and winding as Blitz3D loads them |
| `.jpg`, `.png` | DXT1 / DXT5 texture files with mipmaps |
| `.ttf` (`Pretext.TTF`, substitute for missing `Courier.ttf`) | `font` entries: A8 bitmap atlas + Blitz/GDI metrics at the sizes the game uses (D-131) |
| `.ogg` ≤ 5 s | Decoded to 16-bit PCM in our own container (`pcm` entry); mono for 3D sounds, 44.1 kHz (D-121, D-128) |
| `.ogg` > 5 s, music | Copied as is (lowercase, space-free names, `.2d` / `.3d` suffix per load command) |

Paths are normalised (lowercase, `/`, no spaces); a manifest maps original Blitz paths to
packaged ones. See [ASSETS.md](ASSETS.md).

## Engine (shared with the future CB port)

A Blitz3D-like runtime (`src/engine/`) on top of vitaGL and SoLoud: entities/pivots with parent
transforms, camera + fog, meshes and skinned meshes, sprites, ellipsoid sliding collisions,
picking/visibility, 3D sound emitters, 2D images and text, blur/vignette. Behaviour is ported
from `reference/blitz3d/` (zlib licence: keep its notice in ported files). It contains no
SCP-087-B code, so it can later move to its own repository for the CB port.

## What is intentionally not in the stack

- No PC/desktop build, no SDL, no OpenAL, no FreeType or image decoding at runtime.
- No second renderer (native GXM) and no audio fallback.
- No networking (multiplayer is out of scope, D-104).
