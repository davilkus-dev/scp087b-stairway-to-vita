# Open items: the owner's overview

A short, plain list of everything still open after release 1.0.0. The full notes behind each line are in
[TODO.md](TODO.md) ("Post-port list") and [ORIGINAL_BUGS.md](ORIGINAL_BUGS.md). Updated 2026-12-22 (PR #125 merged: z-fighting, the sign font, credits, pictures). Done items are marked ✅ and struck through.

## Where we are

- **Released:** version 1.0.0 on GitHub Releases (tag `v1.0.0`, VPK from the CI build of `main` commit `03d086a`).
- **Since 1.0.0 (merged to `main`, PR #82, tested on the Vita 2026-12-14):** entrance facing, ending-2 credits, sign
  mipmaps, line-of-sight limit, debug text, gamma calibration screen, pause blur, texture sharpness bias (D-160..D-173).
  Not released yet (no new version number).
- **M8 (release candidate)** is formally still open: your full playthroughs in English and Russian on both modes, plus the
  licensing items in section E.

## A. Bugs found during the port

1. ✅ ~~**Wrong facing at the entrance after the first run.** Only the first run after launch faces down the corridor, away from
   the door. Later runs (Play again, restart) can face sideways.~~ Fixed for every section (D-160).
2. ✅ ~~**Artifacts on the SCP sign** in the entrance section (also black blocks on walls, bricks in the ceiling).~~ Fixed (D-175):
   vitaGL's asynchronous texture copies were never waited for, so a moved texture block got overwritten; tested on the Vita
   2026-12-14 (PR #86).
3. **The 60 Hz game logic falls behind under heavy load** (25-55 ticks per second in the benchmark). Still to check in real
   play, mainly in Battery saver mode.
4. **Single 38-46 ms frame hitches** in about half the benchmark runs. Cause not proven (suspected: log writes of that time, gone since D-187).
   Built, waits for your Vita test (D-194): a slow gameplay frame now writes a `SLOWFRAME:` line in `boot.log` that says where the time went.
5. ✅ ~~**Slow line-of-sight checks for far-away enemies** (51-57 ms ticks).~~ Fixed by C3 (D-163).
6. ✅ ~~**Stale debug text:** the debug menu's ending-2 message names the old "Select + Square" combination.~~ Fixed (D-160).
7. **First boot frame takes about 2.0 s** (target under 1 s). The system's boot picture covers it. Not changed (D-194): most of it is
   suspected to be the graphics library mapping its memory pools; new `boot.log` lines will split the time.
8. **From Play to gameplay takes about 5.4 s** (goal 5 s; was 5.8-5.9 s before the music streaming of D1). Built, waits for your Vita test
   (D-194): sounds are set up while the files are read; estimated 4.0-4.7 s.
9. **One 126 ms hitch on the loading screen** while one monster model loads, and stutter (about 50 ms) while textures upload. Built, waits
   for your Vita test (D-194): models are prepared off the drawing thread, a large texture gets its own frame.
10. **144-156 ms frame gaps** when the boot video opens. Built, waits for your Vita test (D-194): frames between the start-up steps; the
    cause is suspected, not proven, and a long gap now says in `boot.log` what ran.
11. **Changing the language, then pressing Play,** freezes for about 1 s. Built, waits for your Vita test (D-194): the loading bar keeps
    moving while the other language is read.
12. **Launch error C1-2755-9** after many reinstalls. Seen only on the developer setup so far.
13. ✅ ~~**Z-fighting and overlapping geometry.**~~ Fixed, every place of [ZFIGHT_SCAN.md](ZFIGHT_SCAN.md) (D-191, PR #125).
14. ✅ ~~**Sounds keep playing after quitting to the main menu.**~~ Fixed (PR #102).
15. ✅ ~~**Black rectangle in ending 2.**~~ Fixed (D-177, PR #102).
16. ✅ ~~**Debug menu over the pause menu.**~~ Fixed (D-186, PR #120).
17. ✅ ~~**The debug menu refuses silently.**~~ Fixed (D-186, PR #120).
18. ✅ ~~**Bright flash at the start.**~~ Fixed (D-186, PR #120).
19. ✅ ~~**The walls' relief is barely visible.**~~ Fixed (your choice Medium, D-188, PR #120); the menu background, icon, LiveArea and README pictures show the new walls (PR #125).
20. ✅ ~~**Section 2 unlocked without section 1.**~~ Fixed (D-186, PR #120).
21. ✅ ~~**Broken sound and a freeze on return from the home screen.**~~ Fixed (D-187, PR #120); if it ever comes back, `platform.log` now shows what stood still.
22. **Debug menu, floor jump into empty space** (small): the two storeys below the first ending (jumps to 128 and 129) and below the second
    (164 and 165) are empty shafts in the original too. A normal game never goes there, but the debug menu jumped there without a word and you
    fell to your death. Built, waits for your Vita test (D-194): the menu refuses these, and four more jumps found to kill the same way
    (0, 126, 140, and 49 in the lower sector).
23. **The first 173 (floors 31-35, every map) cannot be passed. Blocks every run; must be fixed before the next release.** Our own mistake: the OB-015
    repair (D-182, PR #102) moved it 0.5 units closer to the only way past, inside its 2.3-unit attack radius. Release 1.0.0 does not have this (older than the
    repair). Found by the simulator of [research/BALANCE.md](research/BALANCE.md) and repeated by the maintainer on other maps: 0 of 144 simulated players pass
    today; with the original's place, 24 of 24 near-perfect, 40 of 40 experienced, 28 of 40 average and 4 of 40 first-time ones do. Not yet seen on a Vita.
    Repair (in test, for both balances): `StartX -/+ 1.8` becomes `1.3` in `src/game/events/act_173.h`.

## B. Bugs of the original game

✅ **All repaired** and passed on your Vita on 2026-12-22 (PR #102). OB-001 and OB-007 had nothing to repair in the port. The multiplayer ones
(OB-008 to OB-010) are written down as repaired lines for a later multiplayer port. The list is in [ORIGINAL_BUGS.md](ORIGINAL_BUGS.md).

**New, you decided to repair it in both balances (2026-12-22; simulated, not yet seen on a Vita, not built):** about 3 % of the maps cannot be finished, in the original too: the pit of `map12` closes the
big stairs room two floors below it (floors 52-80). Details and a debug-menu recipe: [research/BALANCE.md](research/BALANCE.md), sections A and B.

## C. Improvements over the original (your ideas)

**The last big step: rebalance the game** (owner, 2026-12-22), after the bug fixes and the full audit. Some encounters cannot be survived and
the first ending is close to impossible. A setting brings back the original balance. Details in TODO.md, "Rebalance the game".

1. Saving between floors: a save icon, deleted when you die.
2. ✅ ~~A gamma calibration screen on first launch.~~ Done (D-170).
3. ✅ ~~A distance limit for line-of-sight checks (fixes A5).~~ Done: 40 units (D-163).
4. ✅ ~~Stop the blur building up while paused.~~ Done: visible build-up, capped at 2 s, fast recovery (D-171).
5. ✅ ~~Smoother floor signs (they shimmer at a distance).~~ Done: trilinear mipmaps (D-162).
6. ✅ ~~Anisotropic filtering.~~ Not possible through GXM on retail firmware (D-172); replaced by a -0.5 texture sharpness bias
   (D-173). Shader-based anisotropic filtering is still proposed (D-174); a cheap version cost
   73 % more on the test scene and looked bad.
7. ✅ ~~Add "Davilkus Games" and "Regalis" to the second ending's credits.~~ Done (D-161).
8. Speed-ups that keep the results identical, in the final optimisation pass.
9. Later: subtitles, a statistics screen, multiplayer.
10. ✅ ~~**Ending-2 credits music.**~~ Done (D-178, PR #102).

## D. Technical notes

1. ✅ ~~Stream the game's own music.~~ Done (D-176, PR #90): about 10 MiB less RAM and the first Play about 0.5 s faster, measured.
2. ✅ ~~**The renderer's memory pool, 32 to 24 MiB.**~~ Done (D-176 item 14, PR #102).
3. Three untested corners of the ported Blitz string / number functions: a decision before game code relies on them.
4. SCP - Containment Breach will need audio that can start at a given second. Five options are listed in TODO.md; nothing is
   decided.
5. ✅ ~~Research Vita hardware anisotropic filtering.~~ Closed, see item 8.
6. **Full audit of the port against the original** (planned, owner 2026-12-22): once the original-bugs pull requests are reviewed, tested and
   merged, compare all of `game.bb` with the port in one Ultracode run, every finding checked by a second agent; report only, no fixes.
   The owner gives the go right before it starts.
7. ✅ ~~**Batching and GPU instancing.**~~ Answered in [research/BATCHING.md](research/BATCHING.md): possible, but nothing in the 3D world is worth it (about 9
   draw calls on a normal floor; the pixels are the limit). The one candidate, menu text (one draw call per letter), is
   built (D-189, PR #120). Instanced skinned enemies: an idea for Containment Breach.
8. ✅ ~~**Anisotropic filtering, second look.**~~ Closed (2026-12-22): two probe runs on your Vita show that a normal app cannot switch it on
   ([report](research/ANISOTROPIC_FILTERING.md)). The -0.5 bias (D-173) stays. For a separate project after this game, with a kernel plugin:
   [the starting prompt](research/ANISO_KERNEL_PLUGIN_PROMPT.md).

## E. Housekeeping

1. **Licensing:** the exact Creative Commons variants of the original and the Extended Edition, two music tracks, the origin of
   textures, models and sounds, the `Pretext.TTF` font; also the SoLoud copyright line and a few small vitaGL library licences.
   **Report done (2026-12-22): [LICENCE_REPORT.md](LICENCE_REPORT.md).** `radioMusic.ogg` (BTS, a commercial song)
   is replaced by Kevin MacLeod's "Your Call" (D-190, heard on the Vita). The missing credits are in (D-192) and
   the sign font is our own, Floor 173 (D-193, PR #125). Open: a licence statement from the Extended Edition's author, and the files whose source is still unknown (the report's list).
2. **Your review list** in [PENDING_REVIEW.md](PENDING_REVIEW.md): docs-only changes merged that you have not confirmed yet.
3. **Branch clean-up on your PC:** run `tools/ci/prune_branches.sh --delete` in WSL (the cloud session may not delete branches).
4. **For the next release notes:** "Install the new version over the old one. Deleting the game's bubble deletes your progress." (Seen on your Vita on
   2026-12-22: bubble deleted, save gone.) Still to check once: a VPK installed over the old version with VitaShell keeps the save.
5. `deploy.cmd` / `build.cmd` fail when started from a `\\wsl.localhost\...` folder (fix parked).
