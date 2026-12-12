# Open items: the owner's overview

A short, plain list of everything still open after release 1.0.0. The full notes behind each line are in
[TODO.md](TODO.md) ("Post-port list") and [ORIGINAL_BUGS.md](ORIGINAL_BUGS.md). Updated 2026-12-12.

## Where we are

- **Released:** version 1.0.0 on GitHub Releases (tag `v1.0.0`, VPK from the CI build of `main` commit `03d086a`).
- **M8 (release candidate)** is formally still open: your full playthroughs in English and Russian on both modes, plus the
  licensing items in section E.

## A. Bugs found during the port (still open)

1. **Wrong facing at the entrance after the first run.** Only the first run after launch faces down the corridor, away from
   the door. Later runs (Play again, restart) can face sideways.
2. **Artifacts on the SCP sign** in the entrance section.
3. **The 60 Hz game logic falls behind under heavy load** (25-55 ticks per second in the benchmark). Still to check in real
   play, mainly in Battery saver mode.
4. **Single 38-46 ms frame hitches** in about half the benchmark runs. Cause unknown.
5. **Slow line-of-sight checks for far-away enemies** (51-57 ms ticks). Improvement C3 fixes it.
6. **Stale debug text:** the debug menu's ending-2 message names the old "Select + Square" combination. Debug only.
7. **First boot frame takes about 2.0 s** (target under 1 s). The system's boot picture covers it.
8. **From Play to gameplay takes about 6.4 s** (goal 5 s).
9. **One 126 ms hitch on the loading screen** while one monster model loads.
10. **144-156 ms frame gaps** when the boot video opens.
11. **Changing the language, then pressing Play,** freezes for about 1 s.
12. **Launch error C1-2755-9** after many reinstalls. Seen only on the developer setup so far.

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

No effect on the Vita: OB-001, OB-003, OB-007, OB-013. Multiplayer only, not ported: OB-008, OB-009, OB-010.

## C. Improvements over the original (your ideas)

1. Saving between floors: a save icon, deleted when you die.
2. A gamma calibration screen on first launch.
3. A distance limit for line-of-sight checks (fixes A5).
4. Stop the blur building up while paused.
5. Smoother floor signs (they shimmer at a distance).
6. Anisotropic filtering.
7. Add "Davilkus Games" and "Regalis" to the second ending's credits.
8. Speed-ups that keep the results identical, in the final optimisation pass.
9. Later: subtitles, a statistics screen, multiplayer.

## D. Technical notes

1. Stream the game's own music: about 20 MiB less RAM and a faster first Play.
2. The renderer's fixed 32 MiB memory pool might shrink, if measured.
3. Three untested corners of the ported Blitz string / number functions: a decision before game code relies on them.
4. SCP - Containment Breach will need audio that can start at a given second. Five options are listed in TODO.md; nothing is
   decided.

## E. Housekeeping

1. **Licensing:** the exact Creative Commons variants of the original and the Extended Edition, two music tracks, the origin of
   textures, models and sounds, the `Pretext.TTF` font; also the SoLoud copyright line and a few small vitaGL library licences.
2. **Your review list** in [PENDING_REVIEW.md](PENDING_REVIEW.md): docs-only changes merged that you have not confirmed yet.
3. **Branch clean-up on your PC:** run `tools/ci/prune_branches.sh --delete` in WSL (the cloud session may not delete branches).
4. `deploy.cmd` / `build.cmd` fail when started from a `\\wsl.localhost\...` folder (fix parked).
