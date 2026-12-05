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
   - Create the save data slot through the save data API (D-114; built in M6 step 6.2, D-149); handle a damaged or missing
     save with a system dialog, not a crash.
7. **Main menu** with music. Confirm and cancel buttons follow the system's enter-button setting
   (Cross or Circle). Optional touch in the menu only (D-113).
8. **Throughout:** suspend and resume (PS button, sleep) pause the game and audio and resume
   cleanly at any boot step; the screen does not dim during splashes and loading.

**Before step 6.6 (D-148 item 7):** the maintainer asks the owner for the splash wording, the credits card text and the
menu placeholders.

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

## Brightness setup on first launch (post-port, owner, 2026-12-03)

The original game sets brightness in its Windows launcher and while paused; on a dark game this
matters. Plan: a production-style display-gamma calibration screen on the first launch, for a console feel:
a gamma slider with three example images of the Smiler (the face with red teeth; which original texture or
render to use is to be decided), "adjust until the left image is barely visible" in the active language.
Reachable again from the Settings menu, stored with the settings (D-148); it sets the display gamma of
`post_final` (D-137), never the original Brightness (AmbientLight, gameplay). Not implemented yet.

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

## Post-port improvements over the original (owner, 2026-12-03; decide later)
Not part of the faithful port (D-126): built after the game behaves like the original, each with its own
decision entry and the owner's test. Listed also in plan §21.

1. **Skipping the intro by pressing a button three times.** The original can only skip the intro with the
   launcher's "Skip intro" option (`skipintro`, game.bb:49, 336-339, 761); a running intro cannot be skipped.
   Owner's idea: press the same button three times to skip, with an on-screen prompt after the first press
   counting down the presses that remain (wording, button, timeout between presses and whether the count
   resets are to be decided). **Decided 2026-12-04: both ways in M6 step 6.5** (hold for 1 s, or press three
   times with the countdown), so players are not confused; plan §15.5. No longer a post-port item.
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

3. **Mipmaps for the floor signs (owner, 2026-12-03).** The original's sign canvas has no mips, so signs shimmer at a
   distance, and the port keeps that (D-138 items 2-3). After the port: sample the sign texture and the glyph atlas
   trilinear (both already carry mips; the atlas is bleed-free to level 3). Plan §21.

4. **The blur must not build up while the game is paused (owner, 2026-12-03).** In the original the pause screen keeps accumulating the
   motion blur: the longer the game stays paused, the stronger the blur, and on resume it is very heavy and fades back to normal over
   time. The port does the same for now (exactly as the original, D-142 item 9). The lines: the pause loop (`game.bb:887-934`) calls
   `UpdateBlur(0.97)` on every pass (891) and sets `BlurTimer = 250` (892); after the resume the blur code (1285-1302) runs
   `UpdateBlur(0.7+(BlurTimer/1000.0))` while `BlurTimer` counts down from 250 (1295-1297) and ends with `UpdateBlur(0.4)` at 0 (1299-1300).
   Improvement: do not let it build up while paused, e.g. hold or reset the blur power on pause and resume. To be decided and
   tested by the owner after the port, with its own decision entry. Plan §21.
5. **Distance cut-off for the line-of-sight checks (owner, 2026-12-04).** Found while testing step 5.3: an enemy that ends up far
   from the player (the debug force put BLUR's eyekiller outside the building, where it fell forever) makes every tick's
   `EntityVisible(enemy\collider, camera)` (`game.bb:1975, 1981, 1985`) test an ever longer, unobstructed line against every floor
   (all 168, hidden ones included, D-139 item 6): 51-57 ms per tick instead of 16.7. Improvement: before the geometry test, if the
   distance between the two entities is greater than the longest distance across one floor (from a floor's start point to the
   opposite end point), skip the geometry checks and answer "not visible". This changes a logic result where the original could
   see further (long open sight lines, e.g. the big rooms or the endings), so it is a post-port change with its own decision
   entry, the exact distance measured from the rooms, and the owner's test. Plan §21.
6. **Credits of the second ending: add Davilkus Games and Regalis (owner, 2026-12-04).** The original's credits
   (`ACT_ENDING_2`, `game.bb:4294-4357`, ported in M5 step 5.4) show the logo and the text "Created by JackFastGame". Add
   "Davilkus Games" (this Extended Edition and the port) and "Regalis" (the creator of the original SCP-087-B) to them, in the
   same style, timing and font, EN and RU. Presentation only (D-126); the wording, order and placement to be shown to the owner
   first, with its own decision entry and the owner's test.

## Stick dead zone (owner, 2026-12-03) - implemented in M5 step 5.1 (D-142 accepted, passed on the Vita)
Done in `src/platform/stick.h` once for both sticks: inner 0.12, outer 0.05, always on (`tests/test_stick.py`); plus a fixed **press
threshold 0.40** (dead-zoned) for the movement directions only, added after the first console run (a drifting stick held "forward"); the debug scenes' own
0.2 dead zones are gone. The text below is the owner's rule as written. Checked 2026-12-03: there is **no** dead zone in the product input path (`platform/runtime` passes the raw stick
bytes); only the debug camera in `src/debug/render_test.cpp` uses its own 0.2 dead zone. Owner's rule: a small
dead zone that is **always on and not configurable**, to protect against drifting sticks, at both ends: a minor
inner dead zone around the centre and a minor outer one near full tilt (so a worn stick still reaches full
input). Put it in the platform/input layer once for both sticks, used by the game's movement and look code (M5).
Movement stays digital as the original (plan §17: speed never scales with tilt); the dead zone decides when a
direction counts. This replaces the plan's configurable "Stick dead zone small/medium/large" setting (plan §15
settings table, §19 `deadZone` field).

## Engine audio follow-ups (M4 step 4.3, D-141 accepted, passed on the Vita; added by the worker, 2026-12-03)

- **Ear test decides, after the owner has run the step:** the 3D model assumptions A1-A9 of D-141 (the direction-to-pan curve, doppler off, the 2D versus 3D
  level at the centre); the four `PlaySound` calls of 3D sounds (OB-014, `kPlain3dAtOrigin` in `engine/audio/audio.cpp`);
  loudness of steps and ambients against the PC game.
- **If the package still differs from `mixer_soloud.cpp`** (checked by the maintainer against the pinned commit, never built): fix
  that one file; D-141 item 10 lists the calls.
- **If RAM or load time matters later:** Ogg entries could be streamed from the pack through a SoLoud `File` instead of staying
  compressed in RAM (about 20 MiB less, an SD read on the mixer thread); not done, D-141 item 2.
- **Russian:** `main.cpp` loads `menu`, `game` and `en`; the language switch (M6) must load `ru.pak` (pack id 3) instead and
  rebuild the `SoundBank` (plan 14: unload and reload only when the language changes). `SoundBank` has no `Unload` yet.
- **M5 hook-up (done in M5 step 5.1, `game/run.cpp`, `game/game_audio.h`; D-142 accepted):** `SoundScene::RenderWorld` next to the game's `RenderWorld`, `Engine::EndTick` once per tick, `EntityFreed` before
  `FreeEntity`, `SetGamePaused` from the pause screen, `SetMasterVolume` from the settings (M6). The ported `While ChannelPlaying(...)`
  loops at `game.bb:775, 795` become states of the intro sequence.
- No mixer CPU figure: SoLoud reports none; the page shows the mixer's callback count, longest gap and late callbacks instead.

## Maintenance reminders

- Each released `APP_VER` gets an entry in `sce_sys/changeinfo/changeinfo.xml` and
  `changeinfo_08.xml`.
- The manual's controls page (`tools/manual/en.txt`, `ru.txt`) follows the D-105 proposal;
  update it and run `python3 tools/make_manual.py` when controls change.
- Replace `screenshot_0..2.png` placeholders with real captures (280×158) once gameplay exists.
- Cleanups left by M6 step 6.5 (D-152): `GameInput::sensitivityDown/Up` (filled by `main.cpp`, read by nothing; `tests/test_stick.py`
  still prints them) and the strings `prompt.resume`, `prompt.sensitivity`, `pause.sensitivity` (no longer drawn; `tests/test_draw2d.py` pins
  them) can go in one small pull request.

## Owner-provided assets (end of development)

- **Main-menu music** (file) and **main-menu background image**: the owner provides both at the end
  of development. Placeholders until then (D-119).

## First-playthrough control hints

Show the control hints (move, look, sprint on L or L3, interact on R or Cross, pause on Start) for
the first few seconds of the very first playthrough only, tracked by a flag in the save data
(D-105, D-114). Not shown on later runs.
