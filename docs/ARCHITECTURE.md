# Architecture

**Status:** the game VPK carries the four asset packs and the baked shader set (M3 step 3.1, D-133);
at start the game loads the English texture, mesh and font entries into GPU memory and shows two debug
screens over them (M3 step 3.2, proposed as D-134, not yet run on a Vita), on the platform layer and the
fixed-step simulation of M1.
Create folders when the first code for them is written, not before. Libraries and formats:
[STACK.md](STACK.md) (vitaGL, SoLoud, direct Vita APIs; one implementation per area, D-015).
The engine is meant to be reused for the SCP – Containment Breach port later.

## Goal

A native PS Vita build of SCP-087-B Extended Edition v4.1 that plays like the original:
same generation, events, timings, sounds and endings, adapted to 960×544 and Vita controls.

## Layers

```
src/
  main.cpp      Boot sequence, Vita thread setup and render loop.
  platform/     Raw controls, app lifecycle, Vita time, clock profiles, logging, file reads
                (sceIoRead) and free-memory queries.
  core/         Plain C++ fixed 60 Hz scheduler. Future Blitz maths, RNG and strings.
  engine/assets Pack reader (opens and validates the four .pak files, looks entries up, reads
                them, CRC-32) and the decoders of texture, mesh and font entries. Plain C++17 over
                platform::FileReader (no Vita, vitaGL or SoLoud headers).
  engine/       Blitz3D-like runtime, no game code: entities/pivots with parent transforms,
                camera + fog, static and skinned meshes, sprites, ellipsoid sliding
                collisions, picking/visibility, 3D sound emitters + listener, 2D images and
                bitmap text, feedback blur and vignette. engine/render/ is the only place
                that calls vitaGL; engine/audio/ the only place that uses SoLoud.
  debug/        Temporary M3 step 3.2 screens and the read-speed comparison; deleted with the
                renderer test scene of step 3.3 (the comparison as soon as D-134 is decided).
  game/         The port of game.bb: generation (CreateMap/CreateFloor), floor events
                (UpdateFloors, one file per event family), player (movement, stamina,
                MouseLook), enemies, glimpses, intro, pause/menu, death/restart, finales.
tools/          Python tools run in WSL (deploy, art, asset inventory, asset converters).
tests/          Python tests for tools/.
assets/         Hand-made files packed into the VPK as app0:/assets/... Converted media are not
                here: tools/assets writes the packs into build/<preset>/assets and the VPK gets them
                as app0:/assets/{menu,game,en,ru}.pak (D-121, D-132).
```

Dependency direction: `game → engine → platform`; everyone may use `core`. Keep `core/` free of
Vita and library headers (plain C++), so it stays easy to reason about and to reuse for CB.
Verification of the pure logic in `src/core/` is planned for the console under the
[Blitz-primitive verification proposal (D-115, commit `78dcce5`)](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/78dcce59af361e7862279b343b9dcaaf3e0219c7),
with no desktop build (D-110).

## Boot scene runtime

- Core 0 owns vitaGL and presents the frames. Core 1 polls the app and pad and advances the
  simulation. The threads share two atomics for the debug screens: the tick counter (the rotation
  runs on it) and the buttons that went down since the render thread last looked.
- `core/fixed_tick` counts elapsed monotonic microseconds at exactly 60 ticks per second.
  Each batch executes up to four ticks and discards any remaining whole ticks. A tick
  counts as late if its successor was already due at the start of its batch.
- `platform/runtime` reads the VitaSDK system timer and raw sticks and buttons. The
  [controller sample](../reference/vita/samples/ctrl/src/main.c) demonstrates analogue
  mode and positive polling. Enter-button preference is deferred to menu input (D-105).
- LiveArea events come from `sceAppMgrReceiveSystemEvent`. The AppMgr state query checks
  `isSystemUiOverlaid` for the PS quick menu. The simulation thread registers a ScePower
  callback and services it during callback-aware sleeps, following the
  [power sample](../reference/vita/samples/power/src/main.c). After resume, it reapplies
  the active clock profile and resets tick phase before advancing the scene.
- Clock setters, settling delay and readbacks follow the
  [platform probe](../tools/platform_probe/clock_test.cpp). The profile comes from
  `ux0:data/DAVG00087/options.ini`. Startup and resume each allow three retries after
  the initial attempt, with a 100 ms settling delay before each readback. The scene
  continues after a persistent mismatch and records `verified=no`.
- Logs are buffered. `platform.log` appends a launch header and flushes at startup,
  transitions, the first tick batch after a resume and every five seconds of active
  sampling. At 256 KiB it rotates to `platform.log.1` before the next event, keeping one backup.

## Asset packs (M2 step 7)

- `build.sh` (game target) runs `tools/assets` through the CMake target `game_assets`; the packs
  are cached on input hashes and tool versions, so a build with nothing changed only checks the
  cache. Details: [ASSETS.md](ASSETS.md#build-integration-m2-step-7).
- `engine/assets/pack.{h,cpp}` is the whole reader: `assets::Pack::Open(path, expectedPackId)`
  validates the header and the table of contents against the format in
  [ASSETS.md](ASSETS.md#packs-and-manifest) and keeps the file open; `Find` is a binary search on
  the normalised path; `Read` copies one entry's stored bytes into a caller-owned buffer;
  `assets::Crc32` is the zlib CRC-32. Status codes, no exceptions. `Open` makes the only
  allocation (the decoded table and the path strings, about 32 bytes per entry); reads allocate
  nothing. Decoding an entry (texture, mesh, font, sound) is the job of the loader that owns that
  type, and only the renderer and the audio module may turn the bytes into GPU or SoLoud objects.
- The M2 boot check of `main.cpp` is gone (M3 step 3.2): loading every texture, mesh and font entry
  and the read comparison replace it.

## File reads and memory queries (M3 step 3.2)

- `platform/file_reader.{h,cpp}`: `platform::FileReader::Open / ReadAt / Close`, `sceIoOpen` and
  `sceIoRead` in requests of at most 1 MiB (a multiple of 4 KiB, as the pack's entry alignment), one
  seek only when a read does not continue where the last ended. `assets::Pack` reads its header, table and
  entries through it, so the engine never includes `<psp2/...>`. It is the single product read path
  proposed in D-134; the stdio path it replaced is kept only in `debug/read_compare` until the owner's
  numbers decide (D-015).
- `platform/memory_info.{h,cpp}`: `sceKernelGetFreeMemorySize` (user RAM, CDRAM, physically contiguous
  RAM). `engine/render/gpu_memory.{h,cpp}` puts it next to `vglMemFree` of vitaGL's own pools for the log.

## GPU resources (M3 step 3.2)

- `engine/assets/{texture,mesh,font}_entry.{h,cpp}`: plain C++ decoders. Each checks an entry's bytes against the
  format of [ASSETS.md](ASSETS.md) and returns the layout (mip levels with offsets, node, surface and texture-link
  records, glyph table) or a `ParseStatus` with a fixed text. The Python twin is `tests/loader_port.py`.
- `engine/render/{texture,mesh,font}.{h,cpp}`: the only code that turns those layouts into vitaGL objects
  (DXT levels with `glCompressedTexImage2D`, one vertex and one index buffer per mesh surface, an A8 atlas).
  `gpu_sizes.h` holds the size rules (vitaGL lays compressed levels out on power-of-two boxes); the loader logs
  its estimate next to the measured change of `vglMemFree`.
- `engine/render/resource_set.{h,cpp}`: `ResourceSet::Load(language, log, hook, user)` opens `game.pak` plus
  `en.pak` or `ru.pak`, reads every entry of the three types with one reusable buffer (sized from the largest
  entry), uploads, sorts by name and checks that every mesh texture link names a loaded texture. `FindTexture /
  FindMesh / FindFont(name)` look up by pack path. Any failure stops loading with one `RESOURCES: FAIL <pack>
  <entry>: <reason>` line and frees everything (D-015, no placeholder). `Unload` deletes every GL object.
- Memory kept in RAM for M4: per mesh surface the positions (12 bytes per vertex) and the u16 indices, and the
  skin section of `mental.b3d.h` as it is stored; per font the 48 + 16 x glyphs byte table. About 1 MB for the
  English set (`tests/test_loader_port.py` prints the exact numbers).
- Suspend and resume: vitaGL keeps no shadow copy of texture or buffer memory and has no code for a suspend
  (checked in `third_party/vitaGL/source`); textures and buffers live in CDRAM and user RAM that the system keeps
  while the app is suspended in the background. Nothing is re-uploaded on resume; the owner's PS-button test
  (D-134) is the proof for these screens.
- `engine/render/painter.{h,cpp}` is a debug-grade immediate-mode painter over the 8 baked programs (2D images and
  text, one static mesh). It is not the renderer of M3 step 3.3.

## Shaders and the registry (M3 step 3.1)

- Eight shader programs (`src/engine/render/shaders/*.vert|*.frag`, Cg dialect of the graphics probe) are compiled
  only by the developer's Shader Baker (`tools/shader_baker/README.md`) into `tools/shader_baker/baked/` (D-101,
  D-133). The one list of programs, with the attribute locations and uniform names the renderer relies on, is
  `engine/render/shader_programs.h` (plain C++, shared with the baker).
- `tools/check_shaders.py` runs in the game build: sources, table, manifest and the pinned vitaGL commit must agree,
  or the build stops naming the program; it stages `app0:assets/shaders/<program>.bin`.
- `engine/render/shader_registry.{h,cpp}` (the only new vitaGL user) reads each program at boot with
  `glProgramBinary`, checks link status, attribute locations and uniforms, logs one `SHADER:` line per program and
  `SHADERS: OK` or `SHADERS: FAIL <program>: <reason>`, and never stops the boot. `Get(Id)` returns the GL handle and
  the uniform locations (in the order of the table) for the renderer that M3 steps 3.2 to 3.6 build. No
  `glCompileShader` exists in the game, and none of vitaGL's fixed-function paths is used.

## Mapping from the original

See [SOURCE_MAP.md](SOURCE_MAP.md) for line-level detail.

| Original | Proposed home |
|---|---|
| `game.bb` 1–52, 359–393, INI functions | `platform/` init, `core/config` |
| Launcher `game.bb:54–358` | `game/menu` (Vita-native, D-104) |
| Asset loading `game.bb:496–656`, `CreateMap` mesh loads | `game/resources` over `engine/` loaders |
| Main loop `game.bb:852–1865` | `main.cpp` simulation and `core/fixed_tick` scheduler. Future `game/` updates retain the original order. |
| `CreateMap`, `CreateFloor` | `game/generation` |
| `UpdateFloors` and `ACT_*` | `game/events/` |
| Movement, stamina, `MouseLook` | `game/player` |
| `UpdateEnemies`, `CreateEnemy` | `game/enemies` |
| Glimpses | `game/glimpses` |
| `Kill`, `RestartGame` | `game/death` |
| `dreamfilter.bb`, vignette | `engine/fx` |
| `server.bb` networking | not ported (D-104) |

Keep the original update order inside a tick (input → pause → music → stamina → movement →
enemies → gravity/collision → ambient → events → glimpses → death → render → blur). Several
behaviours depend on it.

## PS Vita constraints to design for

- Display 960×544. CPU: quad-core ARM Cortex-A9 (default 333 MHz, up to 444 MHz with
  `scePowerSetArmClockFrequency`). GPU: PowerVR SGX543MP4+ driven through GXM.
  512 MB main RAM, 128 MB video RAM (CDRAM). Measure real limits on hardware; record in D-108.
- `app0:` (the installed package) is read-only. Writable data goes to `ux0:data/DAVG00087/`.
- File systems are case-insensitive, but keep all runtime paths lowercase and space-free anyway.
- No system TTF rendering, no mouse/keyboard on a stock console.
- Shaders: precompiled binaries baked by `tools/shader_baker/` and loaded with
  `glProgramBinary`; no runtime compilation, so players need no `libshacccg.suprx` (D-101).
- Keep heavy work out of the frame: load and convert assets before gameplay; avoid per-frame
  allocation; stream long music.
- Rendering guidance for this scene: baked/vertex lighting, persistent vertex/index buffers,
  draw only rooms near the player (far plane is 10 units), cheap forward rendering. Avoid SSAO
  and other heavy post-processing.

## Testing strategy

| Level | What | Where |
|---|---|---|
| Tool tests | `tools/` (deployer, asset inventory, asset pipeline and its cache) | `python3 -m unittest discover -s tests` |
| Reader rules | `src/engine/assets/pack.cpp` has no host build (D-110): `tests/pack_reader_port.py` repeats its rules in Python and is run on the real packs and on damaged ones | same command |
| Build | `./build.sh` must succeed with zero warnings in project code | WSL + VitaSDK |
| Package | `unzip -l build/vita/game.vpk` lists the expected files | WSL |
| In-game checks | Debug overlays/logs comparing values with the original (e.g. generated `FloorActions`, RNG sequence for a fixed seed) | Vita3K |
| Emulator | Day-to-day behaviour | Vita3K (D-111) |
| Hardware | Performance, audio, controls; side by side with the original Windows build | Owner, console |

No PC build exists (D-110). Never report a hardware result that was not observed on a console,
and label Vita3K-only observations as such.
