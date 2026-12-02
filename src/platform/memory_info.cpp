#include "memory_info.h"

#include <psp2/kernel/sysmem.h>

namespace platform {

FreeMemory QueryFreeMemory() {
    SceKernelFreeMemorySizeInfo info{};
    info.size = sizeof(info);
    FreeMemory result;
    if (sceKernelGetFreeMemorySize(&info) < 0) {
        return result;
    }
    result.valid = true;
    result.user = static_cast<std::uint32_t>(info.size_user);
    result.cdram = static_cast<std::uint32_t>(info.size_cdram);
    result.phycont = static_cast<std::uint32_t>(info.size_phycont);
    return result;
}

} // namespace platform
