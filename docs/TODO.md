# To-do

Planned work that is agreed but not scheduled yet. Decisions behind these items are in
[DECISIONS.md](DECISIONS.md).

## Asset loading speed (measured 2026-12-02, not blocking; M3 step 3.2 tooling in place)
The M2 boot check read 5.2 MB from `app0:` in 2019 ms on the owner's Vita Slim with SD2Vita
(about 2.6 MB/s, plain `fread`; D-132). At that rate the full game set (about 60 MB) would take
about 23 s at Play, against the plan's < 5 s (plan §14). The owner accepts long loading as long
as the game runs. M3 step 3.2 added `sceIoRead` in large requests (`platform/file_reader`) and a debug
comparison (`debug/read_compare`: stdio, stdio with a 1 MiB buffer, sceIo at 64 KiB, 256 KiB, 1 MiB and 4 MiB,
stdio again, all CRC-checked) that logs MB/s to `boot.log`. **Open until the owner's numbers are in:** pick the
one read path (D-134 item 5 lists the lines that go for each outcome), then record the numbers in D-108. Still
to do after that: read on cores 1-2 while core 0 draws the loading screen (plan §4).

## Boot sequence (production-grade)

Implement with the engine's platform layer. Goal: the player sees something within a second of
tapping Start, never stares at a black or frozen screen, and reaches the main menu quickly.

1. **System launch.** The gate's Start button launches the app. With `ATTRIBUTE_HEALTH_WARNING`
   set (D-112) the system may show its health notice; nothing for the game to do.
2. **First image (target: under 1 s).** Initialise vitaGL and immediately show a static boot
   image (same artwork as `pic0.png`, so the transition from the system looks seamless). Load
   nothing heavy before this frame.
3. **Prerequisite checks, before anything can crash.** All precompiled shader binaries present
   and loadable (D-101; no `libshacccg.suprx` needed), game data present and readable,
   `ux0:data/DAVG00087/` writable. On failure: a system message
   dialog in the system language (English or Russian) saying what is missing and how to fix it,
   then a clean exit. Never a crash or a black screen.
4. **Splash screens while loading in the background.** Davilkus Games logo, then a credits card
   (SCP-087-B by Regalis, Extended Edition by JackFastGame, SCP Foundation / CC BY-SA). Each
   splash fades in and out, about 2 s, and can be skipped with Cross after the first launch.
   Meanwhile the renderer loads the baked shader programs, and startup loads fonts and menu assets and starts
   SoLoud. The render loop keeps running and presenting frames (no stall over ~100 ms).
5. **Loading screen with progress** if loading outlasts the splashes. Show the original game's
   splash (`GFX/scp.jpg`) as the original does.
6. **First launch only:**
   - Language from the system setting (English or Russian, no prompt).
   - Brightness setup (see below).
   - Create the save data slot through the save data API (D-114); handle a damaged or missing
     save with a system dialog, not a crash.
7. **Main menu** with music. Confirm and cancel buttons follow the system's enter-button setting
   (Cross or Circle). Optional touch in the menu only (D-113).
8. **Throughout:** suspend and resume (PS button, sleep) pause the game and audio and resume
   cleanly at any boot step; the screen does not dim during splashes and loading.

Targets to measure on hardware and record in D-108: time to first image, time to main menu
(cold and warm start), peak memory during boot.

## Graphics groundwork

- The game and [developer graphics probe](../tools/graphics_probe/README.md) link the same pinned
  vitaGL build with `NO_DEBUG=1 NO_SPLASHSCREEN=1` (D-101).
- The game boot test uses the baker's triangle program packaged in the game VPK. The owner verified it
  on a Vita Slim with the shader compiler unavailable.
- **M3 step 3.1 (proposed, D-133; not yet baked or run on a Vita):** eight programs in
  `src/engine/render/shaders/`, the production Shader Baker (`tools/shader_baker/README.md`), the stale-binary
  check `tools/check_shaders.py` and the boot-time `shader_registry` (`SHADERS: OK` in `boot.log`). Next steps:
  3.2 GPU resources from the packs, 3.3 Blitz camera, entities and render states, 3.4 stacked floors and culling,
  3.5 the 2D layer and effects, 3.6 floor signs. The owner bakes on the Vita; the maintainer commits the baked files;
  until then the game package build stops at the shader check by design.
- Open details for those steps are listed at the end of D-133 (fog with start = end, 8-bit packing of ambient and fog
  colour, render-target orientation, A8 atlas upload).

## Brightness setup on first launch

The original game sets brightness in its Windows launcher and while paused; on a dark game this
matters. Plan: a production-style calibration screen on first launch ("adjust until the symbol is
barely visible"), reachable again from the options menu, stored with the settings (D-014). Not
implemented yet.

## Maintenance reminders

- Each released `APP_VER` gets an entry in `sce_sys/changeinfo/changeinfo.xml` and
  `changeinfo_08.xml`.
- The manual's controls page (`tools/manual/en.txt`, `ru.txt`) follows the D-105 proposal;
  update it and run `python3 tools/make_manual.py` when controls change.
- Replace `screenshot_0..2.png` placeholders with real captures (280×158) once gameplay exists.

## Owner-provided assets (end of development)

- **Main-menu music** (file) and **main-menu background image**: the owner provides both at the end
  of development. Placeholders until then (D-119).

## First-playthrough control hints

Show the control hints (move, look, sprint on L or L3, interact on R or Cross, pause on Start) for
the first few seconds of the very first playthrough only, tracked by a flag in the save data
(D-105, D-114). Not shown on later runs.
