#pragma once

// The loading screen of the boot (M3 step 3.5, plan section 14, D-137 Proposed): scp.jpg centred on black, as
// game.bb:379-387 draws it (`ClsColor 0,0,0 : Cls : DrawImage(scp.jpg, GW/2 - ImageWidth/2, GH/2 - ImageHeight/2) :
// Flip`), plus a thin progress bar while the packs load. scp.jpg is in the language pack, so it is loaded first, on its
// own (resource_set.h LoadLanguageTexture), and freed when loading is done (game.bb:387 FreeImage).
//
// Needs vitaGL initialised and the shader registry loaded (ui_2d, fx_fade). vitaGL calls are in loading_screen.cpp
// (layering rule 8).

#include "engine/render/resource_set.h"
#include "platform/log.h"

namespace loading_screen {

// Loads scp.jpg of `language`; logs one line. False if it cannot be shown (the caller falls back to the plain
// progress frame of boot_renderer, which is only a clear, no second renderer).
bool Init(render::Language language, platform::Log &log);
// One frame: black, the picture centred, the bar at `fraction` (0..1), swap. Safe between resource uploads.
void Present(float fraction);
// Frees the picture. Safe to call twice.
void Shutdown();
bool Active();

} // namespace loading_screen
