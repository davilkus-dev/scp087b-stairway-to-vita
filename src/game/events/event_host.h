#pragma once

// The Host of the set pieces (events/event_common.h) over the real engine, M5 step 5.4: SceneHost (the scene, the
// collision world, the audio hook-up and the RNG, game/scene_host.h) plus what only the events need. Every method is
// one Blitz command; the ported handlers call them by the Blitz names, so the C++ reads like the .bb, and
// tests/test_events_54.py instantiates the same templates with a recording host instead.
//
// Header only apart from NullEnemy; no GL and no Vita headers. Simulation thread.

#include "engine/draw2d/layout.h"
#include "game/enemies.h"
#include "game/events/event_common.h"
#include "game/events/sequence_types.h"
#include "game/objects.h"
#include "game/progress.h"
#include "game/scene_host.h"
#include "game/screen_state.h"
#include "game/state.h"
#include "game/teleport.h"

#include <algorithm>
#include <cstring>

namespace game {

class EventHost : public SceneHost {
  public:
    explicit EventHost(GameContext &g) : SceneHost(g) {}

    // --- what a sequence pass reads and writes besides the world (set by the run for a pass; null / empty in a tick)
    ScreenState *screen = nullptr; // where `Flip` commits the frame it built
    FramePublisher publisher;      // `RenderWorld` of a pass that shows the world
    PassTiming timing;             // the Delays and Flips the pass called

    // --- input: MouseDown(1) = interact (R or Cross, D-105)
    bool MouseDown1() const { return g_.s.MouseDown1; }

    // --- the scene
    void TurnEntity(scene::EntityId e, float pitch, float yaw, float roll) { g_.scene.TurnEntity(e, pitch, yaw, roll); }
    void EntityFX(scene::EntityId e, int fx) { g_.scene.EntityFX(e, fx); }
    void CameraRange(float nearRange, float farRange) { g_.scene.CameraRange(g_.s.camera, nearRange, farRange); }
    void CameraFogColor(float r, float g, float b) { g_.scene.CameraFogColor(g_.s.camera, r, g, b); }
    void CameraZoom(float zoom) { g_.scene.CameraZoom(g_.s.camera, zoom); }
    void ScaleTexture(scene::TextureId t, float u, float v) { g_.scene.ScaleTexture(t, u, v); }
    // LoadTexture of the files the set pieces load: each is one shared texture of the loaded set (the original leaks a
    // new texture object per call; resources.h).
    scene::TextureId LoadTexture(const char *path) {
        if (std::strcmp(path, "GFX\\sign.jpg") == 0) {
            return g_.res.signButton;
        }
        if (std::strcmp(path, "GFX\\white.jpg") == 0) {
            return g_.res.whitetexture;
        }
        if (std::strcmp(path, "GFX\\brickwall.jpg") == 0) {
            return g_.res.elevatorBrick;
        }
        if (std::strcmp(path, "GFX\\map\\door.jpg") == 0) {
            return g_.res.doorTexture;
        }
        g_.log.Write("GAME: FAIL LoadTexture(%s): not a texture of the set pieces", path);
        return scene::kNoTexture;
    }
    scene::EntityId CreateObject() { return game::CreateObject(g_); }

    // --- enemies (game/enemies.h)
    int CreateEnemy(float x, float y, float z, scene::TextureId texture) {
        return game::CreateEnemy(g_, x, y, z, texture);
    }
    // `FreeEntity e\collider : FreeEntity e\obj : Delete e` (objFirst: the two frees the other way round,
    // game.bb:3632). DEVIATION(D-143): the sound emitter pivot is freed too.
    void DeleteEnemy(int handle, bool objFirst) {
        Enemy *e = EnemyOf(g_.s, handle);
        if (e == nullptr) {
            return;
        }
        FreeEntity(objFirst ? e->obj : e->collider);
        FreeEntity(objFirst ? e->collider : e->obj);
        DeleteEnemyObject(handle);
    }
    // `Delete e` alone (the frees were separate statements): the emitter pivot (D-143) and the pool entry.
    void DeleteEnemyObject(int handle) {
        Enemy *e = EnemyOf(g_.s, handle);
        if (e == nullptr) {
            return;
        }
        FreeEntity(e->soundemitter);
        g_.s.enemies.Delete(handle);
    }
    void NullEnemy(const char *where);

    // --- the player
    void TeleportToFloor(int num) { game::TeleportToFloor(g_, num); }

    // --- the audio (EmitSound answers the channel, which the base class's does not)
    audio::ChannelId EmitSound(audio::SoundId sound, scene::EntityId e) {
        return g_.audio.EmitSound(sound, g_.scene, e);
    }
    bool ChannelPlaying(audio::ChannelId channel) { return g_.audio.ChannelPlaying(channel); }
    void LoopSound(audio::SoundId sound) { g_.audio.LoopSound(sound); }

    // --- the blocking loops' commands. The pass builds the frame the original draws with Cls / DrawImage / Text and
    // `Flip` shows it (kept in `screen`). RenderWorld is the audio side of the command (the listener and the emitted
    // channels follow the entities) and, for a pass with a publisher, the frame of the world.
    void Cls() {
        pending_ = ScreenState{};
        pending_.kind = ScreenKind::Black;
        cleared_ = true;
        blurCover_ = 0.0f;
    }
    void DrawLogo(int, int) { pending_.kind = ScreenKind::Logo; }
    void Color(int r, int, int) { grey_ = r; }
    void SetFont(int) {}
    void Text(int, int, const char *text, bool) {
        pending_.kind = ScreenKind::Text;
        pending_.textId =
            static_cast<std::uint8_t>(std::strcmp(text, "Thank you for playing") == 0 ? kTextThankYou : kTextCreatedBy);
        pending_.grey = grey_;
    }
    // dreamfilter.bb:35-38: the power is the alpha of the history sprite and the history is a copy of the back buffer:
    // after a Cls (game.bb:4311) that copy is black, so the world is covered by black of that alpha (OB-006: alpha 1).
    void UpdateBlur(float power) {
        g_.scene.UpdateBlur(power);
        if (cleared_) {
            blurCover_ = std::min(1.0f, std::max(0.0f, power));
        }
    }
    void RenderWorld() {
        g_.audio.RenderWorld(g_.scene);
        pending_.kind = ScreenKind::World;
        pending_.blackAlpha = blurCover_;
        if (publisher.publish != nullptr) {
            publisher.publish(publisher.user);
        }
    }
    void Flip() {
        ++timing.flips;
        if (screen != nullptr) {
            *screen = pending_;
        }
    }
    void Delay(int ms) { timing.delayMs += ms; }
    int GraphicsWidth() const { return draw2d::kGraphicsWidth; }
    int GraphicsHeight() const { return draw2d::kGraphicsHeight; }
    int LogoWidth() const { return kLogoWidth; }
    int LogoHeight() const { return kLogoHeight; }
    // The Blitz handle of an entity is never 0 (game.bb:4312 passes the camera's as a number): the port's ids start at
    // 0, so the number is the id plus one (DEVIATION(D-145): OB-006 keeps the huge alpha it has in the original).
    float EntityHandle(scene::EntityId e) const { return static_cast<float>(e) + 1.0f; }

    // --- options.ini: the progress hook (docs/ARCHITECTURE.md "Sequences"; saving is M6)
    void PutProgress(const char *what, const char *value) { game::PutProgress(g_.log, what, value); }

    // scplogo.png as the packs hold it (960 x 540, docs/ASSETS.md: ScaleImage(LogoImg, GW/1280.0, GH/720.0) of
    // game.bb:390)
    static constexpr int kLogoWidth = 960, kLogoHeight = 540;

  private:
    ScreenState pending_;
    bool cleared_ = false;
    float blurCover_ = 0.0f;
    int grey_ = 255;
};

// A host with its assets and its context, for the wrappers of the act_*.cpp files.
struct EventRun {
    explicit EventRun(GameContext &g) : host(g), tex(MakeAssets(g.res)), ctx{g.s, host, g.snd, tex, g.cfg.Brightness} {}
    EventRun(const EventRun &) = delete;
    EventRun &operator=(const EventRun &) = delete;

    static set_pieces::EventAssets MakeAssets(const GameResources &res) {
        set_pieces::EventAssets a;
        a.mental = res.mental;
        a.tex173 = res.tex173;
        a.clothwandertex = res.clothwandertex;
        a.unknownTex = res.unknownTex;
        a.brickwalltexture = res.brickwalltexture;
        a.brickwalltexture_a2 = res.brickwalltexture_a2;
        return a;
    }

    EventHost host;
    set_pieces::EventAssets tex;
    set_pieces::Ctx<EventHost> ctx;
};

} // namespace game
