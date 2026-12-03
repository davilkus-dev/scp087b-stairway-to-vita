#include "platform/system_settings.h"

#include <cstring>
#include <psp2/apputil.h>
#include <psp2/system_param.h>

namespace platform {

EnterButtonResult ReadEnterButton() {
    EnterButtonResult result;
    // "Call this before any of the other functions", both structures zeroed (psp2/apputil.h). The library is left
    // initialised: the game uses no other AppUtil function, and the call is harmless to repeat.
    SceAppUtilInitParam init;
    SceAppUtilBootParam boot;
    std::memset(&init, 0, sizeof(init));
    std::memset(&boot, 0, sizeof(boot));
    const int initStatus = sceAppUtilInit(&init, &boot);
    int value = 0;
    const int status = sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_ENTER_BUTTON, &value);
    if (status < 0) {
        result.status = status;
        return result; // Cross
    }
    result.fromSystem = true;
    result.status = initStatus < 0 ? initStatus : 0; // an init that failed but a read that worked is still reported
    result.button = value == SCE_SYSTEM_PARAM_ENTER_BUTTON_CIRCLE ? EnterButton::Circle : EnterButton::Cross;
    return result;
}

const char *EnterButtonName(EnterButton button) {
    return button == EnterButton::Circle ? "Circle" : "Cross";
}

} // namespace platform
