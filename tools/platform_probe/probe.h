#pragma once

#include <cstdio>

namespace platform_probe {

enum class ClockResult { Passed, Failed, RestoreFailed };

void LogClockBaseline(std::FILE *log);
ClockResult TestClocks(std::FILE *log);
bool TestAudio(std::FILE *log);

} // namespace platform_probe
