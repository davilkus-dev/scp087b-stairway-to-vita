#pragma once

// The state of every event, in one place so that game/state.h embeds a single type. GENERATED ONCE by M5 step 5.1 and
// never edited by the event steps: an event adds its fields to the Act<Name>State struct of its own header.

#include "game/events/act_173.h"
#include "game/events/act_173_2.h"
#include "game/events/act_attention.h"
#include "game/events/act_behind.h"
#include "game/events/act_bigstairsroom.h"
#include "game/events/act_blur.h"
#include "game/events/act_breath.h"
#include "game/events/act_brokenroom.h"
#include "game/events/act_cell.h"
#include "game/events/act_cell_2.h"
#include "game/events/act_charge173.h"
#include "game/events/act_corner_trap.h"
#include "game/events/act_elevator.h"
#include "game/events/act_elevator_start.h"
#include "game/events/act_ending.h"
#include "game/events/act_ending_2.h"
#include "game/events/act_flash.h"
#include "game/events/act_goright.h"
#include "game/events/act_hallwaytrap.h"
#include "game/events/act_illusions.h"
#include "game/events/act_illusions_2.h"
#include "game/events/act_light.h"
#include "game/events/act_lights.h"
#include "game/events/act_lock.h"
#include "game/events/act_maze.h"
#include "game/events/act_mental_trap.h"
#include "game/events/act_proceed.h"
#include "game/events/act_radio2.h"
#include "game/events/act_radio3.h"
#include "game/events/act_radio4.h"
#include "game/events/act_random_sound.h"
#include "game/events/act_roar.h"
#include "game/events/act_run.h"
#include "game/events/act_run_2.h"
#include "game/events/act_run_3.h"
#include "game/events/act_run_4.h"
#include "game/events/act_spider.h"
#include "game/events/act_steps.h"
#include "game/events/act_sudden_attack.h"
#include "game/events/act_transition.h"
#include "game/events/act_trap.h"
#include "game/events/act_trick1.h"
#include "game/events/act_trick2.h"
#include "game/events/act_trick3.h"
#include "game/events/act_turnaround.h"
#include "game/events/act_unknown.h"
#include "game/events/act_wait.h"

namespace game {

struct EventState {
    ActElevatorStartState elevator_start;
    ActAttentionState attention;
    ActMentalTrapState mental_trap;
    ActLightsState lights;
    ActLightState light;
    ActRunState run;
    ActRun4State run_4;
    ActRun2State run_2;
    ActRun3State run_3;
    Act173State act173;
    Act173_2State act173_2;
    ActBrokenRoomState brokenroom;
    ActBigStairsRoomState bigstairsroom;
    ActTrapState trap;
    ActWaitState wait;
    ActSuddenAttackState sudden_attack;
    ActTransitionState transition;
    ActIllusionsState illusions;
    ActIllusions2State illusions_2;
    ActEndingState ending;
    ActEnding2State ending_2;
    ActProceedState proceed;
    ActRadio2State radio2;
    ActRadio3State radio3;
    ActRadio4State radio4;
    ActSpiderState spider;
    ActRandomSoundState random_sound;
    ActFlashState flash;
    ActTurnAroundState turnaround;
    ActUnknownState unknown;
    ActStepsState steps;
    ActBreathState breath;
    ActGoRightState goright;
    ActCellState cell;
    ActCell2State cell_2;
    ActLockState lock;
    ActTrick1State trick1;
    ActTrick2State trick2;
    ActTrick3State trick3;
    ActRoarState roar;
    ActBehindState behind;
    ActCharge173State charge173;
    ActCornerTrapState corner_trap;
    ActBlurState blur;
    ActMazeState maze;
    ActElevatorState elevator;
    ActHallwayTrapState hallwaytrap;
};

} // namespace game
