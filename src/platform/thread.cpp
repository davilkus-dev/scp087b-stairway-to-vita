#include "thread.h"

#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>

namespace platform {
namespace {

constexpr int kCoreMasks[3] = {SCE_KERNEL_CPU_MASK_USER_0, SCE_KERNEL_CPU_MASK_USER_1, SCE_KERNEL_CPU_MASK_USER_2};
// Same priority and stack as the simulation thread of main.cpp (the VitaSDK power sample's values), with twice the
// stack: the control thread calls into SoLoud, whose Ogg set-up needs more than the simulation thread's 64 KiB.
constexpr int kPriority = 0x10000100;
// User priorities run from 64 (highest) to 191; the default the value above stands for is 160.
constexpr int kBackgroundPriority = 176;
constexpr unsigned kStackBytes = 0x20000;

} // namespace

int Thread::Trampoline(unsigned int, void *argument) {
    Thread &self = **static_cast<Thread **>(argument);
    self.entry_(self.user_);
    return 0;
}

bool Thread::Start(const char *name, int core, ThreadEntry entry, void *user) {
    return StartAt(kPriority, name, core, entry, user);
}

bool Thread::StartBackground(const char *name, int core, ThreadEntry entry, void *user) {
    return StartAt(kBackgroundPriority, name, core, entry, user);
}

bool Thread::StartAt(int priority, const char *name, int core, ThreadEntry entry, void *user) {
    if (id_ >= 0 || core < 0 || core > 2 || entry == nullptr) {
        return false;
    }
    entry_ = entry;
    user_ = user;
    const SceUID id = sceKernelCreateThread(name, Trampoline, priority, kStackBytes, 0, kCoreMasks[core], nullptr);
    if (id < 0) {
        return false;
    }
    Thread *self = this;
    if (sceKernelStartThread(id, sizeof(self), &self) < 0) {
        sceKernelDeleteThread(id);
        return false;
    }
    id_ = id;
    return true;
}

void Thread::Join() {
    if (id_ < 0) {
        return;
    }
    sceKernelWaitThreadEnd(id_, nullptr, nullptr);
    sceKernelDeleteThread(id_);
    id_ = -1;
}

int CurrentThreadId() {
    return sceKernelGetThreadId();
}

int PinThreadToCore(int threadId, int core) {
    if (core < 0 || core > 2) {
        return -1;
    }
    const int result = sceKernelChangeThreadCpuAffinityMask(threadId, kCoreMasks[core]);
    if (result < 0) {
        return result;
    }
    return sceKernelGetThreadCpuAffinityMask(threadId);
}

int ThreadCoreMask(int threadId) {
    return sceKernelGetThreadCpuAffinityMask(threadId);
}

bool MaskIsCore(int mask, int core) {
    return core >= 0 && core <= 2 && (mask == kCoreMasks[core] || mask == (kCoreMasks[core] >> 16));
}

void SleepMicros(std::uint32_t micros) {
    sceKernelDelayThread(micros);
}

} // namespace platform
