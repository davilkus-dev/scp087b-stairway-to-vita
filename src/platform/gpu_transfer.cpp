#include "gpu_transfer.h"

#include <psp2/gxm.h>

namespace platform {

void WaitForGpuTransfers() {
    sceGxmTransferFinish();
}

} // namespace platform
