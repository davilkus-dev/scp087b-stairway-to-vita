#include "platform/message_dialog.h"

#include <psp2/common_dialog.h>
#include <psp2/message_dialog.h>

#include <cstring>

namespace platform {
namespace {

bool g_open = false;

} // namespace

int MessageDialogShow(const char *utf8) {
    if (g_open) {
        return -1;
    }
    // The dialog follows the system's language and enter button when the configuration holds the defaults of
    // sceCommonDialogConfigParamInit (psp2/common_dialog.h).
    SceCommonDialogConfigParam config;
    sceCommonDialogConfigParamInit(&config);
    sceCommonDialogSetConfigParam(&config);

    SceMsgDialogUserMessageParam user;
    std::memset(&user, 0, sizeof(user));
    user.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK;
    user.msg = reinterpret_cast<const SceChar8 *>(utf8);

    SceMsgDialogParam param;
    sceMsgDialogParamInit(&param);
    param.mode = SCE_MSG_DIALOG_MODE_USER_MSG;
    param.userMsgParam = &user;
    const int status = sceMsgDialogInit(&param);
    g_open = status >= 0;
    return status;
}

bool MessageDialogRunning() {
    if (!g_open) {
        return false;
    }
    if (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_FINISHED) {
        sceMsgDialogTerm();
        g_open = false;
    }
    return g_open;
}

} // namespace platform
