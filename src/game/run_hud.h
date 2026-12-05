#pragma once

// What the render thread needs to draw the game's own 2D layer and the debug lines of step 5.1; the simulation thread
// fills one per tick (Run::FillHud) and publishes it through the host's triple buffer. Plain data, no pointers.
// M5 step 5.1.

#include "game/screen_state.h"
#include "game/section.h"

#include <cstdint>

namespace game {

constexpr int kHudEnemies = 6;

// One enemy of the debug lines: where it is, how far from the player, what it does.
struct EnemyHud {
    int handle = -1;
    float x = 0, y = 0, z = 0;
    float distance = 0; // Distance2 to the player's collider
    float speed = 0;
    float anim = 0;          // AnimTime of the mesh
    bool dorotation = false; // turns to the player
    bool seen = false;       // playerlastseen
    bool current = false;    // CurrEnemy
};

struct RunHud {
    bool valid = false;
    // The pause screen, game.bb:887-934 (the loop's own variables)
    bool paused = false;
    bool pauseTitle = true; // M6 step 6.5: "PAUSED" is drawn (false while the app's Settings / Controls cover it)
    // M6 step 6.5 (plan 15.5, D-152): the intro skip's prompt: the presses that remain (of 3) and the hold of the enter
    // button in ticks (of 60), shown only while `introSkipPrompt`
    bool introSkipPrompt = false;
    int introSkipPressesLeft = 3;
    int introSkipHold = 0;
    int pauseTimer = 0; // Color PauseTimer, PauseTimer, PauseTimer
    int sensTimer = 0;
    float sensitivity = 0.75f;
    // "Can't pause on this floor", game.bb:1843-1848: drawn while PauseTimer > 0 And IsPaused = False
    bool cantPause = false;
    int cantPauseGrey = 0;
    int killTimer = 0;
    // The death screen (game.bb:5482-5530): while `deathScreen` the overlay draws "YOU DIED" and the two prompts in the
    // grey of PauseTimer (`deathGrey`, the ramp 0 .. 200 and back to 100 of the loop).
    bool deathScreen = false;
    int deathGrey = 0;
    // --- DEBUG tools of step 5.1, hidden since M6 step 6.3 (D-153): the host sets `debugShown` from the debug
    // menu's "HUD lines" overlay; with debug mode off nothing of it is drawn.
    bool debugShown = false;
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
    // DEBUG (step 5.2): the enemies. `enemyCount` live of `enemyCapacity`; the first kHudEnemies in creation order.
    int restarts = 0;
    int enemyCount = 0, enemyCapacity = 0, enemyShown = 0;
    const char *enemyPreset = ""; // the preset the debug menu's spawner makes (a literal of run.cpp)
    const char *debugEvent = "";  // step 5.3: the event the debug menu forces (a literal of event_debug.cpp)
    EnemyHud enemies[kHudEnemies];
    // The pad as the run sees it (console finding of 2026-12-03): raw bytes of both sticks, the dead-zoned values, and
    // whether the game was given a movement key.
    std::uint8_t rawLX = 128, rawLY = 128, rawRX = 128, rawRY = 128;
    float leftX = 0, leftY = 0, rightX = 0, rightY = 0;
    float leftMag = 0;
    bool moving = false;
    // M5 step 5.4: the 2D side of the blocking loops (the intro, the credits): what the last Flip showed, the language
    // of the pictures, and what runs (0 nothing, 1 the first ending's white-out, 2 the credits, 3 the done screen /
    // intro).
    ScreenState screen;
    bool russian = false;
    int sequence = 0;
    int sequencePasses = 0;
    const char *eventPreset = ""; // DEBUG: the set-piece preset the debug menu forces (a literal of debug_events.cpp)
    bool noclip = false;          // DEBUG (D-153): the free-flying camera is on
};

// DEBUG (D-153): totals since the run began that the debug overlay's "counters" line shows (the host takes the differences of
// two readings a second apart). The collision world's picks and the audio engine's command side.
struct RunCounters {
    std::uint32_t picks = 0, visibilityTests = 0, pickMicros = 0; // LinePick calls, EntityVisible calls, time in both
    std::uint32_t collisionUpdates = 0, collisions = 0;           // UpdateWorld calls, registered hits
    bool audioActive = false;
    std::uint32_t plays = 0, refused = 0, noSlot = 0; // play calls that reached a sound, refused commands, full slots
    std::uint32_t activeVoices = 0, voices = 0, liveChannels = 0, queueHighWater = 0;
};

} // namespace game
