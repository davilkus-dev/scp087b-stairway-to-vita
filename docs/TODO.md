# To-do

Planned work that is agreed but not scheduled yet. Decisions behind these items are in
[DECISIONS.md](DECISIONS.md).


## Post-port list (owner, 2026-12-08)

Everything left for after the faithful port, in one place. Each item gets its own decision entry and the owner's Vita test when it is
done; the detailed notes are in the sections below and in `docs/ORIGINAL_BUGS.md`.

**A. Bugs and issues found during the port (not fixed yet)**
1. **DONE in `claude/postport-fixes-1` (D-160 item 1; owner's Vita test pending).** **The player's facing at the entrance is wrong after the first run (owner, 2026-12-08).** At every spawn in the entrance (upper
   sector start) the player must face the corridor, exactly away from the door, as intended (`game.bb:805-806`, 1853: the collider's
   start yaw, the camera follows it). Today that holds only for the first run after launching the game; every later run (Play again
   from the menu, or a restart) starts with a random-looking facing (e.g. to the right). Likely a state the port does not reset
   between runs (the collider's / camera's rotation or the mouse-look averaging of `MouseLook`); check what the original's
   `RestartGame` resets and what a fresh launch sets, and make every new run start as the first one does.
2. **DONE (D-175, owner's Vita A/B 2026-12-14).** **Texture corruption ("SCP sign artifacts"; the walls and the ceiling too).** Cause: vitaGL's asynchronous `sceGxmTransferCopy` is never waited for and the next mip level's `vgl_realloc` moves the block under it; fixed by a wait after every level, plus the chain stops at 4x4 (levels under 4 pixels were never written). Section below.
3. **The 60 Hz logic falls behind under heavy load** (benchmark 25-55 ticks/s, 18-39 ms per tick); check that Battery saver (ARM 333)
   keeps 60 ticks/s in real play (section "CPU ticks under heavy load").
4. **Single 38-46 ms frame hitches** in about half the benchmark runs; cause unknown.
5. **DONE with C3 (D-163; owner's Vita test pending).** **Slow `EntityVisible` for far-away enemies** (51-57 ms ticks in step 5.3); fixed by C3.
6. **DONE (D-160 item 2).** **The debug menu's ending-2 refusal text** named the old "Select + Square" chord (debug only); it now names the debug menu's RUN page.
7. **First boot frame at about 2.0 s** (target under 1 s; `vglInit` 1.5 s; the system shows the same picture meanwhile).
8. **First Play to gameplay about 5.4 s** (plan 14 goal 5 s; measured 2026-12-22 with D-176: 5,371 ms, was 5,821-5,938 ms): shorten the sound set-up (1.5 s in that run).
9. **One 126 ms hitch on the loading screen** while `gfx/npc/mental.b3d` uploads.
10. **Frame gaps of 144-156 ms when the boot video opens.**
11. **A language change followed by Play** still loads through the old path (about a 1 s freeze, D-156).
12. **Launch error C1-2755-9** after many reinstalls (developer only so far; section below).
13. **All z-fighting and overlapping geometry (owner 2026-12-14). Built (D-191, Proposed), Vita test pending.** `docs/ZFIGHT_SCAN.md`, "Fixed": depth
   layers and camera-relative matrices; drawing only, no shader change. Proof: `tests/test_zfight_fix.py`.
14. **Sounds of a run keep playing in the main menu (owner, 2026-12-22). Built (batch 3), Vita test pending.** Quit to the menu while the first
   radio message plays: it went on in the menu. Two causes (both read in the code, the second shown by a host test of the real `audio.cpp`):
   `TearDown` stopped only the five channels the game keeps in variables, never a fire-and-forget `PlaySound` (radio `game.bb:4402-4421`, ending
   radio, stings); and even those five stops were only queued and never published, because no tick follows in the menu. Fix:
   `Engine::StopAllChannels` in `TearDown` (every channel, paused and queued ones included), on every way out (pause quit, death-screen quit, end
   of the credits, debug restart); the menu music is not a channel and goes on. Log: `GAME: run torn down: N sounds stopped`. Not a deviation: the
   original's program ends on each way out (`game.bb:958, 4352, 5527`). The death restart (`RestartGame`, 5423-5425) still stops only its three.
15. **Black rectangle in ending 2** (owner, 2026-12-22, PR #90 test). **Built (batch 3, D-177, OB-043), Vita test pending.** The vignette, a
   camera child sized for zoom 1, at `CameraZoom camera,0.5` (`game.bb:4223`); now scaled by 1 / zoom while the zoom is below 1. Zoom above 1
   is unchanged (the original crops it there).

**B. Bugs of the original (D-127; one fixing pass at the end, each tested by the owner; `docs/ORIGINAL_BUGS.md`)**
OB-002 (bump mapping: restore or not), OB-004 (`introskip` typo), OB-005 (integer `Rand` in the ending shake), OB-006 / OB-041 (the
ending blur gets the camera handle), OB-011 (two sounds loaded twice), OB-012 (4:3 logic frustum on the 16:9 view), OB-014 (3D sounds
played with `PlaySound`), OB-015 (undeclared `StartX` / `EndX`), OB-016 (undeclared `SoundChannel2`), OB-017 (Int position fields),
OB-020 (ACT_MENTAL_TRAP comparison), OB-021 (ACT_WAIT timer index), OB-022 (ACT_TRICK trigger radius), OB-040 (integer division in the
transition music volume), OB-042 (elevator timer overwritten), OB-043 (ending-2 vignette at half zoom: fixed, D-177, Vita test pending). No effect on the Vita: OB-001, OB-003, OB-007, OB-013. Multiplayer only
(not ported): OB-008, OB-009, OB-010.

**C. Improvements over the original (owner's ideas)**
1. Saving between floors (save icon, two files, deleted on death; section "Post-port improvements" item 2).
2. First-launch gamma calibration screen (section "Brightness setup on first launch"). **Built 2026-12-12 (D-170, post-port batch 2); done once the owner's Vita test passes.**
3. **DONE (D-163; Vita test pending).** Distance cut-off for the line-of-sight checks (item 5 there).
4. No blur build-up while paused (item 4 there). **Built 2026-12-12 (D-171, batch 2) as the owner refined it: visible build-up like the PC, capped, almost instant recovery; done once the owner's Vita test passes.**
5. **DONE (D-162; Vita test pending).** Mipmaps for the floor signs (item 3 there).
6. Anisotropic filtering (plan §21): **not possible through GXM on the retail firmware (D-172, rejected 2026-12-14: vitaGL accepts only 1, `sceGxmTextureValidate` rejects the filter value 2 and bit 14, `sceGxmTextureSetAnisoMode` is not in firmware 3.65, and the "anisotropic" min filter value 3 is point sampling); negative LOD bias instead (D-173, DONE 2026-12-14: -0.5 mip level locked after the owner's Vita A/B of 0 / -0.25 / -0.5 / -0.75 (-0.75 starts shimmering), on the 19 world and model textures in both profiles); a shader-based approximation is proposed, not built (D-174: several taps along the major axis in `world_ffp` / `world_ffp_lm`, needs a Shader Baker round).**
7. **DONE (D-161; Vita test pending).** "Davilkus Games" and "Regalis" in the second ending's credits (item 6 there).
8. Logic speed-ups with identical results (SIMD etc., D-126), in the final optimisation pass.
9. Later: subtitles, a statistics screen (the save already counts runs, deaths, deepest floor), multiplayer (plan §21).
10. **Ending-2 credits music** (owner, 2026-12-22; changes D-159). **Built (batch 3, D-178), Vita test pending.** Starts 7.35 s into the credits
   with a 4 s fade-in, about 20 dB under the final radio speech, rises when the speech ends (44.1 s) so that the first sung words (41.2 s into the
   track, measured, **to be confirmed by ear**) land on the "Created by" card (48.55 s); the menu takes the same voice over. Numbers:
   `src/game/credits_music.h` (louder / quieter: `kUnderSpeechDb`). The first estimate of the timeline was wrong: a pass that `Flip`s takes two
   ticks, so the credits last 75.6 s, not 62.7 (D-178 item 1).

**D. Technical notes**
1. **DONE (D-176, PR #90, passed on the Vita 2026-12-22: about 10.3 MiB less C heap, first Play about 0.5 s faster).** Stream the game's own music: ten 2D tracks of `game.pak` (10.99 MiB, not the 20 MiB the first estimate counted: the
   other Ogg are 3D, voice lines, radio and effects, which stay in RAM) are read from the pack while they play; 53 Ogg (9.66 MiB) stay in RAM (D-141 item 2, D-159).
2. **Built (batch 3, D-176 item 14), Vita test pending.** vitaGL's circular pool 32 -> 24 MiB (the owner's floor; measured peak 854 KiB per
   frame, Performance mode), the RAM pool 56 -> 48 MiB with it, the measurement removed. To test: one Vita run in both modes.
3. Three untested corners of the Blitz string / number helpers (HANDOVER pitfalls): a decision before game code depends on them.
4. SCP – Containment Breach: audio from a given position (section below; not decided).
5. **CLOSED (2026-12-22).** Research Vita hardware anisotropic filtering: not possible from a normal app, measured in two runs on the owner's Vita ([research/ANISOTROPIC_FILTERING.md](research/ANISOTROPIC_FILTERING.md), D-172 items 11 and 12). A kernel plugin would be a separate project after this game: [research/ANISO_KERNEL_PLUGIN_PROMPT.md](research/ANISO_KERNEL_PLUGIN_PROMPT.md).

**E. Housekeeping**
1. Licensing for M8 (HANDOVER "Licensing": the original's CC variants, "Deep Hell" / "Elevator", textures / models / sounds, `Pretext.TTF`). Report: [LICENCE_REPORT.md](LICENCE_REPORT.md).
   - **Missing credits added (D-192, proposed; Vita check pending):** MacLeod's "Giant Wyrm" and "Satiate" (all his tracks now CC BY 4.0), SCP:
     Containment Breach, Zaeyde, the Russian team, the 2012 game's licence. **Still open:** the unconfirmed files, the font, the Extended
     Edition's licence.
   - **`SFX/Radio/radioMusic.ogg` replaced (D-190, passed on the Vita):** it was BTS, "Boy With Luv (feat. Halsey)", a commercial song. The
     broken-room radio (`game.bb:5175`) now plays Kevin MacLeod, "Your Call" (CC BY 4.0), with a radio filter and static. Release 1.0.0 still contains the old one.
   - **`Pretext.TTF` replaced (D-193; look, name and licence accepted by the owner 2026-12-22, Vita test pending):** the signs, "PAUSED" and "YOU DIED" use the port's
     own font, Floor 173. Left: render the floor-13 screenshot again (LiveArea, README).
2. The `docs/PENDING_REVIEW.md` batch check.
3. Branch clean-up on the owner's PC (`tools/ci/prune_branches.sh --delete` in WSL; the cloud session may not delete branches).
4. `deploy.cmd` / `build.cmd` fail from a `\\wsl.localhost\...` working directory (fix parked).

## Asset loading speed (measured 2026-12-02, solved for now)
M2 measured 2.6-3.0 MB/s with plain `fread` from `app0:` on the owner's SD2Vita. M3 step 3.2 measured
**11.8 MB/s** with `sceIoRead` in 1 MiB requests (D-134): the English GPU set (16.5 MiB) loads in 1.6 s.
The debug read comparison is gone (M3 step 3.3): `platform::FileReader` reads in fixed 1 MiB requests, the
`requestBytes` parameter of `ReadAt` is removed. **Built in M7 step 7.4 (D-156, Proposed, waiting for the Vita test):** one loader
thread on core 1 reads every entry of the menu set and the game set in 1 MiB requests in file order into a staging ring; core 0 makes the
GPU objects in 6 ms slices between frames of the loading screen; the sounds' set-up runs on the loader thread; the read pump is gone. The
floor is the card: the English game set is 48.7 MiB (17.1 MB graphics, 33.9 MB sounds) = about 4.3 s at 11.8 MB/s, so plan 14's "first
gameplay frame under 5 s" needs fewer bytes (store assets, step 7.5), not more threads. Left to do: the owner's measurement; record load
times in D-108; the language switch still reads on the render thread (D-156 item 9).

## Texture corruption: the "SCP sign artifacts" (owner, 2026-12-08; post-port bug A2): DONE, D-175 accepted 2026-12-14
**Symptom (owner's Vita screenshots and phone videos).** Only up close, fading smoothly with distance (only mip level 0 damaged; trilinear blends
to the intact level 1): the sign texture `gfx/map/label.jpg.t9` (a black shape with a staircase of square blocks at the top left of the header), the
brick wall `gfx/brickwall.jpg.t9` (a black rectangle at the same texture position on both corridor walls), the ceiling (patches of brick pattern).
Different between builds and runs, independent of MSAA, first seen 2026-12-08, the day after the loader thread (M7 step 7.4, D-156) was accepted.
**Cause (D-175).** vitaGL writes a power-of-two DXT level with an asynchronous `sceGxmTransferCopy` that it never waits for (`gpu_utils.c:756-789`; the
only `sceGxmTransferFinish` in the library is `framebuffers.c:175`), and the next level moves the texture's block with `vgl_realloc` (`gpu_utils.c:710`)
while level 0's transfer still runs: level 0 ends up half written and the transfer lands in freed or foreign memory. The baker (deterministic, packs
checked on the host) and the staging ring were excluded.
**Fix (D-175).** `platform::WaitForGpuTransfers()` after every uploaded level (`render/texture.cpp`), and the mip chain stops at the last level that is
still 4 pixels on its smaller side (`UploadedMipCount`, `gpu_sizes.h`), because vitaGL's transfer for a smaller level has a width or height of 0 and
writes nothing (61 wrong 2x2 / 1x1 / 2x4 / 1x2 levels found by the diagnostic). **Owner's Vita A/B (2026-12-14, measured):** without the wait, 71
damaged levels in 30 textures, level 0 of the brick wall, the concrete, doors and others holding the previous texture's bytes; with it, none above 2x2
and no artifact seen. Cost: texture `upload_ms` 954 against 168, loading-frame gaps about 50 ms, the loading total unchanged (about 5.7 s). The 4x4 clamp
is host-proved only (`tests/test_texture_upload.py`). The diagnostic (a read-back audit of every mip level) is removed from the game; its numbers are in D-175.
**Z-fighting at a wall corner** is a different bug: see "Fix all z-fighting and overlapping geometry" in the post-port list below.

## LiveArea text frames are opaque (cosmetic, reported 2026-12-02): fixed in M7 step 7.5 (D-158), passed on the Vita 2026-12-08
On the LiveArea page the title and creator texts have a black background instead of a transparent one.
When the page opens, the Vita's bounce animation scales the elements slightly and the opaque text
blocks visibly stick out of the game card. Check `sce_sys/livearea/contents/template.xml` (text frame
background) and the frame images, fix if possible. Owner tests on the Vita; not urgent.

## Boot sequence (production-grade): done in M6 step 6.6 (D-154, accepted 2026-12-07; follow-ups PR 65, 66)
The boot order, the checks, the splashes (the intro video and the credits card), the loading screen only when needed, the boot image
and the first-launch language are done; see D-154 and `docs/ARCHITECTURE.md` "The boot sequence". What is left:
- **Measure on the Vita and record in D-108 / D-154:** time to the first game frame, time to the main menu (cold and warm start), the
  longest gap between frames while loading (goal: under about 100 ms), peak memory while booting. The `BOOT:` lines of `boot.log` have them.
- **Drop the test floors from `RenderTest::InitGame`** (the 62-floor render-test scene is still built at the first Play although the run builds its own; plan 14's "first gameplay frame under 5 s" may need it). Not done in 6.6. **Done in M7 7.1 (D-153 item 11): the debug scenes are built only when the debug menu opens them; their memory is logged (`MEM:`, D-157).**
- **Brightness setup on first launch** (below, post-port): not part of the boot yet.
- The system's own first-launch language dialog is not used: the language comes from the system setting (D-149 Auto).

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
`post_final` (D-137), never the original Brightness (AmbientLight, gameplay). **Built 2026-12-12 (D-170, post-port batch 2):** the screen is
`app/screens/calibration_screen.cpp`, opened once over the main menu when `calibrationDone` is 0 (so existing players see it once, too: no save change) and from Settings >
"Calibrate display gamma"; three pictures of the Smiler (the original's `glimpse1.png` over black, one menu-pack image drawn three times and darkened to 6 / 12 / 24 %).
Waiting for the owner's Vita test; the three levels are the numbers to tune.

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

3. **Mipmaps for the floor signs (owner, 2026-12-03). DONE in `claude/postport-fixes-1`, D-162.** The original's sign canvas has no mips, so signs shimmer at a
   distance, and the port keeps that (D-138 items 2-3). After the port: sample the sign texture and the glyph atlas
   trilinear (both already carry mips; the atlas is bleed-free to level 3). Plan §21.

4. **The blur must not build up while the game is paused (owner, 2026-12-03).** In the original the pause screen keeps accumulating the
   motion blur: the longer the game stays paused, the stronger the blur, and on resume it is very heavy and fades back to normal over
   time. The port does the same for now (exactly as the original, D-142 item 9). The lines: the pause loop (`game.bb:887-934`) calls
   `UpdateBlur(0.97)` on every pass (891) and sets `BlurTimer = 250` (892); after the resume the blur code (1285-1302) runs
   `UpdateBlur(0.7+(BlurTimer/1000.0))` while `BlurTimer` counts down from 250 (1295-1297) and ends with `UpdateBlur(0.4)` at 0 (1299-1300).
   Improvement: do not let it build up while paused, e.g. hold or reset the blur power on pause and resume. To be decided and
   tested by the owner after the port, with its own decision entry. Plan §21.
   **Refined by the owner and built 2026-12-12 (D-171, batch 2):** the owner saw that the PC build-up is visible while paused and the Vita's is not (an exactly sampled
   feedback of a still picture is a fixed point; Blitz3D samples the history half a texel off with bilinear filtering, so every pass blurs and shifts it; half a texel smeared the Vita picture, the owner's first test
   2026-12-14, so it went to 1/8 of a texel, "much better, a bit more noticeable" on the second test, so it is now 3/16). Now: the pause samples the history with that offset for a capped 100 passes (2 s), then holds the picture; after the resume the power ramps back to the normal 0.4 in 9 ticks (0.15 s) instead of
   the 250-tick tail; `BlurTimer`, the tick order and the RNG are untouched. Waiting for the owner's Vita test.
5. **Distance cut-off for the line-of-sight checks (owner, 2026-12-04). DONE in `claude/postport-fixes-1`, D-163 (the distance computed from the rooms).** Found while testing step 5.3: an enemy that ends up far
   from the player (the debug force put BLUR's eyekiller outside the building, where it fell forever) makes every tick's
   `EntityVisible(enemy\collider, camera)` (`game.bb:1975, 1981, 1985`) test an ever longer, unobstructed line against every floor
   (all 168, hidden ones included, D-139 item 6): 51-57 ms per tick instead of 16.7. Improvement: before the geometry test, if the
   distance between the two entities is greater than the longest distance across one floor (from a floor's start point to the
   opposite end point), skip the geometry checks and answer "not visible". This changes a logic result where the original could
   see further (long open sight lines, e.g. the big rooms or the endings), so it is a post-port change with its own decision
   entry, the exact distance measured from the rooms, and the owner's test. Plan §21.
6. **Credits of the second ending: add Davilkus Games and Regalis (owner, 2026-12-04). DONE in `claude/postport-fixes-1`, D-161.** The original's credits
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
- **Streamed music: done for the ten long 2D tracks (D-176).** The other Ogg entries (3D ambients, voice lines, radio, effects; 9.66 MiB) stay compressed in RAM
  (D-141 item 2): streaming them needs per-voice lanes for sounds that play many at once, and the mixer-thread read risk grows with every stream.
- **Russian: done in M6 step 6.6 (D-154).** The boot loads the pack of the set language; a change is carried out at the next Play
  (`SoundBank::ReloadPack`, `ResourceSet::SwitchLanguage`, in place).
- **M5 hook-up (done in M5 step 5.1, `game/run.cpp`, `game/game_audio.h`; D-142 accepted):** `SoundScene::RenderWorld` next to the game's `RenderWorld`, `Engine::EndTick` once per tick, `EntityFreed` before
  `FreeEntity`, `SetGamePaused` from the pause screen, `SetMasterVolume` from the settings (M6). The ported `While ChannelPlaying(...)`
  loops at `game.bb:775, 795` become states of the intro sequence.
- No mixer CPU figure: SoLoud reports none; the page shows the mixer's callback count, longest gap and late callbacks instead.

## CPU ticks under heavy load (M7 step 7.1 finding, owner fixes later, 2026-12-08)
Measured with the temporary benchmark (D-108, D-155): with several enemies and the frame rate unlocked the 60 Hz simulation managed only
25-55 ticks/s (18-39 ms per tick; ARM 444 about 23 % faster than 333). Normal play at 444 shows no late ticks. Find whether it is the logic
load (the known slow `EntityVisible` of far enemies, post-port item 5) or the unlocked render competing, and check Battery saver (ARM 333)
keeps 60 ticks/s in real play. Also: single 38-46 ms frames in about half the benchmark runs (a periodic hitch, cause unknown).

## SCP – Containment Breach: audio that starts or jumps to a given second (owner, 2026-12-08; NOT decided)

The later Containment Breach port plays some sounds and music from a given position and changes the position while they play.
Our SoLoud build (the VitaSDK package, `SOLOUD_VERSION 111`) cannot seek a streamed Ogg cheaply: `WavStream` has no Ogg seek, the
generic seek decodes from the start under the mixer lock (found in the menu-music work, D-159), and it loops only at the end.
**The audio engine may have to change for Containment Breach; nothing is decided.** Alternatives that can work on the Vita, from the
least to the most change (each needs its own decision and a console test; hard rule 6 / D-015 still allow only one audio library):
1. **Keep SoLoud, newer upstream.** Build our own SoLoud from a pinned newer upstream commit (as we do with vitaGL) and check whether its
   `WavStream` seeks Ogg through `stb_vorbis_seek` (to verify in the source; not confirmed). Smallest change if it does.
2. **Keep SoLoud, our own seekable source.** A small custom `SoLoud::AudioSource` that decodes Ogg with `stb_vorbis` (already inside
   SoLoud) using `stb_vorbis_seek_frame` / `stb_vorbis_seek`, or with libvorbisfile (`ov_pcm_seek`, VitaSDK package `libvorbis`:
   would need to be added to STACK.md), reading from the pack. Same engine, same 3D and mixing; only the streamed source is ours.
3. **Seekable formats for those sounds only.** Store the sounds that need positioning as PCM (`Wav`, exact seek, costs RAM) or split them
   at the cue points offline, if Containment Breach only jumps to a few known positions.
4. **Replace SoLoud with miniaudio** (single-file C library, Ogg via stb_vorbis, `ma_sound_seek_to_pcm_frame`, its own mixer, 3D,
   streaming). It has no Vita backend: we would write a small one on `sceAudioOut` (the same thing SoLoud's homebrew backend does).
5. **Our own mixer** on `sceAudioOut` + a Vorbis decoder with seek (stb_vorbis or libvorbisfile): full control, the most work
   (3D panning and attenuation as D-141, voices, streaming, threading of our own).
Not usable: OpenAL Soft (hard rule 6), FMOD (the original's engine; its Vita build is licensed developers only, not homebrew),
the Vita's hardware decoder `sceAudiodec` (MP3 / AAC / ATRAC9, no Vorbis: only with re-encoded assets, and still no mixer).
Recommendation when the time comes: try 1, then 2; they keep everything D-141 measured and tested.

## Reported in the PR #102 test (owner, 2026-12-22; OPEN_ITEMS A16 to A20)
**A16 to A21 are done: fixed in PR #120 and passed on the owner's Vita on 2026-12-22 (D-186 to D-188). Left: the menu background (A19, last lines).** The notes as they
were reported:
- **A16, debug menu while paused.** The debug menu draws over the pause menu, and "Noclip" cannot be turned on. Wanted: opening the debug menu leaves the
  pause (the debug menu holds the game itself); closing it brings the pause back.
- **A17, silent refusals of the debug menu.** Known: "Jump to ending 2" does nothing from another section. `Run::DebugJumpToEnding`, `DebugForceSetPiece`,
  `DebugAdvanceEvent`, `DebugPlayIntro` and others `return` without a word. Wanted: go through ALL of them. Where another section is
  needed, ask ("This needs section 2. Switch and jump?") and do it on yes; otherwise say on screen why it cannot be done.
- **A18, bright flash at the start.** Sometimes the first one or two frames are bright, then the dark start with the light coming up plays. Cause not known.
- **A19, normal maps barely visible.** The shader already works the way the owner describes: ambient light and fog are untouched and only the relief uses a
  virtual light, 0.3 above the camera; a flat texel is exactly unchanged. Seen head-on that light is almost straight in front of the wall, so
  the slopes hardly count. Try: the virtual light further to the side or above, more strength (`src/game/bump_maps.h`, `kBumpLightRise`: neither
  needs a new bake). **Must not happen:** a wall that turns darker when the camera is close to it.
  **Afterwards (owner, 2026-12-22):** render the main menu's background picture again, so that it shows the improved walls.
  **Rendered again (`tools/render_wall_relief.py`): the menu's picture approved by the owner (D-159 item 13); the icon, the
  LiveArea screenshots and the README pictures (D-158 item 7) are open until the owner has seen them.**
- **A20, sections.** The owner's save has section 2 unlocked and section 1 locked. Rule: section 2 unlocked means section 1 is too. Set both in
  `SaveState::MarkReachedSecondArea` and repair old saves when they are loaded (`Sanitize`).
- **A21, return from the home screen** (owner, 2026-12-22, seen once, in the main menu after several trips): the sound broke up "like broken speakers" and
  the game froze for about 3 s, then went on. The log of that run ends before the event. Suspect: the streamed music is read from the card on the
  mixer thread (`PackStreamFile::Fill`), so a card that answers late starves the audio. Not proven.
- **Already there:** the hint for the debug menu's four buttons is the dim last line of Settings (`ui.settings.debug`).

## Rebalance the game (owner, 2026-12-22; built in `claude/rebalance`, D-195 Proposed; Vita test pending)
The owner: the original Extended Edition is badly unbalanced. Some encounters cannot be survived, and the owner could never finish some endings,
the first one above all. After the original-bugs pass and the full audit the game is rebalanced and tested; that is the last step.
- **Rebalanced is the default. A separate setting brings back the original balance** for players who want it.
- **First:** a list of every encounter and both endings with the numbers that decide them (speeds, distances, timers, stamina, kill radius, where the
  player can go), and which cannot be survived or only by luck. From the code, then checked by the owner in play. The owner approves the new
  numbers before anything is built.
- **Research done (2026-12-22, simulated, nothing built): [research/BALANCE.md](research/BALANCE.md)**: every encounter and both endings with today's numbers, proposed numbers with
  the alternatives tried, and questions for the owner. It also found that `ACT_173` cannot be passed at all since the OB-015 repair.
- **Known candidates:** ending 1; `ACT_TRICK1` / `ACT_TRICK2`, which since the OB-022 repair (D-182, in test) trap the player in a dead end with
  the 173 behind and a drop ahead.
- **Decided (owner, 2026-12-22):** the original-balance setting brings back **only the old numbers, never the original's bugs**. It can be changed
  **only from the main menu**; during a run the row is grayed out, cannot be used and shows the current state.
- **The first 173's place (owner, 2026-12-22):** its repair (`ACT_173`, 1.3 instead of 1.8, OPEN_ITEMS A23) is a bug repair and stays in **both** balances.
- **Numbers chosen (owner, 2026-12-22): the proposal of [research/BALANCE.md](research/BALANCE.md) section C**, not the harder set. Ending 1 keeps its voice; `GORIGHT` becomes
  survivable; `SUDDEN_ATTACK` stays a pure scare.
- **Built (2026-12-22, D-195), not yet run on a Vita:** the table `src/game/balance.h`, the Settings row "Classic balance" (default off),
  the two repairs below (OB-044, OB-045) and the first 173's place (PR #128). The owner's test list is in the pull request.
- **Both balances (owner, 2026-12-22):** a plain room instead of `map12` where it would close the big stairs (floors 52-80, about 3 % of the maps; no random
  number is drawn, all other maps stay the same); monsters that outlive their event go away once the player is two floors further (approved without naming a mode; read as a bug repair).
- **Rules:** this is a deliberate exception to D-126 (logic exact), so it needs its own decision entry. Both balances use one implementation, with the numbers
  in one table (D-015). Map generation stays the same for both.

## Maintenance reminders

- Each released `APP_VER` gets an entry in `sce_sys/changeinfo/changeinfo.xml` and
  `changeinfo_08.xml`.
- The manual's controls page (`tools/manual/en.txt`, `ru.txt`) follows the D-105 proposal;
  update it and run `python3 tools/make_manual.py` when controls change.
- LiveArea screenshots (five): done in M7 step 7.5 (D-158; `tools/make_screenshots.py` from `tools/art_sources/screenshots/`).
- Cleanups left by M6 step 6.5 (D-152): `GameInput::sensitivityDown/Up` (filled by `main.cpp`, read by nothing; `tests/test_stick.py`
  still prints them) and the strings `prompt.resume`, `prompt.sensitivity`, `pause.sensitivity` (no longer drawn; `tests/test_draw2d.py` pins
  them) can go in one small pull request.

## Owner-provided assets (end of development)

- **Main-menu music** (file) and **main-menu background image**: the owner provides both at the end
  of development. Placeholders until then (D-119).

## First-playthrough control hints: done in M6 step 6.6 (D-154, accepted)
Shown for 12.5 s at the start of the very first run, `controlHintsShown` of the save set afterwards. Passed on the Vita.
