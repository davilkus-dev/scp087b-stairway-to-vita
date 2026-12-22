# Source map — SCP-087-B Extended Edition v4.1

Line map of the original Blitz3D source in `reference/original/scp087b-ee-v4.1/source/`.
Line numbers are for the files exactly as shipped (verify with `original/SHA256SUMS`).
"Solo" = single-player path, "MP" = multiplayer only, "dead" = never executed.

Port target names follow [ARCHITECTURE.md](ARCHITECTURE.md). The boot scene exercises
the platform, the fixed-step scheduler and the baked triangle renderer. Gameplay rows
show the intended locations for the port.

Regenerate the function table with:

```bash
tr -d '\r' < reference/original/scp087b-ee-v4.1/source/game.bb \
  | awk '/^Function /{n=$2;s=NR} /^End Function/{print s"-"NR, n}'
```

## Files

| File | Lines | Role |
|---|---|---|
| `game.bb` | 5949 | Entry point: launcher, init, asset loading, intro, main loop, all gameplay functions. Includes the three files below. |
| `server.bb` | 2177 | Included at `game.bb:26`. Multiplayer, **plus** globals the solo game needs (see below). |
| `dreamfilter.bb` | 40 | Included at `game.bb:479`. Feedback motion blur (`CreateBlurImage`, `UpdateBlur`). |
| `bumpmapping.bb` | 166 | Included at `game.bb:480`. Never called — dead. Its two unused normal maps (`bump.jpg`, `brickwallbump.jpg`) are drawn by the port's `world_ffp_bump` (OB-002, D-183; `game/bump_maps.h`). |

### Things in `server.bb` that single-player depends on

| Line | Item | Why it matters |
|---|---|---|
| 4–6 | `GAME_SOLO/SERVER/CLIENT`, `PlayState` (40) | Every branch checks `PlayState = GAME_SOLO`. |
| 25 | `Global flooramount = 210` | Size of the floor arrays and of the generated world. |
| 26–27 | `Dim FloorActions(flooramount)`, `Dim FloorTimer(flooramount)` | The per-floor event table driving the whole game. |
| 29 | `isFlying` | Read by gravity code in the main loop. |
| 116–117 | `PlayerMesh` (`GFX\npc\mental.b3d`), `PlayerTex` | `game.bb:622` reuses `PlayerMesh` as `mentalmesh`, used only by the commented-out `CopyMesh` at `game.bb:2018`; the start-up load is never used and not ported. |
| 500–567 | `Button()`, `RectBox()` | Launcher and pause UI. |

Everything else in `server.bb` (`ConnectToServer`, `LoadMap`, `JoinServer`, `UpdateServer`,
chat, `UpdateLights`) is MP-only.

## `game.bb` top level (runs once, top to bottom)

| Lines | Block | Solo? | Port target |
|---|---|---|---|
| 1–10 | Banner; `Graphics3D 640,480,32,2` (launcher window) | yes | `engine/render/` display init |
| 12–37 | Version `v4.1`, button sound, menu fonts, `Include "server.bb"` (26) | yes | `game/menu` |
| 41–52 | Read `options.ini` (note bug at 44: section `"opt)ons"`) | yes | `core/save_data` (M6 step 6.2, D-149): the settings block of the save data; `brightness`, `invert mouse y`, `framelimit` (as Mode), `skipintro`, `sensitivity`, `area`, `sector` map to `SaveSettings` / `SaveProgress`; the rest (width, height, colordepth, fullscreen, launcher, skip auto-update, multiplayer) has no Vita meaning **M6 step 6.5 (D-152):** `brightness`, `invert mouse y`, `skipintro` and `sensitivity` are rows of `app/screens/settings_screen.cpp` (one screen for the main menu and the pause menu) and reach the run through `Run::SetPlayerSettings` (`PlayerSettings::Brightness`, `::InvertMouse`, `GameState::Sensitivity`; read where the original reads them: a new Brightness shows at the next light change, D-152 item 3); `framelimit` is the Mode row (`RenderTest::RequestProfile`). **Post-port batch 2 (D-170):** the display gamma (a port setting, not in the original) also has the first-launch calibration screen (`app/screens/calibration_screen.cpp`, flag `calibrationDone` of the save data) and a Settings button for it; the original's `brightness` is untouched. |
| 54–95 | Launcher setup: `Local`s, the 3D mode pick (`CountGfxModes3D`, writes `width` and `height`), the seven `launcher*.png` images | no | none: fixed 960×544 display; the launcher pictures are the owner's menu art at the end of development (plan 15.1) |
| 96–188 | **Launcher, single player**: the `Area:` button ("The First" / "The Second") and the `Sector:` button ("Upper" / "Lower"), each writing `area` / `sector` to `options.ini`; the background picture follows the choice | yes | **Section selector** (M6 step 6.4, D-151): `app/screens/section_select_screen.cpp`; the two toggles become three rows, The First — Upper sector, The First — Lower sector, The Second, started with `Services::RequestPlay(section)` (`Run::StartRun`). **DEVIATION(D-119, D-151):** a section that was not reached shows as "???" (`reachedLowerSector`, `reachedSecondArea`, set where the original sets `sector` at 3646-3647 and `area` at 4040-4041) unless Settings > Unlock all sections; the original lets anyone pick freely |
| 189–193 | `MULTIPLAYER` button, then the multiplayer panel (IP, name, `SINGLEPLAYER`, `HOST SERVER`, 196–357) | yes | **Main menu** (M6 step 6.4, D-151): `app/screens/main_menu_screen.cpp`, a disabled Multiplayer item with a hint (D-104); the panel is not ported |
| 194 | `PLAY` button (`Flip : Delay 8 : Exit` leaves the launcher loop) | yes | Main menu **Play** opens the section selector; a section row calls `Services::RequestPlay`, the app flow shows the loading screen and starts the run (D-150) |
| 196 | `EXIT` button (`End`) | yes | none: no Quit item, the PS button closes apps (D-119) |
| 197–358 | Rest of the launcher loop: brightness slider, the `Flip`, the multiplayer / server start-up | yes | brightness is a Settings row (step 6.5); the multiplayer start-up is not ported (D-104) |
| 359–386 | Re-read options, real `Graphics3D`, splash `GFX\scp.jpg` | yes | `platform/`, `game/boot`; the splash is `render/loading_screen` (M3 step 3.5, D-137; since M6 step 6.6, D-154 it is shown only if the loading outlasts the boot sequence's two splashes, `app/boot_sequence`: `scp.jpg` centred with the `DrawImage` idiom of 385, plus a thin progress bar, shown while the packs load). **Shared logo (M4 step 4.2, D-140, DEVIATION(D-123))**: the converter covers the baked "Creating stairwell . . ." line, one `gfx/scp.jpg.img` in `game.pak` serves this screen and the done screen (746, `LoadImage("GFX\scpdone.jpg")` is not shipped), and the label is the string `loading.creating` drawn with the HUD font at the old label's place |
| 389–393 | Logo, fonts (`Courier.ttf` missing, `pretext.ttf` case mismatch) | yes | `game/resources`; fonts are baked entries `gfx/pretext.ttf.f128`, `gfx/courier.ttf.f18` (M2 step 6, D-131) |
| 395–400 | Collision type constants `hit_*` | yes | `game/collision_types.h`. **Ported (M4 step 4.1, D-139)**, with `SetupCollisions` for the `Collisions` table at 644–652 (the duplicate `hit_monster, hit_map` at 651 is a no-op: the first rule of a pair stays, `world.cpp:66-69`) |
| 402 | `SeedRnd MilliSecs()` | yes | `core/blitz_primitives.cpp` (`Random::Seed`); **ported (M5 step 5.1)**: `Run::StartRun(section, seed)` seeds with `Run::MilliSecs()` (the system clock in ms) or a forced debug seed, and logs it (`GAME: run start ... seed=`) |
| 405–442 | Mouse-look tuning, player/stamina/collider constants | yes | **Ported (M5 step 5.1)**: `game/state.h` (`GameState`), `game/player_loop.h` |
| 444–470 | `Type ENEMIES`, `GLIMPSES`, `FLOORS`, `OBJECTS` | yes | **Ported (M5 step 5.1)**: `game/entities.h` (fixed pools with `Each` semantics; ENEMIES are filled by 5.2), `FloorStack` for FLOORS |
| 472–478 | Camera: range 0.001–10, linear fog 1–2.5 black, listener on camera | yes | **Built (M5 step 5.1)** in `Run::Init` (`game/run.cpp`). Earlier ports: | `engine/scene/camera`, `engine/scene/scene` (`CreateCamera`, `CameraRange/FogMode/FogRange/FogColor`; ported M3 step 3.3, D-135), `engine/audio` (`SoundScene::CreateListener`, built M4 step 4.3, D-141 accepted, not built or run) |
| 479–481 | Includes; `CreateBlurImage()` | yes | `Scene::CreateBlurImage` + `SceneRenderer::CreateBlurImage` (history target, shader `fx_blur`, D-133; ported M3 step 3.5, D-137) |
| 484–503 | Ambient light (`AmbientLight`, 486: `Scene::AmbientLight` and the packing of gxscene.cpp:307-310 are ported in M3 step 3.3), player collider pivot, floor-number textures, brick/white/sign textures, map/button entity handles | yes | **Ported (M5 step 5.1)**: `Run::Init`, `game/resources.cpp` (`BuildGameResources`), `GameState` (the handles of 501) |
| 504 | `CurrEnemy`, `CurrObject`, `SoundEmitter` | yes | **Ported (M5 step 5.1)**: `GameState` (`CurrEnemy` is an index into the enemy pool, -1 = Null) |
| 507–514 | `ACT_*` constants (see table below) | yes | **Ported (M5 step 5.1)**: `game/act.h` (`ActName` for the debug lines) |
| 517–615 | **SFX**: every sound, incl. arrays `StepSFX`, `RunSFX`, `AmbientSFX(31)`, `RadioSFX`, music | yes | **Ported (M5 step 5.1)**: `game/sounds.cpp` `LoadGameSounds` fills `game::Sounds` (`game/sound_ids.h`, the original's names) through `Engine::LoadSound` / `Load3DSound` / `SoundVolume` (M4 step 4.3); two files are missing in the original and stay 0 |
| 619–656 | **GFX**: NPC textures, glimpse textures, enemy instances (`EnemyMental`, `EnemyRedmist`, `EnemyClothwander1–4`) | yes | **Textures ported (M5 step 5.1)**: `game/resources.cpp`; the collision table 644-652 is `SetupCollisions` (M4), set in `Run::Init`; the enemy instances are **ported (M5 step 5.2)**: `GameState::EnemyMental`, `EnemyRedmist`, `EnemyClothwander` .. `EnemyClothwander4`, `CurrEnemy` are int handles of the enemy `HandlePool` (-1 = Null; a deleted enemy reads as Null), `game/entities.h`, `game/enemies.h` |
| 659–670 | Vignette sprite (`GFX\fog.jpg`, multiply blend, order -1000) | yes | `engine/fx_vignette` (shader `world_ffp`, entity blend multiply, D-133); the sprite, blend and order commands are ported in M3 step 3.3 and built once in `debug/render_test` (D-135 item 14); M3 step 3.5: the sprite is built by `scene/vignette.h` `CreateVignette` (OB-003 repaired: the scale formula on GraphicsWidth / Height, DEVIATION(D-184); horizontal Hor+ widening DEVIATION(D-137)); **post-port A15:** ORIGINAL-BUG(OB-043) fixed, `scene::FitVignette` in `Run::Impl::PublishFrame` scales it by 1 / zoom below zoom 1 (DEVIATION(D-177)) |
| 674–680 | Ending fog/light settings, `SpeedLimit`, `EndingSceneMod` | yes | **Ported (M5 step 5.1)**: `GameState` fields (the ending's code is step 5.4) |
| 685–711 | Runtime state: pause, quit, timers, crouch, music, sensitivity, `DebugMode` | yes | **Ported (M5 step 5.1)**: `game/state.h`; `Sensitivity` starts at the options.ini value 0.75, not saved before M6 |
| 715–727 | `CreateMap(flooramount)`, `CreateGlimpses()`, MP join | yes | **Ported (M5 step 5.1)**: `game/generation.cpp` (the Rand part, proven) and `Run::StartRun` (the scene part) |
| 729–757 | Intro asset load, "SCP done" screen, wait for Space | yes | **Ported (M5 step 5.4, D-145)**: `game/intro_loop.h` `IntroStep` (743-757 as states; the Delays and the key wait go to the run's clock), driven by `Run::BeginIntro`; the picture and the Vita prompt are `game/run_overlay.cpp` `DrawScreen`. Earlier: `game/intro`; M3 step 3.5 ports the drawing pieces only: the picture (`DrawImage` 747, covered prompt, D-123) and the prompt `Text(GW/2, GH/2+140, True, True)` with string `prompt.continue`; the wait for the button (755) is M6 **M6 step 6.5 (D-152):** the done screen is not skippable by the player's skip (it waits for the enter button as before). **The load block 730-740 (D-183, OB-004):** with Skip intro on, `app/game_set.cpp` leaves the intro's seven entries (`game/intro_assets.h`) out of the load and a later Play with it off loads them (`tests/test_intro_skip_loads.py`). |
| 758–801 | **Intro sequence** (images + `intro1/2.ogg`) for upper-sector starts | yes | **Ported (M5 step 5.4, D-145)**: `game/intro_loop.h` `IntroStep` (cases 4-11), proven against the original text (`tests/test_events_54.py`; OB-013 repaired on both sides, DEVIATION(D-184)); the pictures follow the language of `Run::SetRussian`, the voice is English until M6 **M6 step 6.5 (D-152, plan 15.5):** the player's skip has no `.bb` line (port only): `IntroSkip` (`game/intro_skip.h`: hold 1 s or press three times) and `Run::Impl::SkipIntro` set `pc = 99`, the state `IntroStep` reaches itself at the `EndIf` of 799 (`tests/test_settings_65.py` runs the real `IntroStep` and skips it from every pass: no host call, no `Rand`); offered once `introSeen` is set. |
| 809–849 | Spawn position per area/sector, intro timer, `CreateTimer(60)`, match timer | yes | **Ported (M5 step 5.1)**: `Run::StartRun` (`game/run.cpp`); the timer is `core/fixed_tick` (M1) **Post-port (D-160 item 1):** the start place and facing of 805–823 are `PlaceColliderAtRunStart` (`game/run_start.h`), which resets the collider's rotation before the `TurnEntity` of 806 (the original runs it once per launch on a collider that never turned); `tests/test_run_start.py`. |

## Main loop `game.bb:852–1865` (`While QUIT`, one iteration = one 1/60 s tick)

| Lines | Step | Solo? | Port target |
|---|---|---|---|
| 853–857 | `UpdateServer()` | MP | — |
| 870–885 | Intro match-light (`IntroTimer`) | yes | **Ported (M5 step 5.1)**: `IntroLight` in `game/player_loop.h` (the run's first 150 ticks; checked again in step 5.4 against the original: unchanged) |
| 887–962 | **Pause loop** (blur, sensitivity on `-`/`=`, Esc resume, Space quits) | yes | **Ported (M5 step 5.1)**: `Run::Impl::PauseStep` (one pass every 20 ms), the texts in `game/run_overlay.cpp`; also: M3 step 3.5 provides the pieces, the test page draws them: `UpdateBlur(0.4..)` (`Scene::UpdateBlur`), `Text` PAUSED 895-897 (Pretext, `draw2d::Text`), the quit prompt 906-908 (`prompt.quit`, DEVIATION(D-123)); the loop itself is M6; **M6 step 6.1 (D-150):** the quit (957-959) leaves the run through `Run::QuitRequested` and the app flow ends the run (`Run::EndRun`) and goes to the main menu (`app/app_flow.cpp`); the pause screen's own texts stay in `RunOverlay` until step 6.5 **M6 step 6.5 (D-152):** the pause screen's three prompt lines (898-912) and the sensitivity keys and text (914-918, 936-950) are replaced by the pause menu (`app/screens/pause_menu_screen.cpp`) and the Settings row; the loop reads the menu's Resume as its `KeyHit(1)` (952-956, `Run::RequestResume`) and Quit as its `KeyDown(57)` (957-960, `Run::RequestQuit`, after a confirmation dialog); the title (887-897) and the 0.97 blur are unchanged; the title is hidden while the menu's Settings or Controls page is open (`Run::SetPauseTitleShown`). **Post-port batch 2 (D-171, presentation only):** `BlurTimer = 250` (892) is kept; the 0.97 blur (891) builds up with a 3/16-texel history sampling (`Scene::SetBlurTexelOffset`, `PauseBlur::kTexelOffset`; Blitz3D's half texel was far too strong on the Vita) for `PauseBlur::kBuildUpPasses` = 100 passes and is then held (`game/pause_blur.h`); the resume ends the sampling and starts the recovery (see 1285–1302). |
| 963–984 | Esc toggles pause; "Can't pause on this floor" gate | yes | **Ported (M5 step 5.1)**: `Run::Impl::Tick` **M6 step 6.5 (D-152):** `Run::OpenPauseIfAllowed` applies the same rule (`KillTimer = 0`, not `FloorTimer(PlayerFloor) > 1 And GameStarted`) when the app resumes from a suspend, without the "Can't pause" text (plan 15.4). |
| 986–995 | Frame-limit decimation: `framelimit` 45/30 skips renders, **not** ticks | yes | **Ported (M5 step 5.1)**: `Run::Impl::Tick`, `doRender = ticks % updateWorldEveryNthTick == 0` (the D-108 profile) |
| 997–1006 | FPS counter, `timerlowfps` (computed, never read) | dead-ish | skip |
| 1008–1031 | Music selection and fade-in | yes | **Ported (M5 step 5.1)**: `MusicAndFog` |
| 1034–1040 | `FogTimer` | yes | **Ported (M5 step 5.1)**: `MusicAndFog` |
| 1042–1106 | Sprint (LShift), stamina, exhaustion, crouch timer | yes | **Ported (M5 step 5.1)**: `SprintAndStamina` |
| 1107–1112 | `ACT_DARKNESS` visibility | MP | — |
| 1114–1122 | Match/lighter flicker (`MatchTimer`) | yes | **Ported (M5 step 5.1)**: `SprintAndStamina` |
| 1124–1208 | Movement (WASD/arrows), head bob/shake, strafe, zoom | yes | **Ported (M5 step 5.1)**: `Movement` |
| 1209–1214 | `UpdateEnemies()` | yes | **Ported (M5 step 5.2)**: call site `Run::Impl::Tick` (since 5.1), the function is `UpdateEnemies` in `game/enemy_loop.h` (template over the Blitz commands, proven against the original text), instantiated by `game/enemies.cpp` |
| 1216–1226 | Gravity, collision count/floor contact | yes | **Ported (M5 step 5.1)**: `GravityAndSounds`. The same lines run in the debug WALK mode (`debug/walk_mode`, M4 step 4.1) on `engine/collision` `World::UpdateWorld`, `CountCollisions`, `CollisionY` |
| 1227–1232 | Random ambient sounds (`AmbientTimer`) | yes | **Ported (M5 step 5.1)**: `GravityAndSounds`; the three Rand draws of the emitter's position run y, z, x (see "Order of evaluation" below) |
| 1233–1262 | Fall death, landing/step sounds, MP input history | mostly yes | **Ported (M5 step 5.1)**: `GravityAndSounds` (the `DirList` code is recorded; its bits 16 and 32 are the launcher's stale `MouseHit1/2`, 0 here) |
| 1264–1267 | `UpdateFloors()`, `UpdateGlimpses()` | yes | **Ported (M5 steps 5.1, 5.2)**: `game/update_floors.cpp` (dispatcher, handlers empty until 5.3 / 5.4); `UpdateGlimpses` in `game/enemy_loop.h`, instantiated by `game/glimpses.cpp` |
| 1269 | `Kill()` while `KillTimer > 0` | yes | **Ported (M5 step 5.2)**: `Run::Impl::Tick` calls `Kill(g)` (`game/death.cpp`), and when it enters the death screen (`GameState::DeathScreen`, KillTimer > 240) the ticks run the loop's passes (`Run::Impl::DeathPass`) until the restart key; then the rest of the iteration (1271 on, `Run::Impl::AfterKill`) |
| 1271–1282 | Frame limiter (`WaitTimer(frameTimer)`) | yes | `core/fixed_tick`, called by the simulation thread |
| 1283 | `UpdateWorld : RenderWorld` | yes | `collision::World::UpdateWorld` (**ported, M4 step 4.1, D-139**); the frame-limit rhythm of 986–995 is `render::ProfileSettings::updateWorldEveryNthTick` (1 at 60 fps, 2 at 30 fps), read by the debug walker; the game loop is M5 |
| 1285–1302 | Blur strength by state (death / not started / `BlurTimer`) | yes | **Ported (M5 step 5.1)**: `BlurByState`; drawn by `fx_blur` (D-133). **Post-port batch 2 (D-171, presentation only):** `BlurByState` and `BlurTimer` are untouched; while the 250-tick tail after a pause resume is still the pause's own, `Run::Impl::AfterKill` hands the block an adaptor that replaces the POWER by `PauseBlur::RampPower` (0.907 falling to 0.4 in 9 ticks, then 0.4); any other change of `BlurTimer` or the death blur gets the original's power |
| 1304–1347 | Chat, client timeout | MP | — |
| 1349–1842 | MP pause, admin "spook" menu, AFK, player list | MP | — |
| 1843–1848 | "Can't pause on this floor" text | yes | **Ported (M5 step 5.1)**: `Run::Impl::Tick`, text in `game/run_overlay.cpp` Unchanged in M6 step 6.5. |
| 1850–1854 | `MouseLook()` or frozen camera | yes | **Ported (M5 step 5.1)**: `MouseLook`, `FrozenCamera` |
| 1856–1864 | Camera follows collider (+0.58), `Flip` | yes | **Ported (M5 step 5.1)**: `FollowCamera`; also `engine/render/` (`Scene::PositionEntity/MoveEntity/RotateEntity` and `SceneRenderer::DrawFrame` exist since M3 step 3.3; the start view is in `debug/render_test`) |

## Functions

| Lines | Function | Called from | Solo? | Port target |
|---|---|---|---|---|
| 1870–1880 | `min`, `max`, `even` | everywhere | yes | **Ported (M5 step 5.1)**: `core/blitz_math.h` |
| 1882–1884 | `CurveValue` | nowhere | dead | — |
| 1886–1941 | `MouseLook` | 1851 | yes | **Ported (M5 step 5.1)**: `MouseLook` in `game/player_loop.h` (the right stick is `MouseXSpeed`; the re-centring 1913-1915 is omitted) |
| 1943–2000 | `UpdateEnemies` | 1210 | yes | **Ported (M5 step 5.2)**: `game/enemy_loop.h` `UpdateEnemies` (template), `game/enemies.cpp`. Every line carries its `game.bb` number; the Rand call of the step sound (1954) is the only draw **Post-port (D-163):** the three `EntityVisible(enemy\collider, camera)` of 1975, 1981 and 1985 call `SceneHost::EnemyVisible` (`game/scene_host.h`, `game/los_limit.h`): "not visible" without the geometry test beyond `kEnemyLosLimit`; the limit is computed by `tests/los_limit_63.py`. |
| 2002–2040 | `CreateEnemy` | init, events | yes | **Ported (M5 step 5.2)**: `game/enemy_loop.h` `CreateEnemy` (template), `game/enemies.cpp` `CreateEnemy(g, nx, ny, nz, texture)` returning the pool handle (-1 = Null: the original has no limit, the port logs a `GAME: FAIL CreateEnemy` line). 2018 `LoadAnimMesh` is `SceneHost::LoadMentalMesh` (`Scene::LoadAnimMesh` of `gfx/npc/mental.b3d.h` with its skin model, plus `SetModelGeometry` so that `EntityInView(enemy\obj, camera)` has the rest-pose box); the entities are made in the original's order (mesh, collider, emitter). Events delete with `DeleteEnemy` (`game/enemies.h`), which also frees the emitter pivot the original leaks (DEVIATION(D-143)) |
| 2042–2119 | `CreateFloor` (places a room mesh + floor sign/number) | `CreateMap` | yes | `game/generation`. **Placement ported (M3 step 3.4)** in `game/floor_placement`: `CreateFloorRoom` (2044, 2049–2054), `PlaceSign` / `FloorHasSign` (2056, 2100–2117), `PlayerFloorAtY` (827, 1032). **Sign ported (M3 step 3.6, D-138, passed on the Vita)**: 2056 (no sign on floors 0 and 140), 2098-2117 (`CreateCube`, `ScaleEntity 0.25`, texture, position) in `game/floor_sign` + `FloorStack`; 2103-2111 (the canvas: `DrawImage sign`, `Text(256, 256, number, True, True)`, `CopyRect`) become the shared `sign.jpg` plus a glyph list (`engine/draw2d/canvas_text`, drawn by `SceneRenderer::DrawCanvasText`). **2058-2096, the choice of the text and its `Rand` calls, is ported (M5 step 5.1)** in `game/generation.cpp` (and proven against the original text); `Run::BuildFloors` calls `FloorStack::AddFloor` with the room and text of the plan. `EntityPickMode` / `EntityType` (2046–2047) **ported (M4 step 4.1)** in `CreateFloorRoom`, before the turn and the position as in the original; the door and label types (2275, 2283) in `CreateDoorAndLabel`. `FloorActions` setup is `game/generation.cpp` (M5 step 5.1). **Post-port (D-162):** the sign texture and the glyph atlas are sampled trilinear (`kSignTextureFlags` carries the MIPMAP bit, the atlas chain stops at its last bleed-free level, `render/font.cpp`), where the original's 512 x 512 canvas (2098) has no mips. |
| 2121–2126 | `CreateObject` | events | yes | **Ported (M5 step 5.1)**: `game/objects.cpp` |
| 2129–2182 | `CreateGlimpse`, `UpdateGlimpses`, `CreateGlimpses` | 720, 1266 | yes | `game/glimpses.cpp`: **creation ported (M5 step 5.1)** (`CreateGlimpse`, the sprites; the Rand draws are `generation.cpp` `CreateGlimpses`); **`UpdateGlimpses` ported (M5 step 5.2)**: `game/enemy_loop.h` (no short circuit: `Rand(0,15)` is drawn for every glimpse inside the floor window on every tick, `Rand(0,2)` for every glimpse that vanishes), `game/glimpses.cpp` |
| 2186–2190 | `Animate2` | events, enemies | yes | **`game/animate2.h` (M4 step 4.2, D-140)**, a template over `SetAnimTime` / `AnimTime` (`scene::Scene` has both); its callers are M5: 1968 (walk 0-14 at `10 * speed`), 1969 (idle 205-299 at 0.08), 1971 (32-44 at 0.2), 3397 (206-250 at 0.05), 3607 (88-94 at 0.018); `SetAnimTime(…, 0)` at 4760 and 4796; the `DO_ANIMATION` flag (37, set at 3061-3503 and 3593, 3616) is game logic for M5. The animator is `engine/anim` |
| 2192–2217 | `GetMentalRoomMesh` | only a commented-out call | dead | — |
| 2219–2797 | **`CreateMap`** — load first-area rooms 2221–2257 and second-area rooms 2259–2268; door/label 2273–2288 (**ported**: `game::CreateDoorAndLabel`); assign `FloorActions`/`FloorTimer` with `Rand`: upper sector 2290–2385, lower sector 2386–2481, fixed events 2482–2509, second area 2510–2553; build first-area floors 2554–2697 (`i > 135` exits), second-area floors 2698–2797 | 716 | yes | **Ported (M5 step 5.1)**: `game/generation.cpp` (every `Rand` in the original's order, proven by `tests/test_generation.py`) and `Run::StartRun` / `Run::Impl::BuildFloors` (door, label, floors) |
| 2799–2868 | `DrawFloorMarkers` | nowhere | dead | — |
| 2871–2883 | `CheckHit` | nowhere | dead | — |
| 2885–5339 | **`UpdateFloors`**: part A 2889–4379 loops over *all* floors with `FloorTimer>0`; part B 4381–5338 handles the *player's* floor | 1265 | yes | **Dispatcher ported (M5 step 5.1)**: `game/update_floors.cpp`; handlers in `game/events/act_<name>.{h,cpp}`, empty stubs filled by steps 5.3 and 5.4 (docs/ARCHITECTURE.md "UpdateFloors and the event files"). **Step 5.4 filled** ELEVATOR_START 2906-3001, 173_2 3390-3435 / 4612-4672, BIGSTAIRSROOM 3451-3500, TRANSITION 3590-3673, ILLUSIONS 3674-3748, ILLUSIONS_2 3749-3823, ENDING 3824-4081, ENDING_2 4082-4375 and ELEVATOR 5230-5301 as templates in `game/events/{elevator,room_events,ending}_loop.h` (D-145); the dispatcher got the resume hook for the endings' loops |
| 5341–5346 | `Distance2` | everywhere | yes | **Ported (M5 step 5.1)**: `core/blitz_math.h` `Distance2` |
| 5348–5427 | `RestartGame` | `Kill` | yes | **Ported (M5 step 5.2)**: `game/death_loop.h` `RestartGame` (template), driven by `Run::Impl::DeathPass` through `Run::Impl::RunHost` (the floors, the door and the label, `CreateMap` / `CreateGlimpses` with `Run::Impl::BuildFloors`). Resets what 5349-5426 resets and nothing else |
| 5429–5535 | `Kill` | 1269, MP | yes | **Ported (M5 step 5.2)**: `game/death_loop.h` `Kill` (the fall, the fade, the volumes; **D-180**, OB-016: 5441) and `DeathScreenPass` (one pass of the loop 5482-5530; the texts are `game/run_overlay.cpp`; **M6 step 6.1:** the quit of the loop (5527) leaves the run through `Run::QuitRequested`, the app flow goes to the main menu), `game/death.cpp`. The `PlayState=GAME_SERVER` branch (5453-5478) is ported for the server instantiation only, proven, never taken in solo (D-104) |
| 5537–5562 | `TeleportToFloor` | events | yes | **Ported (M5 step 5.1; template since 5.2, proven against the original text)**: `game/death_loop.h` `TeleportToFloor`, `game/teleport.cpp` (also the debug floor jump) |
| 5564–5598 | `GetINIString/Int/Float` | init | yes | `core/config` |
| 5601–5633 | `WordWrap` | nowhere | dead | — |
| 5634–5744 | `PutINIValue`, `INI_*` helpers | pause, launcher | yes | `core/config` |
| 5746–5800 | `MouseOn`, `rInput`, `InputBox` | launcher, MP chat | launcher | `game/menu` if kept |
| 5802–5945 | `Download` (auto-update) | only itself | dead | — |

`dreamfilter.bb`: `CreateBlurImage` 3–33, `UpdateBlur` 35–39. Port target (M3 step 3.5, D-137): `Scene::CreateBlurImage`, `Scene::UpdateBlur`
(power kept raw) and the renderer's `DrawBlurAndCopy` (`fx_blur` draw of the history with alpha = power, blit copy of the
scene into the history per rendered frame).

2D commands of `game.bb` (M3 step 3.5): ported as `render/draw2d` (`Text`, `DrawImage`, `Color`, `Cls`, `ClsColor`, `Rect`, `SetFont`,
`StringWidth`, `StringHeight`, `FontHeight`, `GraphicsWidth/Height`); each carries its Blitz file:line, see
[ARCHITECTURE.md](ARCHITECTURE.md#the-2d-layer-and-screen-effects-m3-step-35-d-137-accepted). Call sites of the game stay with their
blocks above (death screen 5487-5504 with "YOU DIED" 5491-5493, "Can't pause" 1846).

## Floor events (`ACT_*`)

`FloorActions(floor)` holds an event id, `FloorTimer(floor)` its state (0 = inactive). Columns:
**Assigned** — where `CreateMap` writes the id (random placement; the order of `Rand` calls
matters for seeded reproduction). **Room** — `Select` in `CreateMap` that picks the room mesh.
**All-floors** — handler in `UpdateFloors` part A. **Player floor** — handler in part B.
`ACT_RUN+Rand(0,3)` assigns RUN…RUN_4 and `ACT_ILLUSIONS+Rand(0,1)` both illusions.

| Id | Name | Assigned | Room | All-floors | Player floor | Notes |
|---:|---|---|---|---|---|---|
| 1 | STEPS | 2321 | — | — | 4539 | |
| 2 | LIGHTS | 2337 | 2588 | 3094 | 4530 | |
| 3 | FLASH | 2332, 2373, 2438 | 2624 | — | 4466 | |
| 4 | WALK | — | 2588 | — | — | Not assigned in solo; MP spook |
| 6 | KALLE | — | — | — | — | Unused |
| 7 | BREATH | 2315 | — | — | 4552 | |
| 8 | PROCEED | 2293 | — | — | 4396 | Floor 1, opening |
| 9 | TRAP | — | 2588 | 3501 | 4967 | Not assigned by `CreateMap` |
| 11 | 173 | 2364 | 2574 | 3343 | 4601 | |
| 12 | CELL | 2353 | 2578 | — | 4734 | |
| 13 | LOCK | 2304 | 2588 | — | 4813 | Floor 7 |
| 15 | RADIO2 | 2297 | — | — | 4405 | Floor 3–4 |
| 16 | RADIO3 | 2301 | — | — | 4412 | Floor 5–6 |
| 17 | RADIO4 | 2309 | — | — | 4419 | 1 in 6 |
| 18 | TRICK1 | 2343 | 2584 | — | 4878 | |
| 19 | TRICK2 | 2347 | 2586 | — | 4902 | |
| 20 | ROAR | 2435 | — | — | 4987 | |
| 21 | DARKNESS | — | — | — | 5111 | MP spook only |
| 22 | WAIT | 2368 | 2590 | 3519 | 5003 | |
| 23 | BEHIND | 2377 | 2592 | — | 5030 | |
| 24 | CHARGE173 | 2429 | 2588 | — | 5061 | |
| 25 | ENDING | 2494 | 2608 | 3824 | — | Fixed floor 127: first-area finale **Ported (5.4)**: `ending_loop.h` `EndingAll`, the white-out loop 4012-4017 is `EndingWhiteoutPass` (31 passes). **D-180** (OB-016): 4002. |
| 26 | LIGHT | 2327 | 2562 | 3119 | — | |
| 27 | ELEVATOR | 2464 | 2594 | — | 5230 | **Ported (5.4)**: `elevator_loop.h` `ElevatorPlayer` (D-182, OB-015). |
| 28 | BLUR | 2478, 2502 | 2596 | — | 5154 | |
| 29 | BROKENROOM | 2442 | 2598 | 3436 | 5172 | |
| 30 | 173_2 | 2469 | 2576, 2602 | 3390 | 4612 | **Ported (5.4)**: `room_events_loop.h` `Act173_2All` / `Act173_2Player`. |
| 31 | BIGSTAIRSROOM | 2506 | 2600 | 3451 | — | **Ported (5.4)**: `room_events_loop.h` `BigStairsRoomAll`. |
| 32 | MAZE | 2459 | 2606 | — | 5193 | |
| 33 | NOTHING | 2496, 2498, 2532, 2534 | 2610, 2715 | — | — | Empty room **5.4: no handler, nothing to port.** |
| 34–37 | RUN, RUN_2, RUN_3, RUN_4 | 2359, 2382, 2432 (+`Rand(0,3)`) | 2588, 2612 | 3131, 3231, 3287, 3180 | 4565, 4583, 4592, 4574 | |
| 38–39 | ILLUSIONS, ILLUSIONS_2 | 2518, 2526 (+`Rand(0,1)`) | 2705, 2707 | 3674, 3749 | — | Second area (floors 140+). **Ported (5.4)**: `room_events_loop.h` `IllusionsBody` |
| 40 | HALLWAYTRAP | 2514 | 2709 | — | 5302 | |
| 41 | TRICK3 | 2522 | 2711 | — | 4926 | |
| 42 | ENDING_2 | 2530 | 2713 | 4082 | — | Second-area finale **Ported (5.4)**: `ending_loop.h` `Ending2All`, the credits loop 4294-4357 is `Ending2CreditsPass` (**D-180** repairs OB-005, OB-006, OB-041: 4311-4312, 4369); **M6 step 6.1:** the credits' `QUIT = False` (4352) leaves the run through `Run::QuitRequested`, the app flow shows the state `credits` and then the main menu. **M7 (D-159):** `DEVIATION(D-159)` the port plays the main menu's track from its start during these credits (app flow `MusicWanted`, presentation only); the original has no music there. **Post-port (D-161):** `DEVIATION(D-161)` the credits screen of 4336 shows two more lines under "Created by JackFastGame" (`RunOverlay::DrawScreen`, strings `credits.end2.*`); the pass, the timers and the colours are the original's. **Post-port C10 (D-178):** `DEVIATION(D-178)` that track now starts after a delay, quiet under the radio speech (`game/credits_music.h`); the original's `SFX\Music\Ending.ogg` (4297) is untouched. |
| 43 | TRANSITION | 2484 | 2614 | 3590 | — | Fixed floor 50: upper → lower sector **Ported (5.4)**: `room_events_loop.h` `TransitionAll` (OB-040). |
| 44 | ATTENTION | 2416 | 2616 | 3002 | — | |
| 45 | ELEVATOR_START | 2487 | 2620 | 2906 | — | Fixed floor 92 **Ported (5.4)**: `elevator_loop.h` `ElevatorStartAll` (ends at 0: D-182, OB-042). |
| 46 | ELEVATOR_END | 2490 | 2622 | — | — | Fixed floor 126; room only **5.4: no handler, nothing to port.** |
| 47 | FLASH_2 | — | — | — | — | MP spook only |
| 48 | CELL_2 | 2411 | 2580 | — | 4777 | |
| 49 | CORNER_TRAP | 2401 | 2582 | — | 5081 | |
| 50 | MENTAL_TRAP | 2406 | 2604 | 3046 | — | |
| 51 | TURNAROUND | 2421 | — | — | 4496 | |
| 52 | UNKNOWN | 2396 | 2618 | — | 4508 | |
| 53 | SPIDER | 2391 | — | — | 4426 | `LoadAnimMesh("GFX\map\spider.x")` (4428) is `Scene::LoadAnimMesh(mesh, nullptr)`: a static hierarchy drawn with its node transforms (D-140); `anim_view` places it as 4429-4436 do |
| 54 | SUDDEN_ATTACK | 2454 | 2572 | 3564 | — | |
| 55 | GORIGHT | 2449 | 2570 | — | 4673 | |
| 56 | RANDOM_SOUND | 2426 | — | — | 4438 | |

Ids 5, 10 and 14 are not defined. The web port's ledger
(`reference/web-port/reports/singleplayer-source-coverage.json`) is a second opinion on which
handlers are reachable; trust this table and the source over it when they differ.

### Port targets of the small events (M5 step 5.3, D-144 accepted)

Each event is a template pair `Act<Name>AllT` (part A) / `Act<Name>PlayerT` (part B) over a state and a host in the header, instantiated in
the `.cpp` (docs/ARCHITECTURE.md "The small floor events"). The lines are the original's; the Cases of ELEVATOR_START, ELEVATOR, 173_2,
BIGSTAIRSROOM, TRANSITION, ILLUSIONS, ILLUSIONS_2, ENDING, ENDING_2 (and the multiplayer DARKNESS) are step 5.4's or not played. A dash: the
event has no code in that part. Ported but not built, not run on a Vita.
Original bugs repaired here (D-182): `StartX` / `EndX` are floats in every event (OB-015; CELL, LOCK, TRAP and WAIT also
correct a literal offset by 0.5), ATTENTION, MENTAL_TRAP and WAIT keep the fraction of the last seen position (OB-017), WAIT
counts its own floor's timer (OB-021), TRICK1 / TRICK2 have radius 0.5 (OB-022).

**Balance numbers (D-195, Proposed).** The speeds, distances and timers that the rebalance changes are not literals in the handlers: they
are one table, `src/game/balance.h` (classic column = the original, rebalanced = the default), read as `s.balance.<name>`. Events: 173,
LIGHTS, RUN, RUN_2..4, TRICK1..3, WAIT, MENTAL_TRAP, ATTENTION, GORIGHT, HALLWAYTRAP (M5 5.3), 173_2, BIGSTAIRSROOM, TRANSITION,
ILLUSIONS(_2), ENDING, ENDING_2 (5.4). Each changed line keeps its `game.bb` number and is marked `DEVIATION(D-195)`. After UpdateFloors
the port removes left-over monsters (OB-045, `game/leftover_enemies.h`); CreateMap makes a plain room where `map12` would close the big
stairs (OB-044, `generation.cpp`).

| Event | Files | Part A (all floors) | Part B (player's floor) |
|---|---|---|---|
| PROCEED | `events/act_proceed.{h,cpp}` | — | 4396-4404 |
| RADIO2 | `events/act_radio2.{h,cpp}` | — | 4405-4411 |
| RADIO3 | `events/act_radio3.{h,cpp}` | — | 4412-4418 |
| RADIO4 | `events/act_radio4.{h,cpp}` | — | 4419-4425 |
| SPIDER | `events/act_spider.{h,cpp}` | — | 4426-4437 |
| RANDOM_SOUND | `events/act_random_sound.{h,cpp}` | — | 4438-4465 |
| FLASH | `events/act_flash.{h,cpp}` | — | 4466-4495 |
| TURNAROUND | `events/act_turnaround.{h,cpp}` | — | 4496-4507 |
| UNKNOWN | `events/act_unknown.{h,cpp}` | — | 4508-4529 |
| LIGHTS | `events/act_lights.{h,cpp}` | 3094-3118 | 4530-4538 |
| LIGHT | `events/act_light.{h,cpp}` | 3119-3130 | — |
| STEPS | `events/act_steps.{h,cpp}` | — | 4539-4551 |
| BREATH | `events/act_breath.{h,cpp}` | — | 4552-4564 |
| RUN | `events/act_run.{h,cpp}` | 3131-3179 | 4565-4573 |
| RUN_4 | `events/act_run_4.{h,cpp}` | 3180-3230 | 4574-4582 |
| RUN_2 | `events/act_run_2.{h,cpp}` | 3231-3286 | 4583-4591 |
| RUN_3 | `events/act_run_3.{h,cpp}` | 3287-3342 | 4592-4600 |
| 173 | `events/act_173.{h,cpp}` | 3343-3389 | 4601-4611 |
| GORIGHT | `events/act_goright.{h,cpp}` | — | 4673-4733 |
| CELL | `events/act_cell.{h,cpp}` | — | 4734-4776 |
| CELL_2 | `events/act_cell_2.{h,cpp}` | — | 4777-4812 |
| LOCK | `events/act_lock.{h,cpp}` | — | 4813-4877 |
| TRICK1 | `events/act_trick1.{h,cpp}` | — | 4878-4901 |
| TRICK2 | `events/act_trick2.{h,cpp}` | — | 4902-4925 |
| TRICK3 | `events/act_trick3.{h,cpp}` | — | 4926-4966 |
| TRAP | `events/act_trap.{h,cpp}` | 3501-3518 | 4967-4986 |
| ROAR | `events/act_roar.{h,cpp}` | — | 4987-5002 |
| WAIT | `events/act_wait.{h,cpp}` | 3519-3563 | 5003-5029 |
| BEHIND | `events/act_behind.{h,cpp}` | — | 5030-5060 |
| CHARGE173 | `events/act_charge173.{h,cpp}` | — | 5061-5080 |
| CORNER_TRAP | `events/act_corner_trap.{h,cpp}` | — | 5081-5110 |
| BLUR | `events/act_blur.{h,cpp}` | — | 5154-5171 |
| BROKENROOM | `events/act_brokenroom.{h,cpp}` | 3436-3450 | 5172-5192 |
| MAZE | `events/act_maze.{h,cpp}` | — | 5193-5229 |
| HALLWAYTRAP | `events/act_hallwaytrap.{h,cpp}` | — | 5302-5335 |
| ATTENTION | `events/act_attention.{h,cpp}` | 3002-3045 | — |
| MENTAL_TRAP | `events/act_mental_trap.{h,cpp}` | 3046-3093 | — |
| SUDDEN_ATTACK | `events/act_sudden_attack.{h,cpp}` | 3564-3589 | — |

## Progress and options.ini writes (M6 step 6.2, D-149)

Every `PutINIValue` of the solo game and where its value lives now. Port targets: `src/game/progress.cpp`, `src/core/save_data.h`.

| Lines | Original | Port target |
|---|---|---|
| 3646–3647 | `sector = "Lower"` + `PutINIValue("options.ini","options","sector",...)` | `room_events_loop.h` calls `h.PutProgress("sector","Lower")` → `game::PutProgress` → `core::Save().MarkReachedLowerSector()` and `Commit()` at the same moment |
| 4040–4041 | `area = "The Second"` + `PutINIValue(... "area" ...)` | `ending_loop.h` calls `h.PutProgress("area","The Second")` → `MarkReachedSecondArea()`, `MarkEnding(0)` (port only: the first area's ending is over) and one `Commit()` |
| 4352 | the ENDING_2 credits end (`QUIT = False`) | `Run::Impl::SequenceTick`: `MarkEnding(1)` and `Commit()` (port only; the original keeps nothing) |
| 958, 4352, 5527 | the three ways out of the main loop (the program ends, all sound with it) | `Run::EndRun` -> `TearDown`: `Engine::StopAllChannels` stops every sound of the run before the menu (post-port A14) |
| 937–949, 1390–1402 | the pause screen's `PutINIValue(... "sensitivity" ...)` | not saved yet: the pause screen changes `GameState::Sensitivity` in memory; step 6.5 stores it in `SaveSettings::lookSensitivity` |
| 286–287, 339, 350 | the launcher's `brightness`, `skipintro`, `framelimit` | `SaveSettings::brightness`, `skipIntro`, `powerMode`; the settings screen (6.5) writes them, step 6.2 only stores them |
| — | (port only) | `runsStarted`, `lastSection` at `Run::Impl::StartRun`; `deaths` at the death screen; `introSeen` at the end of the intro; `deepestFloor` from `PlayerFloor` after `MusicAndFog` |

## Input actually read by the solo game

| Blitz | Key | Use |
|---|---|---|
| `KeyDown(17/30/31/32)`, `KeyDown(200/203/205/208)` | W A S D, arrows | Move |
| `KeyDown(42)` | Left Shift | Sprint |
| `MouseXSpeed/MouseYSpeed` (in `MouseLook`) | Mouse | Look |
| `MouseDown(1)` | Left button (held) | Press buttons in events (3475, 3627, 3882–3987, 4136–4152, 4647) |
| `KeyHit(1)` | Esc | Pause / resume |
| `KeyDown(12)`, `KeyDown(13)` | `-`, `=` | Sensitivity while paused |
| `KeyHit(57)`, `KeyDown(57)` | Space | Continue after "SCP done" screen; **quit** from pause |

Vita (M5 step 5.1, `main.cpp` `MakeGameInput`, `platform/stick.h`, D-105, D-142): W A S D = left stick (eight sectors) or D-pad, Left Shift = L or L3, left mouse button = R or Cross, Esc = Start, `-` / `=` = D-pad left / right in the pause screen, Space (quit) = the system's enter button, mouse = right stick.

MP-only: `KeyHit(28)` Enter (chat), `KeyDown(15)` Tab (player list). Scancode reference:
`reference/blitz3d/_release/help/commands/scancodes.htm`.


## Stacked floors (M3 step 3.4)

Facts the placement code and the debug fly-through rely on, checked against `game.bb` and `reference/original/.../GFX`:
- A floor is 2 units below the previous one (`-floornum * 2`, 2050, 2053); even floors at x 0, z 0, odd floors turned 180
  degrees at (8, -7), i.e. x -> 8 - x, z -> -7 - z about the point (4, -3.5). A room mesh spans local y -4..0 (the debug
  scene's floor boxes are the mesh's own bounds, `Mesh::boundsMin/Max`).
- `debug/fly_path` assumes the stair centreline of the standard hallway `map.x` (corridor along +x at z -0.5, then the
  stair along x 7.5, z -1 down to -5, two units down) mirrored on odd floors. This is read from the mesh by eye and
  **not verified against the geometry** (the waypoints are constants in `fly_path.cpp`); rooms other than `map` may have
  walls on the path. The path is a camera path with no collision, for comparable measurements only.
- Port targets: `game/floor_placement` (placement), `game/floor_window.h` and `game/floor_stack` (window and culling, the
  plan §9 layers), `engine/scene/view_cull` (the culling rules), `debug/test_layout.h` (rooms per floor until M5).

## Collision (M4 step 4.1, D-139 accepted)

What the game reaches, so that nothing unused is ported (grep over `game.bb`, line numbers as above):
- `Collisions`: only the eight calls at 644-652 (the one at 516 is commented out). Methods 1 and 2, responses 2 and 3. Never method 3, response 1.
- `EntityType`: `hit_player` on the player (490, 807, 2964, 4035, 5379, 5560) and on every enemy collider (2024, then
  4755 ... 4799 toggle it with `hit_map`); the enemy radii are 0.2 / 0.5 (2025), so the sphere-against-sphere rule
  `hit_player, hit_player, 1, 3` IS reached (enemy against player). `hit_map` on the player when it is switched (803, 1522,
  2962), doors, buttons, walls, platforms and the floors (2047, 2275, 2283, 2915 ... 5241), `hit_invisible` (1524),
  `hit_friendly` (1597, multiplayer), `hit_map2` (2194, no rule uses it), 0 to switch the collider off (4033, 5376).
  No entity is ever given `hit_monster`: the three rules with it can never fire.
- `EntityPickMode room\mesh, 2` at 2046 only. `LinePick` at 5467 only (the respawn: 40 units straight down, radius 0, then
  `PickedY()` at 5468); no `PickedX/Z/Entity/N*`. Ported with the floors the floor window hides included (step 4.1b, D-139
  item 6); the debug walker's respawn (`debug/walk_mode`) uses the same pick for floors other than 0 and settles 1.0 above
  the floor, not `+0.5` (DEVIATION(D-139 step 4.1b), see D-139). The game's own start is `game.bb:805` (`ColliderDefaultY`,
  435), not 489.
- `EntityVisible` at 1963-1985, 2146-2147, 3029 ..., 5049 (monster to camera); `EntityInView` at 2147, 3349 ... 5253 (a
  mesh entity against the camera: the rest-pose box); `EntityCollided` at 1992; `CountCollisions` and `CollisionY` at 1223-1224
  (the floor contact test). `CollisionX/Z/N*/Entity`, `EntityPick`, `CameraPick` are never used (ported anyway where the
  command is trivial: the first group; the picks are not).
- `ResetEntity` at 5466, 5469 (both commented out in the file). `UpdateWorld` at 1220 (multiplayer), 1283 (the loop), 4014,
  4313, 5475.
- Port targets: `engine/collision/` (`collision`, `mesh_collider`, `world`), `engine/scene/object_data.h` + the `Scene`
  commands, `engine/render/mesh` (the collider of a mesh), `game/collision_types.h`, `game/floor_placement`, `debug/walk_mode`.

## Audio (M4 step 4.3, D-141 accepted; passed on the Vita)

Every audio call of the original, from a grep over `game.bb`, `server.bb` and `dreamfilter.bb` (line numbers as above), and where the
port has it. Which sound plays when is M5 (`game/`); the engine only offers the commands.
- `LoadSound` 48 lines (the first at 16, `Button.ogg`), `Load3DSound` 8 lines (525, 528, 529, 541, 571, 585, 586, 588): `Engine::LoadSound` / `Load3DSound` (path rule of
  `engine/audio/path.h`; entry `<path>.2d` / `.3d`; 0 when the entry is absent, e.g. `act_radio6.ogg` 556 and `transision.ogg` 593).
- `SoundVolume` 530-531 (`StepSFX`, `RunSFX` 0.6): `Engine::SoundVolume` (`gxsound.cpp:41-44`: affects the next plays only).
- `LoopSound` 1012, 1016, 2983, 4054, 4131: `Engine::LoopSound` (`gxsound.cpp:32-34`: the sample's loop mode; always called right before `PlaySound`).
- `PlaySound` 107 lines, `StopChannel` 5, `ChannelPlaying` 14 (775, 795, 1008, 1025, 3371-3372, 3417-3418, 3729, 3804, 4064-4065, 4197, 5169),
  `ChannelVolume` 29 lines (713, 1030, 2937, 3098 ...; 3877 is commented out): `Engine::PlaySound` / `StopChannel` / `ChannelPlaying` / `ChannelVolume`.
  `PlaySound(0)` at 539 returns 0. The `While ChannelPlaying(...)` loops at 775 and 795 become sequence states in M5 (plan 5).
  3D-loaded sounds started with `PlaySound` (4165, 4863, 4869, 4872): emitted with a position in the port (OB-014, D-181).
- `EmitSound` 38 lines: `SoundScene::EmitSound(sound, scene, entity)` (follows its entity at each `RenderWorld`). Eight 2D-loaded sounds
  are emitted by the original (D-128: no positioning; the port emits the 3D copies of the two `dontlook` files, D-181). `SoundEmitter` (504) is a plain pivot.
- `CreateListener(camera)` 478: `SoundScene::CreateListener(scene, camera)`; `RenderWorld` sends its pose.
- Never called (not ported): `FreeSound`, `SoundPitch`, `SoundPan`, `ChannelPitch`, `ChannelPan`, `PauseChannel`, `ResumeChannel`, `PlayMusic`,
  `PlayCDTrack`. There is no master-volume option in `options.ini` (the settings screen of M6 uses `Engine::SetMasterVolume`).
- Port targets: `engine/audio/` (`audio`, `sound_bank`, `sound_scene`, `mixer_soloud`, `model3d.h`, `command_queue.h`, `channel_table.h`),
  `platform/thread`, `debug/sound_test`.


## Order of evaluation (found in M5 step 5.1; checked against `reference/blitz3d/compiler`)

Two beliefs of the earlier docs were wrong; `tests/bb_interp.py` (the interpreter behind the generation proof) models both, and its
`order_log` (or `python3 tests/generation_twin.py <seed> <section> --explain-order`) says in which order the operands of a site
run.
- **A `For` bound is evaluated before every pass** (`stmtnode.cpp:329-355`: the bound is compiled into the loop condition). `For n = 1 To Rand(4)` (`game.bb:2093`) draws
  `Rand(4)` again for each character. (The plan and the porting guide said "once".)
- **Sibling operands are not evaluated left to right.** The x86 back end (`codegen_x86/tile.cpp:92-135`) evaluates the right child
  first when its register need is larger, and the arguments of a call form a right-nested chain (`exprnode.cpp:83-110`). It only
  matters where two operands draw random numbers or have other effects: `CreateGlimpse(...)` at 2177 draws z, texture, then x; the
  ambient sound at 1229 draws y, z, then x of `PositionEntity(SoundEmitter, ...)`; the two sides of the `Or` at 2091 run left to right
  (equal need). Rule of thumb from the model: a call with 3 effect-bearing arguments runs 1, 2, 0; with 4 it runs 2, 3, 1, 0; with 2 it stays
  left to right. Do not trust the rule of thumb for a new site: ask `bb_interp`.
