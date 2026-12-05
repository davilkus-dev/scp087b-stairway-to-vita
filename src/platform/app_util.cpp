#include "platform/app_util.h"

#include <psp2/apputil.h>

#include <cstring>

namespace platform {

int AppUtilInit() {
    static bool done = false;
    static int status = 0;
    if (!done) {
        SceAppUtilInitParam init;
        SceAppUtilBootParam boot;
        std::memset(&init, 0, sizeof(init));
        std::memset(&boot, 0, sizeof(boot));
        status = sceAppUtilInit(&init, &boot);
        done = true;
    }
    return status;
}

} // namespace platform
