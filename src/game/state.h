#pragma once

// The Globals of game.bb that the solo game keeps between ticks (game.bb:405-442, 484, 674-711, 825-849 and the solo
// part of server.bb:25-80). M5 step 5.1. One struct, so that RestartGame (step 5.2) and the debug jumps can reset them
// in one place, and so that the event steps (5.3, 5.4) add nothing here: what an event needs on top lives in its own
// Act<Name>State (game/events/act_<name>.h, embedded through events/event_state.h).
//
// Names are the original's. Types follow the original: `#` Globals are 32-bit floats, the rest are Ints (a Boolean is
// an Int that holds 0 or 1: the ported code uses bool where the original only ever stores True/False and compares with
// =/<>, and keeps an int where arithmetic touches it).
//
// MP-only Globals the solo code still reads (VisibilityTimer, PlayingAs, Act, ChatOpened, AFKMode) are kept at their
// solo values (0 / False) so the ported expressions read the same as the original's.

#include "engine/audio/types.h"
#include "engine/scene/scene.h"
#include "game/balance.h"
#include "game/entities.h"
#include "game/events/event_state.h"
#include "game/generation.h"
#include "game/section.h"

namespace game {

struct GameState {
    // --- mouse look and the 5-sample smoothing queue (game.bb:410-420)
    float mouselook_x_inc = 0.3f, mouselook_y_inc = 0.3f;
    float mouse_x_speed[5] = {}; // mouse_x_speed_1# .. _5#  (index 0 = _1)
    float mouse_y_speed[5] = {};
    float user_camera_pitch = 0.0f; // 423
    float up = 0.0f, side = 0.0f;   // 424: the head bob offsets, never reset by the loop

    // --- stamina and timers (425-436)
    float STAMINA_MAX = 230.0f;
    float Stamina = 230.0f; // = STAMINA_MAX
    float StaminaOverload = 0.0f;
    float StaminaTimer = 0.0f;
    float BlurTimer = 0.0f;
    float FogTimer = 0.0f;
    float ColliderXRadius = 0.2f, ColliderYRadius = 0.72f, ColliderYRadiusCrouch = 0.4f;
    float camshake = 0.0f;
    float ColliderDefaultY = -1.0f;
    float DropSpeed = 0.0f; // `Global DropSpeed#` and `dropspeed#`: one variable (Blitz is case-insensitive)

    float shake2coeff = 1.0f, shakeZ = 1.0f, shakeX = 0.0f; // 440-442
    float shake = 0.0f; // `shake#` in the main loop, an implicit variable that persists

    // --- the player and the floors (484)
    int PlayerFloor = 0;
    int KillTimer = 0;
    // Not an original Global: the death screen's `While temp = False` loop (game.bb:5482-5530) blocks the iteration in
    // the original; here it is a state of the tick. True from the tick that enters the loop until the restart key ends
    // it.
    bool DeathScreen = false;

    // --- the ending's settings (674-678)
    float EndingFogRange = 2.0f;
    int EndingFogLight = 0;
    float SpeedLimit = 1.0f;
    bool EndingSceneMod = false;

    // --- run state (685-711)
    bool GameStarted = false;
    bool IsPaused = false;
    int PauseTimer = 0;
    bool PauseBool = false;
    bool QUIT = true; // `While QUIT`: False ends the run (the pause screen's quit)
    bool GAME_END = false;
    int steptimer = 0, breathtimer = 0, crouchtimer = 0;
    bool IsCrouched = false;
    bool RestartGame = false;
    float MusicTimer = 100.0f;
    float ZoomTimer = 0.0f;
    float Sensitivity = 0.75f; // options.ini `sensitivity = 0.75`; the pause screen changes it (not saved before M6)
    float collider_oldy = 0.0f;
    int AmbientTimer = 0; // Rand(500, 2000), drawn by StartRun in the original's order
    bool DeepMusicON = false;
    int Radio = 0; // an entity handle in the original
    bool DebugMode = false;

    // --- the run's counters (825-849)
    int introtimer = 150;
    bool CanMove = true;
    int SensTimer = 0;    // `Local SensTimer%` of the main program
    int MatchTimer = 0;   // Rand(15600, 30000), drawn by StartRun
    bool MUSIC_ON = true; // 567
    int elapsedloops = 0; // 1000-1006, the frame limiter's tick counter (see Run::Tick)

    // --- MP Globals read by solo expressions, fixed at their solo values
    int VisibilityTimer = 0; // server.bb:50
    int PlayingAs = 0;       // PLAYER_CLASSD
    int Act = 0;             // server.bb:80 Global Act% = 0 (the multiplayer spook in force)
    bool isFlying = false;   // server.bb:29
    bool ChatOpened = false; // 842
    bool AFKMode = false;    // 845

    // --- the movement flags and the 60-tick history (server.bb:56-63)
    int MoveForw = 0, MoveBack = 0, MoveLeft = 0, MoveRight = 0, MoveShift = 0;
    int MouseHit1 = 0, MouseHit2 = 0; // game.bb:33: set only by the launcher's Button(); 0 here (D-142 item 14)
    // M5 step 5.4: `MouseDown(1)` of this tick (interact: R or Cross, D-105), set by Run::Tick; the events read it
    bool MouseDown1 = false;
    // M5 step 5.4: the launcher's `area$` and `sector$` of game.bb:50-51 as the run's section. The events change them
    // (3646 `sector = "Lower"`, 4040 `area = "The Second"`) and RestartGame reads them (5402, 5410): a death after the
    // transition restarts in the lower sector, after the first ending in the second area. Set by Run::StartRun.
    Section section = Section::Upper;
    int DirListShift = 0;
    int DirList[60] = {};
    float DirListAngle[60] = {};
    float MemX[60] = {}, MemY[60] = {}, MemZ[60] = {};

    // --- the balance numbers of this run (D-195, game/balance.h): Run::StartRun picks the column by the Settings row
    // and nothing changes it until the next run. The default here is the classic column, the original's numbers, which
    // is what the tests of the ported events compare against the original text.
    Balance balance = kClassicBalance;
    // --- D-195 / OB-045 (port only): the floor and FloorActions of the handler that is running (UpdateFloors), -1
    // outside one; CreateEnemy notes them on the enemy (leftover_enemies.h)
    int eventFloor = -1, eventAct = 0;

    // --- channels (538, 583-587)
    audio::ChannelId BreathChannel = 0, MusicChannel = 0, ChaseChannel = 0, SoundChannel = 0, SoundChannelReverb = 0;
    audio::ChannelId StepChannel = 0;

    // --- entities (472-504, 637-642)
    scene::EntityId camera = scene::kNoEntity;
    scene::EntityId collider = scene::kNoEntity;
    scene::EntityId SoundEmitter = scene::kNoEntity;
    scene::EntityId vignette = scene::kNoEntity;
    // `Global btn, btn1..btn5, wall, door, door1, door2, platform1, platform2, label` (501): shared by the events.
    scene::EntityId btn = scene::kNoEntity, btn1 = scene::kNoEntity, btn2 = scene::kNoEntity, btn3 = scene::kNoEntity,
                    btn4 = scene::kNoEntity, btn5 = scene::kNoEntity, wall = scene::kNoEntity, door = scene::kNoEntity,
                    door1 = scene::kNoEntity, door2 = scene::kNoEntity, platform1 = scene::kNoEntity,
                    platform2 = scene::kNoEntity, label = scene::kNoEntity;
    scene::EntityId spider = scene::kNoEntity; // 623
    // Object variables of Type ENEMIES (504, 637-642): handles of `enemies` (HandlePool), -1 = Null. A handle of a
    // deleted enemy stays in the variable and reads as Null, exactly as in Blitz (`If CurrEnemy <> Null` is `EnemyOf(s,
    // h) != nullptr`, game/enemies.h). The original names `EnemyClothWander` and `EnemyClothwander` for the first of
    // the four (case-insensitive): one variable.
    int CurrEnemy = -1;
    int CurrObject = 0; // entity handle of the last CreateObject (504, 3510)
    int EnemyMental = -1, EnemyRedmist = -1, EnemyClothwander = -1, EnemyClothwander2 = -1, EnemyClothwander3 = -1,
        EnemyClothwander4 = -1;
    bool DO_ANIMATION = true; // 37 `Global DO_ANIMATION% = True`: the events switch the enemies' Animate2 off and on

    // --- the Types (444-470)
    HandlePool<Enemy, kMaxEnemies> enemies;
    FixedList<Glimpse, kMaxGlimpseEntries> glimpses;
    FixedList<GameObject, kMaxObjects> objects;

    // --- the map (server.bb:25-27)
    // ---------------------------------------------------------------------------------------- FloorActions /
    // FloorTimer live in `plan` (generation.h): `plan.floorActions[i]`, `plan.floorTimer[i]`.
    MapPlan plan;

    // --- the floors' arrays by the original's names (server.bb:26-27: Dim FloorActions(flooramount) / FloorTimer(...))
    // ---
    int &FloorActions(int i) { return plan.floorActions[i]; }
    int &FloorTimer(int i) { return plan.floorTimer[i]; }

    // --- the events' own state (events/event_state.h)
    EventState events;
};

} // namespace game
