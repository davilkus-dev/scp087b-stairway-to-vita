# 08. Integration: where multiplayer hooks into our code

Read on branch `claude/multiplayer` at `9a90d81` (same commit as `main`), 2026-12-26. By reading only: nothing was built or run.
C++ paths are relative to `src/`. "Proposal" marks a suggestion; everything else is a fact with its line.
The wire format, the ad-hoc API and the backend are other lanes. Hook numbers (H1...) are used throughout.

## 1. How the program is organised

### 1.1 Threads

| Thread | Core | Does | Where |
|---|---|---|---|
| main = render | 0 | GL, `RenderTest::Frame`, game set loading, swap | main.cpp:383, 582-620 |
| `game_simulation` | 1 | pad, all ticks, menus, `core::Save()` memory; stack 0x10000 (64 KiB) | main.cpp:466-467 |
| `audio_control`, `audio_reader`, `log_writer` | 2 | audio commands, streams, logs | audio.cpp:35, mixer_soloud.cpp:545, log.cpp:188 |
| `save_writer` | 0 | writes the save slots | platform/save_data.cpp:256 |

- Simulation to render is one way, through triple buffers: the scene snapshot, `RunHud` (debug/render_test.cpp:1704) and
  `AppView` (app/app_flow.cpp:728-750). The render thread reads the app view first, then the snapshot.
- Session state should therefore live on the **simulation thread only**: no locks. Proposal: non-blocking sockets there.
  Blocking work (name lookup, HTTP, ad-hoc connection) needs its own `platform::Thread` (platform/thread.h:33-58).
- 64 KiB of stack: no large packet arrays or `MapPlan` copies on the stack (run.cpp:253-254 warns of the same for `GameState`).

### 1.2 The tick

- `RunSimulation` runs 0..n catch-up ticks per pass, then one `Publish` (main.cpp:243-274). Each tick: read the pad, fill
  `TestInput` + `GameInput`, `flow->Tick(input)` (main.cpp:246-268).
- The loop runs at 60 Hz in **every** app state, menus and loading included. So "once per frame in a menu" is the same call as
  "once per tick": one pump in `AppFlow::Tick` covers all.
- System pause (PS button, sleep): no ticks at all (main.cpp:179-196). The network is silent for that time. The original client
  gives up after `autodisconnect time` = 30 s (options.ini, server.bb:21, 1736-1737).
- `timer.Reset` after a resume drops the lost time (main.cpp:215-216): no burst of ticks.
- Map generation and floor building block the simulation thread at Play ("a second or so", app_flow.cpp:502). The pump stands
  still during it.

### 1.3 The app flow

`AppFlow::Tick` (app_flow.cpp:843-873): settings, music, `TickDebug` (**returns early while the debug menu is open**, 853-855),
then by state:

| State | Function | Note |
|---|---|---|
| MainMenu | `TickMenu` 404-428 | screen stack; `playRequested` leads to a music fade, then Loading |
| Loading | `TickLoading` 469-512 | 3 ticks shown, waits for the game set, then `host.BeginPlay` (509) |
| Intro, Run, Pause, Death, Credits | `TickRun` 514-548 | `host.Tick`, quit test, `ObservePhase` |

- `ObservePhase` (605-642) maps `Run::CurrentPhase()` to the app state. `IsPaused` means `Phase::Paused` (run.cpp:1294), and that
  opens the pause menu (app_flow.cpp:215-216).
- `Transition` (169-220) is the only place that changes the state.
- Host calls: `RenderTest::BeginPlay` (render_test.cpp:1990-2002) = `EnterRunMode`, `StartGameRun` (1631-1640), `SetRussian`,
  `BeginIntro`. `EndPlay` (2004-2011) = `Run::EndRun`.

### 1.4 The run

`Run::Tick` (run.cpp:1117) calls `Impl::Tick` (574-705), then `AfterFloors` (709-735), then `AfterKill` (959-1009).

| Step | Ours | game.bb |
|---|---|---|
| intro, blocking endings, death screen | 582-628 | 742-801, 4012, 4294, 5482 |
| `IntroLight` | 632-634 | 870-885 |
| pause loop (stops the world) | 638-650 | 887-961 |
| Start key | 653-668 | 963-981 |
| `doRender`, music, fog | 671-675 | 984-1040 |
| `NoteFloor` (save statistics, port only) | 678-680 | none |
| sprint, stamina, match | 682 | 1041-1122 |
| movement, `UpdateEnemies`, gravity | 690-694 | 1124-1262 |
| `UpdateFloors` | 697 | 1265 |
| glimpses, Kill | 709-734 | 1266-1269 |
| `Follow`, `UpdateWorld` | 963-967 | 1283 |
| blur, `PublishFrame`, look, camera | 985-1007 | 1283-1864 |

Render-only things (snapshot, floor culling) happen in `PublishFrame` (367-380).

## 2. What the original does differently when PlayState is not solo

This is the list the run needs. "Ported" says whether our template already has it.

| game.bb | Multiplayer behaviour | Ported? |
|---|---|---|
| 715-721 | host makes the map; no glimpses; client makes none | no |
| 753, 761 | no wait on the done screen, no intro | we simply skip `BeginIntro` |
| 809-823 | section start ignored: always the upper start (-2.5, `ColliderDefaultY`, -0.5) | use `Section::Upper` |
| 836-838 | `GameStarted = True` from the start | no |
| 853-855 | `UpdateServer()` is the FIRST thing of every iteration | no |
| 870 | the match intro is solo only, so `introtimer` **stays 150** for ever | no |
| 887 | no pause loop | no |
| 963-970 | Esc toggles `IsPaused`; no floor rule, no `PauseTimer` | no |
| 994 | AFK mode: no rendering | `AFKMode` exists, only read in `Movement` |
| 1050-1053 | stamina below 0: speed 1.0, stamina 0 (inside the sprint-key `If`) | no, comment at player_loop.h:118 |
| 1054-1061 | spook visible: walk 1.0; 173, FLASH_2, BEHIND 3.0 | no, same comment |
| 1064, 1101-1105 | no exhaustion; an unseen monster has speed 2.0 | no |
| 1107-1109 | `ACT_DARKNESS` visible: speed 0.5 | no, player_loop.h:166 |
| 1124 | chat or AFK stops movement; **`IsPaused` does not** | yes, player_loop.h:219 |
| 1209-1211 | no `UpdateEnemies` | no |
| 1216-1217 | flying: no gravity | yes, player_loop.h:330-335 |
| 1220 | **an extra `UpdateWorld` right after the gravity move** | no, player_loop.h:337 |
| 1237-1242 | fall death only for Class D | no, player_loop.h:367-374 always kills |
| 1264-1267 | no `UpdateFloors`, no glimpses | no |
| 1269 | `Kill()` | server branch yes, see 5 |
| 1304-1336 | chat lines and chat input | no |
| 1338-1347 | "Lost connection", "High packet lose detected" | no |
| 1349-1796 | menu with AFK, player list, kick, rights, monster choice | no |
| 1807-1841 | player list on Tab | no |
| 1850-1854 | while `IsPaused` only the look is frozen | yes, run.cpp:999-1003 |
| 2542-2545, 2697, 2736-2744 | first floor 0; no second area, no ending room; all FloorActions and timers zeroed | no |

Consequences worth knowing:
- `introtimer` stays 150, so the landing footstep (needs `introtimer = 0`, 1243) never plays in the original multiplayer. The
  walking steps (head bob, player_loop.h:260-268) do. Keep 150 to be exact.
- Because of 1220 the collisions read in 1222-1225 are those of THIS tick, not of the last one as in solo.
- The match flicker (1112-1122) still runs, with its own local `Rand`.

## 3. The map

### 3.1 What exists

- `CreateMap` already writes `MapPlan::mapString`, two characters per floor 0..135 (generation.cpp:98-103, generation.h:44;
  capacity 273 with the terminator). `tests/test_generation.py` compares it (generation.cpp:762 dumps it).
- `BuildFloors` (run.cpp:334-363) needs only `plan.floors[i].room`, `hasSign` and `sign`. A plan can come from a string.
- `StartRun` (run.cpp:411-503) always generates (473) and always makes glimpses (475-476). There is no way in for a given map.
- `RestartGame` generates again (run.cpp:200-209) but is never reached in multiplayer (death_loop.h:195 must not fire, see 5).

### 3.2 What a string parser must do (server.bb:318-397)

| Fact | Line |
|---|---|
| loop `0 To Len/2` **inclusive**: with 272 characters it also makes floor 136, an empty code, so the default room `map` | server.bb:318, 389-390 |
| any unknown code gives `map` | server.bb:389-390 |
| "80" gives `elevator`, but the host writes "80" for `map_elevator` too (`ACT_ELEVATOR_START`) | server.bb:387-388, game.bb:2595, 2621 |
| all FloorActions and FloorTimers are zeroed | server.bb:394-397 |
| `CreateFloor` draws the sign text from the LOCAL random numbers: signs are not the same on each console | game.bb:2060-2096 |

- So on the elevator-start floor an original host and its clients stand in different rooms. Our client of an original host should
  use `Room::Elevator` (what an original client does). What our own host uses there is a design choice; using the parser on our own
  string gives the same room to everybody.
- **Do not apply OB-044 in the parser.** Our `CreateMap` changes one map12 to map and writes "99" (generation.cpp:80-96), so a map
  of ours is consistent for original clients. A map from an original host can hold the blocked pit and must be built as sent.
- `CreateFloor` is a private member of `Builder` in the .cpp (generation.cpp:63-182). The parser belongs in the same file, so that
  the sign code is shared: `bool MapFromString(rng, const char *, MapPlan &)`.
- The host map: `CreateMap(rng, Section::Upper, plan)`, then clear rooms 136..210 and all actions and timers. Our `CreateMap` also
  draws for the second area; that only moves the local random sequence, which nothing sends.

### 3.3 RNG

- One `core::blitz::Random rng` per run (run.cpp:67), seeded in `StartRun` (469) from `MilliSecs()` or a debug preset
  (render_test.cpp:1632-1634). Solo order: AmbientTimer, CreateMap, CreateGlimpses, MatchTimer (470-488).
- Original host order: AmbientTimer (game.bb:707), CreateMap (716), MatchTimer (847), then the loop.
- **No random number is synchronised over the network.** Clients get the map as text and positions as floats. The order matters
  only for fidelity on one console.
- Session random numbers (respawn x at server.bb:1358, horror sounds) use the run's `rng` in the original. Do that on the
  simulation thread. Session identifiers and room codes for our backend must NOT draw from it.

## 4. Collision and the collider type

- Types and the table: game/collision_types.h:11-46, already complete, `hit_friendly` and `hit_invisible` rules included. No change.
- Our player is `hit_player` (6), set at run.cpp:466 and run_start.h:32.
- The host player becomes `hit_friendly` in the first `UpdateServer` (server.bb:587), the client in `JoinServer` (server.bb:475).
- Monsters: hidden `hit_invisible`, flying `hit_map`, visible `hit_monster` (server.bb:1760-1774, every tick).
- `hit_friendly` against `hit_map` is slide, as `hit_player`. There is **no friendly-friendly rule**: players walk through each other.
- Smallest change: the session calls `scene.EntityType(s.collider, type)` through `GameContext` after `StartRun`. No code of
  `StartRun` changes. Three other places write the type back: noclip (`SetNoclip`, run.cpp:1708 on), `TeleportToFloor`
  (death_loop.h:264-266) and `RestartGame` (72-75). All three are debug or solo only: refuse the debug tools in a session.

### 4.1 The floor window: a real problem for a host

- Only floors `PlayerFloor - 3 .. + 6` (one of slack) are shown; the rest are hidden and **do not collide**
  (floor_window.h, floor_stack.cpp:176-259, world.h:113-119). Window = OUR player.
- A host simulates every client with its own `UpdateWorld` (server.bb:1246-1264). A client 10 floors away would fall through.
- `LinePick` sees hidden floors (`SetPickWhenHidden`, run.cpp:359), so the respawn pick is fine.
- Needed: `FloorStack` must keep the floors around every simulated player active. Today `Update` hides again whatever is outside the
  one window (floor_stack.cpp:209-222), so calling `Follow` for each player is not enough.
- Proposal: an extra "keep" set in `FloorStack` (a bit per floor, set by the session each tick, empty in solo), tested at 209 and
  shown in `Follow`. Showing a floor for collision does not draw it: the culling at 233-257 still removes it.
- A client needs none of this: remote players only have positions set from the server.
- `UpdateWorld` runs once per client input in the original (server.bb:1248 "the server needs to be good enough"). The cost on the
  Vita with many clients is **not measured**.

## 5. Death and respawn

`Kill<bool kServer>` (death_loop.h:131-201); the game only instantiates `Kill<false>` (death.cpp:10).

- `Kill<true>` is the HOST's own respawn (death_loop.h:162-193), proven by tests/test_hunt_loop.py:602. `SceneHost` already has all it
  needs: `Rnd`, `LinePick`, `PickedY`, `UpdateWorld` (scene_host.h). Pass `cfg.Brightness` (default argument 80).
- Not usable for a CLIENT. A client runs neither branch: it waits for the server's "alive" (server.bb:1530-1536).
- `Kill<false>` is wrong for a client too: past `KillTimer > 240` it sets `DeathScreen` (death_loop.h:195-198), which game.bb:5480
  allows in solo only. A client calls `Kill` once per received "dead" packet and
  once per tick (server.bb:1531, game.bb:1269), so it counts up to twice as fast and late packets can bring it past 240.
- Proposal: a third case, for example `enum class KillMode { Solo, Server, Client }` with aliases, or `if (s.PlayState == solo)` at
  195. Smallest: skip the call at run.cpp:722 in a session and let the session call its own instantiation.
- `run.cpp:723-732` (death counter, death pass) is only entered with `DeathScreen`, so it stays solo.
- Other players' deaths are the session's work (server.bb:1338-1370), not `Kill`.
- After a client respawns the original calls `UpdateLights()` (server.bb:1534, 2150-2174). Not ported. It sets ambient, fog range,
  camera range and fog colour by `PlayingAs`; all commands exist (scene.h:19, 172, 177).

## 6. Player models

- The model is the enemies' `mental.b3d` with `GFX\npc\player.jpg`, scale 0.15, parented to a pivot (server.bb:459-470).
- `SceneHost::LoadMentalMesh` gives a model with its own animator. `EntityParent`, `EntityAlpha`, `SetAnimTime`, `Animate2`,
  `ResetEntity` are all there (scene.h:67, 98, 124, 150; animate2.h).
- **`player.jpg` is not shipped**: excluded in tools/assets/plan.py:26. It must be taken out of that list, added to
  `GameResources` (resources.h, resources.cpp) and the counts in docs/ASSETS.md:82 and 535 change. It then loads in solo too.
- **Limit: 16.** `kMaxSkinned = 16` bone palettes per snapshot (snapshot.h:25) and as many animators (scene.h:46).
  `LoadAnimMesh` fails for the 17th (scene.cpp:160-167). The original has 31 other players (server.bb:459, 1417).
  - Animators: needed per existing model. Raise it, or create models only for connected players (Proposal; the original
    client makes all 32 at once, hidden with alpha 0).
  - Palettes: only per drawn model, 1,728 bytes each (snapshot.h:23), three snapshots. Raising 16 to 32 costs about 83 KiB
    (estimated: 16 x 1,728 x 3).
- Entity pool: 1,024, the game uses about 400 (scene.h:40). 31 players x 2 entities fit.
- Do not use the `enemies` pool (16, entities.h:168). It has logic of its own, and `DebugTouchKills` and `PruneLeftoverEnemies` read it.
- `TearDown` (run.cpp:303-331) frees only what the run made. The session must free its models **before** `EndRun` and before
  `StartRun`, with `audio.EntityFreed` first (scene_host.h, `FreeEntity`).
- Remote models are published only if they are positioned before `PublishFrame` of the tick. `UpdateServer` runs first, so they are.
- The original draws **no name tags** in the world (no `CameraProject` in either file). Names appear in chat and the Tab list only.

## 7. Hook list

Goal: all new code in new files (`src/net/`, `src/game/mp/`, new screens); shared files get a pointer test or one call.
Proposal: an interface `game::RunSession` (plain C++), owned by the app, handed to `Run`. A null pointer means solo and every line runs
as today.

```cpp
struct RunSession {                      // simulation thread
    virtual void OnRunStarted(GameContext &g) = 0;                 // models, collider type, GameStarted, lights
    virtual void BeginTick(GameContext &g, GameInput &in) = 0;     // UpdateServer, game.bb:853
    virtual void KillTick(GameContext &g) = 0;                     // game.bb:1269
    virtual void BeforeRunEnds(GameContext &g) = 0;                // free the models
    virtual const char *MapString() const = 0;                     // nullptr: host, generate
};
```

### 7.1 Shared files that must change

| # | File:line | Change | Size |
|---|---|---|---|
| H1 | app/screens/main_menu_screen.cpp:26-28 | push `multiplayer`; delete `enabled = false` and the hint | 3 lines |
| H2 | app/services.h:41 | one accessor, `virtual net::Session &Multiplayer() = 0` | 1-2 lines |
| H3 | app/app_flow.cpp:844-846 | pump the session, **before** `TickDebug` and its return at 854 | 1 line |
| H4 | app/app_flow.cpp:327 | `canOpen` false in a session (the debug menu freezes the run, 291) | 1 condition |
| H5 | app/app_flow.cpp:479, 506-509 | session: no intro wanted, `host.BeginSessionPlay(...)` for `BeginPlay` | ~5 lines |
| H6 | app/app_flow.cpp:529-532 | session: also neutral movement and look while the menu is up | ~3 lines |
| H7 | app/app_flow.cpp:540-546 | tell the session the run ended; then the reason as a dialog on the menu | ~3 lines |
| H8 | app/app_flow.cpp:728-750 | draw chat, names and connection text into `v.ui` in Run (see 9) | ~4 lines |
| H9 | app/app_flow.cpp:226-228 | push `mp_pause_menu` instead of `kPauseMenuScreen` in a session | 1 line |
| H10 | debug/render_test.cpp:1990-2002, .h:191 | new method: `BeginPlay` without `BeginIntro`, with the session | new ~10 lines |
| H11 | game/run.h:60, 88 | `SetSession(RunSession *)` | 1 line |
| H12 | game/run.cpp:422-424 | no save counters in a session | 1 condition |
| H13 | game/run.cpp:472-476 | given map: `MapFromString`; no glimpses | ~5 lines |
| H14 | game/run.cpp:488 | after the start: `OnRunStarted` | 1 line |
| H15 | game/run.cpp:590 | session: `return SessionTick(in)`; see 7.2 | 3 lines |
| H16 | game/run.cpp:1210 | `BeforeRunEnds` before `TearDown` | 1 line |
| H17 | game/run.cpp:1246 | `OpenPauseIfAllowed` returns false or only sets `IsPaused` | 1 condition |
| H18 | game/generation.h/.cpp | `MapFromString` beside `CreateMap` | new function |
| H19 | game/floor_stack.h/.cpp:176-222 | the keep set (4.1), host only | ~10 lines |
| H20 | game/player_loop.h:118, 121, 166, 337, 367-374 | multiplayer branches (7.3) | ~20 lines |
| H21 | game/death_loop.h:195 | no death screen for a client | 1 condition |
| H22 | engine/render/scene_renderer.cpp:1525, 1550 | `vglSwapBuffers(GL_TRUE)` while the keyboard is open (10) | 2 lines |
| H23 | engine/scene/snapshot.h:25 | 16 to 32 if more than 16 models are wanted | 1 line |
| H24 | tools/assets/plan.py:26, game/resources.* | ship `player.jpg` | ~4 lines |
| H25 | assets/strings/en.txt, ru.txt | new keys, one block at the end | append |
| H26 | CMakeLists.txt:59 on, 270-273 | new sources; network stubs | append |

main.cpp needs **no** change for the pump. It may need one line for the network's start and end, next to flow.Init (main.cpp:541)
and the quit path (605-617). Loading the module lazily on the first visit of the Multiplayer page avoids even that.

### 7.2 A separate `SessionTick` instead of tests inside `Impl::Tick`

`Impl::Tick` has eight solo-only pieces. Tests around each would touch 582-735 and collide with every other branch. Proposal: one early
return at H15 into a new member, defined in a new file. `Run::Impl` is declared inside run.cpp (54-250), so the new file cannot see it
unless it moves to a header (`run_impl.h`): a big diff. Cheaper: write `SessionTick` as a function template over a host, like the
player loop, in `game/mp/session_loop.h`, and include it in run.cpp. The order, from the original:

1. `session.BeginTick` (853)
2. Start toggles `IsPaused`; no `SetGamePaused`, no `PauseTimer` (963-970). `RequestResume` already latches the same key
   (run.cpp:1226-1231), so the menu's Resume works. `pauseQuitFromMenu` (1236) is only read in `PauseStep` (552): read it here too.
3. `doRender`, `elapsedloops`, `MusicAndFog` (984-1040)
4. `SprintAndStamina`, `Movement` (1041-1207)
5. `GravityAndSounds` with `floors.Follow` + `UpdateWorld` after the gravity move (1213-1262)
6. `session.KillTick` (1269)
7. `AfterKill(in)` unchanged (1283-1864)

- `UpdateWorld` runs twice per tick at 60 fps. In the 30 fps profile the second one runs every second tick (run.cpp:671, 963), the first
  always.
- Phase stays `Playing` or `Paused`, so `AppFlow` needs no new state.
- `s.IsPaused` with the world running: `FrozenCamera` (1002) and the "can't pause" test (993) are already right.
- `FillHud` sets `paused` (run.cpp:1790) and the overlay draws "PAUSED" with grey `pauseTimer` = 0 (run_overlay.cpp:188-201). The
  original shows no such title in multiplayer. Call `SetPauseTitleShown(false)`; note that `TickPauseMenu` sets it each tick (560).

### 7.3 The player loop: templates and flags

- `player_loop.h` is compared tick by tick with the original (tests/test_player_loop.py). A runtime test on a new
  `GameState::PlayState` (0 by default) leaves every solo path as it is.
- Pieces that can be reused as they are: `MusicAndFog`, `Movement`, `BlurByState`, `MouseLook`, `FrozenCamera`, `FollowCamera`.
- Pieces that need branches: `SprintAndStamina` (1050-1061, 1064, 1101-1109), `GravityAndSounds` (1220, 1237-1242).
- The `UpdateWorld` of 1220 needs one new host method, only called when `PlayState` is not solo. The recording hosts of the tests must
  get it too, as they compile the same template.
- `RunHost` and `SceneHost` already have `Rnd`, `LinePick`, `UpdateWorld`. `LoopHost` (run.cpp:153-180) does not.

## 8. Globals: what exists in `GameState` (game/state.h)

| Exists | Line | Missing (session state) |
|---|---|---|
| `VisibilityTimer`, `PlayingAs`, `Act`, `isFlying`, `ChatOpened`, `AFKMode` | 90-95 | `PlayState`, `ID`, `Rights`, `PlayerCount` |
| `MoveForw/Back/Left/Right/Shift` | 98 | `SpookTimer`, `SpookCooldown`, `SpookCount`, `LastRecvSpook`, `LastSentSpook` |
| `MouseHit1`, `MouseHit2` (always 0 today) | 99 | `UDPSend`, `LastMsgID`, `SentMsgID`, `Client_HighPacketLose` |
| `DirListShift`, `DirList[60]`, `DirListAngle[60]`, `MemX/Y/Z[60]` | 106-109 | `Type Player` (server.bb:82-112), `Type ChatMessage` (65) |
| `plan.floorActions`, `plan.floorTimer`, `plan.mapString` | 152-157 | `MessageSendToServer`, `AnimStandTime` = 301 (52) |

- The 60-tick history is filled exactly as the protocol needs it (player_loop.h:325-328, 390-392). It is already the original's.
- `ResetState` (run.cpp:255-266) resets all of it at each `StartRun`. Keep session state (players, chat, IDs) in the session object.
- `Act` constants for spooks exist (act.h). `ACT_DARKNESS` has no handler (update_floors.cpp:206), and needs none: spooks are played by
  `UpdateServer`, not by `UpdateFloors`.
- Sounds used by server.bb exist in `Sounds` (sound_ids.h:19-27): Horror, Behind, Dontlook, FireOn, FireOff, EyeKiller (22). They are
  all loaded with the game set, so nothing is added there.

Input that has no button yet: scare (right mouse, server.bb:600), fly (Space, 602), chat (Enter), player list (Tab). `GameInput` has
movement, look, sprint, interact, pauseHit, quitHeld only (main.cpp:73-96). Left mouse is R or Cross. Triangle, Square, Circle, Select
and D-pad (as a second movement pad) reach `TestInput.pressed/held`, so AppFlow can read them **without** touching `MakeGameInput`.
Select + Start and L + Down + Triangle + Square are debug combinations (app_flow.cpp:328-347); avoid them.

## 9. HUD, chat, names

| Way | Font | Characters | Files touched |
|---|---|---|---|
| A. `ui::DrawList` in `AppView`, as the control hints (app_flow.cpp:678-726, 745-748, 664-666) | menu font 24 or 30 px | ASCII and Cyrillic | app_flow.cpp only |
| B. `RunHud` + `RunOverlay::Draw` (run_overlay.cpp:170) | Courier 18, the original's `font1` | ASCII, plus what the prompts need | run_hud.h, run.cpp, run_overlay.cpp |

- A is the smaller change and works in the pause menu too. B looks like the original (game.bb:1303 `SetFont font1`).
- For A, `DrawLayer` draws `ui` only for hints, menu, pause and debug (664): set a flag such as `v.hints`, or add one.
- Limits of a `DrawList`: 200 commands and 6,144 characters (draw_list.h:50-51). The original keeps 20 lines of up to 200 characters
  and draws each twice (server.bb:2045-2150): 8,000 characters. Show fewer lines, or draw the shadow only for recent ones.
- Overlong lists are dropped, never written past the end (draw_list.h:92-95).
- The fonts have ASCII 32-126 and Russian letters (tools/assets/fonts.py:62, 69). Any other character draws as a space (docs/ASSETS.md
  "Fonts"). Original names and chat are single-byte Windows text; the client must convert to and from UTF-8. A Russian original client
  sends cp1251 bytes: **not verified**.
- Strings: keys in assets/strings/en.txt and ru.txt, both languages, checked by `tools/check_strings.py`. Texts that go over the wire
  stay English for original clients.

## 10. System keyboard

- No use of it in the code today. `sceImeDialogInit/GetStatus/GetResult/Term/Abort` are in `SceCommonDialog_stub` (checked with `nm`),
  which is already linked (CMakeLists.txt:262). No new library for the keyboard.
- The one dialog we have (platform/message_dialog.cpp) is only used in a blocking loop at boot (app/boot_checks.cpp:124,
  game/save_notice.cpp:34) with `boot_renderer::PresentDialogFrame` (`vglSwapBuffers(GL_TRUE)`).
- In the running app every frame ends with `vglSwapBuffers(GL_FALSE)` (scene_renderer.cpp:1525 world, 1550 menus). A dialog opened there
  would not be drawn. That is H22.
- message_dialog.h says common dialogs must be called from the main thread only. The request comes from the simulation thread. Proposal: new
  `platform/ime_dialog.*` with an atomic state; the render thread starts it, polls it and publishes the UTF-8 result; the simulation
  thread takes it. The hook point is `Impl::Poll` (app_flow.cpp:645-653), which already runs on the render thread each frame.
- While it is open the pad must not reach menus or the game: neutral input, `s.ChatOpened = true`. The world goes on, as in the original.
- Limits: 2,048 characters of text (psp2/ime_dialog.h:20). Original: chat 100 (game.bb:1334), name 12 (game.bb:214-215).
- Behaviour of the dialog over a running vitaGL world on hardware: **not verified**.

## 11. Pause menu

- Solo stops the world through the pause loop in the run (run.cpp:638-650), not in the app. With `SessionTick` nothing else is needed.
- Reuse: `RequestResume`, `RequestQuit`, `AppState::Pause`, and the pages `settings`, `controls`, `confirm`.
- New screen `mp_pause_menu` (own file): Resume, Players, Chat, monster choice when rights allow, Settings, Controls, Leave. Existing
  `pause_menu_screen.cpp` stays untouched.
- The menu's D-pad and left stick are also the game's movement. The original keeps walking with the menu open, but it had a mouse for the
  menu; here the input must be neutral (H6).
- AFK mode (no rendering, game.bb:994, 1349-1370) has no use on the Vita. Proposal: leave it out, with a decision entry.
- Settings while in a session: Brightness only shows when the light is next set, as today. Mode switch (30/60 fps) resets the tick clock
  and waits about 100 ms (main.cpp:275-295): harmless.
- Suspend: `OnResume` opens the pause (app_flow.cpp:894-900). In a session: check the connection first (H17).

## 12. Save data

Lines that write progress or statistics and what happens in a session:

| Line | What | In a session |
|---|---|---|
| run.cpp:422-424 | runs started, last section, commit | must be skipped (H12) |
| run.cpp:679 | deepest floor | not reached with `SessionTick` |
| run.cpp:724-725, 812-813, 873-874 | death, ending 2, intro seen | not reached |
| game/progress.cpp | sector and area | only from events: not reached |
| app_flow.cpp:517-520 | control hints shown | only after the intro (180): not reached |
| app_flow.cpp:542 | commit at the end of a run | harmless: writes only if dirty |

- Settings changed during a session should still be saved. So no global "saving off" switch: skip H12 only.
- Player name and last address must be stored (`options.ini` `name`, `ip`, game.bb:227-236). The settings block has 21 reserved bytes
  (file offsets 20..40 of the block, core/save_data.cpp:16); progress has 44 (20..63, line 21). A 12-character ASCII name + 4 bytes of IPv4
  + 2 of port = 18 bytes fit in the settings block, without a new version. A UTF-8 Cyrillic name of 12 letters (24 bytes) does not.
- An old file has zeros there: name empty, use the default (options.ini: "Player").

## 13. Starting and ending

Start (host or client), Proposal:
1. Screens `multiplayer`, `mp_host`, `mp_join` (new files; they register themselves, screen_registry.h).
2. The session connects while the app is in MainMenu, pumped by H3. The client keeps the received map string.
3. When ready, the screen calls `RequestPlay(Section::Upper)`; the session is marked "wants run". The music fade and the loading screen
   work as they are.
4. H5 starts the run. A first Play also loads the game set, which can take seconds: the pump runs meanwhile, as loading is on the render
   thread. Then generation blocks the pump once.
5. An original client builds the map in `JoinServer`, called at game.bb:832-834. The call at 725-727 depends on `JoinToServer`,
   which nothing sets: it never runs.

End: leave, kick, host closed, timeout. The original ends the program with `RuntimeError` (server.bb:1408, 1411, 1737). Ours: set the
quit request (`quitRequested`, run.cpp:95), which takes the normal path through `TakeQuitToMenu` (app_flow.cpp:540), then show the
reason with `ui::PushConfirm` and an empty `no` (a one-button notice, engine/ui/screen.h:113-125).

## 14. Collisions with other branches

- `git ls-remote` today: only `main` and `claude/audit-and-optimise` exist on the remote, both at `9a90d81`. So nothing of the audit is
  visible yet. No branch for saving between floors exists on the remote; the design is in docs/TODO.md:20-29.

| Shared place | Saving between floors (expected) | Audit and optimise (expected) | Ours |
|---|---|---|---|
| run.cpp `StartRun` 411-503 | yes: start from a stored plan | maybe | H12-H14 |
| run.cpp `Tick` 574-735 | yes: the save moment, delete on death | likely | H15, one early return |
| run.cpp `EndRun` | maybe | low | H16 |
| app_flow.cpp `TickLoading` 502-511 | yes: Continue | low | H5 |
| app_flow.cpp `PublishView` | yes: save icon | low | H8 |
| main_menu_screen.cpp | yes: Continue row above line 25 | no | H1, lines 26-28 |
| core/save_data.* | yes, perhaps a new layout | maybe | name and address, 18 bytes |
| generation.cpp, floor_stack.cpp | maybe reads the plan | likely (speed-ups) | H18, H19 |
| player_loop.h, death_loop.h | no | possible | H20, H21 |
| strings, CMakeLists.txt | append | append | append in an own block |

- "Start a run from a given plan" is wanted by both saving and multiplayer. Agree on ONE entry, for example
  `StartRun(const RunStart &)` with an optional ready `MapPlan`. The session then parses its string into a plan, and `StartRun` only asks
  "is a plan given?". A stored save also needs the signs and random state; multiplayer does not.
- Reserved save bytes: tell the other branch which bytes multiplayer takes before either one merges.
- Rebasing order that hurts least: new files first, H18-H21 as one small commit, the run.cpp and app_flow.cpp hooks last.

## 15. Decisions and rules touched

- D-104 (scope) and D-151 item 1 (the greyed Multiplayer row) must be changed by the owner. Docs that say "not ported": ARCHITECTURE.md:1377,
  PORTING_GUIDE.md sections 10-11, DECISIONS.md D-104.
- Layering (AGENTS.md rule 8): `<psp2/net*>` and the keyboard only in `src/platform/`. Protocol and session are plain C++, so host tests can run
  them against a script of the original.
- Repairs OB-008, OB-009, OB-010: start from PORTING_GUIDE.md section 11.
- Libraries: `SceNet`, `SceNetCtl`, `SceHttp`, `SceSsl`, `ScePspnetAdhoc`, `SceNetAdhocMatching` stubs are in the pinned VitaSDK (listed).
  They are VitaSDK stubs as the others, but docs/STACK.md does not name them: add them there.
- tests/test_ob_group5.py:203-237 checks the text of PORTING_GUIDE.md section 11; keep it when editing.

## 16. Not verified

- Anything at run time: no build, no Vita.
- Cost of many `UpdateWorld` calls for a host, and of up to 31 skinned models.
- The keyboard over the running world; the network after a suspend.
- The contents of the parallel branches (not on the remote).
