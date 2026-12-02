#pragma once

// DEBUG ONLY (M3 step 3.2, D-134 Proposed): reads the same pack entries through plain stdio (what M2 used,
// measured by the owner at about 2.6 MB/s on SD2Vita) and through platform::FileReader (sceIoRead in large
// requests), and logs the speed of each, so the owner's numbers decide which single read path the product
// keeps (D-015: one implementation). The product code never includes this file. Once the numbers are in,
// the loser goes in the same change; D-134 lists the lines.

#include "platform/log.h"

namespace debug {

// Reads every texture, mesh and font entry of app0:assets/game.pak with each method and logs one
// "READCMP:" line per method plus the comparison, then "READCMP: DONE". Every read is checked against the
// entry's CRC-32 in the table of contents. Needs the pack file only (no GPU).
//
// The run takes a while (about 15 MiB per method, seven methods): `frame` (may be null) is called with a
// fraction 0..1 after each method so the caller can present a loading frame.
using FrameHook = void (*)(void *user, float fraction);
void RunReadComparison(platform::Log &log, FrameHook frame, void *frameUser);

} // namespace debug
