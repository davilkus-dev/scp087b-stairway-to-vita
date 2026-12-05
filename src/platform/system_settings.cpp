#include "platform/system_settings.h"

#include "platform/app_util.h"

#include <cstring>
#include <psp2/apputil.h>
#include <psp2/system_param.h>

namespace platform {

EnterButtonResult ReadEnterButton() {
    EnterButtonResult result;
    // The library is initialised once per process (platform/app_util.h); the save data shares it (M6 step 6.2).
    const int initStatus = AppUtilInit();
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

bool SystemLanguageIsRussian() {
    AppUtilInit();
    int value = 0;
    return sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &value) >= 0 && value == SCE_SYSTEM_PARAM_LANG_RUSSIAN;
}

const char *EnterButtonName(EnterButton button) {
    return button == EnterButton::Circle ? "Circle" : "Cross";
}

} // namespace platform
