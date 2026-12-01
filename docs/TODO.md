# To-do

Planned work that is agreed but not scheduled yet. Decisions behind these items are in
[DECISIONS.md](DECISIONS.md).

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

## Graphics groundwork (when vitaGL is first linked)

- Run the [developer graphics probe](../tools/graphics_probe/README.md) on hardware for the
  shader binary round trip and the offscreen MSAA and history checks.
- Add vitaGL as a git submodule pinned to one commit; build it from CMake with
  `NO_DEBUG=1 NO_SPLASHSCREEN=1` and link that build, not the VitaSDK package (D-101).
- Build `tools/shader_baker/` (see its TODO.md) and commit the baked shader binaries.
- Verify on the console with `ur0:data/libshacccg.suprx` temporarily renamed: the game must boot
  and render without it.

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
