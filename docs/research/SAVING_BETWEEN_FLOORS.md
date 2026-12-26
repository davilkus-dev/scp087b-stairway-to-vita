# Saving between floors: work in progress (D-197, Proposed)

State note of 2026-12-26, 15:25 UTC. **Stopped on the maintainer's order; start again only on "resume".** Not run on a Vita, no test of the new
game code has run, no pull request, no CI run, no agent or background task is running.

## Done
| Part | State |
|---|---|
| `src/core/run_save.*`: file format, two slots, "no run" mark | Written; `tests/test_run_save.py` was left unfinished by a stopped agent and never run by the orchestrator |
| `src/game/run_snapshot.*`: the run as bytes | Written, compiles; never run |
| `src/game/safe_point.h`: where a run may be saved | Written from the event code by reading; the independent audit was stopped without a report |
| `src/game/run.cpp`: `SaveTick`, `ContinueSavedRun`, removal at the hit, at a new run and after the credits, `neverSave` after a debug tool | Written; never run |
| Host build of the real game code (`docs/research/balance/sim/sim.sh build`) | Compiles and links with the above |
| Icon: `tools/make_save_icon.py`, `gfx/save_icon.png.img` in `menu.pak` (64x64, DXT5) | Its agent reports it done, its tests passing; the orchestrator has not looked at it |

## Open, in this order
1. Review the diff of the stopped menu / writer agent (`src/platform/save_data.*`, `src/app/`, `src/debug/render_test.*`, `src/engine/ui/`, strings):
   unfinished, not read. `tests/test_ui_screens.py` fails on the main menu's list of rows.
2. Syntax-only compile of every changed C++ file with the VitaSDK compiler; whether the Vita build links is not known.
3. The proof: a new `t_save.cpp` beside the simulator's tools: play a run with recorded inputs, load each save into a second `Run`, replay, compare the
   whole `GameState`, the scene and the random generator every tick; both sections, the second area, both balances, many seeds. It also shows on
   which floors saves really happen.
4. Check by that proof: `CaveMusic` (floor test is a guess), stale entity variables, floors where `SoundChannel` (the radio, about 4 minutes) holds saves back.
5. Finish `tests/test_run_save.py`; a hostile review of the death and quit rules; D-197 (Proposed); docs; full tests, `tools/check_strings.py`, one CI
   run by hand; draft pull request with the Vita test list; call back the maintainer.

## Rules chosen so far
1. A run is saved at the end of a tick of normal play: alive, on the ground, no monster exists, no event is running, and the player's floor has
   nothing left that can start; once per floor. Exact rule and reasons: `src/game/safe_point.h`. A run in which a debug tool was used is not saved from then on. Multiplayer never saves.
2. Two files (`run_a.bin`, `run_b.bin`, 8 KiB each), always the older one written. Removing a run is a write of a "no run" mark into the older file
   first, then into the other: deleting files would leave a moment where the older save is the newest.
3. Death: the first tick with `KillTimer > 0` (before the death screen) submits the mark. Open window: one write (160-400 ms measured for the
   137-byte save, not measured for 8 KiB).
4. Continue: the save is removed when the loaded run leaves the place it was saved at, so a crash while loading costs nothing. Quitting between
   there and the next safe point loses the run; the pause menu must say so.
5. A new game over a saved run asks first. Damaged or other-version files: one message, then marks.

## Found so far
- `ILLUSIONS` and `ENDING_2` draw `Rand(1,2)` only if `SoundChannel` is silent (`room_events_loop.h`, `ending_loop.h`). A sound cannot be saved, so a
  point where it still plays and such an event is ahead must not count as safe.
- After the elevator `MUSIC_ON` is off and nothing restarts the cave loop: the snapshot starts it itself (`CaveMusic`, floor test to be checked).
- The simulator's shim no longer compiled (`CreateMesh` was split by D-194): repaired in `docs/research/balance/sim/shim/host_platform.cpp`.
