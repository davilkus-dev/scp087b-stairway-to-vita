# Architecture

**Status:** the boot scene uses the renderer, Vita platform services and a fixed-step simulation;
the game VPK also carries the four asset packs, which a boot check reads and logs (M2 step 7), and the
baked shader set that the registry loads and checks at boot (M3 step 3.1, D-133, pending the first bake).
Create folders when the first code for them is written, not before. Libraries and formats:
[STACK.md](STACK.md) (vitaGL, SoLoud, direct Vita APIs; one implementation per area, D-015).
The engine is meant to be reused for the SCP – Containment Breach port later.

## Goal

A native PS Vita build of SCP-087-B Extended Edition v4.1 that plays like the original:
same generation, events, timings, sounds and endings, adapted to 960×544 and Vita controls.

## Layers

```
src/
  main.cpp      Boot scene, Vita thread setup and render loop.
  platform/     Raw controls, app lifecycle, Vita time, clock profiles and logging.
  core/         Plain C++ fixed 60 Hz scheduler. Future Blitz maths, RNG and strings.
  engine/assets Pack reader: opens and validates the four .pak files, looks entries up, reads
                them, CRC-32. Plain C++17 over std::FILE (no Vita, vitaGL or SoLoud headers).
  engine/       Blitz3D-like runtime, no game code: entities/pivots with parent transforms,
                camera + fog, static and skinned meshes, sprites, ellipsoid sliding
                collisions, picking/visibility, 3D sound emitters + listener, 2D images and
                bitmap text, feedback blur and vignette. engine/render/ is the only place
                that calls vitaGL; engine/audio/ the only place that uses SoLoud.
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

- Core 0 owns vitaGL and presents the baked triangle. Core 1 polls the app and pad and
  advances the simulation. The threads share one atomic horizontal position for this scene.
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
- `main.cpp` runs a boot check on the four packs (a fixed sample of entries, CRC-32 against the
  table of contents) and logs `ASSETS: OK` or `ASSETS: FAIL <reason>` to `boot.log`. It never
  stops the boot. It goes away when the real loaders exist.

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
