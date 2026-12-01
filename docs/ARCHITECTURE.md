# Architecture

**Status: accepted layout, not yet implemented.** Only `src/main.cpp` (black canvas) exists.
Create folders when the first code for them is written, not before. Libraries and formats:
[STACK.md](STACK.md) (vitaGL, SoLoud, direct Vita APIs; one implementation per area, D-015).
The engine is meant to be reused for the SCP – Containment Breach port later.

## Goal

A native PS Vita build of SCP-087-B Extended Edition v4.1 that plays like the original:
same generation, events, timings, sounds and endings, adapted to 960×544 and Vita controls.

## Proposed layers

```
src/
  main.cpp      Entry point: init platform, run the fixed-step main loop, shut down.
  platform/     Everything that includes <psp2/...>: vitaGL initialisation, controls,
                file paths (app0:/ux0:data), power/clock, time, logging sink.
  core/         Pure C++, no Vita headers: fixed 60 Hz clock, Blitz math helpers (bb_int,
                Distance2, CurveValue …), Blitz RNG, INI settings, logging API.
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
assets/         Files packed into the VPK as app0:/assets/... (converted media).
```

Dependency direction: `game → engine → platform`; everyone may use `core`. Keep `core/` free of
Vita and library headers (plain C++), so it stays easy to reason about and to reuse for CB.

## Mapping from the original

See [SOURCE_MAP.md](SOURCE_MAP.md) for line-level detail.

| Original | Proposed home |
|---|---|
| `game.bb` 1–52, 359–393, INI functions | `platform/` init, `core/config` |
| Launcher `game.bb:54–358` | `game/menu` (Vita-native, D-104) |
| Asset loading `game.bb:496–656`, `CreateMap` mesh loads | `game/resources` over `engine/` loaders |
| Main loop `game.bb:852–1865` | `main.cpp` loop + `game/` update functions in the same order |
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
- Shaders: vitaGL compiles our shaders at runtime through `libshacccg.suprx` (required on the
  console and in Vita3K). Compile the small shader set once at startup, never during gameplay.
- Keep heavy work out of the frame: load and convert assets before gameplay; avoid per-frame
  allocation; stream long music.
- Rendering guidance for this scene: baked/vertex lighting, persistent vertex/index buffers,
  draw only rooms near the player (far plane is 10 units), cheap forward rendering. Avoid SSAO
  and other heavy post-processing.

## Testing strategy

| Level | What | Where |
|---|---|---|
| Tool tests | `tools/` (deployer, asset inventory) | `python3 -m unittest discover -s tests` |
| Build | `./build.sh` must succeed with zero warnings in project code | WSL + VitaSDK |
| Package | `unzip -l build/vita/game.vpk` lists the expected files | WSL |
| In-game checks | Debug overlays/logs comparing values with the original (e.g. generated `FloorActions`, RNG sequence for a fixed seed) | Vita3K |
| Emulator | Day-to-day behaviour | Vita3K (D-111) |
| Hardware | Performance, audio, controls; side by side with the original Windows build | Owner, console |

No PC build exists (D-110). Never report a hardware result that was not observed on a console,
and label Vita3K-only observations as such.
