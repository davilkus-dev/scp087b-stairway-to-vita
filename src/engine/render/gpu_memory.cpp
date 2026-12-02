#include "gpu_memory.h"

#include <vitaGL.h>

namespace render {

MemorySnapshot TakeMemorySnapshot() {
    MemorySnapshot snapshot;
    snapshot.vglVram = vglMemFree(VGL_MEM_VRAM);
    snapshot.vglRam = vglMemFree(VGL_MEM_RAM);
    snapshot.vglPhycont = vglMemFree(VGL_MEM_PHYCONT);
    snapshot.vglBudget = vglMemFree(VGL_MEM_BUDGET);
    snapshot.kernel = platform::QueryFreeMemory();
    return snapshot;
}

void LogMemory(platform::Log &log, const char *label, const MemorySnapshot &s) {
    const auto kib = [](std::size_t bytes) { return static_cast<unsigned long>(bytes / 1024); };
    log.Write(
        "MEM %s: vgl vram=%lu ram=%lu phycont=%lu cdlg=%lu | kernel %s user=%lu cdram=%lu phycont=%lu (KiB free)\n",
        label, kib(s.vglVram), kib(s.vglRam), kib(s.vglPhycont), kib(s.vglBudget),
        s.kernel.valid ? "ok" : "unavailable", kib(s.kernel.user), kib(s.kernel.cdram), kib(s.kernel.phycont));
    log.Flush();
}

std::uint64_t VitaGlBytesUsed(const MemorySnapshot &before, const MemorySnapshot &after) {
    const auto lost = [](std::size_t was, std::size_t is) -> std::uint64_t { return was > is ? was - is : 0; };
    return lost(before.vglVram, after.vglVram) + lost(before.vglRam, after.vglRam) +
           lost(before.vglPhycont, after.vglPhycont);
}

} // namespace render
