#pragma once

// Where and how the player's collider stands at the start of a run: game.bb:805-823 (and the same facing in
// RestartGame, 5421-5422), as one function template over the scene (game::Run passes its Scene; tests/test_run_start.py
// compiles it on the host with the real scene module and starts several runs in a row). D-160 item 1.

#include "game/collision_types.h"
#include "game/section.h"

namespace game {

// The coordinates of the three starts (game.bb:805, 811, 817); y of the upper start is ColliderDefaultY.
constexpr float kStartX = -2.5f, kStartZ = -0.5f;                      // 805
constexpr float kLowerX = 7.7f, kLowerY = -98.5f, kLowerZ = -13.0f;    // 811
constexpr float kSecondX = 0.5f, kSecondY = -280.5f, kSecondZ = -0.5f; // 817

// game.bb:803-823. `colliderDefaultY` is ColliderDefaultY; the section's flags are set through the two references.
//
// The original runs this once per launch, on a collider that has never turned: `TurnEntity collider, 0, -90, 0` (806)
// then gives the yaw -90 (down the corridor, away from the door). The port starts any number of runs in one launch on
// the same collider entity, which keeps the yaw the last run (or its ending) left, so a relative turn would add -90 to
// that. PORT-BUG (not an ORIGINAL-BUG: the original is right): the rotation is reset first, so every run, in every
// section, starts with the rotation of the first run after a launch. RotateEntity (not a bare Rotate to -90) keeps the
// first run's exact matrix: identity, then the same TurnEntity of 806.
template <class Scene, class Entity>
void PlaceColliderAtRunStart(Scene &scene, Entity collider, Section section, float colliderDefaultY, bool &gameStarted,
                             bool &deepMusicOn) {
    scene.EntityType(collider, hit_map);                                // 805
    scene.PositionEntity(collider, kStartX, colliderDefaultY, kStartZ); // 805
    scene.RotateEntity(collider, 0.0f, 0.0f, 0.0f);                // D-160 item 1: a collider that has never turned
    scene.TurnEntity(collider, 0.0f, -90.0f, 0.0f);                // 806
    scene.EntityType(collider, hit_player);                        // 807
    if (IsLowerSector(section)) {                                  // 810
        scene.PositionEntity(collider, kLowerX, kLowerY, kLowerZ); // 811, no ResetEntity: as the original
        gameStarted = true;                                        // 812
        deepMusicOn = true;                                        // 813
    }
    if (IsSecondArea(section)) {                                      // 816
        scene.PositionEntity(collider, kSecondX, kSecondY, kSecondZ); // 817
        scene.MoveEntity(collider, 0.0f, 0.1f, 0.0f);                 // 818
        scene.RotateEntity(collider, 0.0f, -90.0f, 0.0f);             // 819
        gameStarted = true;                                           // 820
        deepMusicOn = true;                                           // 821
    }
}

} // namespace game
