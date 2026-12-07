#pragma once

// Which language the game is in (M6 step 6.6, D-154; plan 16): the Language setting of the save data (core::Language: Auto, English,
// Russian) with Auto following the console's system language. One function, used by the boot (which language pack to load first) and by
// the app flow (what the menus and the next Play use), so the two can never disagree.

#include "core/save_data.h"

#include <cstdint>

namespace app {

constexpr bool LanguageIsRussian(std::uint8_t languageSetting, bool systemIsRussian) {
    return languageSetting == static_cast<std::uint8_t>(core::Language::Russian) ||
           (languageSetting != static_cast<std::uint8_t>(core::Language::English) && systemIsRussian);
}

} // namespace app
