#include "game/update_floors.h"

#include "game/events/event_state.h"
#include "game/events/floor_env.h"

namespace game {

// M5 step 5.4's hook (docs/ARCHITECTURE.md "Sequences"): a handler has started a blocking loop of the original.
bool SequencePending(const GameState &s) {
    return s.events.ending.whiteout || s.events.ending_2.credits;
}

// game.bb:2885-5339 Function UpdateFloors(). The only place that knows which event runs when; the handlers live in
// game/events/act_<name>.cpp (one pair of files per event, docs/ARCHITECTURE.md "UpdateFloors and the event files").
// The event steps never edit it, except step 5.4's two small hooks for the endings' blocking loops (`resumeFloor` and
// the early return after a case).
void UpdateFloors(GameContext &g, int resumeFloor) {
    GameState &s = g.s;

    // --- Part A, game.bb:2889-4378: every floor whose timer is running
    for (int i = 0; i <= kFloorAmount - 1; ++i) { // For i = 0 To flooramount-1
        if (i < resumeFloor) {
            continue; // M5 step 5.4: the floors before the one whose blocking loop just ended ran before the loop
        }
        if (s.FloorTimer(i) > 0) {
            const FloorEnv env = MakeFloorEnvAll(i); // 2891-2903
            s.eventFloor = i;                        // port only (OB-045): who makes an enemy now
            s.eventAct = s.FloorActions(i);
            switch (s.FloorActions(i)) { // 2905
            case ACT_ELEVATOR_START:     // 2906-3001
                ActElevatorStartAll(g, env);
                break;
            case ACT_ATTENTION: // 3002-3045
                ActAttentionAll(g, env);
                break;
            case ACT_MENTAL_TRAP: // 3046-3093
                ActMentalTrapAll(g, env);
                break;
            case ACT_LIGHTS: // 3094-3118
                ActLightsAll(g, env);
                break;
            case ACT_LIGHT: // 3119-3130
                ActLightAll(g, env);
                break;
            case ACT_RUN: // 3131-3179
                ActRunAll(g, env);
                break;
            case ACT_RUN_4: // 3180-3230
                ActRun4All(g, env);
                break;
            case ACT_RUN_2: // 3231-3286
                ActRun2All(g, env);
                break;
            case ACT_RUN_3: // 3287-3342
                ActRun3All(g, env);
                break;
            case ACT_173: // 3343-3389
                Act173All(g, env);
                break;
            case ACT_173_2: // 3390-3435
                Act173_2All(g, env);
                break;
            case ACT_BROKENROOM: // 3436-3450
                ActBrokenRoomAll(g, env);
                break;
            case ACT_BIGSTAIRSROOM: // 3451-3500
                ActBigStairsRoomAll(g, env);
                break;
            case ACT_TRAP: // 3501-3518
                ActTrapAll(g, env);
                break;
            case ACT_WAIT: // 3519-3563
                ActWaitAll(g, env);
                break;
            case ACT_SUDDEN_ATTACK: // 3564-3589
                ActSuddenAttackAll(g, env);
                break;
            case ACT_TRANSITION: // 3590-3673
                ActTransitionAll(g, env);
                break;
            case ACT_ILLUSIONS: // 3674-3748
                ActIllusionsAll(g, env);
                break;
            case ACT_ILLUSIONS_2: // 3749-3823
                ActIllusions2All(g, env);
                break;
            case ACT_ENDING: // 3824-4081
                ActEndingAll(g, env);
                break;
            case ACT_ENDING_2: // 4082-4375
                ActEnding2All(g, env);
                break;
            default:
                break;
            }
            s.eventFloor = -1;
            if (SequencePending(s)) {
                return; // M5 step 5.4: the handler began a blocking loop; the run owes the rest of this tick
            }
        }
    }

    // --- Part B, game.bb:4381-5338: the player's floor
    // ------------------------------------------------------------------ FloorTimer(PlayerFloor) indexes the array with
    // PlayerFloor, which is 0..135 or 140..200 in play; a value outside 0..flooramount is not reachable (the player
    // cannot leave the stairwell), and the guard keeps a bad value from reading outside the array (the original,
    // compiled without debug, would read garbage).
    if (s.PlayerFloor >= 0 && s.PlayerFloor <= kFloorAmount && s.FloorTimer(s.PlayerFloor) > 0) { // 4381
        const FloorEnv env = MakeFloorEnvPlayer(s.PlayerFloor);                                   // 4382-4394
        s.eventFloor = s.PlayerFloor;
        s.eventAct = s.FloorActions(s.PlayerFloor);
        switch (s.FloorActions(s.PlayerFloor)) { // 4395
        case ACT_PROCEED:                        // 4396-4404
            ActProceedPlayer(g, env);
            break;
        case ACT_RADIO2: // 4405-4411
            ActRadio2Player(g, env);
            break;
        case ACT_RADIO3: // 4412-4418
            ActRadio3Player(g, env);
            break;
        case ACT_RADIO4: // 4419-4425
            ActRadio4Player(g, env);
            break;
        case ACT_SPIDER: // 4426-4437
            ActSpiderPlayer(g, env);
            break;
        case ACT_RANDOM_SOUND: // 4438-4465
            ActRandomSoundPlayer(g, env);
            break;
        case ACT_FLASH: // 4466-4495
            ActFlashPlayer(g, env);
            break;
        case ACT_TURNAROUND: // 4496-4507
            ActTurnAroundPlayer(g, env);
            break;
        case ACT_UNKNOWN: // 4508-4529
            ActUnknownPlayer(g, env);
            break;
        case ACT_LIGHTS: // 4530-4538
            ActLightsPlayer(g, env);
            break;
        case ACT_STEPS: // 4539-4551
            ActStepsPlayer(g, env);
            break;
        case ACT_BREATH: // 4552-4564
            ActBreathPlayer(g, env);
            break;
        case ACT_RUN: // 4565-4573
            ActRunPlayer(g, env);
            break;
        case ACT_RUN_4: // 4574-4582
            ActRun4Player(g, env);
            break;
        case ACT_RUN_2: // 4583-4591
            ActRun2Player(g, env);
            break;
        case ACT_RUN_3: // 4592-4600
            ActRun3Player(g, env);
            break;
        case ACT_173: // 4601-4611
            Act173Player(g, env);
            break;
        case ACT_173_2: // 4612-4672
            Act173_2Player(g, env);
            break;
        case ACT_GORIGHT: // 4673-4733
            ActGoRightPlayer(g, env);
            break;
        case ACT_CELL: // 4734-4776
            ActCellPlayer(g, env);
            break;
        case ACT_CELL_2: // 4777-4812
            ActCell2Player(g, env);
            break;
        case ACT_LOCK: // 4813-4877
            ActLockPlayer(g, env);
            break;
        case ACT_TRICK1: // 4878-4901
            ActTrick1Player(g, env);
            break;
        case ACT_TRICK2: // 4902-4925
            ActTrick2Player(g, env);
            break;
        case ACT_TRICK3: // 4926-4966
            ActTrick3Player(g, env);
            break;
        case ACT_TRAP: // 4967-4986
            ActTrapPlayer(g, env);
            break;
        case ACT_ROAR: // 4987-5002
            ActRoarPlayer(g, env);
            break;
        case ACT_WAIT: // 5003-5029
            ActWaitPlayer(g, env);
            break;
        case ACT_BEHIND: // 5030-5060
            ActBehindPlayer(g, env);
            break;
        case ACT_CHARGE173: // 5061-5080
            ActCharge173Player(g, env);
            break;
        case ACT_CORNER_TRAP: // 5081-5110
            ActCornerTrapPlayer(g, env);
            break;
        // case ACT_DARKNESS (5111-5153): a multiplayer spook, FloorActions never holds it in solo
        case ACT_BLUR: // 5154-5171
            ActBlurPlayer(g, env);
            break;
        case ACT_BROKENROOM: // 5172-5192
            ActBrokenRoomPlayer(g, env);
            break;
        case ACT_MAZE: // 5193-5229
            ActMazePlayer(g, env);
            break;
        case ACT_ELEVATOR: // 5230-5301
            ActElevatorPlayer(g, env);
            break;
        case ACT_HALLWAYTRAP: // 5302-5335
            ActHallwayTrapPlayer(g, env);
            break;
        default:
            break;
        }
        s.eventFloor = -1;
    }
}

} // namespace game
