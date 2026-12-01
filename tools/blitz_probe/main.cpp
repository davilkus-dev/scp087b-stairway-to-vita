#include "run_vectors.h"

#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>

#include <algorithm>
#include <cstdint>

namespace {

constexpr char kLogDirectory[] = "ux0:data/" BLITZ_PROBE_TITLEID;
constexpr char kLogPath[] = "ux0:data/" BLITZ_PROBE_TITLEID "/blitz-self-test.log";
constexpr unsigned kWidth = 960;
constexpr unsigned kHeight = 544;
constexpr SceSize kCdramAlignment = 256 * 1024;
constexpr SceSize kFramebufferBytes = kWidth * kHeight * sizeof(std::uint32_t);
constexpr SceSize kBlockBytes = (kFramebufferBytes + kCdramAlignment - 1) & ~(kCdramAlignment - 1);

// CPU-filled display buffer, using the same Vita display path as platform_probe.
int ShowResult(bool passed) {
    const SceUID block =
        sceKernelAllocMemBlock("blitz_probe_fb", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, kBlockBytes, nullptr);
    if (block < 0) {
        return block;
    }
    void *base = nullptr;
    const int allocated = sceKernelGetMemBlockBase(block, &base);
    if (allocated < 0 || base == nullptr) {
        sceKernelFreeMemBlock(block);
        return allocated < 0 ? allocated : -1;
    }
    auto *pixels = static_cast<std::uint32_t *>(base);
    std::fill_n(pixels, kWidth * kHeight, passed ? 0xff459224u : 0xff2828c8u);

    SceDisplayFrameBuf frame{};
    frame.size = sizeof(frame);
    frame.base = pixels;
    frame.pitch = kWidth;
    frame.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    frame.width = kWidth;
    frame.height = kHeight;
    const int submitted = sceDisplaySetFrameBuf(&frame, SCE_DISPLAY_SETBUF_NEXTFRAME);
    if (submitted < 0) {
        sceKernelFreeMemBlock(block);
        return submitted;
    }
    return sceDisplayWaitSetFrameBuf();
}

} // namespace

int main() {
    sceIoMkdir(kLogDirectory, 0777);
    std::FILE *log = std::fopen(kLogPath, "w");
    bool passed = false;
    if (log != nullptr) {
        passed = RunBlitzVectors(log);
        const bool writeError = std::ferror(log) != 0;
        if (std::fclose(log) != 0 || writeError) {
            passed = false;
        }
    }

    const int display = ShowResult(passed);
    if (display < 0) {
        if (std::FILE *diagnostics = std::fopen(kLogPath, "a")) {
            std::fprintf(diagnostics, "FAIL display error %d\n", display);
            std::fclose(diagnostics);
        }
        return 1;
    }

    for (;;) {
        SceCtrlData pad{};
        if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0 && (pad.buttons & SCE_CTRL_START)) {
            return passed ? 0 : 1;
        }
        sceKernelDelayThread(50000);
    }
}
