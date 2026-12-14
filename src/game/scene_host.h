#pragma once

// The Host of enemy_loop.h and death_loop.h over the real engine (M5 step 5.2): every method is one Blitz command and
// does what the command does on the scene, the collision world, the audio hook-up or the RNG of the run. The ported
// functions (UpdateEnemies, Kill, RestartGame, TeleportToFloor ...) call these by the Blitz names, so the C++ reads
// like the .bb; tests/test_hunt_loop.py instantiates the same templates with a recording host instead.
//
// Header only, no GL and no Vita headers (the scene, the world and the audio hook-up are plain C++). Simulation thread.

#include "game/game_context.h"
#include "game/los_limit.h"

namespace game {

class SceneHost {
  public:
    explicit SceneHost(GameContext &g) : g_(g) {}

    // --- the RNG
    int Rand(int from, int to) { return g_.rng.Rand(from, to); }
    float Rnd(float from, float to) { return g_.rng.Rnd(from, to); }

    // --- reads
    float EntityX(scene::EntityId e) { return g_.scene.EntityX(e); }
    float EntityY(scene::EntityId e) { return g_.scene.EntityY(e); }
    float EntityZ(scene::EntityId e) { return g_.scene.EntityZ(e); }
    float EntityYaw(scene::EntityId e) { return g_.scene.EntityYaw(e); }
    float EntityRoll(scene::EntityId e) { return g_.scene.EntityRoll(e); }
    float AnimTime(scene::EntityId e) { return g_.scene.AnimTime(e); }
    bool EntityVisible(scene::EntityId a, scene::EntityId b) { return g_.world.EntityVisible(a, b); }
    // game.bb:1975, 1981, 1985 `EntityVisible(enemy\collider, camera)`: the same test with the distance limit before the
    // geometry (DEVIATION(D-163), game/los_limit.h). EntityVisible draws no random number and changes nothing, so
    // answering without calling it changes no state, no RNG order and no other call.
    bool EnemyVisible(scene::EntityId enemy, scene::EntityId camera) {
        if (BeyondEnemyLosLimit(g_.scene.EntityX(enemy, true), g_.scene.EntityY(enemy, true),
                                g_.scene.EntityZ(enemy, true), g_.scene.EntityX(camera, true),
                                g_.scene.EntityY(camera, true), g_.scene.EntityZ(camera, true))) {
            return false;
        }
        return g_.world.EntityVisible(enemy, camera);
    }
    bool EntityInView(scene::EntityId e, scene::EntityId camera) { return g_.world.EntityInView(e, camera); }
    bool EntityCollided(scene::EntityId e, int type) { return g_.world.EntityCollided(e, type) != scene::kNoEntity; }
    bool LinePick(float x, float y, float z, float dx, float dy, float dz) {
        return g_.world.LinePick(x, y, z, dx, dy, dz) != scene::kNoEntity;
    }
    float PickedY() { return g_.world.PickedY(); }

    // --- the scene
    void PositionEntity(scene::EntityId e, float x, float y, float z) { g_.scene.PositionEntity(e, x, y, z); }
    void MoveEntity(scene::EntityId e, float x, float y, float z) { g_.scene.MoveEntity(e, x, y, z); }
    void TranslateEntity(scene::EntityId e, float x, float y, float z) { g_.scene.TranslateEntity(e, x, y, z); }
    void RotateEntity(scene::EntityId e, float p, float y, float r) { g_.scene.RotateEntity(e, p, y, r); }
    void PointEntity(scene::EntityId e, scene::EntityId target) { g_.scene.PointEntity(e, target); }
    void ScaleEntity(scene::EntityId e, float x, float y, float z) { g_.scene.ScaleEntity(e, x, y, z); }
    void EntityType(scene::EntityId e, int type) { g_.scene.EntityType(e, type); }
    void EntityRadius(scene::EntityId e, float x, float y) { g_.scene.EntityRadius(e, x, y); }
    void EntityTexture(scene::EntityId e, scene::TextureId t) { g_.scene.EntityTexture(e, t); }
    void SetAnimTime(scene::EntityId e, float t) { g_.scene.SetAnimTime(e, t); }
    scene::EntityId CreatePivot() { return g_.scene.CreatePivot(); }
    // LoadAnimMesh("GFX\npc\mental.b3d"): a model with its own animator and the rest-pose box of the mesh for
    // EntityInView (SetModelGeometry; the enemy's mesh has no collider and no EntityType). kNoEntity when the entity or
    // the animator pool is full.
    scene::EntityId LoadMentalMesh() {
        if (g_.res.mentalMesh == nullptr || g_.res.mentalSkin == nullptr) {
            return scene::kNoEntity;
        }
        const scene::EntityId e = g_.scene.LoadAnimMesh(g_.res.mentalMesh, g_.res.mentalSkin);
        if (e != scene::kNoEntity) {
            g_.scene.SetModelGeometry(e, g_.res.mentalGeometry);
        }
        return e;
    }
    // FreeEntity: the audio's last position update of the entity first (docs/TODO.md "M5 hook-up", D-141).
    void FreeEntity(scene::EntityId e) {
        g_.audio.EntityFreed(g_.scene, e);
        g_.scene.FreeEntity(e);
    }

    // --- the camera, the light, the blur
    void AmbientLight(float r, float g, float b) { g_.scene.AmbientLight(r, g, b); }
    void CameraFogRange(float nearRange, float farRange) { g_.scene.CameraFogRange(g_.s.camera, nearRange, farRange); }
    void UpdateBlur(float power) { g_.scene.UpdateBlur(power); }
    void UpdateWorld() { g_.world.UpdateWorld(); }

    // --- the audio
    audio::ChannelId PlaySound(audio::SoundId sound) { return g_.audio.PlaySound(sound); }
    void StopChannel(audio::ChannelId channel) { g_.audio.StopChannel(channel); }
    void ChannelVolume(audio::ChannelId channel, float volume) { g_.audio.ChannelVolume(channel, volume); }
    void EmitSound(audio::SoundId sound, scene::EntityId e) { g_.audio.EmitSound(sound, g_.scene, e); }

  protected:
    GameContext &g_;
};

} // namespace game
