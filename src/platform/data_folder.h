#pragma once

// The developer and log folder of the game, ux0:data/DAVG00087/ (D-014, hard rule 10: logs and developer files only; the
// player's settings and progress are the system save data). M6 step 6.6 (D-154): one of the boot's prerequisite checks is that
// the folder exists and can be written. <psp2/...> stays in data_folder.cpp (layering rule 8).

namespace platform {

// Creates the folder if it is missing, then creates, writes and removes a small probe file in it. True if all of that worked.
// `status` is the first failing system call's return code (negative), or 0. Main thread, at boot.
bool DataFolderWritable(int &status);

} // namespace platform
