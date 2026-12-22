# Implementation plan — SCP-087-B Extended Edition v4.1 for PS Vita

**Status (2026-12-01): M0 spikes are done; M1 has started (vitaGL boot triangle and the build and
deploy pipeline are merged; the platform layer is in review). Gameplay, engine and assets are not
implemented yet.** The owner approved P-01 to P-08 on 2026-12-01 (see §24 and DECISIONS.md). Items marked **[P-xx]** are proposals
the owner approves; once approved they move to [DECISIONS.md](DECISIONS.md) and this file links
to them. Line numbers refer to `reference/original/scp087b-ee-v4.1/source/game.bb` unless another
file is named. Blitz3D engine references are to `reference/blitz3d/`.

Contents

1. [Ground rule: 1:1 with Blitz3D](#1-ground-rule-11-with-blitz3d)
2. [Targets](#2-targets)
3. [CPU clocks and power modes](#3-cpu-clocks-and-power-modes)
4. [Using all three cores](#4-using-all-three-cores)
5. [Tick and frame model](#5-tick-and-frame-model)
6. [Engine layer (Blitz3D runtime replacement)](#6-engine-layer-blitz3d-runtime-replacement)
7. [Rendering](#7-rendering)
8. [Shaders](#8-shaders)
9. [Culling: frustum, distance, floors](#9-culling-frustum-distance-floors)
10. [Floor-number signs: font rendering proposal](#10-floor-number-signs-font-rendering-proposal)
11. [Memory: CDRAM for textures, RAM budget](#11-memory-cdram-for-textures-ram-budget)
12. [Asset formats and sizes](#12-asset-formats-and-sizes)
13. [Unused, missing and odd assets](#13-unused-missing-and-odd-assets)
14. [Loading: fast menu, full preload on Play](#14-loading-fast-menu-full-preload-on-play)
15. [Game flow and screens](#15-game-flow-and-screens)
16. [Localisation](#16-localisation)
17. [Controls](#17-controls)
18. [Core mechanics to port](#18-core-mechanics-to-port)
19. [Save data](#19-save-data)
20. [Console polish](#20-console-polish)
21. [Future improvements (not in scope now)](#21-future-improvements-not-in-scope-now)
22. [Milestones](#22-milestones)
23. [Verification](#23-verification)
24. [Owner decisions needed](#24-owner-decisions-needed)

---

## 1. Ground rule: 1:1 with Blitz3D

**Physics, logic and maths behave exactly as the original running on Blitz3D.** When the
behaviour of a Blitz command matters, port the command's source from `reference/blitz3d/`
(collision, picking, animation, RNG, maths, camera frustum), not a look-alike. Rendering is
matched as closely as the hardware allows (the DirectX 7 fixed-function pipeline is transcribed
into shaders, §8). Restructuring code is fine; changing results is not (D-011).

Blitz3D facts that the port must reproduce, all verified in the reference sources:

| Area | Blitz3D behaviour | Port rule |
|---|---|---|
| Floats | Runtime sets the x87 FPU to **24-bit precision**, round-to-nearest, all exceptions masked (`bbruntime_dll.cpp:103`; the compiler folds constants the same way, `exprnode.cpp:240`) | Use `float` (never `double`) for every Blitz float. Build `core/`, `engine/`, `game/` with `-ffp-contract=off`, no `-ffast-math`, IEEE denormals. Float division by zero gives ±inf, not a crash. |
| Float → int | `FISTP`: round to nearest, ties to even | `lrintf()` under the default rounding mode, in one helper `bb::toInt()` |
| Int division | x86 `idiv` traps on zero (runtime error) | Helper that reports an error in debug builds (ARM `sdiv` silently returns 0) |
| `And` / `Or` / `Xor` | Bitwise, **no short-circuit**, all three at the same precedence, left to right (`parser.cpp:543`) | Evaluate every operand. Matters for RNG: `(floornum > 70 And Rand(6) = 1) Or (floornum > 100 And Rand(3) = 1)` calls **both** `Rand`s on every floor (`game.bb:2091`). Line 1042 mixes `Xor` and `Or` without brackets; keep the left-to-right meaning. **But the ORDER in which two operands that both draw random numbers are evaluated is not the written order** (next row; found in M5 step 5.1). |
| `Not` | Applies to the whole rest of the expression (`parseExpr`) | Bracket accordingly when translating |
| RNG | Park–Miller minimal standard (A=48271, Q=44488, R=3399), `Rand(from,to=1)`, `Rnd(from,to=0)`, `SeedRnd` | Port `bbmath.cpp` exactly into `core/random`; keep every call in the original order |
| `For … To` | The upper bound is part of the loop condition and is **evaluated before every pass** (`compiler/stmtnode.cpp:329-355`; corrected in M5 step 5.1, this row said "once") | `For n = 1 To Rand(4)` calls `Rand(4)` before each pass and once more to leave (`game.bb:2093`): `for (n = 1; n <= rng.Rand(4); ++n)` |
| Order of evaluation of operands | **Not left to right in general**: the x86 back end evaluates the right child first when its register need is larger (`codegen_x86/tile.cpp:92-135`), and a call's arguments are a right-nested chain (`exprnode.cpp:83-110`). It matters only where two operands draw random numbers or have other effects | `CreateGlimpse(...)` (2177) draws z, texture, x; `PositionEntity(SoundEmitter, EntityX(collider)+Rand(-1,1), EntityY(collider)+Rand(-1,-5), EntityZ(collider)+Rand(-1,1))` (1229) draws y, z, x. Use `tests/bb_interp.py` (`order_log`) for every such site |
| Arrays | `Dim A(n)` has n+1 elements | Size arrays n+1 |
| Types | `New`/`Delete`/`Each` lists, deleted objects skipped by `Each` | Intrusive lists with the same insertion order |
| Strings | `number = 7` converts an int to "7"; `Chr`, `Str`, `Int("…")` rules | `core/bbstring` helpers |
| Coordinates | Left-handed, Y up, angles in degrees, Euler order pitch/yaw/roll as Blitz | `engine/transform` ported from `blitz3d/geom.h` |
| Collisions | Ellipsoid sweep against polygons/ellipsoids, `MAX_HITS=10`, responses 1 stop / 2 slide / 3 slide without sliding down slopes (`world.cpp`) | Port `world.cpp`, `collision.cpp`, `meshcollider.cpp` verbatim (same traversal order so ties resolve the same way) |
| `Collisions` registration | **First** registration of a src/dst pair wins, later duplicates are ignored (`world.cpp:70`) | `Collisions hit_monster,hit_map,2,2` (line 651) is ignored; response 3 from line 644 applies. Reproduce. |
| Picking / visibility | `EntityVisible` = line pick against pickable geometry; `EntityInView` = camera frustum test | Port `world.cpp` pick code and `camera.cpp` frustum. `EntityInView` is used 22 times in **gameplay logic**, so the logic frustum must match the original (see §7.4). |
| Camera | Frustum width `near*2/zoom`, height `width*aspect` → zoom fixes the **horizontal** FOV (zoom 1 = 90°) | §7.4 |
| Animation | Keyframe interpolation (linear position/scale, quaternion slerp), `SetAnimTime`/`AnimTime`/`Animate` semantics | Port `animator.cpp`, `animation.cpp`; `Animate2` (`game.bb:2186`) on top |
| Missing media | `LoadSound` of a missing file returns 0; `PlaySound 0` returns 0 silently (`bbaudio.cpp:58`) | Null handles, never crashes (two such files exist, §13) |
| Textures | Loaded textures are stretched to the next power of two (`ddutil.cpp:60`); `LoadTexture` reuses an already-loaded file with the same flags | Same lookup-by-name-and-flags; size rule in §12.1 |
| Time | `MilliSecs()` drives `SeedRnd` and the FPS counter | Map `MilliSecs()` to the tick clock (tick × 1000 / 60) everywhere except `SeedRnd`, which uses real time |

If any Blitz behaviour is unclear, the Blitz3D source wins over memory, the web port, or the
competitor project.

---

## 2. Targets

| Item | Target |
|---|---|
| Resolution | Native **960×544**, rendered at full size, no upscaling |
| Frame rate | **Stable 60 fps**, no stutter (no loads, allocations or shader compiles during play) |
| Battery saver | 30 fps cap with lower clocks (§3) |
| Simulation | Fixed 60 Hz, identical to the original in both modes (§5) |
| Anti-aliasing | Original calls `AntiAlias True` (line 375). Plan: 4× MSAA in Performance mode if the 60 fps budget holds on hardware, otherwise 2×. Measured, then fixed — not a runtime fallback. **Battery saver renders without MSAA** (owner direction, 2026-12-01; it is a setting, not a fallback: same renderer, different scene-target sample count). |
| Load times | Main menu < 3 s after Start (cold); Play → first gameplay frame < 5 s |
| Memory | All textures and render targets in CDRAM (§11); no spill to main RAM |

Frame budget at 60 fps (16.7 ms): render thread ≤ 12 ms CPU, GPU ≤ 14 ms, simulation tick
≤ 10 ms on its own core, audio mixer ≤ 40 % of its core. Measured on hardware with the
in-game performance overlay (debug builds) and recorded in D-108.

---

## 3. CPU clocks and power modes

Set **manually in code at startup**, immediately after platform init, with the user-mode power
API (`scePowerSetArmClockFrequency`, `scePowerSetBusClockFrequency`,
`scePowerSetGpuClockFrequency`, `scePowerSetGpuXbarClockFrequency`; `ScePower_stub`). Read back
with the matching `Get` functions and log the result.

| Mode | ARM | BUS | GPU | GPU XBAR | Frame cap |
|---|---:|---:|---:|---:|---:|
| **Performance** (default) — maximum stock | 444 MHz | 222 MHz | 222 MHz | 166 MHz | 60 fps |
| **Battery saver** (setting) — applied explicitly, MSAA off | 333 MHz | 222 MHz | 111 MHz | 111 MHz | 30 fps |
| Launch values measured on a Vita Slim (S-3 log excerpt in D-108; probably idle scaling) | 333 MHz | 222 MHz | 41 MHz | 111 MHz | — |

Owner direction (2026-12-01): Battery saver uses the 111 MHz GPU set, Performance the 222 MHz
stock maximum. Battery saver also renders without MSAA and is locked to 30 fps. The owner called
111 MHz the system default, but the S-3 log shows 41 MHz at launch (probably low-load scaling),
so the GPU clock is never left floating: every profile is applied explicitly and read back. The clock policy is accepted in D-108 (2026-12-02); final clock values are tuned in M7.

**Assumption for the cut-off sentence** ("If during testing we discover than…"): if testing shows
a mode holds its target with clear headroom at lower clocks, we lower that mode's clocks to the
lowest step that still holds the target with ≥ 20 % margin, to save battery and heat. If a mode
misses its target, we optimise the code; we do not raise clocks beyond stock maximum
(no overclocking plugins). Results go into D-108.

Rules:

- Clocks are re-applied after resume from sleep (power callback), because the system may restore
  defaults.
- Switching mode in Settings applies immediately (clocks + vsync interval), no restart.
- Vita3K ignores clock calls; clock behaviour is verified on the console only.
- Auto-suspend and screen dimming are disabled while playing and loading
  (`sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND)` once per frame), not in menus.

---

## 4. Using all three cores

The Vita gives an application three user cores (affinity masks `SCE_KERNEL_CPU_MASK_USER_0..2`).
At 444 MHz a single Cortex-A9 core is slow, so work is split by core with fixed affinity:

| Core | Thread | Work |
|---|---|---|
| 0 | **Render** (main thread) | Read controls; pick the newest simulation snapshot; culling (§9); build bone palettes for visible skinned meshes; all vitaGL calls (vitaGL is single-threaded — only this thread touches GL); post-processing; swap |
| 1 | **Simulation** | The 60 Hz tick: the whole `game.bb` main loop in original order (input → pause → music → stamina → movement → enemies → gravity/collision → ambient → events → glimpses → death), Blitz-world update (collisions, picks, animation sampling), writes a snapshot |
| 2 | **Audio + jobs** | SoLoud mixer thread (pinned here) and Ogg stream decoding; a job worker for load-time work |

The boot scene intentionally polls the controller on the simulation thread (core 1) to keep
input independent of presentation. Revisit the planned core 0 polling with the gameplay snapshot.

**Snapshot hand-off.** The simulation writes into one of three snapshot buffers (entity
transforms and visibility flags, animation poses, camera, fog and ambient values, 2D overlay
state, blur power) and publishes it with an atomic index swap. The render thread always takes the
newest complete one. Neither side ever waits for the other. Snapshots are fixed-size,
preallocated at load.

**Cost:** one frame (16.7 ms) of extra input latency compared with a single thread. That is the
price of using a second core for simulation; it is normal for console games and invisible in a
slow-paced horror game. (P-01, approved 2026-12-01, D-116)

**Audio commands.** The simulation never calls SoLoud directly. It pushes commands (play, stop,
volume, pan, 3D position, pitch) into a lock-free queue that the audio side drains once per
tick. `ChannelPlaying()` queries read a mirrored channel state updated by the audio side, so
gameplay logic that waits for a sound to finish still works. As built in M4 step 4.3 (D-141 accepted, passed on the Vita): the
ring is 512 commands of 52 bytes, published once per tick; a channel started in a tick reads as playing in that tick because the
simulation thread keeps its own channel table and only the end of a channel comes back through the mirror; the control thread
is a thread of its own on core 2 that applies each published tick, and SoLoud's mixer thread is pinned to core 2 as in S-4.

**Loading (on Play), as built in M7 step 7.4 (D-156, Proposed):** one loader thread on core 1 does all the file reading
(1 MiB requests, file order) and the sounds' set-up; core 0 makes the GPU objects of the staged graphics in short slices between
frames of the loading screen; core 2 stays with the audio mixer (its real-time margin is not spent on loading). The simulation
thread (core 1) only polls a flag during the load.

vitaGL's own garbage-collector thread is created by vitaGL; its affinity is set to core 2 after
init if vitaGL exposes the thread id, otherwise it is left to the scheduler (measure).

---

## 5. Tick and frame model

The original runs one main-loop iteration per 1/60 s (`CreateTimer(60)` + `WaitTimer`,
lines 844 and 1280). Everything advances per tick; there is no delta time. The `framelimit`
setting (30/45/60) does **not** slow the game: it skips `UpdateWorld : RenderWorld` on some
ticks (lines 986–995, 1283). So with framelimit 30, collisions resolve every second tick.

| Port mode | Simulation | Rendering | Equivalent original setting |
|---|---|---|---|
| Performance | 60 ticks/s, `UpdateWorld` every tick | 60 fps, vsync interval 1 | `framelimit = 60` |
| Battery saver | 60 ticks/s, `UpdateWorld` every **second** tick (as the original) | 30 fps, vsync interval 2, no MSAA | `framelimit = 30` |

This makes both modes 1:1 with a real configuration of the original.

- The simulation thread keeps its own 60 Hz clock. If it overruns, it runs late ticks
  back to back (max 4), then drops time, like `WaitTimer`. A sustained overrun is a bug to fix.
- **Blocking sequences.** The original has loops that render and `Delay` inside one tick (intro
  `Delay 30/70/80`, ending fade loops such as lines 4011–4019, `RestartGame`). These become
  explicit sequence states with the same number of steps and the same wall-clock delays, so they
  look and sound the same but never freeze the app.
- `MilliSecs()` in logic reads the tick clock (§1), which removes frame-rate dependence from the
  FPS counter (`timerlowfps` is never read anyway).
- The feedback blur is per **rendered** frame in the original, so its trails decay more slowly
  at 30 fps. That is also 1:1 with `framelimit = 30`.

---

## 6. Engine layer (Blitz3D runtime replacement)

`src/engine/` is a small Blitz3D-compatible runtime with C++ names close to the Blitz commands,
so `game.bb` translates line by line. Only `engine/render/` calls vitaGL; only `engine/audio/`
calls SoLoud (AGENTS.md).

| Module | Blitz commands covered (used by the game) | Source to port |
|---|---|---|
| `engine/entity` | `CreatePivot`, `CopyMesh`/`CopyEntity`, `FreeEntity`, `EntityParent`, `Position/Move/Turn/Rotate/ScaleEntity`, `EntityX/Y/Z/Pitch/Yaw/Roll`, `PointEntity`, `TFormPoint`, `EntityDistance`, `GetChild`, `HideEntity`/`ShowEntity`, `EntityOrder` | `blitz3d/entity.cpp`, `object.cpp`, `geom.h` |
| `engine/camera` | `CreateCamera`, `CameraRange`, `CameraZoom`, `CameraFogMode/Range/Color`, `CameraClsMode/Color`, `CameraViewport`, `EntityInView`, `CameraProject` | `camera.cpp`, `frustum.cpp` |
| `engine/collision` | `EntityType`, `EntityRadius`, `Collisions`, `UpdateWorld`, `CountCollisions`, `CollisionX/Y/Z/NX/NY/NZ/Entity`, `ResetEntity`, `EntityPickMode`, `LinePick`, `EntityVisible`, `PickedX…` (`EntityPick`, `CameraPick`, `EntityBox` and method 3 are not used by the game and not ported). **M4 step 4.1: passed on the Vita (D-139 accepted).** `EntityInView` lives here too (rest-pose box against the 4:3 logic frustum) | `world.cpp`, `collision.cpp`, `meshcollider.cpp` |
| `engine/mesh` | Static meshes, `CreateCube`, `CreateSprite`, `CreateMesh`/`AddVertex`/`AddTriangle` (blur quad), `EntityTexture`, `EntityColor`, `EntityAlpha`, `EntityFX`, `EntityBlend`, `ScaleTexture`, `TextureBlend` | `mesh*.cpp`, `brush.cpp`, `sprite.cpp` |
| `engine/anim` | `LoadAnimMesh` (B3D), `SetAnimTime`, `AnimTime` (the game calls nothing else; `Animate`, `ExtractAnimSeq` are never called and not ported). **M4 step 4.2: implemented, not built or run on a Vita (D-140 accepted)**; `LoadAnimMesh` is `Scene::LoadAnimMesh`, the game's `Animate2` is `game/animate2.h` | `animator.cpp`, `animation.cpp`, `loader_b3d.cpp` |
| `engine/audio` | `LoadSound`, `Load3DSound`, `SoundVolume`, `LoopSound`, `PlaySound`, `EmitSound`, `StopChannel`, `ChannelPlaying`, `ChannelVolume`, `CreateListener`. **M4 step 4.3 (D-141 accepted): passed on the Vita; was written and syntax-checked, not built or run.** `ChannelPan`, `ChannelPitch`, `SoundPan`, `SoundPitch`, `FreeSound`, `PauseChannel`, `ResumeChannel`, `PlayMusic` are not used by the game and not ported | Semantics from `bbaudio.cpp`, `gxaudio.cpp`, `gxsound.cpp`, `object.cpp`, `listener.cpp`; engine is SoLoud |
| `engine/draw2d` | `DrawImage`, `Text` (with centring flags), `Color`, `Rect`, `StringWidth`, `FontHeight`, `SetFont` | `gxcanvas.cpp`, `gxfont.cpp` |
| `engine/fx` | Feedback blur (`dreamfilter.bb`), vignette sprite, gamma | §8 |

**GPU skinning (replaces Blitz CPU skinning).** Blitz transforms skinned vertices on the CPU
every frame (up to 4 bones per vertex). The port:

- Converts `mental.b3d` (35 bones, one animation sequence of 305 frames, 69 key chunks) offline
  (M2 step 5, D-130) into a vertex format with 4 bone indices (u8) and 4 weights (u8, sum 255; 28 bytes per vertex),
  weights and bone order taken exactly as Blitz's B3D loader reads them (same truncation to 4,
  same normalisation). **Measured: all 3,348 vertices have exactly one bone** (weight 1.0), 20 of
  the 35 bones carry vertices; the 4-weight path is never used by this model.
- Samples the animation on the simulation thread (ported Blitz animator → bone local transforms →
  world matrices; the sampling rules with file:line are in [ASSETS.md](ASSETS.md#skinned-mesh-m2-step-5))
  and stores 36 bone matrices (the 35 bones plus the mesh object's, which no vertex of this model uses, but
  the shader's "no bone" case reads it) per drawn skinned entity in the snapshot, **in the entity's space** (the
  entity's own transform stays in the model matrix; D-140 item 3), only when the time changed. **As built (M4
  step 4.2, D-140 accepted):** 1,728 bytes per palette, 16 per snapshot, snapshot +27,656 bytes.
- The render thread uploads the palette as 36 `float3x4` (108 `vec4` uniforms) per drawn skinned entity;
  the vertex shader blends up to 4 bones (§8); all of mental.b3d's vertices take the one-bone path.
- Gameplay never reads skinned vertex positions (enemy collisions use pivot ellipsoids; picks
  hit room meshes only), so GPU skinning cannot change behaviour.
- The original reloads `mental.b3d` for every enemy (`game.bb:2018`). The port loads it once and
  instances it; each instance keeps its own animation state. Same behaviour, a fraction of the
  memory.
- Culling bounds for skinned meshes: bind-pose bounding box plus a margin measured over the
  animation (Blitz uses the bare rest-pose box; the posed model leaves it, e.g. y up to 13.6
  against 9.6 at rest at frame 150). **As built:** computed at load from the posed boxes of each
  bone's vertices at every half frame plus 0.05 units: (-3.49, -1.72, -15.65) to (4.30, 20.32, 13.91)
  model units against the rest box (-1.50, 0.01, -0.72) to (1.50, 9.59, 0.82) (D-140 item 7).

**Collision performance without changing results.** Blitz tests the player's swept ellipsoid
against every `hit_map` entity in the world (210 floor copies). A sweep over one tick spans a few
centimetres, so only geometry overlapping the swept volume can produce a hit. The port adds a
broad phase **in front of** the ported narrow phase, keeping candidates in original creation
order. Same results, ~100× fewer triangle tests. As built in M4 step 4.1 (D-139 item 5): the
floor window (§9) takes a floor out of the world with `HideEntity`, and per sweep a box test of
the sweep against the box of each remaining mesh leaves out exactly the meshes that Blitz's own
root box test would reject (measured on the host: about 97% of the candidates, 0 differences in
20000 random sweeps). The same box test is applied to `LinePick`/`EntityVisible`, where the ray is
finite. (The "floor index window ± 1" of the first plan is not needed: the window already
removes distant floors and the box test removes the rest.)

---

## 7. Rendering

### 7.1 Pipeline per frame (render thread)

1. Take the newest snapshot.
2. Cull (§9) and sort: opaque front-to-back by `EntityOrder` then distance; blended entities
   back-to-front, as Blitz orders them (`EntityOrder` first, then alpha entities after opaque).
3. Draw the world into the **scene target** (960×544, MSAA per §2), clear colour from
   `CameraClsColor` (black), depth cleared.
4. Draw the vignette sprite (camera child, multiply blend, order -1000, §7.5).
5. Feedback blur: draw the previous frame's history texture over the scene with alpha = blur power
   (§8, `fx_blur`), then copy the result into the history texture. Equivalent to
   `dreamfilter.bb`.
6. 2D overlay: texts ("PAUSED", "YOU DIED", "Can't pause on this floor"), intro images, fades,
   new menus.
7. Final pass to the display buffer with display gamma (§8, `post_final`).

**As built in M3 step 3.5 (D-137 Proposed):** steps 6 and 7 are swapped: `post_final` (with the display gamma) first,
then the 2D layer on the display, so the gamma does not touch text and fades; the blur copy is a
`glBlitNamedFramebuffer` into a non-MSAA history target and is the last use of the scene target. The history is drawn
and copied per rendered frame, `UpdateBlur` marks which frames copy. Not run on a Vita yet.

Spike first (**S-1**): confirm vitaGL supports an MSAA framebuffer object and a cheap copy into
the history texture. If MSAA FBOs are not supported, render the world into the display buffer
with MSAA and use a copy for the history; pick one approach after measuring and record it.

### 7.2 Lighting and fog — what the original actually uses

- No `CreateLight` anywhere. Lighting is **ambient only**: `AmbientLight Brightness+34`
  (line 486) and event changes (match/lighter flicker, darkness). Each vertex's colour =
  clamp(ambient × material ambient), where material ambient is the brush colour, or the vertex
  colour when `EntityFX 2` is set (`AMBIENTMATERIALSOURCE`). `EntityFX 1` (full-bright) uses
  white ambient.
- The **Brightness** setting of the original is therefore gameplay lighting, not a display
  setting. It stays exactly as in the original (10..150, stored as before).
- Fog: linear, per-pixel on eye-space depth (D3D `FOGTABLEMODE` linear with W-fog), colour
  black, range 1–2.5 by default, changed by `FogTimer` and events (up to 1–15, white fog in one
  ending). `EntityFX 8` disables fog (used on 32 calls, mostly glowing objects).

### 7.3 Texture stages and blending

Transcribed from `gxscene.cpp`: texture blend 1 alpha (`BLENDTEXTUREALPHA`), 2 multiply
(`MODULATE`, default), 3 add, 5 multiply×2 (`MODULATE2X`); entity blend 1 alpha
(`SRCALPHA, INVSRCALPHA`), 2 multiply (`DESTCOLOR, ZERO`), 3 add (`SRCALPHA, ONE`). Alpha test:
`GREATER` than the reference (masked textures, flag 4, black = transparent). Default filtering:
trilinear with mipmaps. Back-face culling as `setTriCull`: `CCW` normally, `CW` when the
entity's scale is mirrored, none with `EntityFX 16` (double-sided).

### 7.4 Field of view and aspect ratio

Blitz fixes the horizontal FOV: zoom 1 = 90° horizontal at any aspect ratio. The original's
default `options.ini` is 800×600 (4:3), so players saw 90° horizontal / 73.7° vertical.

- **Render:** keep the 4:3 vertical FOV (73.7° at zoom 1) and widen horizontally for 16:9
  (≈ 105.8° horizontal). The view looks like the original with extra space at the sides instead
  of a cropped top and bottom. `CameraZoom` effects (line 1205) scale the same way. (P-02, approved 2026-12-01, D-117)
- **Logic:** `EntityInView` (22 uses: buttons, enemies, sounds) keeps the original 4:3 frustum
  at the same zoom, so every trigger fires exactly as on PC at 800×600. The logic camera and the
  render camera share position, rotation and zoom; only the aspect differs.
  **Replaced by D-182 (OB-012):** `EntityInView` now uses the render camera's 16:9 frustum.

### 7.5 Vignette

`ScaleSprite(Vignette, Max(GraphicWidth / 1240.0, 1.0), …)` uses an undeclared variable
(`GraphicWidth`, not `GraphicsWidth`), which Blitz treats as 0, so the vignette is always
scaled 1.0 × 0.8 (lines 663–668). Ported 1:1 as a camera-child sprite. With the 16:9 render
frustum, the sprite is widened horizontally by the Hor+ factor (×1.32) so it still covers the
screen edges as it does at 4:3.

### 7.6 Draw-call budget

Static room meshes are shared by all floors (instanced by transform). With floor culling (§9)
we expect under 6 floors on screen, each a handful of surfaces: well under 150 draw calls and
under 40k triangles per frame. Measured in milestone M3.

---

## 8. Shaders

Blitz3D has **no programmable shaders**: its "shaders" are DirectX 7 fixed-function states. We
convert those states as they are into a small set of Vita shaders whose equations are the
DX7 equations. All shaders are written once, compiled offline by `tools/shader_baker/` into
`.gxp` binaries and loaded with `glProgramBinary` (D-101) — no runtime compilation, no
`libshacccg.suprx`.

| # | Shader | Purpose | Equation / variants |
|---|---|---|---|
| 1 | `world_ffp` | Every non-skinned 3D surface: rooms, props, signs, sprites, glimpses | **Vertex:** position, eye depth, colour = clamp(ambient × (FX2 ? vertex colour : brush colour)), FX1 → white ambient; alpha = brush alpha × vertex alpha. **Fragment:** texture stages (§7.3), `ScaleTexture` UV scale, linear W-fog `f = clamp((end − z)/(end − start))`, `rgb = mix(fogColour, rgb, f)` unless FX8; alpha test when masked. Variants (only the ones the data uses, enumerated by the asset tool): texture count 0/1/2 (2 = `endingScene` lightmap on UV1), fog on/off, alpha test on/off, flat shading (FX4) if used. |
| 2 | `world_skinned` | `mental.b3d` instances | `world_ffp` with a 36-object palette (35 bones + the mesh object) and 4 bone slots in the vertex stage; its fragment stage is `world_ffp.frag` itself. **M4 step 4.2 (D-140 accepted): baked on the owner's Vita and tested (2026-12-03)** |
| 3 | `sign_text` | Floor-number glyphs (§10) | Alpha-blended black glyph coverage with the same fog equation |
| 4 | `ui_2d` | `DrawImage`, menus, loading screen | Textured quad × colour; image mask colour black → transparent as Blitz `LoadImage` |
| 5 | `ui_text` | Bitmap fonts (menus, HUD texts) | Pretext (`PAUSED`, `YOU DIED`) is 1-bit coverage and alpha-tested (Blitz turns font smoothing off: `gxgraphics.cpp:250`); the HUD font (Liberation Mono, D-103) and the new menu font are antialiased and alpha-blended (D-131) |
| 6 | `fx_blur` | `dreamfilter.bb` feedback blur | Fullscreen quad of the history texture blended over the frame with alpha = power (0.4–0.97 by state, lines 891, 1115, 1286–1300), result copied to history |
| 7 | `fx_fade` | Fades and flashes (white flash events, menu dim, transitions) | Solid colour × alpha |
| 8 | `post_final` | Final pass to the display | **Display gamma** `rgb^(1/γ)`, γ from Settings (default 1.0 = identity); new console setting, separate from the original Brightness |
| — | vitaGL built-ins | Clear, blit | Already precompiled in vitaGL |

**M3 step 3.1 (D-133, proposed):** the table above is implemented as eight programs. `world_ffp` is baked in two
variants only, one texture and two textures with the second on UV set 1 (`world_ffp_lm`), because that is all the
converted data uses (`tools/shader_variants.py`); alpha test, vertex colours and zero textures are not baked. `sign_text`
lights its text colour like the sign texture, and `fx_blur` has no fog (the blur sprite's camera has none).

Brightness vs gamma: **Brightness** (original, 10–150) changes `AmbientLight`, exactly as the
original. **Display gamma** (new) is post-processing only, so the game logic is untouched. The
first-launch calibration screen (D-170) sets gamma.

---

## 9. Culling: frustum, distance, floors

The original draws all 210 copied floors and relies on Blitz's per-entity frustum test. The port
adds three layers that remove work without changing what is visible.

| Layer | Rule | Notes |
|---|---|---|
| **Floor culling** | Only floors that the camera range can reach are drawn: floors whose vertical span intersects `[camY − far, camY + far]`, with `far = min(CameraRange far, fog end + margin)` (**implemented in step 3.4 with the actual y extent of the frustum's corners instead of the symmetric `± far`, which a tilted view can exceed; D-136**) | Floors are 2 units apart (`PositionEntity …, -floornum*2`). Camera far = 10 → at most 5 floors up and down. With default fog end 2.5 → 2 floors each way. |
| **Frustum culling** | Per floor (AABB), then per entity (bounding box/sphere), against the **render** frustum | Logic uses its own 4:3 frustum (§7.4) |
| **Distance culling** | Fogged entities beyond **fog end + 0.5 units** are skipped | Valid only while fog colour equals clear colour (black). One ending uses white fog; then only the camera far plane culls. `EntityFX 8` (no fog) entities are culled at the far plane only. |

**Floor residency window — "unload top floors as we descend, bottom floors as we ascend".**
Room geometry is shared, so floors cost little GPU memory; the costly parts are scene traversal,
draw submission and collision candidates. The port keeps a window of active floors around the
player's floor:

- Active window: player floor −3 … +6 (more floors below because the player mostly descends),
  updated with hysteresis of one floor so walking on a landing does not toggle floors.
- Floors leaving the window are **deactivated**: removed from the render list and the collision
  broad phase, their sign glyph quads (§10) released to the pool. Floors entering are reactivated
  from the pool. No file I/O, no GPU uploads, no allocation — everything was preloaded (§14).
- **Logic is never culled:** `UpdateFloors` part A loops over all floors with
  `FloorTimer > 0` (lines 2889–4379) and keeps doing so. Entities created by events on far
  floors exist in the simulation; they are simply not drawn.
- Teleports (`TeleportToFloor`, line 5537) move the window in one step.
- **Step 3.4 (D-136):** a floor outside the window is still drawn while the camera frustum can reach it (the window is a
  minimum). Counts per layer are logged once per second. No frame-time numbers are measured yet; the numbers of this
  section stay estimates until the owner's fly-through logs exist.

---

## 10. Floor-number signs: font rendering proposal

**Original** (`CreateFloor`, lines 2042–2119): for every floor except 0 and 140 it creates a
512×512 texture (`CreateTexture(512, 512)`, flags 0: **no mip chain**), draws `sign.jpg`, writes
the floor text centred in black with `pretext.ttf` at 128 px (font smoothing off, so hard-edged
glyphs), copies it into the texture and puts it on a cube scaled 0.25 next to the stairs. 208 × 512×512 × 4 bytes ≈ **208 MiB** of
textures (plus mips) — impossible on the Vita.

Floor text rules to keep 1:1, including RNG order per floor:
`Rand(700)` only for floors > 40 (case 2 also calls `Rand(1200,2400)`); then **both**
`Rand(6)` and `Rand(3)` for every floor (no short-circuit); if the condition holds, `Rand(4)`
once for the length and `Rand(33,122)` per character. Otherwise the text is `floornum + 1`.

**Proposal: one shared sign texture + glyph decals.**

1. **Offline (done, M2 step 6, D-131, [ASSETS.md](ASSETS.md#fonts-m2-step-6)):** `Pretext.TTF` is
   baked **aliased** (1-bit coverage as 0 / 255, matching smoothing-off GDI) for `LoadFont(…,128)`.
   128 is a GDI **cell height**, not an em size: the font's own VDMX table gives **em 100**,
   `FontHeight()` 128 = ascent 104 + descent 24. Export `gfx/pretext.ttf.f128`: a 1024×1024 A8
   atlas of the 91 characters 32–122 with the full mip chain (11 levels, **1.335 MiB**) and
   metrics (Blitz's per-character widths, which widen the cell of the 80 characters that hang over
   it, ascent, cell height) so `StringWidth` and `FontHeight` match: `StringWidth("152")` is 258.
   One atlas texel = one texel of the original 512×512 sign texture. Every glyph has an 8 px
   margin on an 8 px grid, so mips 0–3 do not bleed; levels 4 and up (a sign below 1/16 of its
   size) mix neighbouring glyphs, and the engine may cap the level.
2. **At map generation:** run the original text logic (same RNG calls), then lay out the string
   exactly as `Text(256,256,number,True,True)` does: `x = 256 − StringWidth/2`,
   `y = 256 − FontHeight/2` with integer division (`bbgraphics.cpp:596-601`), the top-left of the
   cell row; glyph *i* is drawn at pen + `xoff`, row top + `yoff`, pen += `advance`. For `152`
   the row starts at (127, 192) and the baked ink spans x 147–371, y 215–298. Store per floor: a
   short glyph list (≤ 11 characters).
3. **Rendering:** the sign cube uses the shared `sign.jpg` (DXT1), sampled at level 0 only (the
   original's canvas has no mips, so the port shows the same shimmer at a distance). For each
   visible face, glyph quads are drawn coplanar with a clip-space depth bias, mapped with that
   face's Blitz `CreateCube` UVs (all six faces show the texture; none is mirrored, the faces
   differ by a quarter turn; the first draft of this section said "some mirrored", which the
   `meshutil.cpp` tables do not support, D-138).
   Shader `sign_text`: colour = (0, 0, 16) with fog applied (Blitz draws black text as RGB (0, 0, 16),
   `gxfont.cpp:34-36`), alpha = glyph coverage. With alpha
   blending this gives `f·sign·(1−c) + (1−f)·fogColour`, the same as fogging the original
   baked texture, for black **and** white fog.
4. Cost: 1 shared texture + 1 atlas instead of 208 textures; at most 12 glyphs per sign and
   one draw call per visible sign (1 to 3 faces); only signs on active floors exist.

**As built (M3 step 3.6, D-138 accepted, passed on the Vita 2026-12-03):** `game/floor_sign.*` makes the
cube and the glyph list, `engine/draw2d/canvas_text.*` lays the text out and builds the quads,
`FloorStack` keeps a sign with its floor (D-136), `SceneRenderer::DrawCanvasText` draws them.
Which text a floor shows is M5. See [ARCHITECTURE.md](ARCHITECTURE.md#floor-signs-m3-step-36-d-138-accepted).

Rejected alternatives: per-floor render-to-texture at Play (13–52 MiB of CDRAM depending on
resolution, and slower load); signed-distance-field text (softer edges than the hard GDI
glyphs, and a second look).

Other fonts: `GFX\Courier.ttf` (size 18, HUD texts and credits; 16, launcher) is **missing** from the
original, so Windows substitutes a system font (GDI maps the face name "Courier"). Approved
(P-03, 2026-12-01, D-103): bake **Liberation Mono** (SIL OFL, metric-compatible with Courier New,
has Cyrillic; source in `tools/font_sources/liberation_mono/`) for the size-18 texts. Size 18 is a
cell height again: em **15** px (cell 18 = ascent 13 + descent 5), antialiased, 95 glyphs, a
128×128 atlas without mips, 17,952 bytes (`gfx/courier.ttf.f18`, M2 step 6). The 16 px launcher
use is not baked. The
owner's launcher screenshot is the style reference: the same Courier-like look, but baked
antialiased, so less pixelated than the original.
Pretext has no Cyrillic; in-game texts stay English in both languages (as in the original
Russian release), so this matters only for the new menus, which use their own font (§16).

---

## 11. Memory: CDRAM for textures, RAM budget

**Rule:** every texture, render target and vertex/index buffer lives in CDRAM (128 MiB
physical). Nothing spills to main RAM. vitaGL normally falls back silently from CDRAM to RAM
(`gpu_alloc_mapped_aligned_for_gpu`: VRAM → RAM → PHYCONT → CDLG → newlib), so the port
enforces the rule itself:

- `vglUseExtraMem(GL_FALSE)` (no newlib fallback) and `vglInitWithCustomSizes` with a CDRAM pool
  sized from `sceKernelGetFreeMemorySize` at boot and a small RAM pool for vitaGL internals.
- vitaGL built without `HAVE_TEXTURE_CACHE` (default) so it never evicts textures to RAM.
- The asset tool computes every texture's GPU size; the loader checks the total against the
  CDRAM budget before Play and checks `vglMemFree(VGL_MEM_VRAM)` before and after each upload.
  A mismatch (texture placed outside CDRAM) is a fatal error in debug builds, naming the file.

**As built in M7 step 7.3 (D-157, accepted 2026-12-08):** the pools are fixed sizes (`vglInitWithCustomSizes`: CDRAM 72 MiB, RAM 56 MiB (48 MiB since D-176 item 14, post-port), phycont 4 MiB at the
first Play) instead of "everything free"; `vglUseExtraMem` stays at its default; the check observes through the kernel's block type of every
texture's data, the pool deltas of every load and the pool margins of every sample (`spill_check.h`), and the memory is logged at fixed points
(`memory_monitor.h`). Fatal = a build without `NDEBUG` (`./build.sh --debug`).

**CDRAM budget (estimates; measured in M2/M3):**

| Item | Size |
|---|---:|
| Display buffers, triple buffered, 960×544 RGBA8 | 6.0 MiB |
| Depth/stencil, 4× MSAA | 8.0 MiB |
| Scene target + blur-history target, 960×544 RGBA8 | 6.0 MiB (step 3.5 builds one non-MSAA history: 2,040 KiB texture + 2,040 KiB depth that vitaGL makes at the first copy; the table keeps the earlier total until measured) |
| 3D textures (DXT, with mips, §12.1) | ≈ 15 MiB |
| 2D images, menu background, fonts (§12.1) | ≈ 8 MiB |
| Vertex and index buffers (52k vertices, measured 1.2 MiB; was ≈ 128k, ≈ 6 MiB) | ≈ 1.2 MiB |
| vitaGL internal pools (to measure) | ≈ 16 MiB (M7 7.3, D-157: CDRAM pool 72 MiB, of which about 45 MiB measured in use at 4x MSAA; RAM pool 56 MiB, of which about 37 MiB in use, 32 MiB of it vitaGL's circular temporary pool; post-port 48 MiB and 24 MiB, D-176 item 14) |
| **Total** | **≈ 60 MiB** — about half of CDRAM, leaves room for Containment Breach later |

**Main RAM budget (estimates):** audio ≈ 51 MiB (§12.2, incl. menu music), collision meshes
≈ 5 MiB, game state and snapshots < 4 MiB, code + libraries ≈ 10 MiB, loader staging buffers
freed after Play. Total under 100 MiB.

---

## 12. Asset formats and sizes

Converted offline by `tools/` (Python, WSL) from `reference/original/` (never modified) into a
packed asset tree. Paths lowercased and space-free. Numbers below cover **used assets only**
(§13 lists unused ones) and come from `tools/asset_inventory.py` plus size calculations;
the converter will print exact figures.

### 12.1 Images and textures

| Kind | Format | Notes | Size |
|---|---|---|---:|
| 3D textures without alpha (30 used in total) | **DXT1** (BC1), full mip chain | Masked textures (flag 4: black = transparent) use DXT1's 1-bit alpha, which represents Blitz masking exactly | ≈ 14.9 MiB for all 30 incl. DXT5 ones |
| 3D textures with alpha (glimpse PNGs, flag 2) | **DXT5** (BC3), mips | | (included above) |
| Sizes | Power of two, max 1024 | Blitz stretches non-POT textures **up** to the next POT (567 → 1024). Decided (P-04, 2026-12-01, D-118): the converter writes the 567×567 NPC textures as 512×512 into the game's asset directory (invisible at 960×544, 4× less memory); nothing is resized at run time. | |
| 2D full-screen images (`intro1–5` 1920×1080, `scplogo.png` 1280×720) | DXT1 / DXT5 at **screen size** (960×540) | Downscaled offline; padded to POT if NPOT compressed textures prove unsupported (S-2), padding cost included | ≈ 3.5 MiB |
| Loading/ending images (`scp.jpg`, `scpdone.jpg` 640×480) | DXT1, native size | `scp.jpg` is the original's loading screen; kept as ours | ≈ 0.5 MiB |
| Main-menu background (new, pre-rendered later by owner) | DXT1, 960×544 | Static image, one per language only if it contains text | ≈ 0.5 MiB |
| Fonts | A8 atlases + metrics (entry type `font`, D-131) | Pretext 128 (signs, "PAUSED", "YOU DIED"): **1.335 MiB measured**, 1024×1024 with 11 mips; Liberation Mono 18 (HUD): **0.017 MiB measured**, **0.034 MiB** since step 3.5 (Russian alphabet and two button symbols, 163 glyphs, 128×256); menu font with Cyrillic (2 sizes): not chosen yet | 1.35 MiB measured + the menu font |
| LiveArea, manual | PNG (system formats) | Already in `sce_sys/` | — |

For comparison, the same 30 textures uploaded as RGBA8 at Blitz's POT sizes would need about
117 MiB.

### 12.2 Audio

Mixer: SoLoud, 44.1 kHz stereo, native Vita backend. Codec on disk: **Ogg Vorbis** (already the
original's format; SoLoud decodes it natively; sample-accurate looping, unlike MP3, which the
web port used for browser reasons). No re-encoding of original Ogg streams (no generation loss).

| Group | Rule | Storage at runtime | Size |
|---|---|---|---:|
| **Short SFX** (≤ 5 s; steps, clicks, stings) | Decoded **offline** to 16-bit PCM in our own small container; sounds used with `Load3DSound` downmixed to mono (3D sounds are mono in Blitz's FMOD 3); 48 kHz files resampled to 44.1 kHz | Custom SoLoud `AudioSource` holding **int16** (SoLoud's `Wav` stores float32, twice the size) | ≈ 11.7 MiB RAM (≈ 12 MiB in the package) |
| **Medium SFX** (> 5 s, up to 20 s, not music: ambients, voices, radio) | Original Ogg bytes | Compressed in RAM, decoded while playing (`WavStream` from memory) on core 2 | 5.5 MiB measured (46 entries, English set; M2 step 3). The earlier ≈ 20.5 MiB was wrong: all used English `.ogg` files total 22.1 MiB, music 15.1 |
| **Music** (17 streamed/long tracks, 19.3 min) | Original Ogg bytes | Compressed in RAM (`WavStream` from memory) | ≈ 15.1 MiB |
| **Main-menu music** (new, owner provides) | Ogg Vorbis q5, 44.1 kHz stereo, with a loop point | Compressed in RAM while in the menu, seamless loop | ≈ 3–4 MiB for 3 min |
| Russian overlay (voiced lines, two ambients, two event sounds) | Same rules per file | Replaces the English entries when Russian is active | measured by the tool |

Why not decode everything: all 93 short SFX decoded to float would take 143 MiB; as int16 mono
where possible 62.8 MiB. The 5-second split keeps decoding on the mixer to a few streams at
once. Active voices: SoLoud default is 16; raise to 32 if the original ever plays more at once
(measure; `AmbientSFX`, steps and events overlap).

3D audio: `CreateListener(camera)` with Blitz defaults (rolloff 1, doppler 1, distance scale 1)
maps to SoLoud `set3dListenerParameters` + `INVERSE_DISTANCE` attenuation, min distance 1.
`EmitSound` follows the emitter entity every tick. Verified by ear against the original on PC.

### 12.3 Meshes

| Kind | Format |
|---|---|
| Static rooms and props (47 used `.x` files and `endingScene.b3d`: **measured 52,105 vertices, 32,182 triangles, 1.23 MiB** stored, M2 step 4; the earlier ≈ 128k vertices and `map20.x` at 8 972 could not be reproduced: `map20.x` has 2 989) | Own binary (D-129, [ASSETS.md](ASSETS.md#static-meshes-m2-step-4)): nodes, surfaces grouped by brush, per surface positions f32×3, UV0 f32×2, colour RGBA8 only when a vertex is not white (none are), UV1 only for `endingScene` (lightmap). No normals (no lights in the game). u16 indices. Blitz axes, winding, vertex and triangle order kept; the surface order is the file's material order (the original's is heap dependent). |
| Skinned (`mental.b3d`: **measured 3,348 vertices, 5,412 triangles, 36 nodes, 35 bones, 305 frames, 1,905 position, scale and rotation keys each, 230,272 bytes (0.22 MiB)**, M2 step 5) | Same plus 4 × u8 bone numbers + 4 × u8 weights per vertex (sum 255), a skin section with per-object inverse bind transforms and the keys as Blitz holds them after loading (D-130, [ASSETS.md](ASSETS.md#skinned-mesh-m2-step-5)). Every vertex has one bone. |
| Collision | Triangles per mesh in Blitz `MeshCollider` input order (surfaces, then triangles of the same entry, no second copy); the tree is built at load by the ported code (deterministic) |

Vertex and index data **1.2 MiB measured** (was estimated at 3–4 MiB) in CDRAM; collision input for
one copy of every model 0.8 MiB (positions and indices; the number of copies and the tree are an
engine matter).

### 12.4 Package

Everything converted is packed into a few uncompressed, 4 KiB-aligned pack files read with large
sequential reads: `menu.pak` (menu set), `game.pak` (language-neutral gameplay set), `en.pak` /
`ru.pak` (the language overlay). The earlier estimate of ≈ 85–95 MiB was too high: the four packs
measure 58.2 MiB together (M2 step 7, [ASSETS.md](ASSETS.md#build-integration-m2-step-7)), so the VPK is about
59 MiB if the packer stores them, about 42 MiB if it deflates them.

---

## 13. Unused, missing and odd assets

**Unused — not shipped** (33 files, found by `tools/asset_inventory.py`; nothing loads them):

| Kind | Files |
|---|---|
| Textures | `GFX/barrel.jpg`, `blackmask.png`, `bloodwall.jpg`, `brickwallbump.jpg`, `bump.jpg`, `concretefloor2.jpg`, `dirtymetal.jpg`, `light1.jpg`, `lightcone.png`; `GFX/map/Door01.jpg`, `SH3.png`, `Spinnen_Bein_tex.jpg`, `Spinnen_Bein_tex_COLOR_.jpg`, `Spinnen_Bein_tex_COLOR_.png`, `haar_detail_NRM.jpg` |
| Meshes | `GFX/endindScene.x`, `ending2.x`, `endingScene.x`, `endingscene2.x`, `lightcone.b3d`, `map.b3d`, `map24.x`, `map25.x` (0 bytes), `mapend.x`, `maze.x`, `stairs.x`, `stairs2.x`, `test.x`; `GFX/map/Door.3ds`; `GFX/npc/player.b3d` |
| Other | `GFX/new scene.dxs` (editor scene), `SFX/Monsters/Derp/Ambient9.ogg`, `SFX/PDrumble.ogg` |

Full list with paths: `python3 tools/asset_inventory.py --list`.

**Unused after our changes — not shipped:**

| Asset | Why |
|---|---|
| `GFX/launcher*.jpg/png` (7 images) | The Windows launcher is replaced by the main menu |
| `GFX/npc/player.jpg` | Multiplayer avatar only (`game.bb:1596`, `server.bb`) |
| `bumpmapping.bb` code | Included but never called |
| `DrawFloorMarkers`, `CheckHit`, `WordWrap`, `Download`, `GetMentalRoomMesh` | Dead functions ([SOURCE_MAP.md](SOURCE_MAP.md)) |
| `server.bb` networking | Multiplayer not ported now (§21); its solo-relevant globals are ported |
| `options.ini`, `icon.ico`, `Chatlogs/` | PC runtime files (the Windows `.exe` and `fmod.dll` are removed from the repository) |

**Missing in the original** (referenced but not shipped): `GFX/Courier.ttf` (Windows substitutes
a system font, §10), `SFX/Monsters/act_radio6.ogg` and `SFX/Events/transision.ogg` (loaded into
globals but never played; Blitz returns null handles silently, the port does the same).

**Odd:** `pretext.ttf` in code vs `Pretext.TTF` on disk; five music files with spaces in their
names; `.x` files referencing textures by name next to the model. The converter normalises all
of these.

---

## 14. Loading: fast menu, full preload on Play

No lazy loading and no LRU cache. Two fixed resident sets:

| Set | Loaded | Contents | Target |
|---|---|---|---|
| **Menu set** | At boot, behind the splash screens (D-154) | Menu background, logo, menu font, UI sounds (`Button.ogg`), menu music, settings | Main menu < 3 s after Start |
| **Game set** | When the player presses **Play** (after choosing a section) | Every texture, mesh, collision mesh and sound the game can use, for the active language; then map generation (`CreateMap` → 210 floors, RNG) | First gameplay frame < 5 s |

Play loading screen: the original shows `GFX/scp.jpg` while it loads (line 376); the port shows
the same image with a thin progress bar (as built in step 3.5: `scp.jpg` centred, a 3 px grey bar at the bottom of the
picture's width, redrawn between loading steps). All three cores work (§4): about 75 MiB of sequential
reads, GPU uploads on core 0.

After returning to the menu, the game set stays resident, so the next Play only regenerates the
map (about 1 s). It is unloaded and reloaded only when the language changes.

Event-time loads in the original (e.g. `LoadTexture("GFX\brickwall.jpg")` inside
`UpdateFloors`, line 2910) become lookups into the preloaded set, which matches Blitz's own
texture reuse by file name.

---

## 15. Game flow and screens

```
Boot (TODO.md) → splash → [first launch: language auto, brightness/gamma calibration]
   → MAIN MENU ──► Section selector ──► loading (scp.jpg) ──► intro (if Upper sector) ──► game
        │                                                              │
        ├─► Settings (shared component)                       PAUSE ◄──┘ (Start)
        ├─► Credits / licences                                  ├─ Resume
        └─► Manual (system e-manual)                            ├─ Settings (shared)
                                                                └─ Quit to main menu (confirm)
```

### 15.1 Main menu (replaces the launcher)

- **Static pre-rendered image** 960×544 (owner renders later; placeholder until then) with the
  game logo; menu items on top.
- **Looping music** (owner downloads later): Ogg Vorbis, seamless loop point, fades in when the
  menu appears and out on Play.
- Items: **Play**, **Multiplayer** (shown but disabled for now, D-104), **Settings**, **Credits**, **Manual** (opens the system e-manual). No Quit item:
  on the Vita the PS button closes apps (console convention). (P-05, approved 2026-12-01, D-119)
- Navigation with D-pad/left stick, confirm/cancel per the system's enter-button setting
  (Cross or Circle); touch optional in the menu only (D-113).

### 15.2 Section selector

Replaces the launcher's Area/Sector buttons (lines 96–190):

| Section | Starts at | Original spawn | Intro |
|---|---|---|---|
| The First — Upper sector | Floor 1 | (−2.5, −1.3, −0.5) | Yes (skippable) |
| The First — Lower sector | After the transition (floor 50) | (7.7, −98.5, −13.0) | No |
| The Second | Second area (floor 140) | (0.5, −280.5, −0.5) | No |

**Built in M5 step 5.1** (`Run::StartRun`; since M6 step 6.3 the debug menu's *Run* page chooses the section, the menu with locks is step 6.4). Progress as in the original: reaching the transition records "Lower" (line 3647); finishing the
first area records "The Second" (line 4041). The original launcher lets anyone pick any section
freely. Decided: sections not reached yet show as locked ("???") with an **Unlock all
sections** option in Settings for players who already finished the PC version. (P-06, approved 2026-12-01, D-119)

### 15.3 Settings (one component, reachable from the main menu and the pause screen)

| Group | Setting | Values | Original |
|---|---|---|---|
| Display | Brightness (game lighting) | 10–150 | `brightness`, launcher + pause |
| Display | Display gamma | 0.8–1.6, step 0.05; slider in Settings from 6.5 (D-148), first-launch calibration screen built 2026-12-12 (D-170) | new |
| Display | Mode | Performance 60 fps / Battery saver 30 fps (§3) | `framelimit` 60/30 |
| Controls | Look sensitivity | Original range (pause `-`/`=` steps) | `sensitivity` |
| Controls | Invert look Y | on/off | `invert mouse y` |
| Controls | Stick dead zone | none: always on, fixed small inner and outer dead zone (owner, 2026-12-03; TODO) | new |
| Audio | Master, Music, Effects volume | 0–100 % | new (original: music on/off) |
| Gameplay | Skip intro | on/off | `skipintro` |
| Gameplay | Unlock all sections | on/off (P-06) | — |
| Language | Language | Automatic / English / Русский | new |

**Language in game:** the dropdown is shown **disabled** in the pause screen with the hint
"Change the language from the main menu — game assets for the current language are already
loaded." (localised). Everything else applies immediately in both places.

### 15.4 Pause screen

Original (lines 887–962): world frozen behind a 0.97 feedback blur, "PAUSED" in Pretext, Esc to
resume, Space to quit, `-`/`=` for sensitivity; some floors refuse to pause ("Can't pause on
this floor", lines 963–984, 1843–1848).

Port: the same frozen, blurred frame and "PAUSED" title, plus a vertical menu: **Resume**,
**Settings**, **Controls** (button map), **Quit to main menu** (confirmation dialog). Start
opens and closes it. The "can't pause on this floor" rule is gameplay and stays. The simulation
does not tick while paused.

Suspend (PS button, sleep): the app is frozen by the system and the tick clock does not advance,
so the run continues where it stopped. On resume, the game opens the pause screen if pausing is
allowed on that floor; otherwise it continues as the original would. Audio pauses with the app.

### 15.5 Death, restart, endings, intro

- `Kill()` (5429) → "YOU DIED" → `RestartGame` (5348), which regenerates the whole map and
  respawns at the section start. Same RNG calls, same timings. **Step 5.2 (not built, not run):** the camera falls for 89 ticks, the
  light goes red and black until tick 240, the screen from tick 241 (the loop of 5482-5530 as a state of the tick, a pass every 20 ms,
  the text fading in from black); Start restarts, the enter button (after it was up once) quits; `RestartGame` resets what the original
  resets and keeps the rest; the RNG is not reseeded; no extra `Rand` (proven against the original text, D-143).
- Intro (758–801) and the two endings (`ACT_ENDING`, `ACT_ENDING_2`) are ported as sequence
  states (§5). **Intro skip (owner, 2026-12-04): both ways work, so players are not confused:** hold the
  skip button for 1 s (a prompt with a filling bar), OR press it three times (after the first press a prompt
  counts down the presses that remain). Only if the player has seen the intro once or enabled Skip intro.
  Built in M6 step 6.5.
  **Step 5.4 (not built, not run; D-145):** the done screen and the intro (`intro_loop.h`), the first ending's white-out and the second
  ending's credits (`ending_loop.h`, sequences of passes on the original's clock, `sequence_clock.h`) are ported and proven against the original text;
  the skip by a held Cross and the saving of what the player has seen are M6 (no settings yet); the Russian voice needs the language switch of M6.

---

## 16. Localisation

- **Languages:** English, Russian. The original's Russian release differs in 35 media files
  (intro images, `scp.jpg`, `scpdone.jpg`, `label.jpg`, voiced lines, two ambients, two event
  sounds); in-game texts are English in both. The new menus are fully translated.
- **Automatic detection:** `SCE_SYSTEM_PARAM_ID_LANG` — Russian → `ru`, any other → `en`.
  Stored setting: `auto` (default), `en`, `ru`.
- **Manual selection:** Settings → Language, **main menu only** (§15.3).
- **Runtime swap (in the main menu):** strings, menu font atlas pages, and language-specific
  menu images switch immediately; the language-specific game assets (`en.pak`/`ru.pak`) are
  swapped by unloading the resident game set, which the next Play reloads.
- **Lookups:** the asset tool generates a manifest mapping every logical asset id to the English
  file and, where it exists, the Russian override. The game asks for logical ids only.
- **Strings:** one UTF-8 table per language (`strings/en.txt`, `strings/ru.txt`) compiled into
  the packs; a check fails the build if a key is missing in either language.
- **Menu font:** Liberation Mono (Latin and Cyrillic, OFL; D-148 item 2), baked at two sizes.

Decision D-106 (ship the Russian content) is answered by this plan: one build, both languages.
(P-07, approved 2026-12-01, D-106)

---

## 17. Controls

The original reads digital keys and mouse deltas. Analog inputs are converted so that gameplay
values stay identical.

| Action | Original | Vita | Conversion |
|---|---|---|---|
| Move | WASD / arrows (`KeyDown`) | Left stick (and D-pad) | Stick → 4 digital directions with a dead zone and 45° sectors; **speed never scales with stick tilt** (1:1 speeds) |
| Look | Mouse (`MouseXSpeed/YSpeed`) | Right stick | Stick → virtual mouse delta per tick (response curve, sensitivity setting), then the original `MouseLook` maths unchanged (5-sample average × 0.3 × sensitivity, pitch −50…+30) |
| Sprint | Left Shift | **L** (hold); on PS TV also **L3** (hold) | Same stamina rules |
| Interact (buttons in the world) | Left mouse (`MouseDown(1)`) | **R** or **Cross** (hold) | Same `EntityInView` + distance checks |
| Pause | Esc | Start | |
| Skip / confirm in sequences | Space | Enter button (Cross, or Circle if the system is set that way) | |
| Sensitivity in pause | `-` / `=` | Settings slider | |

Rear touch is not used (accidental touches in a horror game). Front touch: menus only (D-113).
The Vita handheld has no L3/R3 (the sticks do not click, and the rear touchpad is not a button).
L3 exists only on PS TV with a DualShock 4, so it is a second binding of the same sprint input.
The first playthrough shows control hints for the first few seconds only (flag in the save data,
§19). Approved 2026-12-01 as D-105 (P-08); the manual's controls page follows it.

---

## 18. Core mechanics to port

All ported 1:1 from `game.bb`; line ranges in [SOURCE_MAP.md](SOURCE_MAP.md). **M5 step 5.1 has ported (passed on the Vita):** map generation, player movement, sprint and stamina, mouse look, atmosphere (fog breathing, match flicker, ambient sounds), zoom, music selection, the input history, pause, and the dispatcher of the floor events (empty handlers). **Step 5.2 has ported (not built, not run):** `CreateEnemy` and `UpdateEnemies`, `UpdateGlimpses`, `Kill` with the death screen, `RestartGame`, `TeleportToFloor` as the real function (all proven against the original text on the host). The rest of the table is steps 5.3 and 5.4.

| Mechanic | Lines | Key details |
|---|---|---|
| Map generation | `CreateMap` 2219–2797, `CreateFloor` 2042–2119 | 210 floors (`flooramount`); first area 0–135, second area 140–170; even floors at (0, −2n, 0), odd floors turned 180° at (8, −2n, −7); event table `FloorActions`/`FloorTimer` drawn with `Rand` in fixed order; floor signs (§10) |
| Floor events | `UpdateFloors` 2885–5339 | 56 `ACT_*` events; part A runs for **all** floors with an active timer, part B for the player's floor. Fixed floors: 1 PROCEED, 7 LOCK, 50 TRANSITION, 92 ELEVATOR_START, 126 ELEVATOR_END, 127 ENDING; ENDING_2 in the second area. Full table in SOURCE_MAP. |
| Player movement | 1124–1208, 1216–1262 | Collider ellipsoid, gravity, slide response 2 against `hit_map`, head bob, step/run sounds, fall death, camera = collider + 0.58 |
| Sprint and stamina | 1042–1106 | Speed × 1.7, `Stamina`, `StaminaOverload` up to 140, exhaustion blur, `StaminaTimer` |
| Mouse look | `MouseLook` 1886–1941 | Averaged deltas, pitch clamp, `RotateEntity camera, pitch+20, yaw, -yaw/2` |
| Atmosphere | 1034–1040, 1114–1122, 1227–1232 | `FogTimer` fog breathing, match/lighter flicker via `AmbientLight` (`MatchTimer`), random ambient sounds |
| Zoom | 1205 | `CameraZoom 1 + Abs(ZoomTimer/3000)` |
| Music | 1008–1031 | Track choice by depth/area, fade-in, `DeepMusicON` |
| Enemies | `UpdateEnemies` 1943–2000, `CreateEnemy` 2002–2040 | Mental (skinned), Redmist, Clothwander ×4, 173, eye killer, unknown; `EntityVisible`/`EntityInView` driven behaviour. **Step 5.2 (not built, not run):** `game/enemy_loop.h`; pool of 16, estimated worst case about 12 alive (docs/ARCHITECTURE.md "Enemies, glimpses, death and restart"); the object variables are `HandlePool` handles |
| Glimpses | 2129–2182 | Sprites that vanish when seen; sounds. **Step 5.2:** `UpdateGlimpses` ported (`Rand(0,15)` drawn for every glimpse in the window every tick, no short circuit) |
| Radio | events RADIO2–4 | Voiced lines (localised) |
| Input history | 1213–1257 | 60-tick history of directions/buttons/positions used by events; ported as is |
| Pause | 887–984 | §15.4 |
| Death and restart | `Kill` 5429, `RestartGame` 5348 | Full regeneration, respawn per section. **Step 5.2:** `game/death_loop.h`; the death screen is a state of the tick (one pass per 20 ms), Start restarts, the enter button quits |
| Endings | `ACT_ENDING`, `ACT_ENDING_2` | Sequence states, white fog, `endingScene` lightmapped mesh |
| Progress | 3647, 4041 | Saved to save data (§19) instead of `options.ini` |
| Feedback blur | `dreamfilter.bb`, 1285–1302 | Power per state (§8) |
| Vignette | 659–670 | §7.5 |

---

## 19. Save data

Settings and progress are both stored through the system save data API (D-114, D-148; no settings file) in the app's save data directory (mounted as
`savedata0:`), so it appears in the system's save data manager and is copied by the system's
backup tools. Settings and progress only — the original has no mid-run saves (death and Quit
regenerate the map), and the port keeps it that way.

**Files**

| File | Contents |
|---|---|
| `savedata0:/save_a.bin`, `save_b.bin` | Two alternating copies; the newer valid one is used (power-loss safe) |

**Layout** (little-endian, fixed size, versioned):

```c
struct SaveHeader {             // 32 bytes
    char     magic[4];          // "S087"
    uint16_t version;           // 1
    uint16_t headerSize;        // 32
    uint32_t payloadSize;       // sizeof(SavePayload)
    uint32_t sequence;          // incremented on every write; higher = newer
    uint32_t payloadCrc32;      // CRC-32 of the payload
    uint8_t  reserved[12];
};

struct SaveSettings {           // what options.ini held, plus console settings
    uint8_t  language;          // 0 auto, 1 en, 2 ru
    uint8_t  powerMode;         // 0 performance (60), 1 battery saver (30)
    uint8_t  invertLookY;       // 0/1
    uint8_t  skipIntro;         // 0/1
    int16_t  brightness;        // 10..150 (original semantics)
    uint16_t gammaX100;         // 80..160
    float    lookSensitivity;   // original "sensitivity"
    uint8_t  deadZoneUnused;    // was the dead-zone setting; fixed dead zone since 2026-12-03 (TODO)
    uint8_t  volMaster, volMusic, volEffects;   // 0..100
    uint8_t  unlockAllSections; // P-06
    uint8_t  controlHintsShown; // 0/1, D-105: first-playthrough hints already shown
    uint8_t  calibrationDone;   // first-launch gamma screen shown
    uint8_t  reserved[22];
};

struct SaveProgress {
    uint8_t  reachedLowerSector;   // original: sector = "Lower"
    uint8_t  reachedSecondArea;    // original: area = "The Second"
    uint8_t  lastSection;          // 0 upper, 1 lower, 2 second (menu default)
    uint8_t  introSeen;
    uint32_t endingsSeen;          // bit 0 ENDING, bit 1 ENDING_2
    uint32_t deaths, runsStarted;  // statistics for a future stats screen
    uint32_t deepestFloor;
    uint8_t  reserved[44];
};

struct SavePayload { SaveSettings settings; SaveProgress progress; };
```

Rules: write only on change (leaving Settings, progress events), never every frame; write the
older slot, then it becomes current. On load: pick the slot with a valid magic, version and CRC
and the higher sequence; if none is valid, start with defaults and tell the player once with a
system dialog (no crash). Newer versions append fields inside `reserved` or bump `version` with
an explicit upgrade function.

**Built in M6 step 6.2 (D-149):** `src/core/save_data.*`, `src/platform/save_data.*`; the file is 137 bytes (payload 105: the
structs above are written field by field, not copied) and every offset is in [ARCHITECTURE.md](ARCHITECTURE.md#save-data-m6-step-62-d-149-plan-section-19-d-114-d-148-item-1).

---

## 20. Console polish

Compared with the original PC game:

- Main menu instead of a Windows launcher; section selector; proper pause menu; settings from
  menu and pause; confirmation before quitting a run.
- No black screens: boot image within 1 s, splash screens, loading progress (TODO.md).
- Enter button follows the system (Cross/Circle); all prompts show Vita button icons.
- System dialogs for errors (missing data, damaged save) in the system language.
- Suspend/resume safe at every point; auto-suspend disabled only while playing.
- Native 960×544, 60 fps, MSAA, Hor+ widescreen.
- Display gamma calibration on first launch.
- Russian voices and texts in the same build with automatic detection.
- System e-manual, update history, LiveArea (done).
- Intro skip by holding or by pressing three times (§15.5), volume sliders, battery saver mode.
- Developer tools stay in the shipped game behind a hidden debug menu (D-146, M6 step 6.3):
  performance overlay (frame, tick, GPU time, CDRAM/RAM use), event/floor inspector, fixed seed,
  noclip, the test views.

---

## 21. Future improvements (not in scope now)

**Post-port improvements decided in principle by the owner (2026-12-03):** skip the intro by pressing a
button three times with a countdown prompt, and saving between floors with a save icon, two alternating
files and deletion on death. Details and open questions: [TODO.md](TODO.md#post-port-improvements-over-the-original-owner-2026-12-03-decide-later).

**Distance cut-off for line-of-sight checks (owner, 2026-12-04).** `EntityVisible` between two entities further apart than
the longest distance across one floor (start point to the opposite end point) answers "not visible" without geometry tests, so
a far-away or fallen enemy cannot make the visibility checks expensive (step 5.3 found 51-57 ms ticks). A logic change: its own
decision and the owner's test, after the port. Details: [TODO.md](TODO.md) post-port item 5.

**Blur must not build up during the pause (owner, 2026-12-03).** In the original the pause loop (`game.bb:887-934`) calls `UpdateBlur(0.97)`
on every pass (891) and sets `BlurTimer = 250` (892), so the longer the pause lasts the stronger the blur, and on resume it is very heavy and
fades back over time (1285-1302). The port copies that. A post-port improvement: hold or reset the blur power on pause and resume. Presentation
only; to be decided and tested by the owner. Details: [TODO.md](TODO.md#post-port-improvements-over-the-original-owner-2026-12-03-decide-later) item 4. **Built 2026-12-12 (batch 2, [D-171](DECISIONS.md)):** a capped build-up that is visible while paused (as on the PC) and a recovery in 0.15 s; waiting for the owner's Vita test.

**Mipmaps for the floor signs (owner, 2026-12-03).** The original's sign canvas is `CreateTexture` with no mip
chain (`game.bb:2098`, D-138 item 2), so signs shimmer at a distance; the port copies that. A post-port
improvement: sample the sign texture and the glyph atlas trilinear (both already have mips; the atlas is
bleed-free to level 3). Presentation only (D-126), with its own decision and the owner's test.

**Anisotropic filtering (owner, 2026-12-02).** The original samples every texture trilinear without
anisotropic filtering (Blitz3D's D3D 7 stage defaults, `gxscene.cpp`), so floors and walls seen at
grazing angles blur; the owner finds it very noticeable on the Vita. A post-port improvement over the
original: enable anisotropic filtering for 3D textures if vitaGL/the GPU support it, measure the cost
(D-108), and let the owner compare. Presentation only (D-126), never part of the faithful port.
**Not possible through GXM ([D-172](DECISIONS.md), rejected 2026-12-14):** vitaGL accepts only an anisotropy of 1, the GXM validator rejects the min filter value 2 and bit 14 on every descriptor, `sceGxmTextureSetAnisoMode` is not in firmware 3.65 (the owner's crash dump), and the "hardware anisotropic" min filter value 3 of other ports is point sampling (the owner's A/B). **Built instead ([D-173](DECISIONS.md), batch 2, owner request 2026-12-14):** a small negative texture LOD bias on the 19 world and model textures with mips, in both profiles, through vitaGL's `GL_TEXTURE_LOD_BIAS` (1/8 mip level per step); **-0.5 level is locked after the owner's Vita A/B (0 / -0.25 / -0.5 / -0.75 at one spot; -0.75 starts shimmering)**. **Future (proposed, not built, [D-174](DECISIONS.md)):** a shader-based anisotropic approximation, several taps along the major axis of the footprint in `world_ffp` / `world_ffp_lm`, possibly Performance only; GPU cost per pixel on a GPU-bound game, needs a Shader Baker round on the Vita. **Tested again on 2026-12-22 and closed** ([report](research/ANISOTROPIC_FILTERING.md)).

**Multiplayer.** The original has a multiplayer mode in `server.bb` (UDP streams, a text
protocol, chat, a "spook" admin menu, AFK handling, `ACT_WALK`/`ACT_DARKNESS` spooks). Not ported
now. Options for later, in order of effort:

| Option | How | Notes |
|---|---|---|
| Vita ↔ Vita, **ad hoc** (no router) | `SceNetAdhoc` / `SceNetAdhocMatching` | Local play like PSP-style ad hoc; homebrew-friendly; needs the protocol reimplemented on ad hoc sockets |
| Vita ↔ Vita over **LAN (Wi-Fi)** | BSD sockets (`SceNet`), UDP, host on one Vita | Close to the original design |
| **Cross-play with PC v4.1** over LAN | Speak the original UDP text protocol exactly | Possible in principle because the protocol is in `server.bb`; needs the same map string and version string "v4.1" |
| Internet | Not planned (no servers, homebrew) | — |

The `ATTRIBUTE` flag "no communication zone" (0x8000) would have to be removed from
`param.sfo` for networking.

Other ideas: subtitles for voiced lines (EN/RU), touch-based menu gestures, a statistics screen
(the save already records counts), photo mode. (Rumble is not possible: the handheld has no
vibration motor.) Then the engine moves on to SCP – Containment Breach.

---

## 22. Milestones

| # | Milestone | Done when |
|---|---|---|
| M0 | **Spikes** | S-1 MSAA + offscreen scene + history copy in vitaGL; S-2 NPOT DXT support; S-3 clocks set/read on hardware; S-4 SoLoud pinned to core 2 with an int16 source; S-5 precompiled `.gxp` loaded with `glProgramBinary` on a console with `libshacccg.suprx` renamed. Results recorded in DECISIONS. **Done 2026-12-01** (all five passed on a Vita Slim; D-101, D-102, D-108). |
| M1 | Platform + core | vitaGL (own build, no splash) linked, clocks, controls, threads with affinities, tick clock, Blitz RNG/maths/strings with unit tests against values from the Blitz sources |
| M2 | Asset pipeline | Converters for textures, meshes, audio, fonts, packs, manifest; CDRAM/RAM budget report; unused-asset list in sync with §13  **Done 2026-12-02** (steps 1-7; packs checked on a Vita Slim, D-132). |
| M3 | Engine render | `world_ffp` variants, fog, blending, camera FOV (§7.4), culling (§9), floor window, signs (§10); first area walkable as a static scene at 60 fps |
| M4 | Engine physics, animation, audio | Ported collisions, picks, `EntityInView`, animation + GPU skinning, engine audio (SoLoud). **Done 2026-12-03** (steps 4.1-4.3, all passed on a Vita Slim; D-139, D-140, D-141). |
| M5 | Game logic | Generation, player, events, enemies, glimpses, music, death/restart, endings — all of `game.bb` solo. Steps 5.1-5.4 below. **Done 2026-12-04** (all steps passed on a Vita Slim; D-142 to D-145). |
| M6 | UI | Boot sequence, main menu, section selector, settings, pause, localisation, save data; **the debug menu (D-146)**: all developer tools stay in the game, hidden by default, enabled by a four-button and disabled by a two-button combination, one menu for overlays and modes (noclip, floor jump, event force, enemy spawner, test views) instead of the Select chords and the always-on debug text; fix the skinning view placing models in the walls |
| M7 | Polish and tuning | Clock tuning (§3), MSAA choice, budgets, battery saver, LiveArea screenshots, manual update |
| M8 | Release candidate | Full playthroughs EN/RU on hardware in both power modes; credits and licences complete |

---

### M3 worker steps (agreed 2026-12-02)

**M3 is done (2026-12-03):** steps 3.1-3.6 passed on the owner's Vita Slim and are merged.

One worker session and one pull request per step; every step is critical (rendering and
shaders), so the owner tests each on the Vita before it is merged. Shaders are baked on the
owner's Vita by the Shader Baker (D-101), so each new or changed shader costs a round trip.

| Step | Content |
|---|---|
| 3.1 | Shader set and baker: production Shader Baker (sources in `src/engine/render/shaders/`, `.bin` + manifest with source hashes, stale-binary build check); the game loads every program at boot and logs it; first versions of all §8 shaders except `world_skinned` (M4) |
| 3.2 | GPU resources from the packs: DXT textures with mips and Blitz sampler state, mesh buffers, font atlases; large direct reads measured against `fread` (TODO "Asset loading speed"); test screen |
| 3.3 | Blitz camera, entities and render states: transforms, `CameraZoom`/`CameraRange`, Hor+ render frustum and 4:3 logic frustum (D-117, OB-012), fog, `AmbientLight`, brush/`EntityFX`/`EntityBlend`/`EntityOrder`, Blitz draw order and culling faces, MSAA scene target and final pass; free-camera test room. **Status:** implemented and syntax-checked, not yet run on a Vita; proposal D-135 |
| 3.4 | Stacked floors (original placement, fixed test layout; map generation is M5), floor/frustum/fog-distance culling and the floor window (§9), frame-time and draw-call log as D-108 evidence, the D-108 render profiles with a live switch. **Status:** implemented and syntax-checked, host tests of the rules, not built, not run on a Vita; proposal D-136 |
| 3.5 | 2D layer and effects: `DrawImage`, `Text` with baked fonts and Blitz centring (D-131), vignette (§7.5, OB-003 as is), `dreamfilter` blur, fades, `post_final` gamma. **Status:** implemented and syntax-checked, not built or run (D-137 Proposed); also D-123 option A (covered prompt, string table, Cyrillic HUD font, enter button) and the MSAA diagnostics |
| 3.6 | Floor signs (§10): shared `sign.jpg`, `CreateCube` UVs, Pretext glyph quads with `sign_text`, exact fog; also the Vita pause / death prompts (Start symbol) and the logo check. **Status:** passed on the Vita (2026-12-03), merged; D-138 accepted. The shared logo with text labels is approved and left in TODO |

Not in M3: collisions, picks, `EntityInView` and animation (M4); generation and game logic (M5);
menus and settings (M6). The M3 test camera is a debug free camera; it stays in the game behind the debug menu (D-146).

### M4 worker steps (agreed with the owner 2026-12-03)

**M4 is done (2026-12-03):** steps 4.1-4.3 and the 4.1 follow-up passed on the owner's Vita Slim and are merged.

One worker session and one pull request per step; all three are critical, so the owner tests each on the Vita before it
is merged. Engine audio was in no milestone; the owner moved it into M4 (4.3) so that M5 is game logic only.

| Step | Content |
|---|---|
| 4.1 | Collisions, picks, `EntityVisible`, `EntityInView`: `engine/collision` (ellipsoid sweep with the slide responses, `MeshCollider` tree, `UpdateWorld` order, `LinePick`, line of sight, the rest-pose box test), the broad phase, the frame-limit rhythm, a debug WALK mode in the render test. **Status:** passed on the Vita (2026-12-03), merged; D-139 accepted. Step 4.1b (hidden floors in picks, two debug-walker respawn bugs, D-139 follow-up) is built and waits for the owner's console test |
| 4.2 | Animation and GPU skinning: the Blitz animator (`SetAnimTime`, `AnimTime`, the game's `Animate2`, key interpolation as Blitz), bone matrices built on the simulation thread and passed in the snapshot, the `world_skinned` shader (full 32-bit float; one bake round on the owner's Vita, D-101), `mental.b3d` loaded once and instanced, culling box = rest-pose box plus a margin measured over the animation, the hierarchy of `spider.x`; also the approved shared logo with the `scp.jpg` label as text (`TODO.md`). **Status:** passed on the Vita (2026-12-03), merged (PR 36); D-140 accepted |
| 4.3 | Engine audio (SoLoud, `engine/audio` only): `LoadSound`/`Load3DSound`, `PlaySound`/`EmitSound`, `StopChannel`, `ChannelPlaying`/`Volume`/`Pan`/`Pitch`, `CreateListener` with Blitz's 3D rolloff (`bbaudio.cpp`), the command queue from the simulation and the mirrored channel state, Ogg streaming for music, silence on pause and sleep; a sound test page. **Status:** passed on the Vita (2026-12-03), merged (PR 33); D-141 accepted |

### M5 worker steps (proposed by the maintainer 2026-12-03)

**M5 is done (2026-12-04):** steps 5.1-5.4 passed on the owner's Vita Slim and are merged; the whole solo game runs, from the intro to both endings.

One worker session and one pull request per step; all are critical (game logic, input, boot flow, audio use), so the owner tests
each on the Vita before it is merged. 5.3 and 5.4 run in parallel and fill only their own event files (docs/ARCHITECTURE.md
"UpdateFloors and the event files"). 5.1 is done; 5.2 is in review.

| Step | Content |
|---|---|
| 5.1 | The run: map generation in the original's exact Rand order (`CreateMap`, the sign texts, `CreateGlimpses`, proven against the original text for hundreds of seeds), the three section starts, the main loop in the original's order (pause, framelimit rhythm, music, fog breathing, sprint, stamina, head bob, zoom, gravity, ambient sounds, fall-death call site, blur, MouseLook, camera), the input layer (fixed stick dead zone, eight-sector directions, right stick as mouse speed), the `UpdateFloors` dispatcher with empty event files, debug tools (floor jump, seed, section). **Status:** passed on the Vita (2026-12-03), merged (PR 41); D-142 accepted |
| 5.2 | `UpdateEnemies`, `CreateEnemy`, `UpdateGlimpses`, `Kill` and `RestartGame` (death screen, restart), `TeleportToFloor` as a proven template, the enemy handles (`HandlePool`), `Animate2` call sites, debug spawner and kill chords. **Status:** passed on the Vita (2026-12-04, in the combined test), merged (PR 43); D-143 accepted |
| 5.3 | The small floor events (38 pairs of files in `game/events/`, listed in ARCHITECTURE): every Case of PROCEED, RADIO2-4, SPIDER, RANDOM_SOUND, FLASH, TURNAROUND, UNKNOWN, LIGHTS, LIGHT, STEPS, BREATH, RUN..RUN_4, 173, GORIGHT, CELL, CELL_2, LOCK, TRICK1-3, TRAP, ROAR, WAIT, BEHIND, CHARGE173, CORNER_TRAP, BLUR, BROKENROOM, MAZE, HALLWAYTRAP, ATTENTION, MENTAL_TRAP and SUDDEN_ATTACK, part A and part B, as templates over a host, proven against the original text of `UpdateFloors` (`tests/test_events_53.py`); debug chords Select + R + the D-pad force an event on the floor below the player. **Status:** passed on the Vita (2026-12-04), merged (PR 46); D-144 accepted |
| 5.4 | The set pieces: elevators, transition, big stairs, illusions, the two endings, the intro sequence, the progress hook, debug tools (Select + L / R + a face button). **Status:** passed on the Vita (2026-12-04), merged (PR 45, combined with 5.3); D-145 accepted |

### M6 worker steps (approved by the owner 2026-12-04)

One worker session and one pull request per step; all critical (UI, input, boot, save data), so the owner tests each on
the Vita before it is merged. Steps of the same wave run in parallel; a wave starts after the previous one is merged.

| Wave | Step | Content |
|---|---|---|
| 1 | 6.1 | App flow and UI toolkit: the app states (boot, main menu, loading, intro, run, pause, death, credits) and their transitions (the pause screen's Quit and the end of the credits go to the menu); one menu toolkit (list, button, toggle, slider, confirmation dialog, button-prompt icons, D-pad/left-stick navigation, the system's enter button, optional touch in menus only, D-113); the menu font (Latin + Cyrillic, two sizes); menu strings through the EN/RU string table with a build check for missing keys; a placeholder menu that proves the flow. D-148: Liberation Mono, generated button symbols, touch built in (buttons alone always enough). |
| 1 | 6.2 | Save data (D-114, §19): the system save data API in the platform layer, A/B slots with CRC, the fixed versioned layout, write on change only, defaults plus one system dialog on a damaged or missing save; 5.4's progress hook (sections unlocked, endings and intro seen); settings live in the same payload and `options.ini` is retired (D-148 item 1). No UI. |
| 2 | 6.3 | Debug menu (D-146): hidden by default, a four-button combination opens it and a two-button one hides it (proposed to the owner, clear of PSVShell); overlays and modes (noclip, floor/seed/section, event force and milestones, enemy spawner, test views) replace the Select chords and the always-on debug text; fix the skinning view placing models in walls. The owner picks the combinations before merge (D-148 item 5). |
| 2 | 6.4 | Main menu and section selector (§15.1-15.2): Play, Multiplayer (disabled, D-104), Settings, Credits/licences, Manual (system e-manual); placeholder art and music until the owner's; locked sections as "???" from the progress, Play -> loading -> intro (upper) -> run. |
| 2 | 6.5 | Settings and the pause menu (§15.3-15.4): every row applied at once and saved; language shown disabled in the pause screen; pause menu Resume / Settings / Controls / Quit to menu (confirm); the intro skip by holding OR pressing three times (§15.5); the display gamma slider (D-148 item 6). |
| 3 | 6.6 | Language switch and the boot sequence (§16, TODO "Boot sequence"): automatic language, switch from the main menu (strings, menu images, `ru.pak`, the sound bank: the Russian intro voice, radio and ambients); first image under 1 s, prerequisite checks with system dialogs, splashes (Davilkus Games, the credits card), loading progress, suspend-safe at every step; first-playthrough control hints (D-105). |

**Wave 1 done (2026-12-05):** 6.1 (PR 56, D-150) and 6.2 (PR 55, D-149) passed on the owner's Vita Slim and are merged. **Wave 2 done (2026-12-06):** 6.4 (PR 59, D-151), 6.5 (PR 60, D-152) and 6.3 (PR 61, D-153; debug menu on L + D-pad Down + Triangle + Square, off with Select + Start) passed on the owner's Vita and are merged. **Wave 3 done (2026-12-07):** 6.6 (PR 63, D-154: boot image, checks, the Davilkus Games video through sceAvPlayer, the credits card, menu-first loading with the game set at the first Play, the language switch with the Russian sounds, control hints, intro always skippable) passed on the owner's Vita and is merged; a follow-up PR fixes the video speed, the control-hint time (12.5 s) and the card stall. **M6 is done (2026-12-07).**

Not in M6 (post-port, TODO): the first-launch gamma screen, saving between floors, the other post-port items.

### M7 and M8 worker steps (proposed by the maintainer 2026-12-07)

**Status 2026-12-22:** M8 closed by the owner: 8.1 replaced by the tests of every event and both endings, 8.2 done (D-192, D-196); left is the release itself.

**Status 2026-12-08:** 7.4 done (PR 67, D-156, passed on the Vita). 7.1 + 7.2 done: measured with a temporary benchmark (D-155, removed), the owner kept both D-108 profiles as they are (Performance 444/222/222/166 4x MSAA, Battery saver 333/222/111/111 no MSAA; numbers in D-108); the debug scenes are now built only from the debug menu (D-153 item 11). Open from 7.1: the 60 Hz tick falls behind under the benchmark's heavy logic load (the owner fixes the CPU ticks later). 7.3 done (PR 70, D-157 accepted; measured `vglInit` 1,769 ms, lowest free vram 27 MiB / ram 19 MiB in play, no spill): the `MEM:` log at fixed points, the spill check (fatal in debug builds), vitaGL pools sized from the measurements (CDRAM 72 MiB, RAM 56 MiB, phycont 4 MiB), the 4x target's 32 MiB explained (a measuring window that included the game set load; the 14,280 KiB estimate was right). 7.5 done (PR 71, D-158: icon, five LiveArea screenshots, LiveArea logos without black boxes, manual EN/RU, update history); a follow-up (PR 72) put the SCP-173 shot first and the credits image on the start button. **M7 is done (2026-12-08).** The main-menu background (a rendered hallway in menu.pak with a slight flashlight flicker) and the main menu music (Glenn Leroi, CC BY-SA 3.0, STREAMED from menu.pak, looped, faded in and out) are added on the owner's request (D-159 Proposed).

The owner approves or changes these before any worker starts. All game-package steps are critical (Vita test before merge).

| Block | Step | Content |
|---|---|---|
| M7 | 7.1 | Clocks and frame budgets (plan §3, D-108): per-frame CPU / GPU / tick timing over full runs in both profiles from the debug overlay and logs, the worst floors (the 51-57 ms `EntityVisible` ticks of 5.3 are known), final clock numbers for Performance and Battery saver; boot timings of D-154 (vglInit 2.3 s, the vitaGL RAM pool size). |
| M7 | 7.2 | MSAA and image quality per profile (4x or none), measured against cost; record in D-108. |
| M7 | 7.3 | **Done (D-157).** Memory budget: CDRAM / RAM / phycont at the menu, at Play and at both endings; a fatal check in debug builds (plan §11, §23); drop the 62-floor render-test scene from the first Play if the owner agrees (TODO). |
| M7 | 7.4 | Loading on cores 1-2 while core 0 draws (TODO "Asset loading speed"): first gameplay frame under 5 s (plan §14), menu under 3 s after the splashes. |
| M7 | 7.5 | Store and LiveArea: real screenshots, the opaque LiveArea text frames (TODO), the manual's controls page for the final controls (D-105, `tools/manual/`), changeinfo; the owner's menu art and music when they arrive. |
| M8 | 8.1 | Release candidate: the owner's full playthroughs EN / RU in both profiles, intro to both endings; findings become fix steps. |
| M8 | 8.2 | Credits and licences complete (HANDOVER "Licensing": the original's CC variants, "Deep Hell" / "Elevator", textures / models / sounds, `Pretext.TTF`), version and changelog, the final VPK. |

After M8 (post-port, each with its own decision and the owner's test; plan §21, TODO): the ORIGINAL_BUGS fix pass, logic speed-ups, the line-of-sight distance cut-off, no blur build-up in the pause, sign mipmaps, anisotropic filtering, "Davilkus Games" and "Regalis" in the second ending's credits, saving between floors, the first-launch gamma screen; later ideas: subtitles, a statistics screen, multiplayer.

## 23. Verification

| What | How |
|---|---|
| RNG and generation | Debug build with a fixed seed prints `FloorActions`, `FloorTimer` and sign texts; compare with the same values computed by a reference implementation of the Blitz RNG over the original `CreateMap` (Python, from the `.bb` source) |
| Maths and conversions | Unit tests for `bb::toInt`, string conversions, `Rand`/`Rnd` sequences, Euler/matrix helpers |
| Collisions and picks | Replay recorded input sequences; compare positions per tick with captures from the original on Windows (same section, same seed where possible) |
| Visuals | The owner compares on the Vita by eye against the original (fog, ambient levels, blur, vignette, signs); no screenshots are asked for |
| Audio | Listening tests on hardware against the original; 3D panning and falloff |
| Performance | Overlay numbers on hardware in both modes; no frame over budget during a full playthrough |
| Memory | CDRAM spill check (fatal in debug), peak RAM logged at Play and at the endings (built in M7 7.3, D-157: `MEM:` and `SPILL:` lines of `boot.log`; debug = `./build.sh --debug`) |
| Boot without shader compiler | Console with `ur0:data/libshacccg.suprx` renamed boots and plays |

Hardware results are only reported when observed on a console; Vita3K-only observations are
labelled as such (D-111).

---

## 24. Owner decisions

All approved by the owner on 2026-12-01.

| Id | Decision | Recorded as |
|---|---|---|
| P-01 | Simulation on its own core, one frame of extra input latency | D-116 |
| P-02 | Hor+ widescreen render FOV (keep the 4:3 vertical FOV), logic frustum stays 4:3 | D-117 |
| P-03 | Liberation Mono as the substitute for the missing `Courier.ttf`, baked antialiased | D-103 |
| P-04 | 567×567 NPC textures stored as 512×512 in the game's asset directory (offline) | D-118 |
| P-05 | No Quit item in the main menu | D-119 |
| P-06 | Lock unreached sections, with "Unlock all sections" in Settings | D-119 |
| P-07 | One build with English and Russian | D-106 |
| P-08 | Controls: sprint on L (and L3 on PS TV), interact on R and Cross | D-105 |
| — | Stock clock values (§3) | Owner direction 2026-12-01: GPU 111 / 222 MHz profiles; launch GPU clock measured at 41 MHz (D-108, accepted 2026-12-02) |
| — | Main-menu music file and background image | The owner provides them at the end of development (TODO.md) |
