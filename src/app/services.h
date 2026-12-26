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
    // D-197: Continue: the same way (loading screen, game set), then the saved run (core::RunSave()) goes on; no intro.
    virtual void RequestContinue() = 0;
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

    // --- M6 step 6.5 (D-152): the pause menu and the Settings page
    // True while the pause screen is up: the Settings page then sits over the frozen world (it dims a panel behind its
    // rows and shows the Language row disabled, plan 15.3).
    virtual bool InGame() const = 0;
    // The pause menu's Resume (also its Start and back buttons): the run's `KeyHit(1)` of game.bb:952.
    virtual void ResumeGame() = 0;
    // The pause menu's confirmed "Quit to main menu": the run's quit of game.bb:957-959; the app then goes to the menu.
    virtual void QuitToMenu() = 0;
};

} // namespace app
