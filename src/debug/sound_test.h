#pragma once

// DEBUG ONLY (M4 step 4.3): the engine audio test page, opened over the render test from the debug menu (Test views, M6 step
// 6.3, D-153; SetOpen, and the same entry closes it). It lists every sound entry the engine loaded, plays
// them through the same Blitz commands the game will call (PlaySound for a sound loaded with LoadSound, EmitSound for
// one loaded with Load3DSound), circles a 3D emitter around the listener, starts and stops a looping sound, fades a
// music stream with ChannelVolume as game.bb:1030 does, and shows the engine's counters live.
//
// clang-format off
// Buttons while the page is open (the sticks still move and turn the camera, which is the listener, so turning the head
// changes the panning; L and R are modifiers here, they do not move the camera up and down):
//   Up / Down         select the previous / next sound entry         Left / Right   page up / down (8 entries)
//   Cross             play the entry: a 2d entry with PlaySound, a 3d entry with EmitSound at a fixed point 3 units ahead;
//                     up to 8 copies of one entry can play at once
//   Circle            StopChannel on every copy of the entry that is still playing
//   R + Cross         LoopSound(entry), then play it (a loop cannot be undone in Blitz: stop it with Circle)
//   Square            the circling emitter on / off: radiomusic.ogg.3d emitted at a pivot that goes round the camera,
//                     emitted again whenever its channel has ended (game.bb:5169-5175)
//   Triangle          the ring of the circle: near (2 units) / far (12 units)
//   L + Square        music fade: the longest 2d Ogg starts at volume 0 and rises over 100 ticks (game.bb:713, 1030);
//                     pressed again it falls over 30 ticks and stops (game.bb:2937, 2947)
//   R + Left / Right  SoundVolume of the entry down / up by 0.2 (the next plays of it; Blitz does not touch playing channels)
//   R + Down          the game's own pause call (SetGamePaused) on / off
//   Select            a stale handle: ChannelPlaying / StopChannel / ChannelVolume on a channel that has ended, and on 0
//   Start             (not taken by this page)
// clang-format on
//
// While the page is open it takes the pad (SoundTest::Tick removes what it uses from the input), so nothing else of the
// render test fires on the same press.

#include "debug/log_queue.h"
#include "debug/test_input.h"
#include "engine/audio/audio.h"
#include "engine/audio/sound_scene.h"
#include "engine/render/font.h"
#include "engine/scene/scene.h"

#include <cstdint>
#include <memory>

namespace debug {

constexpr unsigned kSoundHudLines = 26;
constexpr unsigned kSoundHudLineBytes = 112;

// What the render thread draws; the simulation thread fills it (carried by render_test's HudState).
struct SoundHud {
    bool open = false;
    unsigned lines = 0;
    char text[kSoundHudLines][kSoundHudLineBytes] = {};
    std::uint8_t colour[kSoundHudLines] = {}; // 0 white, 1 yellow, 2 green, 3 red
};

class SoundTest {
  public:
    // Main thread, before the simulation thread calls Tick. `engine` may be null (audio failed to start): the page then
    // says so. Creates the listener on `camera` (game.bb:478) and two pivots for the emitters. False (logged) on
    // failure.
    bool Init(audio::Engine *engine, scene::Scene &scene, scene::EntityId camera, platform::Log &log);

    // M7 step 7.1 (the debug scenes are freed when debug mode goes off). StopAll: simulation thread, stops every channel the page started
    // (the commands go out with the caller's next end of tick). Shutdown: render thread, after StopAll: forgets the listener's
    // bookkeeping and every handle; the page can be Init-ed again.
    void StopAll();
    void Shutdown();

    // Simulation thread: opens or closes the page (the debug menu's Test views entry).
    void SetOpen(bool open, LogQueue &queue);
    bool Open() const { return open_; }
    // Simulation thread, once per tick, before the tick's camera movement. Runs the page and clears the buttons the page took
    // from `input` (everything but Start while it is open, and the L / R held flags).
    void Tick(TestInput &input, scene::Scene &scene, LogQueue &queue);
    // Simulation thread, once per tick, after the camera has moved: RenderWorld's audio side (emitted channels and the
    // listener follow their entities), then the end of the tick for the audio thread.
    void EndTick(scene::Scene &scene);

    const SoundHud &Hud() const { return hud_; }
    // Render thread. Draws nothing while the page is closed.
    static void Draw(const render::Font *font, const SoundHud &hud);

  private:
    void BuildHud(scene::Scene &scene);
    void Select(int delta);
    void PlaySelected(scene::Scene &scene, bool loop, LogQueue &queue);
    void StopSelected(LogQueue &queue);
    unsigned PlayingCopies(int id) const;
    void StepCircle(scene::Scene &scene, LogQueue &queue);
    void StepMusic(LogQueue &queue);
    void ToggleMusic(LogQueue &queue);
    void StaleProbe(LogQueue &queue);
    void LogSecond(LogQueue &queue);

    audio::Engine *engine_ = nullptr;
    std::unique_ptr<audio::SoundScene> sounds_;
    scene::EntityId camera_ = scene::kNoEntity;
    scene::EntityId fixed_ = scene::kNoEntity;   // the 3d entry's emitter, put 3 units ahead at each press
    scene::EntityId circler_ = scene::kNoEntity; // the pivot that goes round the camera
    bool open_ = false;
    int selected_ = 1;
    // Every channel the page started for an entry (up to kCopies at once), so that Circle can stop all of them.
    static constexpr unsigned kCopies = 8;
    audio::ChannelId copies_[audio::kMaxSounds + 1][kCopies] = {};
    audio::ChannelId stale_ = 0;
    // circling emitter
    bool circling_ = false;
    bool farRing_ = false;
    float angle_ = 0.0f;
    audio::ChannelId circleChannel_ = 0;
    audio::SoundId circleSound_ = 0;
    unsigned circleEmits_ = 0;
    // music fade (game.bb:1030, 2937)
    audio::SoundId musicSound_ = 0;
    audio::ChannelId musicChannel_ = 0;
    int musicMode_ = 0; // 0 idle, 1 rising, 2 falling
    int musicTimer_ = 0;
    // misc
    bool gamePaused_ = false;
    bool pinLogged_ = false;
    std::uint32_t ticks_ = 0;
    audio::EngineStats lastStats_;
    char lastAction_[160] = ""; // the longest line is under 110 bytes (a 63-byte name at most)
    SoundHud hud_;
};

} // namespace debug
