#pragma once

// Where and how the player's collider stands at the start of a run: game.bb:805-823 (and the same facing in
// RestartGame, 5421-5422), as one function template over the scene (game::Run passes its Scene; tests/test_run_start.py
// compiles it on the host with the real scene module and starts several runs in a row). D-160 item 1.

#include "engine/scene/scene.h"
#include "game/collision_types.h"
#include "game/section.h"

#include <algorithm>
#include <initializer_list>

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

// The camera and the sound emitter as the program makes them (game.bb:474, 476-477, 504). The original sets them once per
// launch, and a launch is one run; the port starts many runs with the same two entities. PORT-BUG (D-198, as D-160 item 1): an
// ending leaves CameraRange 20 or 30 (3997, 4210) and a grey or white fog colour (3999, 4010, 4024), the last ambient sound or
// event leaves the emitter on its floor; the far plane is also part of EntityInView. RestartGame (a death) resets none of
// them, as the original's.
template <class Scene, class Entity>
void ResetCameraAndEmitterAtRunStart(Scene &scene, Entity camera, Entity soundEmitter) {
    scene.CameraRange(camera, 0.001f, 10.0f);               // 474
    scene.CameraFogMode(camera, 1);                         // 475
    scene.CameraFogColor(camera, 0.0f, 0.0f, 0.0f);         // 477
    scene.PositionEntity(soundEmitter, 0.0f, 0.0f, 0.0f);   // 504 CreatePivot
}

// D-198: frees every entity that is neither one of `keep` (what lives as long as the program) nor below one of them, after
// `freed(entity)`. The original never frees the radio of the broken room (5174, solid) and the spider (4428): they stay
// for the rest of the run, also after a death, and end with the program.
template <class Scene, class Entity, class Freed>
int FreeEntitiesExcept(Scene &scene, std::initializer_list<Entity> keep, Freed &&freed) {
    int count = 0;
    for (Entity e = 0; e < scene::kMaxEntities; ++e) {
        if (!scene.Alive(e) || scene.GetParent(e) != scene::kNoEntity ||
            std::find(keep.begin(), keep.end(), e) != keep.end()) {
            continue;
        }
        freed(e);
        scene.FreeEntity(e);
        ++count;
    }
    return count;
}

} // namespace game
