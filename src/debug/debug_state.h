#pragma once

// The debug mode of the shipped game (M6 step 6.3, D-146, D-153). Every developer tool of M3 to M5 stays in the game, hidden: a
// normal player sees nothing, no debug text is drawn, nothing extra is logged and no tool is reachable. Four buttons held
// together (debug/debug_combo.h) turn debug mode on and open the DEBUG MENU (src/app/screens/debug_*.cpp); two buttons held
// together turn it off and put everything back. The state is NOT saved: every launch starts hidden.
//
// Two small things live here, both plain C++ (no Vita header, no GL):
//   DebugState  what is on: the mode itself, the five overlays, and what the app tells the tools about the screen.
//   Tools       what the menu may ask for. The host (debug/render_test.cpp) implements it; the screens of the menu call it from
//               the simulation thread, between ticks, as every other tool does. Nothing here is thread safe on purpose.
//
// The menu reaches both through app::Services::DebugApi() (src/app/services.h).

#include <cstdint>

namespace debug {

// What the overlays show (each is a toggle in the menu; all start off). The corner marker is not one of them: it is on
// whenever debug mode is.
struct DebugOverlays {
    bool hudLines = false; // the run's lines (seed, floor, position, enemies, the event to force); in the test scene its text
    bool stats = false;    // frame and tick: fps, frame ms (avg, max), tick ms (avg, max), draws, triangles, floors
    bool counters = false; // collision picks per second, audio voices and the command ring
    bool input = false;    // the pad: raw sticks, dead-zoned values, the buttons held
    bool perf = false;     // CDRAM and RAM free, the profile, MSAA, vsync, GPU time (not available through vitaGL)
};

struct DebugState {
    bool enabled = false; // debug mode (the marker, the overlays, the tools)
    bool menuOpen = false;
    bool inWorld = false; // the world (a run or the test scene) is what the display shows: set by the app flow each tick
    DebugOverlays overlays;
};

// The views of the render test scene (M3 / M4): one at a time, plus the plain free camera.
enum class TestView : std::uint8_t { Free, SignView, Walk, Animation, Page2D, SoundPage };
constexpr int kTestViewCount = 6;

// The debug texture LOD bias toggle (post-port batch 2, D-173 item 4, owner request 2026-12-14): the bias of the textures that carry it cycles
// through these states, in steps of 1/8 mip level (render::kLodBiasStepsPerLevel); the release value is the third (render::kReleaseLodBiasSteps).
// The toggle is not saved and every launch starts at the release value.
constexpr int kLodBiasModeCount = 4;
constexpr int kLodBiasModeSteps[kLodBiasModeCount] = {0, -2, -4, -6};
constexpr const char *kLodBiasModeName[kLodBiasModeCount] = {"0", "-0.25", "-0.5", "-0.75"};
constexpr int kLodBiasDefaultMode = 2;

class Tools {
  public:
    virtual ~Tools() = default;

    // --- where the game is
    virtual void FreezeRun(bool frozen) = 0; // the app flow: while the menu is open the run waits and its voices pause
    virtual bool RunLive() const = 0;        // a run is built and not idle: the run tools work
    virtual bool TestMode() const = 0;       // the render test scene is up instead of the run
    virtual void EnterTestMode() = 0;        // the run waits (its voices pause); the test scene takes the pad
    virtual void LeaveTestMode() = 0;        // back to the run (the view in use is left first)
    virtual TestView View() const = 0;       // test mode only
    virtual void SetView(TestView view) = 0; // test mode only: leaves the current view, enters this one

    virtual void DisableDebug() = 0; // debug mode off: overlays off, noclip and the test scene left, the menu closed (the app flow
                                     // closes its stacks)

    // --- noclip: a free-flying camera in the real run, no collision, no gravity; leaving puts the player back where it began
    virtual bool Noclip() const = 0;
    virtual void SetNoclip(bool on) = 0;

    // --- the run: floors, restart, seed, section
    virtual int PlayerFloor() const = 0;
    virtual int FloorCount() const = 0; // the highest floor number the jump accepts
    virtual void JumpToFloor(int floor) = 0;
    virtual void Restart() = 0; // a new run of the chosen section and seed
    virtual int SeedCount() const = 0;
    virtual const char *SeedName(int index) const = 0;
    virtual int Seed() const = 0;
    virtual void SetSeed(int index) = 0;
    virtual int SectionCount() const = 0;
    virtual const char *SectionLabel(int index) const = 0;
    virtual int Section() const = 0;
    virtual void SetSection(int index) = 0;

    // --- enemies
    virtual int EnemyPresetCount() const = 0;
    virtual const char *EnemyPresetName(int index) const = 0;
    virtual int EnemyPreset() const = 0;
    virtual void SetEnemyPreset(int index) = 0;
    virtual void SpawnEnemy() = 0; // 2.5 units in front of the player (or remove every enemy: the last preset)
    virtual void KillPlayer() = 0;

    // --- events (steps 5.3 and 5.4)
    virtual int EventCount() const = 0; // the 38 small floor events
    virtual const char *EventName(int index) const = 0;
    virtual int Event() const = 0;
    virtual void SetEvent(int index) = 0;
    virtual void ForceEvent() = 0;
    virtual int SetPieceCount() const = 0; // the 11 set-piece presets
    virtual const char *SetPieceName(int index) const = 0;
    virtual int SetPiece() const = 0;
    virtual void SetSetPiece(int index) = 0;
    virtual void ForceSetPiece() = 0;
    virtual void JumpToEnding(int which) = 0; // 1: the first area's (floor 127), 2: the second area's (floor 163)
    virtual void AdvanceEvent() = 0;          // the next milestone of the running event
    virtual void PlayIntro() = 0;             // the "SCP done" screen and the intro
    virtual bool PicturesRussian() const = 0; // the language of the intro's and the credits' pictures
    virtual void SetPicturesRussian(bool russian) = 0;
    virtual void SkipSequence() = 0; // skip the intro, the white-out or the credits that runs

    // --- texture LOD bias (D-173): the debug toggle of the treated textures' bias; the mode is an index into kLodBiasModeSteps / kLodBiasModeName
    virtual int LodBiasMode() const = 0;
    virtual void SetLodBiasMode(int mode) = 0; // sets it on every treated texture (render thread job), logs one line, shows a note
};

// What the app flow hands to the screens of the debug menu.
struct DebugAccess {
    DebugState &state;
    Tools &tools;
};

} // namespace debug
