# Open items: the owner's overview

A short, plain list of everything still open after release 1.0.0. The full notes behind each line are in
[TODO.md](TODO.md) ("Post-port list") and [ORIGINAL_BUGS.md](ORIGINAL_BUGS.md). Updated 2026-12-22 (A15, C10, D1, D2). Done items are marked ✅ and struck through.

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
14. **Sounds keep playing after quitting to the main menu.** Quit while the first radio message plays and it goes on in the menu.
    Wanted: every sound of the run stops when you go back to the main menu. Cause found, not fixed yet (TODO.md A14).
15. **Black rectangle in ending 2**, right after the white fade puts you at the entrance door, until the cutscene ends. It is the
    vignette: the camera zooms out to half there, so the vignette covers only the middle half of the screen. Not fixed yet (TODO.md A15).

## B. Bugs of the original game

Copied on purpose; fixed in one pass at the end, each tested by you.

| Bug | What happens |
|---|---|
| OB-002 | Bump mapping is in the code but never switched on; you said it was meant to be on |
| OB-004 | Intro files load even when the intro is skipped (typo) |
| OB-005 | The ending's camera shake never moves (integer random) |
| OB-006, OB-041 | The ending blur gets a wrong value, which may give a fully opaque or black frame in the credits |
| OB-011 | The red-mist voice is not placed in 3D |
| OB-012 | Game logic "sees" a 4:3 view while the screen shows 16:9, so things at the screen edges count as out of view |
| OB-014 | Four 3D sounds are played without a position |
| OB-015 | Some enemies and objects spawn 0.5 units off; glimpses can stand in the wall |
| OB-016 | One sound fade at death and in the ending never happens |
| OB-017 | Enemies remember your position rounded to whole units |
| OB-020 | A scare sound plays regardless of distance |
| OB-021 | One event's timer counts on the wrong floor |
| OB-022 | The SCP-173 "trick" events almost never trigger (trigger area too small) |
| OB-040 | The transition music cuts off instead of fading |
| OB-042 | The elevator event can restart if you climb back up |
| OB-043 | Black rectangle (the vignette) in ending 2; being fixed now, see A15 |

No effect on the Vita: OB-001, OB-003, OB-007, OB-013. Multiplayer only, not ported: OB-008, OB-009, OB-010.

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
10. **Ending-2 credits music:** a delay and a fade-in instead of an instant start; barely heard under the final radio speech, then a
    smooth rise to normal when it ends; the song's first words timed to a good transition. It must carry on into the main menu
    without restarting (the code already does that). Details in TODO.md C10.

## D. Technical notes

1. ✅ ~~Stream the game's own music.~~ Done (D-176, PR #90): about 10 MiB less RAM and the first Play about 0.5 s faster, measured.
2. **The renderer's 32 MiB memory pool can shrink to 24 MiB** (your floor): measured peak 0.83 MiB in one frame (D-176). The change
   itself is still to do.
3. Three untested corners of the ported Blitz string / number functions: a decision before game code relies on them.
4. SCP - Containment Breach will need audio that can start at a given second. Five options are listed in TODO.md; nothing is
   decided.
5. Research Vita hardware anisotropic filtering (outside this project): any way to enable the SGX543's 2x anisotropy on retail
   firmware. Everything already tried is in D-172.
6. **Full audit of the port against the original** (planned, owner 2026-12-22): once the original-bugs pull requests are reviewed, tested and
   merged, compare all of `game.bb` with the port in one Ultracode run, every finding checked by a second agent; report only, no fixes.
   The owner gives the go right before it starts.

## E. Housekeeping

1. **Licensing:** the exact Creative Commons variants of the original and the Extended Edition, two music tracks, the origin of
   textures, models and sounds, the `Pretext.TTF` font; also the SoLoud copyright line and a few small vitaGL library licences.
2. **Your review list** in [PENDING_REVIEW.md](PENDING_REVIEW.md): docs-only changes merged that you have not confirmed yet.
3. **Branch clean-up on your PC:** run `tools/ci/prune_branches.sh --delete` in WSL (the cloud session may not delete branches).
4. `deploy.cmd` / `build.cmd` fail when started from a `\\wsl.localhost\...` folder (fix parked).
