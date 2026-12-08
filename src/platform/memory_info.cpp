#include "memory_info.h"

#include <malloc.h>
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

HeapUse QueryHeapUse() {
    const struct mallinfo info = mallinfo();
    HeapUse result;
    result.inUse = static_cast<std::uint32_t>(info.uordblks);
    result.arena = static_cast<std::uint32_t>(info.arena) + static_cast<std::uint32_t>(info.hblkhd);
    return result;
}

MemoryKind KindOfAddress(const void *address) {
    if (address == nullptr) {
        return MemoryKind::Unknown;
    }
    SceKernelMemBlockInfo info{};
    info.size = sizeof(info);
    if (sceKernelGetMemBlockInfoByAddr(const_cast<void *>(address), &info) < 0) {
        return MemoryKind::Unknown;
    }
    switch (info.type) {
    case SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW:
        return MemoryKind::Cdram;
    case SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_RW:
    case SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW:
        return MemoryKind::PhysicallyContiguous;
    default:
        return MemoryKind::UserRam; // vitaGL's RAM pool (USER_RW_UNCACHE), the C heap (USER_RW) and anything else in main RAM
    }
}

const char *MemoryKindName(MemoryKind kind) {
    switch (kind) {
    case MemoryKind::Cdram:
        return "CDRAM";
    case MemoryKind::PhysicallyContiguous:
        return "phycont";
    case MemoryKind::UserRam:
        return "RAM";
    case MemoryKind::Unknown:
        break;
    }
    return "unknown";
}

} // namespace platform
