#pragma once

// The pack entries that only the intro uses (game.bb:730-738): its two voice files and its five pictures. All seven come from the
// language pack (en.pak / ru.pak).
//
// DEVIATION(D-183, OB-004): the original tests the undeclared `introskip` (game.bb:730), so it loads them even when the intro is
// skipped. The port tests the option that was meant, `skipintro`: with it on, the load of the game set leaves these entries out
// (app/game_set.cpp) and a later Play with it off loads them behind the loading screen. Plain C++.

#include <cstring>

namespace game {

constexpr const char *kIntroPictureEntries[5] = {"gfx/intro1.jpg.img", "gfx/intro2.jpg.img", "gfx/intro3.jpg.img",
                                                 "gfx/intro4.jpg.img", "gfx/intro5.jpg.img"};
constexpr const char *kIntroSoundEntries[2] = {"sfx/intro1.ogg.2d", "sfx/intro2.ogg.2d"};

inline bool IsIntroEntry(const char *name) {
    for (const char *entry : kIntroPictureEntries) {
        if (std::strcmp(name, entry) == 0) {
            return true;
        }
    }
    for (const char *entry : kIntroSoundEntries) {
        if (std::strcmp(name, entry) == 0) {
            return true;
        }
    }
    return false;
}

} // namespace game
