#pragma once

#include <cstdio>

namespace platform {

class Log {
  public:
    explicit Log(const char *name);
    ~Log();
    Log(const Log &) = delete;
    Log &operator=(const Log &) = delete;

    void Write(const char *format, ...) __attribute__((format(printf, 2, 3)));
    void Flush();

  private:
    std::FILE *file_ = nullptr;
    char buffer_[1024];
};

} // namespace platform
