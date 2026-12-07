#include "platform/video_player.h"

#include <psp2/avplayer.h>
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/sysmodule.h>

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

namespace platform {
namespace {

constexpr int kFrameBuffers = 5;              // the vitaGL sample: at least 4 with triple buffering
constexpr std::uint32_t kPhycontAlign = 1024 * 1024; // physically contiguous memory blocks are 1 MiB aligned
constexpr std::uint32_t kPlayerPriority = 0xA0;

std::atomic<std::uint32_t> g_heapAllocs{0}, g_frameAllocs{0}, g_frameAllocFailures{0}, g_frameBytes{0},
    g_lastAlignment{0}, g_lastSize{0};

void *AllocHeap(void *, std::uint32_t alignment, std::uint32_t size) {
    g_heapAllocs.fetch_add(1, std::memory_order_relaxed);
    return memalign(alignment, size);
}
void FreeHeap(void *, void *pointer) {
    free(pointer);
}

// The decoded frames: physically contiguous, mapped read / write for the GPU.
void *AllocFrame(void *, std::uint32_t alignment, std::uint32_t size) {
    g_lastAlignment.store(alignment, std::memory_order_relaxed);
    g_lastSize.store(size, std::memory_order_relaxed);
    const std::uint32_t aligned = (size + kPhycontAlign - 1) & ~(kPhycontAlign - 1);
    const SceUID block = sceKernelAllocMemBlock("scp_video_frame", SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, aligned, nullptr);
    if (block < 0) {
        g_frameAllocFailures.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }
    void *base = nullptr;
    if (sceKernelGetMemBlockBase(block, &base) < 0 || base == nullptr) {
        sceKernelFreeMemBlock(block);
        g_frameAllocFailures.fetch_add(1, std::memory_order_relaxed);
        return nullptr;
    }
    sceGxmMapMemory(base, aligned, SCE_GXM_MEMORY_ATTRIB_RW);
    g_frameAllocs.fetch_add(1, std::memory_order_relaxed);
    g_frameBytes.fetch_add(aligned, std::memory_order_relaxed);
    return base;
}
void FreeFrame(void *, void *address) {
    const SceUID block = sceKernelFindMemBlockByAddr(address, 0);
    sceGxmUnmapMemory(address);
    if (block >= 0) {
        sceKernelFreeMemBlock(block);
    }
}

// sceAvPlayerInit returns a HANDLE that is a pointer into user memory (0x81xxxxxx on the console: a "negative" int, the first test of
// this step took it for an error and the video never started, owner's boot.log 2026-12-07). The AvPlayer's own error codes are
// 0x806Axxxx (SCE_AVPLAYER_ERROR_*). So: 0 and the 0x806A0000..0x806AFFFF range are failures, everything else is a handle. (The
// functions that take the handle return 0 / a negative error code, or SCE_TRUE / SCE_FALSE: those results are tested as the header says.)
bool HandleIsValid(int handle) {
    const std::uint32_t value = static_cast<std::uint32_t>(handle);
    return value != 0 && (value >> 16) != 0x806A;
}

} // namespace

VideoPlayer::~VideoPlayer() {
    Close();
}

bool VideoPlayer::Open(const char *path, Log &log) {
    Close();
    g_heapAllocs = 0;
    g_frameAllocs = 0;
    g_frameAllocFailures = 0;
    g_frameBytes = 0;
    const int module = sceSysmoduleLoadModule(SCE_SYSMODULE_AVPLAYER);
    if (module < 0) {
        log.Write("VIDEO: FAIL sceSysmoduleLoadModule(AVPLAYER) returned 0x%08X\n", static_cast<unsigned>(module));
        log.Flush();
        return false;
    }
    moduleLoaded_ = true;

    SceAvPlayerInitData init;
    std::memset(&init, 0, sizeof init);
    init.memoryReplacement.allocate = AllocHeap;
    init.memoryReplacement.deallocate = FreeHeap;
    init.memoryReplacement.allocateTexture = AllocFrame;
    init.memoryReplacement.deallocateTexture = FreeFrame;
    init.basePriority = kPlayerPriority;
    init.numOutputVideoFrameBuffers = kFrameBuffers;
    init.autoStart = SCE_TRUE;
    const int handle = sceAvPlayerInit(&init);
    if (!HandleIsValid(handle)) {
        log.Write("VIDEO: FAIL sceAvPlayerInit returned 0x%08X (0 or an AvPlayer error code)\n", static_cast<unsigned>(handle));
        log.Flush();
        return false;
    }
    handle_ = handle;
    open_ = true;
    log.Write("VIDEO: sceAvPlayerInit gave handle 0x%08X\n", static_cast<unsigned>(handle));
    const int added = sceAvPlayerAddSource(handle_, path);
    if (added < 0) {
        log.Write("VIDEO: FAIL sceAvPlayerAddSource(%s) returned 0x%08X\n", path, static_cast<unsigned>(added));
        log.Flush();
        Close();
        return false;
    }
    log.Write("VIDEO: player open, source %s, %d frame buffers (hardware decoder through sceAvPlayer)\n", path, kFrameBuffers);
    log.Flush();
    return true;
}

bool VideoPlayer::PollVideo(VideoFrame &frame) {
    if (!open_) {
        return false;
    }
    SceAvPlayerFrameInfo info;
    std::memset(&info, 0, sizeof info);
    if (!sceAvPlayerGetVideoData(handle_, &info) || info.pData == nullptr) {
        return false;
    }
    frame.data = info.pData;
    frame.width = info.details.video.width;
    frame.height = info.details.video.height;
    frame.timeMs = info.timeStamp;
    return true;
}

bool VideoPlayer::PollAudio(AudioBlock &block) {
    if (!open_) {
        return false;
    }
    SceAvPlayerFrameInfo info;
    std::memset(&info, 0, sizeof info);
    if (!sceAvPlayerGetAudioData(handle_, &info) || info.pData == nullptr) {
        return false;
    }
    const std::uint32_t channels = info.details.audio.channelCount;
    if (channels == 0 || info.details.audio.size < channels * sizeof(std::int16_t)) {
        return false;
    }
    block.samples = reinterpret_cast<const std::int16_t *>(info.pData);
    block.channels = channels;
    block.rate = info.details.audio.sampleRate;
    block.frames = info.details.audio.size / (channels * static_cast<std::uint32_t>(sizeof(std::int16_t)));
    return true;
}

bool VideoPlayer::Active() const {
    return open_ && sceAvPlayerIsActive(handle_);
}

std::uint64_t VideoPlayer::CurrentTimeMs() const {
    return open_ ? static_cast<std::uint64_t>(sceAvPlayerCurrentTime(handle_)) : 0;
}

void VideoPlayer::Pause() {
    if (open_) {
        sceAvPlayerPause(handle_);
    }
}

void VideoPlayer::Resume() {
    if (open_) {
        sceAvPlayerResume(handle_);
    }
}

void VideoPlayer::Close() {
    if (open_) {
        sceAvPlayerStop(handle_);
        sceAvPlayerClose(handle_);
        open_ = false;
        handle_ = 0;
    }
    if (moduleLoaded_) {
        // The module stays loaded: unloading it saves little and the vitaGL sample never does.
        moduleLoaded_ = false;
    }
}

VideoPlayer::MemoryStats VideoPlayer::Memory() const {
    MemoryStats stats;
    stats.heapAllocs = g_heapAllocs.load(std::memory_order_relaxed);
    stats.frameAllocs = g_frameAllocs.load(std::memory_order_relaxed);
    stats.frameAllocFailures = g_frameAllocFailures.load(std::memory_order_relaxed);
    stats.frameBytes = g_frameBytes.load(std::memory_order_relaxed);
    stats.lastFrameAlignment = g_lastAlignment.load(std::memory_order_relaxed);
    stats.lastFrameSize = g_lastSize.load(std::memory_order_relaxed);
    return stats;
}

} // namespace platform
