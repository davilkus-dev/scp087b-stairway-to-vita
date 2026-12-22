#pragma once

// The boot sequence (M6 step 6.6, D-154; TODO "Boot sequence", plan 14 and 15): what the player sees from the first game frame to the
// main menu, while everything the game needs is loaded in the background.
//
//   1. the first frame        the boot logo, drawn by main.cpp as soon as vitaGL and the 2D programs are up (boot_screens::PresentLogo);
//                             the system's boot image (sce_sys/pic0.png) is the same picture
//   2. prerequisite checks    app/boot_checks.h, with a system dialog and a clean exit on failure (main.cpp)
//   3. splash 1               the Davilkus Games intro VIDEO, decoded by the console's hardware through sceAvPlayer
//                             (platform/video_player.h), shown by the engine renderer (video_surface.h); its sound goes through the
//                             engine's own mixer (audio::Engine::VideoAudioPush), following the Master and Effects volumes
//   4. splash 2               the credits card: the SCP emblem and "SCP-087-B by Regalis / Extended Edition by JackFastGame /
//                             SCP Foundation, CC BY-SA 3.0" (EN / RU), faded in and out over about 2 s
//   5. the loading screen     the original's scp.jpg with its label and a progress bar, ONLY if the loading outlasts the splashes
//   6. the main menu          (the app flow, app_flow.h)
//
// Either splash can be skipped at any time with the system's enter button, also on the very first launch. Both splashes fade in and out.
//
// HOW THE FRAMES KEEP COMING WHILE THE PACKS LOAD. Since M7 step 7.4 (D-156) the files are read by a loader thread on core 1
// (engine/assets/pack_loader.h); the main thread, which owns vitaGL, only makes the GPU objects of what the loader staged, a few
// milliseconds at a time, and main.cpp's load hook calls Frame() between the slices (the read pump of M6 step 6.6 is gone). Frame() polls
// the pad and the video, advances the timeline and presents one frame. The longest time between two presented frames is measured and
// logged (BOOT: lines); "to be measured on the Vita" is the honest status of the goals.
//
// SUSPEND / RESUME. Frame() waits while the system has the app paused (the hook), pauses the player and the video's sound, and carries on
// from the same point on resume: the timeline counts only the time the app runs.
//
// Threads: main thread (vitaGL, the loaders, Frame) plus one small FEEDER thread (core 1, idle during the boot) that moves the decoded audio
// from the player to the mixer every few milliseconds, so that a loader that holds the main thread for longer than a frame does not
// starve the sound. No Vita header is used here (layering rule 8): the pad and the system state come through BootHooks.

#include "core/string_table.h"
#include "engine/audio/audio.h"
#include "platform/log.h"
#include "platform/thread.h"
#include "platform/video_player.h"

#include <atomic>
#include <cstdint>

namespace app {

struct BootHooks {
    bool (*enterPressed)(void *user) = nullptr;   // true once per press of the enter button (an edge): skips the splash on screen
    bool (*appPaused)(void *user) = nullptr;      // the system has the app paused (PS button, sleep): the sequence waits
    bool (*quitRequested)(void *user) = nullptr;  // the system asks the app to quit
    void (*quit)(void *user) = nullptr;           // saves, flushes and ends the process; does not return
    void *user = nullptr;
};

class BootSequence {
  public:
    BootSequence(platform::Log &log, audio::Engine *audio, const BootHooks &hooks);
    ~BootSequence();
    BootSequence(const BootSequence &) = delete;
    BootSequence &operator=(const BootSequence &) = delete;

    // Main thread, after boot_screens::Init and loading_screen::Init: loads the credits card's texts, opens the video and its sound and
    // starts the clock. `russian` is the language of the card. If the video cannot start (a line says why) splash 1 is skipped. Always
    // true: the sequence has no failure that stops the boot.
    bool Start(bool russian);

    // Main thread. One step: asks the hooks (quit, pause, enter), advances the timeline by the time that really passed and presents a
    // frame (every call presents: the swap waits for the vertical blank, which paces the caller). Called by the load hook of main.cpp while
    // loading and by Finish().
    void Frame();

    // What the caller is about to do, or has just done, between two frames: named in the line of a long gap (OPEN_ITEMS A10). A
    // literal: the pointer is kept.
    void Note(const char *work) { note_ = work; }

    // The loaders tell how far they are, 0..1 of everything that has to load (shown as the loading screen's bar).
    void SetProgress(float fraction);
    // The loading is complete. From now on the sequence only has to run its timeline out.
    void LoadingDone();
    // Presents frames until both splashes are over (played or skipped) and the loading is done, then releases the video. Call after LoadingDone().
    void Finish();
    bool Done() const { return phase_ == Phase::Done; }

    // What the sequence measured, for the log of main.cpp.
    std::uint32_t FramesPresented() const { return framesPresented_; }
    std::uint32_t LongestGapMs() const { return static_cast<std::uint32_t>(maxGapUs_ / 1000); }
    // How long the loading screen was up: the time the menu set needed after both splashes were over (M7 step 7.4's "menu under 3 s").
    std::uint32_t LoadingScreenMs() const { return static_cast<std::uint32_t>(loadingScreenUs_ / 1000); }

  private:
    enum class Phase : std::uint8_t { Video, Card, Loading, Done };

    void Step();
    void HandlePause();
    void PollVideo();
    void PresentCurrent();
    void EnterPhase(Phase next, const char *why);
    void ReleaseVideo();
    void SampleMemory(std::uint64_t now);
    void LogSummary();
    static void FeederEntry(void *self);
    void FeederMain();
    const char *PhaseName() const;

    platform::Log &log_;
    audio::Engine *audio_;
    BootHooks hooks_;
    bool russian_ = false;
    core::StringTable strings_[2];
    bool stringsReady_ = false;

    Phase phase_ = Phase::Video;
    bool started_ = false;
    bool loadingDone_ = false;
    float progress_ = 0.0f;
    bool skip_ = false; // the enter button was pressed during this step

    // the clock of the sequence: only the time the app runs
    std::uint64_t lastStepUs_ = 0, lastPresentUs_ = 0;
    std::uint64_t phaseUs_ = 0;  // time in the current phase
    std::uint64_t startedUs_ = 0; // ProcessMicros() at Start, for the log
    // splash 1
    platform::VideoPlayer player_;
    bool videoOpen_ = false;
    bool videoFirstFrame_ = false;
    bool videoEnding_ = false;
    std::uint64_t videoUs_ = 0;  // time since the first frame
    std::uint64_t endingUs_ = 0; // time since the video finished
    std::uint32_t videoFrames_ = 0; // DISTINCT frames drawn (not frames polled)
    // The video's own presenter (M6 step 6.6 follow-up, D-154 item 15): one frame is taken from the player per step and held until its
    // decoder timestamp is due on the sequence's own clock (time since the first frame); then it is drawn, for as long as the next one is not due.
    bool pendingValid_ = false;
    platform::VideoFrame pending_;
    std::uint64_t firstTimestampMs_ = 0, lastTimestampMs_ = 0, lastShownUs_ = 0;
    std::uint32_t videoPolled_ = 0, videoPresents_ = 0, videoShownLogged_ = 0;
    std::uint64_t intervalSumUs_ = 0, intervalMaxUs_ = 0, stampSumMs_ = 0, stampMaxMs_ = 0, lateMaxMs_ = 0;
    bool audioStreamOn_ = false;
    platform::Thread feeder_;
    std::atomic<bool> feederStop_{false};
    std::atomic<std::uint32_t> audioBlocks_{0}, audioFormatErrors_{0}, audioFramesPulled_{0}, audioStalls_{0};
    // splash 2
    bool cardSkipping_ = false;
    std::uint64_t cardSkipUs_ = 0;
    // measurements
    std::uint32_t framesPresented_ = 0;
    std::uint64_t maxGapUs_ = 0;
    unsigned gapLogs_ = 0;
    const char *note_ = "the menu set's load"; // Note()
    std::uint64_t stepEndUs_ = 0;              // when the last step returned
    std::uint64_t nextMemoryUs_ = 0;
    bool memoryValid_ = false;
    std::uint32_t minUser_ = ~0u, minCdram_ = ~0u, minPhycont_ = ~0u;
    std::uint64_t loadingScreenUs_ = 0;
};

} // namespace app
