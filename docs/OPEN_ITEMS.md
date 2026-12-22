# Open items: the owner's overview

A short, plain list of everything still open after release 1.0.0. The full notes behind each line are in
[TODO.md](TODO.md) ("Post-port list") and [ORIGINAL_BUGS.md](ORIGINAL_BUGS.md). Updated 2026-12-22 (PR #102 merged; A16 to A20, D7, D8). Done items are marked ✅ and struck through.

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
4. **Single 38-46 ms frame hitches** in about half the benchmark runs. Cause unknown.
5. ✅ ~~**Slow line-of-sight checks for far-away enemies** (51-57 ms ticks).~~ Fixed by C3 (D-163).
6. ✅ ~~**Stale debug text:** the debug menu's ending-2 message names the old "Select + Square" combination.~~ Fixed (D-160).
7. **First boot frame takes about 2.0 s** (target under 1 s). The system's boot picture covers it.
8. **From Play to gameplay takes about 5.4 s** (goal 5 s; was 5.8-5.9 s before the music streaming of D1).
9. **One 126 ms hitch on the loading screen** while one monster model loads. Since the A2 fix (D-175) the loading
   screen also stutters more (frame gaps about 50 ms while textures upload; total loading time unchanged).
10. **144-156 ms frame gaps** when the boot video opens.
11. **Changing the language, then pressing Play,** freezes for about 1 s.
12. **Launch error C1-2755-9** after many reinstalls. Seen only on the developer setup so far.
13. **Z-fighting and overlapping geometry** (later): fix every coplanar / overlapping place listed in
    [ZFIGHT_SCAN.md](ZFIGHT_SCAN.md) (Z1 critical: the `map3.x` alcove ceiling; Z2-Z6 major). The original has the same
    overlaps, so each fix is a deliberate improvement (decision entry + DEVIATION).
14. ✅ ~~**Sounds keep playing after quitting to the main menu.**~~ Fixed (PR #102).
15. ✅ ~~**Black rectangle in ending 2.**~~ Fixed (D-177, PR #102).
16. **Debug menu over the pause menu:** the two overlap, and noclip cannot be turned on while the game is paused.
17. **The debug menu refuses silently**, for example "Jump to ending 2" from the wrong section. It should offer to switch, or say why not.
18. **Bright flash at the start:** sometimes the picture is bright for a frame or two before the dark start.
19. **The walls' relief (normal maps) is barely visible.** It must become clearer without darkening a wall you stand close to.
20. **Section 2 can be unlocked while section 1 is not.** Section 2 must always unlock section 1.
21. **Broken sound and a freeze of about 3 seconds** once when coming back from the home screen to the main menu. Being worked on; the cause is not
    proven yet.

## B. Bugs of the original game

✅ **All repaired** and passed on your Vita on 2026-12-22 (PR #102). OB-001 and OB-007 had nothing to repair in the port. The multiplayer ones
(OB-008 to OB-010) are written down as repaired lines for a later multiplayer port. The list is in [ORIGINAL_BUGS.md](ORIGINAL_BUGS.md).

## C. Improvements over the original (your ideas)

**The last big step: rebalance the game** (owner, 2026-12-22), after the bug fixes and the full audit. Some encounters cannot be survived and
the first ending is close to impossible. A setting brings back the original balance. Details in TODO.md, "Rebalance the game".

1. Saving between floors: a save icon, deleted when you die.
2. ✅ ~~A gamma calibration screen on first launch.~~ Done (D-170).
3. ✅ ~~A distance limit for line-of-sight checks (fixes A5).~~ Done: 40 units (D-163).
4. ✅ ~~Stop the blur building up while paused.~~ Done: visible build-up, capped at 2 s, fast recovery (D-171).
5. ✅ ~~Smoother floor signs (they shimmer at a distance).~~ Done: trilinear mipmaps (D-162).
6. ✅ ~~Anisotropic filtering.~~ Not possible through GXM on retail firmware (D-172); replaced by a -0.5 texture sharpness bias
   (D-173). Shader-based anisotropic filtering is proposed for later, maybe a quality mode (D-174).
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
5. Research Vita hardware anisotropic filtering: see item 8.
6. **Full audit of the port against the original** (planned, owner 2026-12-22): once the original-bugs pull requests are reviewed, tested and
   merged, compare all of `game.bb` with the port in one Ultracode run, every finding checked by a second agent; report only, no fixes.
   The owner gives the go right before it starts.
7. ✅ ~~**Batching and GPU instancing.**~~ Answered in [research/BATCHING.md](research/BATCHING.md): possible, but nothing in the 3D world is worth it (about 9
   draw calls on a normal floor; the pixels are the limit). The one candidate, menu text (one draw call per letter), is
   being built (owner, 2026-12-22). Instanced skinned enemies: an idea for Containment Breach.
8. **Anisotropic filtering, second look** (research running): the first probe run (2026-12-22) shows that the setting in the texture words
   alone does nothing ([report](research/ANISOTROPIC_FILTERING.md)). The owner wants it followed down to the lowest level until it is clear
   that no way works. One untested difference is left (vitaGL's texture type 5; Apple's driver uses type 0 on the same chip generation): **the owner
   runs the second probe** ([steps](../tools/aniso_probe/README.md)). Nothing is built into the game meanwhile; the -0.5 bias (D-173) stays.

## E. Housekeeping

1. **Licensing:** the exact Creative Commons variants of the original and the Extended Edition, two music tracks, the origin of
   textures, models and sounds, the `Pretext.TTF` font; also the SoLoud copyright line and a few small vitaGL library licences.
   **Report done (2026-12-22): [LICENCE_REPORT.md](LICENCE_REPORT.md).** Open before the next release: replace
   `radioMusic.ogg` (it is BTS, "Boy With Luv (feat. Halsey)", a commercial song), add the missing credits (two Kevin MacLeod tracks, SCP: Containment Breach, the Russian voice team), decide
   about the font, ask the Extended Edition's author for a licence statement.
2. **Your review list** in [PENDING_REVIEW.md](PENDING_REVIEW.md): docs-only changes merged that you have not confirmed yet.
3. **Branch clean-up on your PC:** run `tools/ci/prune_branches.sh --delete` in WSL (the cloud session may not delete branches).
4. `deploy.cmd` / `build.cmd` fail when started from a `\\wsl.localhost\...` folder (fix parked).
