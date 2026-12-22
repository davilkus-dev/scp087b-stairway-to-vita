#pragma once

#include <atomic>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <mutex>

namespace platform {

// One log file in ux0:data/DAVG00087/.
//
// At first Write and Flush go to the file on the calling thread. After Defer() (D-187) neither touches the card: the
// lines go into a bounded buffer in RAM and one writer thread, shared by the deferred logs, puts them in the file about
// 10 ms later. A card that is slow to answer then holds up no thread that draws, simulates or plays sound.
// What is lost against a write on the calling thread: the lines not yet written when the app crashes or is killed (about
// the last 10 ms; everything queued since the card stopped answering, if it has), and lines beyond the buffer while the
// card stands (the file says how many).
class Log {
  public:
    enum class Mode { Replace, AppendRotating };
    static constexpr std::size_t kDeferredBytes = 32 * 1024; // lines waiting for the writer; twice this much RAM
    static constexpr std::size_t kLineBytes = 1024;          // a longer line of a deferred log is cut

    explicit Log(const char *name, Mode mode = Mode::Replace);
    ~Log();
    Log(const Log &) = delete;
    Log &operator=(const Log &) = delete;

    void Write(const char *format, ...) __attribute__((format(printf, 2, 3)));
    void Flush(); // deferred: nothing to do, the writer flushes what it writes
    void Defer();
    // Returns once everything written so far is in the file (2 s at most): before the process is ended.
    void Sync();
    // The writer thread's: writes what is waiting.
    void Drain();

  private:
    void Open();
    void Close();
    void CheckSize();
    void Rotate();

    const Mode mode_;
    std::FILE *file_ = nullptr; // the writer thread's once deferred
    bool rotationPending_ = false;
    char path_[64];
    char buffer_[1024];
    std::mutex lock_; // held to copy lines, never across a file access of a deferred log
    std::atomic<bool> deferred_{false};
    std::unique_ptr<char[]> waiting_, writing_;
    std::size_t waitingBytes_ = 0;
    unsigned dropped_ = 0;
    bool busy_ = false; // the writer holds lines that are not in the file yet
};

} // namespace platform
