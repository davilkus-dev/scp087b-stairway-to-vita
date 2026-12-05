#pragma once

// The front touch screen, for the menus only (M6 step 6.1, D-113, D-148 item 4). <psp2/...> headers are included in
// touch.cpp only (layering rule 8).
//
// No touch in gameplay and no rear touch (D-113, plan 17): the app reads this once per tick while a menu is up and
// never in the run. The touch screen is never required: every menu also works with the buttons (a Vita whose screen is
// not touched, a PS TV that has none). On a console without a touch panel, or if the system refuses the sampling,
// Peek() reports no finger and the menus run on the buttons alone.

#include <cstdint>

namespace platform {

// One finger, in the 960 x 544 pixels of the screen (origin top left). The first finger of the panel's reports; further
// fingers are ignored (the menus have no gestures).
struct TouchPoint {
    bool down = false;
    int x = 0, y = 0;
};

// The panel's active area and the screen it covers, from the system (sceTouchGetPanelInfo) or, if the query fails, the
// Vita's own numbers (1920 x 1088). Pure arithmetic, no system call: the host tests of the maths use it.
struct TouchMapping {
    int minX = 0, minY = 0;          // the panel's first active coordinate
    int width = 1920, height = 1088; // the active size
    TouchPoint Map(int rawX, int rawY) const {
        const int px = (rawX - minX) * 960 / (width > 0 ? width : 1);
        const int py = (rawY - minY) * 544 / (height > 0 ? height : 1);
        return {true, px < 0 ? 0 : (px > 959 ? 959 : px), py < 0 ? 0 : (py > 543 ? 543 : py)};
    }
};

// Starts the sampling of the front panel and reads its size. Once, from the thread that peeks. Returns the system's
// status (0 or the error of the call that failed; the panel then stays unused). The mapping is available either way.
int InitTouch();
// The finger now, or `down == false`. Polls (sceTouchPeek), never blocks.
TouchPoint PeekTouch();
const TouchMapping &CurrentTouchMapping();

} // namespace platform
