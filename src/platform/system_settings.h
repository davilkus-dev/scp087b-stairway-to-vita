#pragma once

// Settings of the console's system software that the game follows (M3 step 3.5, D-105, D-123, D-137 Proposed).
// <psp2/...> headers are included in system_settings.cpp only (layering rule 8).

namespace platform {

enum class EnterButton { Cross, Circle };

struct EnterButtonResult {
    EnterButton button = EnterButton::Cross;
    bool fromSystem = false; // false: the query failed and Cross (the default of every region but Japan) was used
    int status = 0;          // the return code of the failing call, 0 if both worked
};

// Reads the enter button assignment of the system (Settings > System > Enter Button Assignment) with
// sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_ENTER_BUTTON). Once, at boot, on the main thread; a change
// made in the system settings while the game runs is picked up at the next launch (D-137 Proposed). On a failure the
// result says so and the caller logs it.
EnterButtonResult ReadEnterButton();

const char *EnterButtonName(EnterButton button);

// True if the system language (Settings > Language) is Russian: the language of the system dialogs the game raises
// before it knows the player's own choice (M6 step 6.2, the damaged-save notice). False on any other language and when
// the query fails.
bool SystemLanguageIsRussian();

} // namespace platform
