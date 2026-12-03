#pragma once

// A printf-style sink for the lines the game wants in boot.log from the simulation thread. The game layer does not know
// debug::LogQueue (dependency direction), the host hands in a function that forwards to it. With no sink the lines are
// dropped. M5 step 5.1.

#include <cstdarg>
#include <cstdio>

namespace game {

class GameLog {
  public:
    using Sink = void (*)(void *user, const char *line);

    void Set(Sink sink, void *user) {
        sink_ = sink;
        user_ = user;
    }
    void Write(const char *format, ...) const __attribute__((format(printf, 2, 3))) {
        if (sink_ == nullptr) {
            return;
        }
        char line[192];
        va_list args;
        va_start(args, format);
        std::vsnprintf(line, sizeof line, format, args);
        va_end(args);
        // a trailing newline is the caller's habit from platform::Log; the sink adds its own
        for (char *p = line; *p != '\0'; ++p) {
            if (p[0] == '\n' && p[1] == '\0') {
                *p = '\0';
            }
        }
        sink_(user_, line);
    }

  private:
    Sink sink_ = nullptr;
    void *user_ = nullptr;
};

} // namespace game
