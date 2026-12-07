#include "runtime.h"

#include <psp2/appmgr.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>

#include <utility>

namespace platform {
namespace {

// AppMgr's documented version for its 0x80-byte state. Activation, deactivation and
// quit are present in the reference headers but were not named in older VitaSDK headers.
constexpr std::uint32_t kAppStateVersion = 0x03600011;
constexpr int kAppActivate = 0x10000001;
constexpr int kAppDeactivate = 0x10000002;
constexpr int kAppQuit = 0x20000001;

} // namespace

std::uint64_t MonotonicMicros() {
    return static_cast<std::uint64_t>(sceKernelGetSystemTimeWide());
}

std::uint64_t ProcessMicros() {
    return static_cast<std::uint64_t>(sceKernelGetProcessTimeWide());
}

void ExitApp() {
    sceKernelExitProcess(0);
    for (;;) { // sceKernelExitProcess does not return; the loop only satisfies [[noreturn]]
        sceKernelDelayThread(1000000);
    }
}

void WaitForEvents(std::uint32_t micros) {
    sceKernelDelayThreadCB(micros);
}

void KeepScreenAwake() {
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}

int InitPad() {
    const int status = sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    // One blocking read, so that the analogue sampling is running and the first Peek of the first tick sees real data
    // (console finding of 2026-12-03: a stick that was never read must not count as pushed).
    SceCtrlData first{};
    sceCtrlReadBufferPositive(0, &first, 1);
    return status;
}

PadState ReadPad() {
    // A stick that was never read is CENTRED (128), not 0: the byte 0 is the full up-left deflection (-1.0).
    SceCtrlData sample{};
    sample.lx = sample.ly = sample.rx = sample.ry = 128;
    if (sceCtrlPeekBufferPositive(0, &sample, 1) <= 0) {
        return {};
    }
    return {sample.buttons, sample.lx, sample.ly, sample.rx, sample.ry};
}

int Lifecycle::Init() {
    callback_ = sceKernelCreateCallback("game_power", 0, OnPowerEvent, this);
    if (callback_ < 0) {
        return callback_;
    }
    const int result = scePowerRegisterCallback(callback_);
    if (result < 0) {
        sceKernelDeleteCallback(callback_);
        callback_ = -1;
    }
    return result;
}

Lifecycle::~Lifecycle() {
    if (callback_ >= 0) {
        scePowerUnregisterCallback(callback_);
        sceKernelDeleteCallback(callback_);
    }
}

int Lifecycle::OnPowerEvent(int, int, int flags, void *context) {
    auto &lifecycle = *static_cast<Lifecycle *>(context);
    lifecycle.powerEvents_ |= static_cast<unsigned>(flags);
    return 0;
}

AppStatus Lifecycle::Poll() {
    sceKernelCheckCallback();
    const unsigned powerEvents = std::exchange(powerEvents_, 0);
    if (powerEvents & SCE_POWER_CB_SYSTEM_RESUME) {
        systemSuspended_ = false;
    } else if (powerEvents & SCE_POWER_CB_SYSTEM_SUSPEND) {
        systemSuspended_ = true;
    }

    AppStatus result{};
    result.resumed = (powerEvents & (SCE_POWER_CB_SYSTEM_RESUME | SCE_POWER_CB_APP_RESUME)) != 0;

    SceAppMgrAppState state{};
    result.error = _sceAppMgrGetAppState(&state, sizeof(state), kAppStateVersion);
    if (result.error < 0) {
        result.pauseReason = "app-state-error";
        return result;
    }

    for (unsigned i = 0; i < state.systemEventNum; ++i) {
        SceAppMgrSystemEvent event{};
        result.error = sceAppMgrReceiveSystemEvent(&event);
        if (result.error < 0) {
            result.pauseReason = "app-event-error";
            return result;
        }
        switch (event.systemEvent) {
        case kAppActivate:
            result.resumed |= !appActive_;
            appActive_ = true;
            break;
        case SCE_APPMGR_SYSTEMEVENT_ON_RESUME:
            result.resumed = true;
            appActive_ = true;
            break;
        case kAppDeactivate:
            appActive_ = false;
            break;
        case kAppQuit:
            result.quit = true;
            return result;
        }
    }

    if (systemSuspended_) {
        result.pauseReason = "system-suspend";
    } else if (!appActive_) {
        result.pauseReason = "app-deactivated";
    } else if (state.isSystemUiOverlaid) {
        result.pauseReason = "system-ui";
    }
    return result;
}

} // namespace platform
