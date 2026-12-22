#pragma once

// EmitSound and CreateListener over the scene graph (M4 step 4.3, D-141 Proposed): the part of the Blitz audio that
// depends on entities (blitz3d/listener.cpp, object.cpp:143-162, bbblitz3d.cpp:1322-1337). Plain C++ apart from the
// Engine it calls; simulation thread only, like the Scene.
//
// WHEN THE AUDIO FOLLOWS THE ENTITIES. In Blitz an emitted channel's position is refreshed only inside RenderWorld
// (Object::beginRender -> updateSounds, object.cpp:87-88, 155-162, once per rendered frame, for visible entities
// only: world.cpp:12-26, 546-557) and when the entity is freed (object.cpp:22-26); the listener is refreshed at the end
// of RenderWorld (world.cpp:589-596, listener.cpp:25-34). The port keeps that rhythm: call RenderWorld() where the game
// calls RenderWorld (the framelimit 30 rhythm of plan section 5 included) and EntityFreed() just before FreeEntity.

#include "engine/audio/audio.h"
#include "engine/scene/scene.h"

#include <cstdint>

namespace audio {

class SoundScene {
  public:
    static constexpr unsigned kMaxEmitted = 128; // (entity, channel) pairs followed at one time

    explicit SoundScene(Engine &engine) : engine_(engine) {}

    // bbblitz3d.cpp:1322-1329, listener.cpp:7-12: the listener becomes a child of `parent` (the camera), the options go
    // to the audio side and the listener is placed at the origin until the first RenderWorld (the Listener object is
    // not inserted yet when its constructor calls renderListener). A second listener is refused (Blitz stops in debug
    // mode: "Listener already created"). Defaults are the command's: rolloff 1, doppler 1, distance 1
    // (bbblitz3d.cpp:2144).
    bool CreateListener(scene::Scene &scene, scene::EntityId parent, float rolloff = 1.0f, float doppler = 1.0f,
                        float distance = 1.0f);
    bool HasListener() const { return listenerParent_ != scene::kNoEntity; }

    // bbblitz3d.cpp:1331-1337, object.cpp:143-153: plays `sound` at the entity's world position and follows the entity.
    // 0 for sound 0, a dead entity or a failed play.
    ChannelId EmitSound(SoundId sound, scene::Scene &scene, scene::EntityId entity);

    // World::render's audio side effects (world.cpp:546-557 and 589-596): refreshes the position of every emitted
    // channel whose entity is visible, forgets the channels that ended, and refreshes the listener if its camera is
    // visible.
    void RenderWorld(scene::Scene &scene);

    // ~Object (object.cpp:22-26) and ~Listener (listener.cpp:18-23): the last position update of an entity that is
    // about to be freed (and of its children), after which its channels play on where they were. Call before
    // Scene::FreeEntity. If the entity is, or holds, the listener's parent the listener returns to its default pose.
    void EntityFreed(scene::Scene &scene, scene::EntityId entity);

    // Not a Blitz command (OB-045): the channels emitted from the entity or its children stop, for something that is
    // taken out of the game while the player is elsewhere.
    void StopEmitted(scene::Scene &scene, scene::EntityId entity);

    unsigned Tracked() const;
    std::uint32_t Untracked() const {
        return untracked_;
    } // emitted channels that did not fit the table (they play unmoving)

  private:
    struct Emitted {
        scene::EntityId entity = scene::kNoEntity;
        ChannelId channel = 0;
    };
    // entity.cpp:119-125: an entity is enumerated when it and all its ancestors are visible.
    static bool Visible(const scene::Scene &scene, scene::EntityId entity);
    static bool IsSelfOrAncestor(const scene::Scene &scene, scene::EntityId ancestor, scene::EntityId entity);
    void Track(scene::EntityId entity, ChannelId channel);
    void SendListener(scene::Scene &scene);

    Engine &engine_;
    Emitted emitted_[kMaxEmitted];
    scene::EntityId listenerParent_ = scene::kNoEntity;
    std::uint32_t untracked_ = 0;
};

} // namespace audio
