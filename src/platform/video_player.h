#pragma once

// The system's AV player (sceAvPlayer, psp2/avplayer.h) for the boot's intro video (M6 step 6.6, D-154, D-109 direct Vita APIs).
// The decoding is done by the console's own hardware media block through the system player: the H.264 video goes through the
// hardware AVC decoder and the AAC audio through the system's audio decoder. There is no software decoder anywhere in the game
// (hard rule 6, D-015). This wrapper owns the player handle and the memory the player decodes into, and offers two polls:
//
//   PollVideo   the render thread (main), once per frame: the newest decoded frame, if there is a new one. The memory of a frame
//               stays valid until the player has decoded several newer frames (numOutputVideoFrameBuffers, 5): draw a frame within
//               the next frame or two after you get it, then forget the pointer.
//   PollAudio   the feeder thread (app/boot_sequence.cpp), about every 5 ms: the next block of decoded PCM, if there is one. The
//               block's memory is valid until the next PollAudio call.
//
// The two polls are called from two threads, as the vitaGL video sample does (third_party/vitaGL/samples/video_playback/main.c);
// everything else (Open, Pause, Resume, Close) from the main thread only. The audio is NOT played here (no second audio output,
// D-015): the feeder pushes it into the engine's audio (engine/audio/audio.h, Engine::VideoAudioPush).
//
// MEMORY. The player asks for two kinds (psp2/avplayer.h SceAvPlayerMemReplacement): ordinary heap memory (memalign) and the
// memory of the decoded frames, which the hardware decoder writes and the GPU reads: a physically contiguous block (1 MiB
// aligned) mapped for the GPU, exactly as in the vitaGL sample. vitaGL must therefore leave physically contiguous memory unused
// while the player runs (engine/render/boot_renderer.cpp: no vitaGL PHYCONT pool until the video is closed).
//
// <psp2/...> headers are included in video_player.cpp only (layering rule 8).

#include "platform/log.h"

#include <cstdint>

namespace platform {

struct VideoFrame {
    const std::uint8_t *data = nullptr; // two planes, no padding: Y (width x height bytes), then interleaved chroma (V first,
                                        // the GXM format YVU420P2, as sceAvPlayer delivers it)
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint64_t timeMs = 0; // presentation time of the frame
};

struct AudioBlock {
    const std::int16_t *samples = nullptr; // interleaved 16-bit PCM
    std::uint32_t frames = 0;              // samples per channel
    std::uint32_t channels = 0;
    std::uint32_t rate = 0; // Hz
};

class VideoPlayer {
  public:
    VideoPlayer() = default;
    ~VideoPlayer();
    VideoPlayer(const VideoPlayer &) = delete;
    VideoPlayer &operator=(const VideoPlayer &) = delete;

    // Loads the system's player module, creates the player and starts playing `path` (autoStart: the clock of the video runs from
    // this call; the first frame arrives some tens of milliseconds later). False, with the reason logged, if anything fails; the
    // object is closed then. Main thread.
    bool Open(const char *path, Log &log);
    bool IsOpen() const { return open_; }

    // Render thread. True and `frame` filled if a frame newer than the last one is ready.
    bool PollVideo(VideoFrame &frame);
    // Feeder thread. True and `block` filled if decoded audio is ready.
    bool PollAudio(AudioBlock &block);

    // True while the player is playing (sceAvPlayerIsActive): false before the first frame arrives AND after the end; the caller
    // combines it with "a frame has arrived" to tell the two apart (the vitaGL sample does).
    bool Active() const;
    // The player's own playback time in ms (sceAvPlayerCurrentTime), for the log: 0 when not open.
    std::uint64_t CurrentTimeMs() const;
    void Pause();
    void Resume();
    // Stops and closes the player and frees its memory. The caller must have finished every GPU job that reads a frame (glFinish)
    // and must not poll any more. Main thread. Safe to call twice.
    void Close();

    // What the player asked for since Open (the memory callbacks run on the player's own threads, so they only count; the
    // main thread logs the numbers).
    struct MemoryStats {
        std::uint32_t heapAllocs = 0, frameAllocs = 0, frameAllocFailures = 0;
        std::uint32_t frameBytes = 0; // total of the aligned frame blocks
        std::uint32_t lastFrameAlignment = 0, lastFrameSize = 0;
    };
    MemoryStats Memory() const;

  private:
    int handle_ = 0; // sceAvPlayerInit's result: a POINTER-valued handle, not a small non-negative number (see video_player.cpp)
    bool open_ = false;
    bool moduleLoaded_ = false;
};

} // namespace platform
