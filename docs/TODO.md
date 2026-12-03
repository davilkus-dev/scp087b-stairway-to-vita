# To-do

Planned work that is agreed but not scheduled yet. Decisions behind these items are in
[DECISIONS.md](DECISIONS.md).

## Asset loading speed (measured 2026-12-02, solved for now)
M2 measured 2.6-3.0 MB/s with plain `fread` from `app0:` on the owner's SD2Vita. M3 step 3.2 measured
**11.8 MB/s** with `sceIoRead` in 1 MiB requests (D-134): the English GPU set (16.5 MiB) loads in 1.6 s.
The debug read comparison is gone (M3 step 3.3): `platform::FileReader` reads in fixed 1 MiB requests, the
`requestBytes` parameter of `ReadAt` is removed. Left to do: read on cores 1-2 while core 0 draws the
loading screen (plan §4) once audio is loaded too; record load times in D-108.

## LiveArea text frames are opaque (cosmetic, reported 2026-12-02)
On the LiveArea page the title and creator texts have a black background instead of a transparent one.
When the page opens, the Vita's bounce animation scales the elements slightly and the opaque text
blocks visibly stick out of the game card. Check `sce_sys/livearea/contents/template.xml` (text frame
background) and the frame images, fix if possible. Owner tests on the Vita; not urgent.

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

## Launch error C1-2755-9 after reinstall (2026-12-02, dev only so far)
The M3 step 3.3 build failed right after the start splash with "An error has occurred (C1-2755-9)", before
`main()` ran (no `ux0:data/DAVG00087`, no crash dump, the menu music kept playing), also after deleting the data
folder and a fresh reinstall from VitaShell. After a console restart the same build started and passed every
test. So the build was fine; the system was in a bad state, most likely from the many USB deploys and
reinstalls of an app that was still suspended in the background during development. Players install once
from a VPK, so this is not expected in production, but it is not proven either. Developer rule: close the
game fully (LiveArea, hold and drag the page off) before deploying; if C1-2755-9 appears with no data folder,
restart the Vita first. If it ever happens after a restart, collect the build log, `arm-vita-eabi-nm -u` of
`game.elf` and a Vita3K log before changing code.

## MSAA after a live profile switch (found 2026-12-03, M3 step 3.4 logs; M3 step 3.5 diagnosis)
In the owner's run, the first Performance scene target (4x MSAA) used about 10,200 KiB of vitaGL VRAM, but each target
re-created by a live switch Battery saver -> Performance used about 4,080 KiB, the same as the 1x Battery saver
target, although the log said `msaa=4x`.
**Step 3.5 finding (static analysis of our vitaGL build, nothing measured):** the multisampled depth buffer of a
framebuffer object is allocated lazily at the first scene begun on it (`gxm.c:693`, `init_depth_stencil_buffer`), so the
4,080 KiB measured right after creation does not include the 4x depth buffer (8,160 KiB); the 10,200 KiB of the first
target was measured after its first frame. The code path shows no defect, so the "lost MSAA" may be a measuring artifact.
vitaGL has no `GL_SAMPLES` query. The renderer now logs `SCENE: target check (start | profile switch): requested Nx ...
measured X KiB, estimated Y KiB` after the **first drawn frame** on every new target (D-137 item 16).
**Owner check:** switch Battery saver -> Performance on the console; expect `measured` near 10,200 KiB (plus 4,080 KiB at
start-up for the blur history, whose depth is made at its first copy) and look at polygon edges before and after the switch.
**Proposed rule if the log still shows the 1x number:** the sample count applies at the next launch only, the Settings
menu says so; no second backend, no fallback. Not urgent (the setting changes only from the Settings menu, M6), but
decide before release.

## Post-port improvements over the original (owner, 2026-12-03; decide later)
Not part of the faithful port (D-126): built after the game behaves like the original, each with its own
decision entry and the owner's test. Listed also in plan §21.

1. **Skipping the intro by pressing a button three times.** The original can only skip the intro with the
   launcher's "Skip intro" option (`skipintro`, game.bb:49, 336-339, 761); a running intro cannot be skipped.
   Owner's idea: press the same button three times to skip, with an on-screen prompt after the first press
   counting down the presses that remain (wording, button, timeout between presses and whether the count
   resets are to be decided). This replaces the plan's earlier "hold Cross for 1 s" idea (plan §15.5, §20):
   decide which one when the intro is ported.
2. **Saving progress between floors.** The original has no mid-run saves (plan §19). Owner's design:
   - Save after a floor is completed (peacefully or after its encounters), in the stretch where no encounter
     can happen any more: the floor ID, the needed game state and the generated staircase (the whole map
     snapshot, so the same map comes back).
   - While saving, show a save icon in a screen corner; at game launch show a notice not to turn off the
     console while that icon is shown (console convention).
   - Two save files written alternately, each with a timestamp/sequence, so a failed write never breaks the
     previous save (plan §19 already plans `save_a`/`save_b` with CRC through the system save data API, D-114).
   - On death, delete the save at once, so closing the game during a jumpscare cannot dodge a death.
   - On the next launch, load the save (continue), then clean it up.
   To decide later: what "no encounter can happen any more" means per floor type, exactly which state is saved
   (RNG state, timers, enemies, events), where Continue appears in the menu, and how this fits D-126 (the map
   regenerates only on a new game; the RNG sequence after loading must match).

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
