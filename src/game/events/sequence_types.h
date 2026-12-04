#pragma once

// The two small types of the sequences of M5 step 5.4 (docs/ARCHITECTURE.md "Sequences"): what a pass of a blocking
// loop tells the run about its clock, and how a pass can publish a frame.

namespace game {

// What the pass did that takes time in the original: the `Delay`s it called (milliseconds, summed) and the `Flip`s
// (each waits for the next vertical blank, about 16.7 ms, before the pass's Delay starts). Filled by the host of the
// pass; the run charges it to its clock.
struct PassTiming {
    int delayMs = 0;
    int flips = 0;
};

// RenderWorld of a pass that shows the world: the run publishes the frame (game::Run::Impl::PublishFrame) when the host
// of the pass calls this. A pass with no publisher (the white-out of the first ending) leaves the last frame on the
// screen, as the original does.
struct FramePublisher {
    void (*publish)(void *user) = nullptr;
    void *user = nullptr;
};

} // namespace game
