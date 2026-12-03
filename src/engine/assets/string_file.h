#pragma once

// Loads a string table file (assets/strings/en.txt, ru.txt; format: core/string_table.h) through platform::FileReader.
// Plain C++17 (no Vita headers); once at load, never while a frame is drawn. M3 step 3.5.

#include "core/string_table.h"
#include "platform/log.h"

namespace assets {

// Reads `path` ("app0:assets/strings/en.txt") into `table`. False on any failure; one line is logged that names the
// file and, for a parse error, the line.
bool LoadStringTable(const char *path, core::StringTable &table, platform::Log &log);

} // namespace assets
