#include "platform/touch.h"

#include <psp2/touch.h>

namespace platform {
namespace {

TouchMapping g_mapping;
bool g_started = false;

} // namespace

int InitTouch() {
    // SCE_TOUCH_SAMPLING_STATE_START (the reference sample says older SDKs had a wrong value for it: 1 is the value).
    const int sampling = sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    SceTouchPanelInfo info{};
    const int panel = sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT, &info);
    if (panel >= 0 && info.maxAaX > info.minAaX && info.maxAaY > info.minAaY) {
        g_mapping.minX = info.minAaX;
        g_mapping.minY = info.minAaY;
        g_mapping.width = info.maxAaX - info.minAaX + 1;
        g_mapping.height = info.maxAaY - info.minAaY + 1;
    }
    g_started = sampling >= 0;
    return sampling < 0 ? sampling : (panel < 0 ? panel : 0);
}

TouchPoint PeekTouch() {
    if (!g_started) {
        return {};
    }
    SceTouchData data{};
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &data, 1) <= 0 || data.reportNum == 0) {
        return {};
    }
    return g_mapping.Map(data.report[0].x, data.report[0].y);
}

const TouchMapping &CurrentTouchMapping() {
    return g_mapping;
}

} // namespace platform
