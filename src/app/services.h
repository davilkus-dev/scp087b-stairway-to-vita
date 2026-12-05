#pragma once

// What a screen of the app may ask the app to do (M6 step 6.1, D-150). The toolkit (engine/ui) knows nothing about the
// game: the screens of src/app/screens get a Services from their factory and call these; AppFlow implements them. A
// request is carried out by the app after the screen's tick, never from inside it.
//
// Settings values are NOT stored here: step 6.2 owns the settings and the save data (core::Save()), and step 6.5's
// screens take a getter and a setter for each value from it (ui::Page::AddToggle / AddSlider / AddChoice), so the one
// copy stays where it lives. The language below is such a value: it is the Language setting of the save data.

#include "debug/debug_state.h"
#include "game/section.h"

namespace app {

class Services {
  public:
    virtual ~Services() = default;
    // Play: the main menu -> loading -> intro (the upper sector's) -> the run. Step 6.4's section selector passes the
    // section it chose.
    virtual void RequestPlay(game::Section section) = 0;
    // M6 step 6.3 (D-153): the debug mode's state and tools, for the screens of the debug menu (src/app/screens/debug_*.cpp). The app
    // flow owns when the menu is open; nothing else of the app uses these.
    virtual debug::DebugAccess DebugApi() = 0;
    // The language of the menus and of the pictures of the run: the Language setting of the save data (Auto follows the
    // system language). SetRussian changes the setting in memory; the caller commits (core::Save().Commit()) when it
    // leaves its page. Step 6.6 builds the real switch on this.
    virtual bool Russian() const = 0;
    virtual void SetRussian(bool russian) = 0;
    // One line into boot.log, from the simulation thread.
    virtual void Log(const char *line) = 0;
};

} // namespace app
