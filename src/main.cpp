#include "engine/render/boot_renderer.h"

#include <psp2/io/stat.h>

#include <cstdio>

namespace {

void WriteBootLog(const char *message, const char *mode) {
    std::FILE *file = std::fopen("ux0:data/DAVG00087/boot.log", mode);
    if (file != nullptr) {
        std::fprintf(file, "%s\n", message);
        std::fclose(file);
    }
}

} // namespace

int main() {
    sceIoMkdir("ux0:data/DAVG00087", 0777);
    WriteBootLog("Game boot: initialising vitaGL.", "w");

    const char *error = boot_renderer::Init();
    if (error != nullptr) {
        WriteBootLog(error, "a");
        for (;;) {
            boot_renderer::PresentFailure();
        }
    }

    boot_renderer::PresentTriangle();
    WriteBootLog("Packaged shader loaded and first triangle frame submitted.", "a");
    for (;;) {
        boot_renderer::PresentTriangle();
    }
}
