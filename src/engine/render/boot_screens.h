#pragma once

// The pictures of the boot sequence (M6 step 6.6, D-154), drawn by the render thread (the main thread during the boot) through
// the engine's own 2D programs:
//
//   the boot logo   the first frame the game shows: the shared logo (game.pak gfx/scplogo.png.img, the original's scplogo.png,
//                   960 x 540) centred on black, the same picture as the system's boot image sce_sys/pic0.png
//                   (tools/make_boot_image.py), so the hand-over from the system to the game does not flicker
//   the video       frames from the hardware decoder (video_surface.h), full screen, with a black fade over them
//   the card        splash 2: the small SCP emblem (menu.pak) and three lines of credits in the menu font, with a fade
//
// Every Present* draws one complete frame and swaps. The loading screen of the boot with the progress bar is
// loading_screen.h (the original's scp.jpg). vitaGL calls live in boot_screens.cpp and video_surface.cpp (layering rule 8). Needs
// vitaGL initialised and the shader registry loaded.

#include "platform/log.h"

#include <cstdint>

namespace boot_screens {

// Loads the logo, the emblem and the card's font. False (logged) if one is missing: the caller stops the boot with a message (no
// placeholder).
bool Init(platform::Log &log);
// Frees the pictures and the video surface. Safe to call twice.
void Shutdown();

// The first frame: the logo on black.
void PresentLogo();
// Black.
void PresentBlack();
// Splash 2: `alpha` 0..1 is the fade (0 black, 1 fully shown). The three lines are UTF-8 and centred under the emblem.
void PresentCard(const char *line1, const char *line2, const char *line3, float alpha);

// Splash 1. VideoInit makes the texture ring; VideoShutdown waits for the GPU and deletes it (before the player is closed).
bool VideoInit(platform::Log &log);
void VideoShutdown();
// Points the picture at a decoded frame (zero copy, video_surface.h). False if the surface is not ready.
bool VideoSetFrame(const std::uint8_t *planes, std::uint32_t width, std::uint32_t height);
bool VideoHasFrame();
// The newest frame, full screen, shown at `alpha` (0 black .. 1 plain); black if no frame has arrived yet.
void PresentVideo(float alpha);

} // namespace boot_screens
