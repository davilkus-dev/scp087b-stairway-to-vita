#pragma once

// The one notice of the save data (M6 step 6.2, plan section 19): a damaged save (no valid slot, defaults in use) is
// told to the player once, with the system's message dialog, before anything else is loaded. A first launch with no
// save says nothing. Main thread, after boot_renderer::Init (the dialog is drawn through vitaGL's swap).

#include "platform/log.h"

namespace game {

// Loads the string table of the system language (Russian systems: ru.txt, every other language: en.txt; the player's
// own language setting is not known when the save is damaged), shows `save.damaged` in the system message dialog and
// presents frames until the player has pressed OK. If the table or the text is missing, or the dialog does not open,
// the reason is logged to `log` and the game goes on without the notice.
void ShowDamagedSaveNotice(platform::Log &log);

} // namespace game
