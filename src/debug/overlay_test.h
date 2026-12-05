#pragma once

// DEBUG ONLY (M3 step 3.5): the 2D layer test page over the floor scene of render_test.h. The debug menu opens and closes it
// (Test views, M6 step 6.3, D-153; SetOpen). It
// shows what the game's 2D code will draw, with the original's own numbers (each line names its game.bb source): the
// "PAUSED" and "YOU DIED" screens in Pretext, "Press ESC ..." and "Can't pause on this floor" in the HUD font, the
// Vita prompts in the active language, an intro image, scpdone.jpg with the prompt, the loading screen, fades and
// flashes, the feedback blur presets and display gamma. The game logic is not here: only the presets a tester steps
// through.
//
// Controls while the page is open (the sticks still move the camera; the scene's own presets are off):
//   Cross     next blur preset: off, 0.4, 0.7, 0.93, 0.97, 1.00 (UpdateBlur, once per tick)
//   Circle    next display gamma: 1.0, 0.8, 1.25, 1.5
//   Triangle  next picture: none, intro1, scpdone + prompt, loading screen
//   Square    next text screen: none, PAUSED, YOU DIED, Can't pause
//   Up        fade to black and back (2 s)       Down   white flash (1 s)
//   Left / Right  language of the prompts and of the pictures: English / Russian
//   (closed from the debug menu)
//
// The simulation thread owns OverlayTest::Tick and the state; the render thread draws a copy (OverlayState, carried
// by render_test's HudState). Nothing is allocated while a frame is drawn.

#include "core/string_table.h"
#include "debug/log_queue.h"
#include "engine/render/font.h"
#include "engine/render/resource_set.h"
#include "engine/render/texture.h"
#include "platform/log.h"
#include "platform/system_settings.h"

#include <cstdint>

namespace debug {

constexpr unsigned kBlurPresetCount = 6;
constexpr unsigned kGammaPresetCount = 4;
constexpr unsigned kPictureCount = 4;
constexpr unsigned kTextScreenCount = 4;
extern const float kBlurPresets[kBlurPresetCount];
extern const float kGammaPresets[kGammaPresetCount];

struct OverlayState {
    bool open = false;
    std::uint8_t blur = 0;    // index into kBlurPresets
    std::uint8_t gamma = 0;   // index into kGammaPresets
    std::uint8_t picture = 0; // 0 none, 1 intro1, 2 scpdone + prompt, 3 loading screen
    std::uint8_t text = 0;    // 0 none, 1 PAUSED, 2 YOU DIED, 3 Can't pause
    bool russian = false;
    std::uint16_t pauseTimer = 100; // game.bb:924-933: 100..200 and back, one step per tick
    float fadeAlpha = 0.0f;
    std::uint8_t fadeLevel = 0; // 255 white flash, 0 black fade
};

class OverlayTest {
  public:
    // Render thread, at load: the fonts, the two language versions of the pictures, the string tables. False (logged)
    // if something is missing.
    bool Init(const render::ResourceSet &resources, platform::EnterButton enterButton, platform::Log &log);
    // Frees the Russian pictures (needs the GL context).
    void Shutdown();

    // Simulation thread, once per tick: `pressed` are TestButton bits. Returns true if the page took the input.
    // `blurPower` is set when UpdateBlur must be called this tick.
    bool Tick(std::uint32_t pressed, LogQueue &queue, bool &callUpdateBlur, float &blurPower);
    // Opens or closes the page (the debug menu). Everything goes back to the defaults (gamma 1.0, blur off) either way. Returns
    // true if the blur was on and the caller must call UpdateBlur(0) once, so that the history is no longer drawn.
    bool SetOpen(bool open, LogQueue &queue);
    const OverlayState &State() const { return state_; }

    // Render thread: draws the page for `state` (display bound, 2D states set by the caller). Log lines are the
    // simulation thread's business.
    void Draw(const OverlayState &state) const;

  private:
    const render::Texture *Picture(unsigned which, bool russian) const;
    const char *Text(const char *key, bool russian) const;

    OverlayState state_;
    unsigned fadeTicks_ = 0, fadeKind_ = 0;
    bool pauseBool_ = false; // game.bb PauseBool

    const render::Font *hud_ = nullptr;
    const render::Font *pretext_ = nullptr;
    const render::Texture *en_[3] = {}; // intro1, scpdone, scp (English: the loaded set)
    render::Texture ru_[3];             // the same, Russian (loaded on their own)
    bool ruLoaded_ = false;
    core::StringTable strings_[2]; // 0 English, 1 Russian
};

} // namespace debug
