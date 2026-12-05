#include "game/save_notice.h"

#include "core/string_table.h"
#include "engine/assets/string_file.h"
#include "engine/render/boot_renderer.h"
#include "platform/message_dialog.h"
#include "platform/system_settings.h"

namespace game {

void ShowDamagedSaveNotice(platform::Log &log) {
    const bool russian = platform::SystemLanguageIsRussian();
    core::StringTable strings;
    const char *path = russian ? "app0:assets/strings/ru.txt" : "app0:assets/strings/en.txt";
    if (!assets::LoadStringTable(path, strings, log)) {
        log.Write("SAVE: damaged-save notice not shown: %s did not load\n", path);
        log.Flush();
        return;
    }
    const char *text = strings.Get("save.damaged");
    if (text == nullptr) {
        log.Write("SAVE: damaged-save notice not shown: no \"save.damaged\" in %s\n", path);
        log.Flush();
        return;
    }
    const int status = platform::MessageDialogShow(text);
    log.Write("SAVE: damaged-save notice (%s) dialog status=0x%08X\n", russian ? "ru" : "en",
              static_cast<unsigned>(status));
    log.Flush();
    if (status < 0) {
        return;
    }
    while (platform::MessageDialogRunning()) {
        boot_renderer::PresentDialogFrame();
    }
    log.Write("SAVE: damaged-save notice closed by the player\n");
    log.Flush();
}

} // namespace game
