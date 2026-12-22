#include "log.h"

#include "platform/io_watch.h"
#include "platform/runtime.h"
#include "platform/thread.h"

#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>

#include <cstdarg>
#include <cstring>

namespace platform {
namespace {

constexpr char kDataDirectory[] = "ux0:data/DAVG00087";
constexpr long kRotationBytes = 256 * 1024;
// Short: a line not yet written when the app crashes or is killed is lost.
constexpr std::uint32_t kWriterPeriodUs = 10000;
constexpr int kMaxDeferred = 4;

// The writer of the deferred logs: it starts with the first and ends with the last.
std::mutex gListLock;  // the list; held only to read or change it, so that Defer never waits for the card
std::mutex gWriteLock; // held by the writer for a whole pass, so that a log cannot go away under it
Log *gDeferred[kMaxDeferred] = {};
int gDeferredCount = 0;
std::atomic<bool> gWriterStop{false};
Thread gWriter;

void WriterEntry(void *) {
    while (!gWriterStop.load(std::memory_order_acquire)) {
        {
            const std::lock_guard<std::mutex> writing(gWriteLock);
            Log *logs[kMaxDeferred];
            int count = 0;
            {
                const std::lock_guard<std::mutex> list(gListLock);
                for (; count < gDeferredCount; ++count) {
                    logs[count] = gDeferred[count];
                }
            }
            for (int i = 0; i < count; ++i) {
                logs[i]->Drain();
            }
        }
        SleepMicros(kWriterPeriodUs);
    }
}

} // namespace

Log::Log(const char *name, Mode mode) : mode_(mode) {
    sceIoMkdir(kDataDirectory, 0777);
    std::snprintf(path_, sizeof(path_), "%s/%s", kDataDirectory, name);
    Open();
}

Log::~Log() {
    if (deferred_.load()) {
        Sync();
        bool last = false;
        {
            const std::lock_guard<std::mutex> writing(gWriteLock);
            const std::lock_guard<std::mutex> list(gListLock);
            for (int i = 0; i < gDeferredCount; ++i) {
                if (gDeferred[i] == this) {
                    gDeferred[i] = gDeferred[--gDeferredCount];
                    last = gDeferredCount == 0;
                    break;
                }
            }
        }
        if (last) {
            gWriterStop.store(true, std::memory_order_release);
            gWriter.Join();
        }
    }
    Close();
}

void Log::Open() {
    const bool append = mode_ == Mode::AppendRotating;
    file_ = std::fopen(path_, append ? "a" : "w");
    if (file_ != nullptr) {
        std::setvbuf(file_, buffer_, _IOFBF, sizeof(buffer_));
        if (append) {
            if (std::fseek(file_, 0, SEEK_END) != 0) {
                Close();
                return;
            }
            CheckSize();
        }
    }
}

void Log::Close() {
    if (file_ != nullptr) {
        std::fclose(file_);
        file_ = nullptr;
    }
}

void Log::CheckSize() {
    const long size = std::ftell(file_);
    if (size < 0) {
        Close();
        return;
    }
    rotationPending_ = size >= kRotationBytes;
}

void Log::Rotate() {
    Close();
    rotationPending_ = false;
    char previousPath[sizeof(path_) + 2];
    std::snprintf(previousPath, sizeof(previousPath), "%s.1", path_);
    sceIoRemove(previousPath);
    // Keep the current file in place if rotation fails, and stop appending to it.
    if (sceIoRename(path_, previousPath) >= 0) {
        Open();
    }
}

void Log::Write(const char *format, ...) {
    std::va_list args;
    va_start(args, format);
    std::unique_lock<std::mutex> lock(lock_);
    if (!deferred_.load(std::memory_order_acquire)) { // looked at under the lock: Defer changes it there
        // Rotate before the next event so each flushed event stays together in one file.
        if (rotationPending_) {
            Rotate();
        }
        if (file_ != nullptr) {
            std::vfprintf(file_, format, args);
        }
        va_end(args);
        return;
    }
    lock.unlock();
    char line[kLineBytes];
    const int wanted = std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (wanted <= 0) {
        return;
    }
    std::size_t length = static_cast<std::size_t>(wanted);
    if (length >= sizeof(line)) {
        length = sizeof(line) - 1;
        line[length - 1] = '\n';
    }
    lock.lock();
    if (waitingBytes_ + length > kDeferredBytes) {
        ++dropped_;
        return;
    }
    std::memcpy(waiting_.get() + waitingBytes_, line, length);
    waitingBytes_ += length;
}

void Log::Flush() {
    if (deferred_.load(std::memory_order_acquire)) {
        return; // without the lock: nothing to do
    }
    const std::lock_guard<std::mutex> lock(lock_);
    if (!deferred_.load(std::memory_order_acquire) && file_ != nullptr) {
        const int result = std::fflush(file_);
        if (mode_ == Mode::AppendRotating) {
            if (result == 0) {
                CheckSize();
            } else {
                Close();
            }
        }
    }
}

void Log::Defer() {
    if (deferred_.load(std::memory_order_acquire)) {
        return;
    }
    Flush();
    const std::lock_guard<std::mutex> list(gListLock);
    if (gDeferredCount >= kMaxDeferred) {
        return;
    }
    if (gDeferredCount == 0) {
        gWriterStop.store(false, std::memory_order_release);
        if (!gWriter.Start("log_writer", 2, &WriterEntry, nullptr)) {
            return; // the log stays on the calling thread
        }
    }
    {
        const std::lock_guard<std::mutex> lock(lock_);
        waiting_.reset(new char[kDeferredBytes]);
        writing_.reset(new char[kDeferredBytes]);
        deferred_.store(true, std::memory_order_release);
    }
    gDeferred[gDeferredCount++] = this;
}

void Log::Drain() {
    std::size_t bytes = 0;
    unsigned dropped = 0;
    {
        const std::lock_guard<std::mutex> lock(lock_);
        bytes = waitingBytes_;
        dropped = dropped_;
        if (bytes == 0 && dropped == 0) {
            return;
        }
        waiting_.swap(writing_);
        waitingBytes_ = 0;
        dropped_ = 0;
        busy_ = true;
    }
    const std::uint64_t start = MonotonicMicros();
    if (rotationPending_) {
        Rotate();
    }
    if (file_ != nullptr) {
        std::fwrite(writing_.get(), 1, bytes, file_);
        if (dropped != 0) {
            std::fprintf(file_, "LOG: %u lines dropped (the writer's buffer was full)\n", dropped);
        }
        const int result = std::fflush(file_);
        if (mode_ == Mode::AppendRotating) {
            if (result == 0) {
                CheckSize();
            } else {
                Close();
            }
        }
    }
    NoteFileAccess("write", path_, static_cast<std::uint32_t>(bytes), start);
    const std::lock_guard<std::mutex> lock(lock_);
    busy_ = false;
}

void Log::Sync() {
    if (!deferred_.load(std::memory_order_acquire)) {
        Flush();
        return;
    }
    for (int i = 0; i < 2000; ++i) {
        {
            const std::lock_guard<std::mutex> lock(lock_);
            if (waitingBytes_ == 0 && !busy_) {
                return;
            }
        }
        SleepMicros(1000);
    }
}

} // namespace platform
