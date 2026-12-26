# Saving between floors: work in progress (D-197, Proposed)

State note of 2026-12-26, 15:22 UTC. Paused by the maintainer's order (usage limit). Nothing here has been tested or run on a Vita.

| Part | State |
|---|---|
| `src/core/run_save.*`: file format, two slots, "no run" mark | Written, compiles; tests not finished |
| `src/game/run_snapshot.*`: the run as bytes | Written, syntax-checked on the host only; never run |
| `Scene::ReadState/WriteState`, `World::RestoreContacts`, `FloorWindow::Restore`, `Random::Restore` | Written for it |
| `Run::ContinueSavedRun` | Declared in `run.h`, NOT implemented |
| Safe-point rule (`src/game/safe_point.h`) | Not written; the per-event audit was stopped before its report |
| Menu, notices, save writer | Started by an agent that was stopped: read the diff before trusting it |
| Icon | `tools/make_save_icon.py`; agent was finishing |
| Proof on whole runs, hostile review, D-197 entry, pull request, CI | Not started or stopped |

## Rules chosen so far
1. A run is saved at the end of a tick of normal play: alive, on the ground, no monster exists, no event is running, and the player's floor has
   nothing left that can start; once per floor. A run in which a debug tool was used is not saved from then on. Multiplayer never saves.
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
