#pragma once

// The prerequisite checks of the boot and the notice for a failure (M6 step 6.6, D-154; TODO "Boot sequence" item 3): everything
// the game needs is looked at BEFORE anything can crash, and a failure ends in a system message dialog in the language of the
// console (English or Russian) that says what is wrong and how to fix it, then a clean exit. Never a crash or a black screen.
//
//   shaders       every baked program loads (shader_registry::Load, D-101); checked by the caller (main.cpp) because the first frame needs
//                 the registry
//   game data     the four packs open and their tables are valid (menu, game, en, ru: assets::Pack::Open), both string tables parse, and
//                 the intro video can be opened
//   data folder   ux0:data/DAVG00087/ exists and a file can be written in it (platform/data_folder.h)
//   the save      loaded and told about in main.cpp (a damaged save is the one notice that does not stop the boot, D-149)
//
// The texts of the notices are compiled in (not read from the string tables): the string tables are among the files that may be
// missing.

#include "platform/log.h"

#include <cstdint>

namespace app {

enum class BootFailure : std::uint8_t { None, Shaders, GameData, DataFolder };

struct BootNeeds {
    // What the loading has to read, so that the loading screen's bar is a real fraction (bytes of pack entries). `language` is the pack
    // of the language the boot loads.
    std::uint64_t graphicsBytes = 0; // textures, meshes and fonts of menu, game and the language pack
    std::uint64_t soundBytes = 0;    // pcm and ogg entries of the same three packs
};

struct BootCheckResult {
    BootFailure failure = BootFailure::None;
    char detail[128] = {}; // the file or the step that failed, for the dialog and the log
    BootNeeds needs;
};

// Runs the game data and the data folder checks (the shaders are the caller's). `russian` picks the language pack whose sizes go in
// `needs`. Logs one "BOOT: check ..." line per check. Main thread.
BootCheckResult RunBootChecks(bool russian, platform::Log &log);

// Shows the notice for `failure` in the system's message dialog (the console's language: Russian or English) and presents frames
// until the player has pressed OK. Main thread, vitaGL initialised. The caller then exits (platform::ExitApp).
void ShowBootFailure(BootFailure failure, const char *detail, platform::Log &log);

// The text of a notice, for the tests and the log: `russian` picks the language. `detail` may be empty.
void FormatBootFailure(BootFailure failure, bool russian, const char *detail, char *out, std::size_t capacity);

} // namespace app
