#pragma once

// D-187: what happened on the way back from the system (home screen, system dialog, sleep), written to platform.log.
// Per return, two lines, about 5 s after the resume (or at the next pause): when each step of the return was done, then
// the longest gap of every thread, the longest file access and how often a streamed voice ran dry in those 5 s. Slow
// file accesses (over 100 ms, with thread and file) get a line of their own at any time, and a stall outside a return
// one line. The log is a deferred one: no line waits for the card on a thread that draws, simulates or plays.

#include <atomic>
#include <cstdint>

namespace audio {
class Engine;
}
namespace platform {
class Log;
}

namespace app {

class ReturnReport {
  public:
    static constexpr std::uint64_t kWindowUs = 5000000;
    static constexpr std::uint32_t kStallUs = 500000; // a gap worth a line of its own outside a return
    static constexpr unsigned kSlowLines = 4;         // slow accesses written per window; the rest are counted

    // Before the simulation thread starts. `audio` may be null.
    void Init(platform::Log &log, audio::Engine *audio);

    // --- the simulation thread ---------------------------------------------------------------------------------------
    void Paused(std::uint64_t nowUs, const char *reason); // the first pause of a trip
    void Resumed(std::uint64_t nowUs);                    // the clocks' setters are next
    void ClocksSet(std::uint64_t nowUs);
    void AppTold(std::uint64_t nowUs); // AppFlow::OnResume has run
    void Ticked(std::uint64_t nowUs);
    void ClocksDone(std::uint64_t nowUs, unsigned attempts, bool verified); // the voices go on now
    // Every pass of the loop. `running`: not paused and no resume to handle; only then do the gaps count, so that the
    // time away (or asleep) is not taken for a stall.
    void Loop(std::uint64_t nowUs, bool running);
    void Finish(std::uint64_t nowUs); // the app quits

    // --- the render thread
    // ---------------------------------------------------------------------------------------------
    void Frame(std::uint64_t nowUs); // a frame is about to be drawn
    void NotDrawing() { lastFrameUs_ = 0; }

  private:
    void Close(std::uint64_t nowUs, const char *why);
    void Check(std::uint64_t nowUs);
    void WriteSlow();

    platform::Log *log_ = nullptr;
    audio::Engine *audio_ = nullptr;
    // the simulation thread's
    unsigned returns_ = 0;
    bool open_ = false;
    const char *reason_ = nullptr;
    std::uint64_t pausedUs_ = 0, resumedUs_ = 0, clocksSetUs_ = 0, toldUs_ = 0, tickUs_ = 0, clocksDoneUs_ = 0;
    std::uint64_t awayUs_ = 0;
    unsigned attempts_ = 0;
    bool verified_ = false;
    std::uint64_t lastLoopUs_ = 0, nextCheckUs_ = 0;
    std::uint32_t simGapUs_ = 0;
    std::uint32_t starves_ = 0, silentMs_ = 0; // as of the window's start or the last check
    unsigned slowLines_ = 0, slowSeen_ = 0;
    // shared with the render thread
    std::atomic<std::uint32_t> renderGapUs_{0}, resumes_{0}, resumeAtUs_{0}, firstFrameAfterUs_{0};
    std::atomic<bool> frameWanted_{false};
    std::uint64_t lastFrameUs_ = 0;  // the render thread's
    std::uint32_t frameResumes_ = 0; // ... and `resumes_` at that frame
};

} // namespace app
