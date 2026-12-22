#pragma once

// The balance numbers of the events (D-195, Proposed): ONE table with two columns, read by the one implementation of
// every event (D-015). "Classic" is the original game's numbers (the Settings row "Classic balance"), "rebalanced" is
// the proposal of docs/research/BALANCE.md section C, which the owner chose on 2026-12-22 and which is the default.
// A run takes its column when it starts (game::Run::StartRun) and keeps it until it ends: GameState::balance.
//
// Only numbers live here. A rule the original does not have (a monster gives up, stares, appears at the far end, the
// lift waits, the 173 stops when seen) is a number too: 0 gives the original behaviour. The repairs of bugs (D-127,
// D-182; the first 173's place of game.bb:4604/4606; docs/ORIGINAL_BUGS.md) are NOT here: they are in both columns.
//
// Times are ticks of 1/60 s, speeds are units per tick, distances are units. The line numbers are game.bb's.
// tests/test_balance.py reads this table and checks it against the report's section C.

namespace game {

// clang-format off
//    type   name                    classic   rebalanced
#define GAME_BALANCE_TABLE(X)                                                                                          \
    /* ACT_173 (3361): within this distance the first 173 rushes, looked at or not */                                  \
    X(float, rushDistance173,        2.3f,     1.9f)                                                                   \
    /* ACT_LIGHTS (3106): at the hall's other end if the player is closer than this to EndX (0: never) */              \
    X(float, lightsFarEnd,           0.0f,     3.6f)                                                                   \
    /* ACT_RUN (3158): the same rule, and the mental's speed */                                                        \
    X(float, runFarEnd,              0.0f,     3.6f)                                                                   \
    X(float, runSpeed,               0.035f,   0.028f)                                                                 \
    /* ACT_RUN_2 (3263), ACT_RUN_3 (3319), ACT_RUN_4: the mentals' speeds */                                           \
    X(float, run2Speed,              0.035f,   0.031f)                                                                 \
    X(float, run3Speed,              0.035f,   0.028f)                                                                 \
    X(float, run4Speed,              0.035f,   0.040f)                                                                 \
    /* ACT_RUN_4 (3207): how far up the stairs behind the player it starts (the Z offset) */                           \
    X(float, run4Start,              6.0f,     4.0f)                                                                   \
    /* ACT_TRICK1 / ACT_TRICK2 (4882, 4906): the 173's Z offset from the hall line; how long it stays (0: for ever) */ \
    X(float, trickStart,             2.0f,     1.0f)                                                                   \
    X(int,   trickStay,              0,        160)                                                                    \
    /* ACT_WAIT (5027, 5028): the tick the mental starts moving, its speed, and when it gives up: after this many      \
       ticks at a place where it lost the player (0: never) */                                                         \
    X(int,   waitMoveAt,             70,       130)                                                                    \
    X(float, waitSpeed,              0.022f,   0.018f)                                                                 \
    X(int,   waitGiveUp,             0,        90)                                                                     \
    /* ACT_MENTAL_TRAP: ticks it only stares once seen (0: none), its speed (3076), when it gives up */                \
    X(int,   mentalTrapStare,        0,        40)                                                                     \
    X(float, mentalTrapSpeed,        0.02f,    0.018f)                                                                 \
    X(int,   mentalTrapGiveUp,       0,        120)                                                                    \
    /* ACT_TRANSITION (3608): the head start cannot end before this tick (0: it ends out of sight), the speed (3614), \
       when the hunter gives up (then as if the button had been pressed) */                                            \
    X(int,   transitionHeadStart,    0,        300)                                                                    \
    X(float, transitionSpeed,        0.02f,    0.018f)                                                                 \
    X(int,   transitionGiveUp,       0,        90)                                                                     \
    /* ACT_BIGSTAIRSROOM (3493): the FloorTimer at which its mental is gone */                                         \
    X(int,   bigStairsHunt,          500,      380)                                                                    \
    /* ACT_173_2 (3407): the rush distance */                                                                          \
    X(float, rushDistance173_2,      1.9f,     1.5f)                                                                   \
    /* ACT_ATTENTION: the mental leaves this long after the player entered the floor (0: never) */                     \
    X(int,   attentionStay,          0,        1650)                                                                   \
    /* ACT_GORIGHT (4688): ticks the pair of the "right" side stays (0: for ever); their speed (4683, 4685) */         \
    X(int,   goRightStay,            0,        300)                                                                    \
    X(float, goRightSpeed,           0.015f,   0.011f)                                                                 \
    /* ACT_HALLWAYTRAP (5307, 5309; 5324): the figures' speed and the tick they are gone */                            \
    X(float, hallwayTrapSpeed,       0.012f,   0.010f)                                                                 \
    X(int,   hallwayTrapEnd,         200,      170)                                                                    \
    /* ACT_ILLUSIONS / ACT_ILLUSIONS_2 (3682, 3726): the figures' speed and contact distance */                        \
    X(float, illusionSpeed,          0.0166f,  0.010f)                                                                 \
    X(float, illusionKill,           0.8f,     0.6f)                                                                   \
    /* ACT_TRICK3 (4937, 4944; 4958): where the figure appears (Z) and the tick it is gone */                          \
    X(float, trick3Z,                2.0f,     1.0f)                                                                   \
    X(int,   trick3End,              200,      100)                                                                    \
    /* ACT_ENDING, the 173 (4072-4076): its speed when it rushes, whether it stops when seen, the rush distance */     \
    X(float, ending173Speed,         0.1f,     0.05f)                                                                  \
    X(int,   ending173Stops,         0,        1)                                                                      \
    X(float, ending173Rush,          3.0f,     2.3f)                                                                   \
    /* ACT_ENDING, the lift (3964-3972): descent steps per tick (2: 10 s instead of 20), ticks it waits at the        \
       bottom for a player who is not on it */                                                                         \
    X(int,   liftDownSteps,          1,        2)                                                                      \
    X(int,   liftWait,               0,        30)                                                                     \
    /* ACT_ENDING_2 (4091, 4194): the figures' speed and contact distance */                                           \
    X(float, ending2Speed,           0.013f,   0.010f)                                                                 \
    X(float, ending2Kill,            0.8f,     0.6f)
// clang-format on

// One column. The member initialisers are the classic column.
struct Balance {
#define GAME_BALANCE_FIELD(type, name, classic, rebalanced) type name = classic;
    GAME_BALANCE_TABLE(GAME_BALANCE_FIELD)
#undef GAME_BALANCE_FIELD
};

constexpr Balance RebalancedBalance() {
    Balance b;
#define GAME_BALANCE_SET(type, name, classic, rebalanced) b.name = rebalanced;
    GAME_BALANCE_TABLE(GAME_BALANCE_SET)
#undef GAME_BALANCE_SET
    return b;
}

inline constexpr Balance kClassicBalance{};
inline constexpr Balance kRebalancedBalance = RebalancedBalance();

// The column of a run, by the Settings row (core::SaveSettings::classicBalance).
constexpr const Balance &BalanceFor(bool classic) {
    return classic ? kClassicBalance : kRebalancedBalance;
}
constexpr const char *BalanceName(bool classic) {
    return classic ? "classic" : "rebalanced";
}

} // namespace game
