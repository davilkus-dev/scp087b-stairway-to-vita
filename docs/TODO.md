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
2. **Texture corruption ("SCP sign artifacts"; the walls and the ceiling too) and, later, z-fighting at a wall corner** (owner; section below; investigation in progress, D-175).
3. **The 60 Hz logic falls behind under heavy load** (benchmark 25-55 ticks/s, 18-39 ms per tick); check that Battery saver (ARM 333)
   keeps 60 ticks/s in real play (section "CPU ticks under heavy load").
4. **Single 38-46 ms frame hitches** in about half the benchmark runs; cause unknown.
5. **DONE with C3 (D-163; owner's Vita test pending).** **Slow `EntityVisible` for far-away enemies** (51-57 ms ticks in step 5.3); fixed by C3.
6. **DONE (D-160 item 2).** **The debug menu's ending-2 refusal text** named the old "Select + Square" chord (debug only); it now names the debug menu's RUN page.
7. **First boot frame at about 2.0 s** (target under 1 s; `vglInit` 1.5 s; the system shows the same picture meanwhile).
8. **First Play to gameplay about 6.4 s** (plan 14 goal 5 s): stream the game's music (item D1), shorten the sound set-up (1.1 s).
9. **One 126 ms hitch on the loading screen** while `gfx/npc/mental.b3d` uploads.
10. **Frame gaps of 144-156 ms when the boot video opens.**
11. **A language change followed by Play** still loads through the old path (about a 1 s freeze, D-156).
12. **Launch error C1-2755-9** after many reinstalls (developer only so far; section below).

**B. Bugs of the original (D-127; one fixing pass at the end, each tested by the owner; `docs/ORIGINAL_BUGS.md`)**
OB-002 (bump mapping: restore or not), OB-004 (`introskip` typo), OB-005 (integer `Rand` in the ending shake), OB-006 / OB-041 (the
ending blur gets the camera handle), OB-011 (two sounds loaded twice), OB-012 (4:3 logic frustum on the 16:9 view), OB-014 (3D sounds
played with `PlaySound`), OB-015 (undeclared `StartX` / `EndX`), OB-016 (undeclared `SoundChannel2`), OB-017 (Int position fields),
OB-020 (ACT_MENTAL_TRAP comparison), OB-021 (ACT_WAIT timer index), OB-022 (ACT_TRICK trigger radius), OB-040 (integer division in the
transition music volume), OB-042 (elevator timer overwritten). No effect on the Vita: OB-001, OB-003, OB-007, OB-013. Multiplayer only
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

**D. Technical notes**
1. Stream the game's own music (about 20 MiB RAM less, faster first Play; D-141 item 2, D-159).
2. vitaGL's 32 MiB circular pool could shrink, if measured (D-157 item 5).
3. Three untested corners of the Blitz string / number helpers (HANDOVER pitfalls): a decision before game code depends on them.
4. SCP – Containment Breach: audio from a given position (section below; not decided).
5. Research Vita hardware anisotropic filtering (owner, outside this project's scope): is there any way to enable the SGX543's 2x anisotropy on retail firmware (e.g. the removed `sceGxmTextureSetAnisoMode` of early firmware, GPU register / control word bits not validated by GXM, how retail games or Sony's own SDK did it); not a task of this port, see D-172 for everything already tried.

**E. Housekeeping**
1. Licensing for M8 (HANDOVER "Licensing": the original's CC variants, "Deep Hell" / "Elevator", textures / models / sounds, `Pretext.TTF`).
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

## Texture corruption: the "SCP sign artifacts" (owner, 2026-12-08; post-port bug A2; investigation in `claude/texture-corruption`, D-175)
**Symptom (owner's Vita screenshots and phone videos).** Only up close, fading smoothly with distance (so only mip level 0 is damaged; trilinear
blends to the intact level 1): (1) the sign texture `gfx/map/label.jpg.t9` (EN and RU): a black shape at the top left of the yellow header with a
staircase of square blocks as its edge; (2) the brick wall `gfx/brickwall.jpg.t9`: a black rectangle at the same texture position on both
corridor walls, a few blue / green pixels in its corner; (3) the ceiling (concrete): patches of brick pattern. The shape changes between builds
and runs, and is sometimes absent. Independent of MSAA. First seen 2026-12-08, the day after the loader thread and the staging ring (M7 step 7.4,
D-156) were accepted. Block-aligned rectangles and staircases are what a contiguous byte range overwritten in a block-swizzled DXT texture looks
like. The z-fighting at a wall corner seen at the same time is a different bug (round 2 of this item, below).

**Round 1 (this branch): findings.**
- **The data we ship is clean (host check, 2026-12-14).** The asset packs were built (`python3 tools/assets build`, twice: all four packs
  byte-identical, so the baker is deterministic), every texture entry's CRC matches its TOC record and its levels add up to its size; mips 0 and 1
  of `brickwall`, `brickwall_a2`, `concretefloor(_a2)`, `concretewall(_a2)` and `label` (EN and RU) were decoded with Pillow's DXT reader and compared
  with the original JPG per 4x4 block: the worst block's mean error is 13-21 (0-255 scale) for every one, no outlier, no black or foreign block
  (the zero DXT blocks of `label` are the sign's black lettering). So the damage happens on the way to GPU memory, not in the baker.
- **The staging ring is not the suspect.** vitaGL copies the entry's bytes into its own temporary memory synchronously (`gpu_alloc_mapped_temp` +
  `vgl_fast_memcpy`, `gpu_utils.c:753-791`) before the GPU transfer; `TEXTURE_UPLOADS_SPEEDHACK`, which would hand the GPU the caller's pointer,
  is not set (`cmake/VitaGL.cmake`). The ring's release rule (`pack_loader.cpp` `Reserve` / `Release`, the host ThreadSanitizer run of D-156 item 11)
  and the language-texture switch (`resource_set.cpp` `SwitchLanguage`: reads on the render thread, makes the new texture before the old one goes)
  hold up under review.
- **The prime suspect is vitaGL's compressed upload, `gpu_utils.c` (pinned commit a226645).** For a power-of-two DXT level
  `gpu_alloc_compressed_texture` copies with **`sceGxmTransferCopy` (an asynchronous GPU transfer, notification `NULL`, lines 756 / 774 / 789)**
  and never waits for it: `sceGxmTransferFinish` is called in one place only (`framebuffers.c:175`, `glReadPixels`). The next level then needs a
  bigger block: **line 710 `vgl_realloc(tex->data, tex_size)`** (a level above 0 whose chain is longer than the block); a moved block copies the
  old bytes with the CPU **while level 0's transfer may still be running**, and the transfer then finishes writing into the old, freed block (or
  into whatever was allocated there since). That gives exactly the picture: only level 0 (the level whose block is moved) is damaged, in the
  block-swizzle order (rectangles / staircases of squares), with zeros or another texture's bytes, never the same twice, and only since
  uploads were made back to back with the GPU busy (the loader thread and the slices of D-156; before, frames and sleeps sat between uploads).
  Every 3D texture is a power of two, so all of them take this path (`CreateTexture` in `render/texture.cpp` uploads the levels in order).
  A second, smaller observation: for a level under 4 pixels a side (2x2, 1x1) the transfer's `w / 4` or `h / 4` is 0.
  **Not proven on the Vita:** the code shows the hazard, only the owner's run shows that it is the cause.
- **A diagnostic is in the build** (`render/texture_audit.*`): it knows what every mip level of every 3D texture must look like in GPU memory and
  reads it back after the game set loads, after 60 s of play and at the main menu; see D-175 for the `TEXAUDIT:` lines and the owner's test.
- **The fix is the pull request's second commit** (D-175 item 4): `platform::WaitForGpuTransfers()` (`sceGxmTransferFinish`) after every level
  `CreateTexture` uploads. The first commit alone is the control build; the owner compares the two. Not confirmed on the Vita.

**Round 2 (after the owner's run).** The z-fighting at a wall corner (per-frame flicker): handled after the corruption, with the report of the
geometry scan (coplanar or overlapping faces); D-158 item 1(b) (the 24-bit depth buffer) is the earlier note on the same kind of sign.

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
- **If RAM or load time matters later:** Ogg entries could be streamed from the pack through a SoLoud `File` instead of staying
  compressed in RAM (about 20 MiB less, an SD read on the mixer thread); not done, D-141 item 2.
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
