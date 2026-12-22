#include "engine/audio/sound_scene.h"

namespace audio {

bool SoundScene::Visible(const scene::Scene &scene, scene::EntityId entity) {
    for (scene::EntityId e = entity; e != scene::kNoEntity; e = scene.GetParent(e)) {
        if (!scene.Alive(e) || !scene.Enabled(e)) {
            return false;
        }
    }
    return true;
}

bool SoundScene::IsSelfOrAncestor(const scene::Scene &scene, scene::EntityId ancestor, scene::EntityId entity) {
    for (scene::EntityId e = entity; e != scene::kNoEntity && scene.Alive(e); e = scene.GetParent(e)) {
        if (e == ancestor) {
            return true;
        }
    }
    return false;
}

bool SoundScene::CreateListener(scene::Scene &scene, scene::EntityId parent, float rolloff, float doppler,
                                float distance) {
    if (listenerParent_ != scene::kNoEntity || (parent != scene::kNoEntity && !scene.Alive(parent))) {
        return false;
    }
    listenerParent_ = parent;
    engine_.SetListenerOptions(rolloff, doppler, distance); // gxAudio::set3dOptions (listener.cpp:10)
    engine_.SetListener(ListenerPose{}); // renderListener of the not yet inserted object (listener.cpp:11)
    return true;
}

ChannelId SoundScene::EmitSound(SoundId sound, scene::Scene &scene, scene::EntityId entity) {
    if (sound == 0 || !scene.Alive(entity)) {
        return 0; // object.cpp:144
    }
    const core::b3d::Vec3 &p = scene.WorldTransform(entity).v;
    const float position[3] = {p.x, p.y, p.z}; // object.cpp:146: getWorldTform().v
    const ChannelId channel = engine_.PlaySoundAt(sound, position);
    if (channel != 0) {
        Track(entity, channel);
    }
    return channel;
}

void SoundScene::Track(scene::EntityId entity, ChannelId channel) {
    for (Emitted &e : emitted_) {
        if (e.channel != 0 && !engine_.ChannelPlaying(e.channel)) {
            e = Emitted{}; // object.cpp:159: a channel that ended is forgotten
        }
        if (e.channel == 0) {
            e.entity = entity;
            e.channel = channel;
            return;
        }
    }
    ++untracked_; // the table is full of playing channels: this one keeps its start position
}

void SoundScene::SendListener(scene::Scene &scene) {
    const core::b3d::Transform &w = scene.WorldTransform(listenerParent_);
    const core::b3d::Vec3 forward = w.m.k.normalized(); // listener.cpp:30
    const core::b3d::Vec3 up = w.m.j.normalized();      // listener.cpp:31
    ListenerPose pose;
    pose.pos[0] = w.v.x;
    pose.pos[1] = w.v.y;
    pose.pos[2] = w.v.z;
    pose.forward[0] = forward.x;
    pose.forward[1] = forward.y;
    pose.forward[2] = forward.z;
    pose.up[0] = up.x;
    pose.up[1] = up.y;
    pose.up[2] = up.z;
    engine_.SetListener(pose);
}

void SoundScene::RenderWorld(scene::Scene &scene) {
    for (Emitted &e : emitted_) {
        if (e.channel == 0) {
            continue;
        }
        if (!scene.Alive(e.entity)) {
            e = Emitted{};
            continue;
        }
        if (!Visible(scene, e.entity)) {
            continue; // not enumerated by World::render: its sounds stay where they were (and are not forgotten)
        }
        if (!engine_.ChannelPlaying(e.channel)) {
            e = Emitted{}; // object.cpp:159
            continue;
        }
        const core::b3d::Vec3 &p = scene.WorldTransform(e.entity).v;
        const float position[3] = {p.x, p.y, p.z}; // object.cpp:158
        engine_.SetChannelPosition(e.channel, position);
    }
    if (listenerParent_ != scene::kNoEntity && Visible(scene, listenerParent_)) {
        SendListener(scene); // world.cpp:589-596
    }
}

void SoundScene::EntityFreed(scene::Scene &scene, scene::EntityId entity) {
    for (Emitted &e : emitted_) {
        if (e.channel == 0 || !IsSelfOrAncestor(scene, entity, e.entity)) {
            continue;
        }
        if (engine_.ChannelPlaying(e.channel)) {
            const core::b3d::Vec3 &p = scene.WorldTransform(e.entity).v;
            const float position[3] = {p.x, p.y, p.z}; // ~Object: updateSounds with the velocity cleared
            engine_.SetChannelPosition(e.channel, position);
        }
        e = Emitted{};
    }
    if (listenerParent_ != scene::kNoEntity && IsSelfOrAncestor(scene, entity, listenerParent_)) {
        // listener.cpp:18-23: the destructor puts the listener at the origin looking along +z, with up (0, 1, 1) (as
        // written)
        ListenerPose pose;
        pose.up[2] = 1.0f;
        engine_.SetListener(pose);
        listenerParent_ = scene::kNoEntity;
    }
}

void SoundScene::StopEmitted(scene::Scene &scene, scene::EntityId entity) {
    for (Emitted &e : emitted_) {
        if (e.channel == 0 || !IsSelfOrAncestor(scene, entity, e.entity)) {
            continue;
        }
        engine_.StopChannel(e.channel);
        e = Emitted{};
    }
}

unsigned SoundScene::Tracked() const {
    unsigned n = 0;
    for (const Emitted &e : emitted_) {
        n += e.channel != 0 ? 1u : 0u;
    }
    return n;
}

} // namespace audio
