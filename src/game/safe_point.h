#pragma once

// Where a run may be saved (D-197): the floor behind the player is done and nothing on this one can start any more. Asked at
// the END of a tick of normal play, by game::Run, once the player is on a floor deeper than the last saved one.
//
// WHY THIS IS ENOUGH (UpdateFloors, game.bb:2885-5339):
//   * an event is a floor number with an action and a timer; the timer 0 means over or none, 1 means waiting. Every event waits
//     until PlayerFloor is its own floor (BIGSTAIRSROOM only puts its door and button there first, and waits at 2). So while the
//     player's own floor has timer 0, only an event that is already RUNNING from another floor could do anything;
//   * those are part A's (2889-4378). Each ends with timer 0; three have an armed state, 2, in which they wait for the player as at 1;
//   * the other events run only with the player on their floor. What they leave behind is a monster, and no monster may exist. One that
//     outlived its event is removed two floors further (leftover_enemies.h);
//   * a waiting event above, a block or a door left standing are plain state and are saved (run_snapshot.h).
// The one hidden input is a sound: ILLUSIONS, ILLUSIONS_2 and ENDING_2 draw Rand(1,2) only while SoundChannel is silent (3729,
// 4197). A sound is not saved, so where one still plays on that channel and such an event is still ahead, the place is not safe: the
// save waits for the end of the sound.

#include "game/act.h"
#include "game/state.h"

namespace game {

// Part A's event of a floor is in the middle of something.
constexpr bool EventIsRunning(int act, int timer) {
    switch (act) {
    case ACT_TRAP:          // 2: the block hangs, waits for the player below it (4979)
    case ACT_BIGSTAIRSROOM: // 2: the button waits (3475)
    case ACT_ELEVATOR_START: // 2: the doors wait (2924)
        return timer > 2;
    case ACT_ATTENTION:
    case ACT_MENTAL_TRAP:
    case ACT_LIGHTS:
    case ACT_LIGHT:
    case ACT_RUN:
    case ACT_RUN_2:
    case ACT_RUN_3:
    case ACT_RUN_4:
    case ACT_173:
    case ACT_173_2:
    case ACT_WAIT:
    case ACT_TRANSITION:
    case ACT_ENDING:
    case ACT_ENDING_2:
        return timer > 1;
    default:
        return false; // needs the player on its floor (part B, SUDDEN_ATTACK, BROKENROOM, ILLUSIONS)
    }
}

constexpr bool EventListensToSoundChannel(int act) {
    return act == ACT_ILLUSIONS || act == ACT_ILLUSIONS_2 || act == ACT_ENDING_2;
}

// `soundChannelPlaying`: ChannelPlaying(SoundChannel).
inline bool IsSafePoint(GameState &s, bool soundChannelPlaying) {
    if (!s.GameStarted || s.introtimer > 0 || s.KillTimer != 0 || s.DeathScreen || s.IsPaused || !s.QUIT || s.EndingSceneMod ||
        s.enemies.Size() != 0 || s.DropSpeed != 0.0f || !s.CanMove) {
        return false;
    }
    if (s.PlayerFloor < 1 || s.PlayerFloor >= kFloorAmount || s.FloorTimer(s.PlayerFloor) != 0) {
        return false;
    }
    for (int i = 0; i < kFloorAmount; ++i) {
        const int timer = s.FloorTimer(i);
        if (timer == 0) {
            continue;
        }
        if (EventIsRunning(s.FloorActions(i), timer) ||
            (soundChannelPlaying && EventListensToSoundChannel(s.FloorActions(i)))) {
            return false;
        }
    }
    return true;
}

} // namespace game
