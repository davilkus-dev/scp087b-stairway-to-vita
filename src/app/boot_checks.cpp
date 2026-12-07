#include "app/boot_checks.h"

#include "core/string_table.h"
#include "engine/assets/pack.h"
#include "engine/assets/string_file.h"
#include "engine/render/boot_renderer.h"
#include "platform/data_folder.h"
#include "platform/file_reader.h"
#include "platform/message_dialog.h"
#include "platform/system_settings.h"

#include <cstdio>
#include <cstring>

namespace app {
namespace {

constexpr const char *kPackFiles[4] = {"app0:assets/menu.pak", "app0:assets/game.pak", "app0:assets/en.pak",
                                       "app0:assets/ru.pak"};
constexpr std::uint32_t kPackIds[4] = {0, 1, 2, 3}; // the ids of the pack headers (docs/ASSETS.md)
constexpr const char *kVideoFile = "app0:assets/video/davilkus_intro.mp4";
constexpr const char *kStringFiles[2] = {"app0:assets/strings/en.txt", "app0:assets/strings/ru.txt"};

constexpr std::uint8_t kEntryTexture = 1, kEntryPcm = 2, kEntryOgg = 3, kEntryMesh = 4, kEntryFont = 5;

void Fail(BootCheckResult &result, BootFailure failure, const char *what, platform::Log &log) {
    result.failure = failure;
    std::snprintf(result.detail, sizeof result.detail, "%s", what);
    log.Write("BOOT: check FAILED (%s): %s\n", failure == BootFailure::GameData ? "game data" : "data folder", what);
    log.Flush();
}

} // namespace

void FormatBootFailure(BootFailure failure, bool russian, const char *detail, char *out, std::size_t capacity) {
    const char *d = detail != nullptr ? detail : "";
    switch (failure) {
    case BootFailure::Shaders:
        std::snprintf(out, capacity,
                      russian ? "Графические программы игры отсутствуют или повреждены (%s).\n\nУстановите игру заново "
                                "из файла VPK."
                              : "The game's graphics programs are missing or damaged (%s).\n\nPlease install the game "
                                "again from its VPK file.",
                      d);
        break;
    case BootFailure::GameData:
        std::snprintf(out, capacity,
                      russian ? "Файлы игры отсутствуют или повреждены (%s).\n\nУстановите игру заново из файла VPK."
                              : "The game's files are missing or damaged (%s).\n\nPlease install the game again from "
                                "its VPK file.",
                      d);
        break;
    case BootFailure::DataFolder:
        std::snprintf(out, capacity,
                      russian ? "Игра не может записывать файлы в свою папку ux0:data/DAVG00087 (%s).\n\nОсвободите "
                                "место на карте памяти, проверьте, что она не защищена от записи, и запустите игру "
                                "снова."
                              : "The game cannot write to its data folder ux0:data/DAVG00087 (%s).\n\nFree some "
                                "space on the memory card, check that it is not write-protected, then start the game "
                                "again.",
                      d);
        break;
    case BootFailure::None:
        out[0] = '\0';
        break;
    }
}

BootCheckResult RunBootChecks(bool russian, platform::Log &log) {
    BootCheckResult result;

    // --- the data folder: first, because the logs themselves need it
    int folderStatus = 0;
    if (!platform::DataFolderWritable(folderStatus)) {
        char what[64];
        std::snprintf(what, sizeof what, "system error 0x%08X", static_cast<unsigned>(folderStatus));
        Fail(result, BootFailure::DataFolder, what, log);
        return result;
    }
    log.Write("BOOT: check ok: ux0:data/DAVG00087 is writable\n");

    // --- the four packs: open, header and table valid; the sizes of what the loading will read
    const unsigned languagePack = russian ? 3u : 2u;
    for (unsigned i = 0; i < 4; ++i) {
        assets::Pack pack;
        const assets::Status status = pack.Open(kPackFiles[i], kPackIds[i]);
        if (status != assets::Status::Ok) {
            char what[96];
            std::snprintf(what, sizeof what, "%s: %s", kPackFiles[i] + 5 /* after "app0:" */, assets::StatusText(status));
            Fail(result, BootFailure::GameData, what, log);
            return result;
        }
        const bool counted = i < 2 || i == languagePack;
        if (counted) {
            for (std::uint32_t e = 0; e < pack.EntryCount(); ++e) {
                const std::uint8_t type = pack.At(e)->type;
                if (type == kEntryTexture || type == kEntryMesh || type == kEntryFont) {
                    result.needs.graphicsBytes += pack.At(e)->dataSize;
                } else if (type == kEntryPcm || type == kEntryOgg) {
                    result.needs.soundBytes += pack.At(e)->dataSize;
                }
            }
        }
        log.Write("BOOT: check ok: %s (%u entries, %u bytes)\n", kPackFiles[i], static_cast<unsigned>(pack.EntryCount()),
                  static_cast<unsigned>(pack.FileSize()));
    }

    // --- the string tables, and the video
    for (const char *path : kStringFiles) {
        core::StringTable table;
        if (!assets::LoadStringTable(path, table, log)) {
            Fail(result, BootFailure::GameData, path + 5, log);
            return result;
        }
    }
    platform::FileReader video;
    if (!video.Open(kVideoFile)) {
        Fail(result, BootFailure::GameData, kVideoFile + 5, log);
        return result;
    }
    log.Write("BOOT: check ok: strings and %s (%u bytes)\n", kVideoFile, static_cast<unsigned>(video.Size()));
    log.Flush();
    return result;
}

void ShowBootFailure(BootFailure failure, const char *detail, platform::Log &log) {
    const bool russian = platform::SystemLanguageIsRussian();
    char text[511];
    FormatBootFailure(failure, russian, detail, text, sizeof text);
    const int status = platform::MessageDialogShow(text);
    log.Write("BOOT: failure notice (%s) dialog status=0x%08X: %s\n", russian ? "ru" : "en", static_cast<unsigned>(status),
              text);
    log.Flush();
    if (status < 0) {
        return;
    }
    while (platform::MessageDialogRunning()) {
        boot_renderer::PresentDialogFrame();
    }
    log.Write("BOOT: failure notice closed by the player\n");
    log.Flush();
}

} // namespace app
