#include "platform/data_folder.h"

#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>

namespace platform {
namespace {

constexpr char kFolder[] = "ux0:data/DAVG00087";
constexpr char kProbe[] = "ux0:data/DAVG00087/write_probe.tmp";

} // namespace

bool DataFolderWritable(int &status) {
    status = 0;
    // Exists already (the logs are in it) is not an error: sceIoMkdir then answers "exists", which is ignored.
    sceIoMkdir(kFolder, 0777);
    const SceUID fd = sceIoOpen(kProbe, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (fd < 0) {
        status = fd;
        return false;
    }
    static const char kBytes[16] = {'d', 'a', 'v', 'g', '0', '0', '0', '8', '7', ' ', 'p', 'r', 'o', 'b', 'e', '\n'};
    const SceSSize written = sceIoWrite(fd, kBytes, sizeof kBytes);
    const int closed = sceIoClose(fd);
    sceIoRemove(kProbe);
    if (written != static_cast<SceSSize>(sizeof kBytes)) {
        status = written < 0 ? static_cast<int>(written) : -1;
        return false;
    }
    if (closed < 0) {
        status = closed;
        return false;
    }
    return true;
}

} // namespace platform
