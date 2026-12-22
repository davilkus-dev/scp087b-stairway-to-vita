#pragma once

// The Blitz audio commands the game ports call, with the one thing the engine layer does not do: if SoLoud did not
// start (audio::Engine::Start failed, logged at boot) every command is a no-op that answers 0, like a Blitz LoadSound
// that found no file, so the game logic runs the same without sound. Not a fallback backend (D-015): there is no second
// way to play a sound, only the absence of one. M5 step 5.1. Simulation thread only.

#include "engine/audio/audio.h"
#include "engine/audio/sound_scene.h"

namespace game {

class GameAudio {
  public:
    void Bind(audio::Engine *engine, audio::SoundScene *sounds) {
        engine_ = engine;
        sounds_ = sounds;
    }
    bool Active() const { return engine_ != nullptr; }
    audio::Engine *Engine() { return engine_; }
    audio::SoundScene *SoundScene() { return sounds_; }

    audio::SoundId LoadSound(const char *path) const { return engine_ != nullptr ? engine_->LoadSound(path) : 0; }
    audio::SoundId Load3DSound(const char *path) const { return engine_ != nullptr ? engine_->Load3DSound(path) : 0; }
    void SoundVolume(audio::SoundId sound, float volume) {
        if (engine_ != nullptr) {
            engine_->SoundVolume(sound, volume);
        }
    }
    // D-181, not a Blitz command: engine audio.h SoundNoFalloff.
    void SoundNoFalloff(audio::SoundId sound) {
        if (engine_ != nullptr) {
            engine_->SoundNoFalloff(sound);
        }
    }
    void LoopSound(audio::SoundId sound) {
        if (engine_ != nullptr) {
            engine_->LoopSound(sound);
        }
    }
    audio::ChannelId PlaySound(audio::SoundId sound) { return engine_ != nullptr ? engine_->PlaySound(sound) : 0; }
    void StopChannel(audio::ChannelId channel) {
        if (engine_ != nullptr) {
            engine_->StopChannel(channel);
        }
    }
    // A14, not a Blitz command: every channel of the run stops (engine audio.h StopAllChannels).
    unsigned StopAllChannels() { return engine_ != nullptr ? engine_->StopAllChannels() : 0; }
    bool ChannelPlaying(audio::ChannelId channel) { return engine_ != nullptr && engine_->ChannelPlaying(channel); }
    void ChannelVolume(audio::ChannelId channel, float volume) {
        if (engine_ != nullptr) {
            engine_->ChannelVolume(channel, volume);
        }
    }
    audio::ChannelId EmitSound(audio::SoundId sound, scene::Scene &scene, scene::EntityId entity) {
        return sounds_ != nullptr ? sounds_->EmitSound(sound, scene, entity) : 0;
    }
    // Not a Blitz command (OB-045, sound_scene.h StopEmitted).
    void StopEntitySounds(scene::Scene &scene, scene::EntityId entity) {
        if (sounds_ != nullptr) {
            sounds_->StopEmitted(scene, entity);
        }
    }
    // Just before Scene::FreeEntity (docs/TODO.md "M5 hook-up").
    void EntityFreed(scene::Scene &scene, scene::EntityId entity) {
        if (sounds_ != nullptr) {
            sounds_->EntityFreed(scene, entity);
        }
    }
    // Where the original calls RenderWorld (game.bb:1283): the positions of the emitted channels and the listener.
    void RenderWorld(scene::Scene &scene) {
        if (sounds_ != nullptr) {
            sounds_->RenderWorld(scene);
        }
    }
    // Once per tick, after the last audio call of the tick.
    void EndTick() {
        if (engine_ != nullptr) {
            engine_->EndTick();
        }
    }
    // The pause screen (game.bb:887-962): every voice pauses while it is up.
    void SetGamePaused(bool paused) {
        if (engine_ != nullptr) {
            engine_->SetGamePaused(paused);
        }
    }

  private:
    audio::Engine *engine_ = nullptr;
    audio::SoundScene *sounds_ = nullptr;
};

} // namespace game
