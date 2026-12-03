#pragma once

// What the render thread needs to draw the game's own 2D layer and the debug lines of step 5.1; the simulation thread
// fills one per tick (Run::FillHud) and publishes it through the host's triple buffer. Plain data, no pointers.
// M5 step 5.1.

#include "game/section.h"

#include <cstdint>

namespace game {

struct RunHud {
    bool valid = false;
    // The pause screen, game.bb:887-934 (the loop's own variables)
    bool paused = false;
    int pauseTimer = 0; // Color PauseTimer, PauseTimer, PauseTimer
    int sensTimer = 0;
    float sensitivity = 0.75f;
    // "Can't pause on this floor", game.bb:1843-1848: drawn while PauseTimer > 0 And IsPaused = False
    bool cantPause = false;
    int cantPauseGrey = 0;
    int killTimer = 0; // the death screen is step 5.2
    // --- DEBUG tools of step 5.1 (debug builds and this phase; removed at release)
    bool debugShown = true;
    std::int32_t seed = 0;
    bool seedForced = false;
    Section section = Section::Upper;
    int playerFloor = 0;
    int floorAction = 0; // FloorActions(PlayerFloor)
    int floorTimer = 0;  // FloorTimer(PlayerFloor)
    int introtimer = 0;
    float colliderX = 0, colliderY = 0, colliderZ = 0;
    float stamina = 0, staminaTimer = 0;
    bool gameStarted = false;
    bool quitRequested = false;
    std::uint32_t tick = 0;
    int floorsBuilt = 0;
    int glimpses = 0;
    // The pad as the run sees it (console finding of 2026-12-03): raw bytes of both sticks, the dead-zoned values, and
    // whether the game was given a movement key.
    std::uint8_t rawLX = 128, rawLY = 128, rawRX = 128, rawRY = 128;
    float leftX = 0, leftY = 0, rightX = 0, rightY = 0;
    float leftMag = 0;
    bool moving = false;
};

} // namespace game
