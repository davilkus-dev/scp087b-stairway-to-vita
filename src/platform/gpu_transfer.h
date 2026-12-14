#pragma once

// Post-port bug A2 (D-175): waiting for the GPU's transfer queue.
//
// vitaGL writes a power-of-two DXT mip level with sceGxmTransferCopy, an asynchronous GPU job it never waits for (third_party/vitaGL/source/utils/
// gpu_utils.c, gpu_alloc_compressed_texture), and the next level may move the texture's block (vgl_realloc) while that job still runs. The renderer
// calls this after every uploaded level so that the block is final and complete before anything else touches it. Render thread (the one that owns
// vitaGL); `<psp2/gxm.h>` stays in platform/ (hard rule 8).

namespace platform {

// Returns when every transfer job queued so far (sceGxmTransferCopy, sceGxmTransferDownscale) has finished.
void WaitForGpuTransfers();

} // namespace platform
