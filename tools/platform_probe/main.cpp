#include "probe.h"

#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/sysmem.h>

#include <algorithm>
#include <cstdint>

namespace {

constexpr int kWidth = 960;
constexpr int kHeight = 544;
constexpr int kMargin = 32;
constexpr SceSize kMemoryAlignment = 256 * 1024;
constexpr SceSize kFramebufferBytes = kWidth * kHeight * sizeof(std::uint32_t);
constexpr SceSize kBlockBytes = (kFramebufferBytes + kMemoryAlignment - 1) & ~(kMemoryAlignment - 1);

constexpr std::uint32_t kBackground = 0xff13100e;
constexpr std::uint32_t kIdle = 0xff504838;
constexpr std::uint32_t kRunning = 0xff14bfe9;
constexpr std::uint32_t kPassed = 0xff45ae25;
constexpr std::uint32_t kFailed = 0xff3434d9;

class Screen {
public:
    bool Init(std::FILE *log) {
        const SceUID block = sceKernelAllocMemBlock("platform_probe_fb", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
                                                  kBlockBytes, nullptr);
        void *base = nullptr;
        const int result = block < 0 ? block : sceKernelGetMemBlockBase(block, &base);
        if (result < 0 || base == nullptr) {
            std::fprintf(log, "Display: could not allocate the framebuffer (%d).\n", result);
            return false;
        }
        pixels_ = static_cast<std::uint32_t *>(base);
        Show(kIdle, kIdle);

        SceDisplayFrameBuf frame{};
        frame.size = sizeof(frame);
        frame.base = base;
        frame.pitch = kWidth;
        frame.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
        frame.width = kWidth;
        frame.height = kHeight;
        const int displayResult = sceDisplaySetFrameBuf(&frame, SCE_DISPLAY_SETBUF_NEXTFRAME);
        if (displayResult < 0) {
            std::fprintf(log, "Display: sceDisplaySetFrameBuf returned %d.\n", displayResult);
            return false;
        }
        return true;
    }

    void Show(std::uint32_t clockColor, std::uint32_t audioColor) const {
        constexpr int kHalfWidth = kWidth / 2;
        std::fill_n(pixels_, kWidth * kHeight, kBackground);
        for (int y = kMargin; y < kHeight - kMargin; ++y) {
            auto *row = pixels_ + y * kWidth;
            std::fill_n(row + kMargin, kHalfWidth - 2 * kMargin, clockColor);
            std::fill_n(row + kHalfWidth + kMargin, kHalfWidth - 2 * kMargin, audioColor);
        }
    }

private:
    std::uint32_t *pixels_ = nullptr;
};

} // namespace

int main() {
    sceIoMkdir("ux0:data/DAVG00090", 0777);
    std::FILE *log = std::fopen("ux0:data/DAVG00090/platform.log", "w");
    if (log == nullptr) {
        return 1;
    }

    std::fputs("Platform Probe. Cross: clocks. Square: audio. Start: exit.\n", log);
    platform_probe::LogClockBaseline(log);
    std::fflush(log);

    Screen screen;
    if (!screen.Init(log)) {
        std::fclose(log);
        return 1;
    }
    std::uint32_t clockColor = kIdle;
    std::uint32_t audioColor = kIdle;
    bool restoreFailed = false;
    unsigned previous = 0;
    for (;;) {
        sceDisplayWaitVblankStart();
        SceCtrlData controller{};
        if (sceCtrlPeekBufferPositive(0, &controller, 1) <= 0) {
            continue;
        }
        const unsigned pressed = controller.buttons & ~previous;
        previous = controller.buttons;
        if (pressed & SCE_CTRL_START) {
            break;
        }
        if ((pressed & SCE_CTRL_CROSS) && !restoreFailed) {
            screen.Show(kRunning, audioColor);
            const auto result = platform_probe::TestClocks(log);
            restoreFailed = result == platform_probe::ClockResult::RestoreFailed;
            clockColor = result == platform_probe::ClockResult::Passed ? kPassed : kFailed;
            screen.Show(clockColor, audioColor);
            std::fflush(log);
        }
        if ((pressed & SCE_CTRL_SQUARE) && !restoreFailed) {
            screen.Show(clockColor, kRunning);
            audioColor = platform_probe::TestAudio(log) ? kPassed : kFailed;
            screen.Show(clockColor, audioColor);
            std::fflush(log);
        }
    }

    std::fclose(log);
    return 0;
}
