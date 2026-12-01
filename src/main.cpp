// SCP-087-B Extended Edition - PS Vita port.
//
// Current stage: empty black canvas. Allocates one 960x544 framebuffer, clears it to black,
// hands it to the display and idles on vblank until the user closes the app from LiveArea.
//
// No renderer or audio library has been chosen yet (docs/DECISIONS.md). When one is, this
// raw framebuffer goes away: vitaGL or a native GXM backend owns display memory instead.
#include <psp2/display.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>

#include <cstring>

namespace {

constexpr int kScreenWidth = 960;
constexpr int kScreenHeight = 544;
constexpr int kPitch = 960;       // in pixels; must be a multiple of 64
constexpr int kBytesPerPixel = 4; // A8B8G8R8
// CDRAM memory blocks must be a multiple of 256 KiB.
constexpr SceSize kFramebufferSize =
    (kPitch * kScreenHeight * kBytesPerPixel + 0x3FFFF) & ~static_cast<SceSize>(0x3FFFF);

[[noreturn]] void Fail() {
    sceKernelExitProcess(1);
    for (;;) {
    }
}

} // namespace

int main() {
    const SceUID block =
        sceKernelAllocMemBlock("framebuffer", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, kFramebufferSize, nullptr);
    if (block < 0) {
        Fail();
    }
    void *pixels = nullptr;
    if (sceKernelGetMemBlockBase(block, &pixels) < 0 || pixels == nullptr) {
        Fail();
    }
    std::memset(pixels, 0, kFramebufferSize); // all-zero pixels are black; scan-out ignores alpha

    SceDisplayFrameBuf framebuffer{};
    framebuffer.size = sizeof(framebuffer);
    framebuffer.base = pixels;
    framebuffer.pitch = kPitch;
    framebuffer.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    framebuffer.width = kScreenWidth;
    framebuffer.height = kScreenHeight;
    if (sceDisplaySetFrameBuf(&framebuffer, SCE_DISPLAY_SETBUF_NEXTFRAME) < 0) {
        Fail();
    }

    // The original game ticks at a fixed 60 Hz (CreateTimer(60)); the Vita refreshes at ~59.94 Hz.
    // A real main loop will replace this idle wait.
    for (;;) {
        sceDisplayWaitVblankStart();
    }
}
