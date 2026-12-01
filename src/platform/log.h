#pragma once

#include <cstdio>

namespace platform {

class Log {
  public:
    enum class Mode { Replace, AppendRotating };

    explicit Log(const char *name, Mode mode = Mode::Replace);
    ~Log();
    Log(const Log &) = delete;
    Log &operator=(const Log &) = delete;

    void Write(const char *format, ...) __attribute__((format(printf, 2, 3)));
    void Flush();

  private:
    void Open();
    void Close();
    void CheckSize();
    void Rotate();

    const Mode mode_;
    std::FILE *file_ = nullptr;
    bool rotationPending_ = false;
    char path_[64];
    char buffer_[1024];
};

} // namespace platform
