#pragma once

// Triple buffer between the simulation thread (writer, core 1) and the render thread (reader, core 0) (D-116).
// One atomic word holds the index of the "middle" buffer and a dirty bit; each side owns one more buffer.
//   writer: fill Back(), then Publish():   old = middle.exchange(back | dirty); back = old & 3
//   reader: Acquire(): if dirty, old = middle.exchange(front); front = old & 3; returns Front()
// Nobody waits and nothing is allocated after construction. The reader sees the newest completed publish, and a
// buffer is never modified while the reader holds it, because the writer only ever writes its own buffer.
//
// `T` must be default constructible; before the first Publish the reader's Front() is a default T.

#include "engine/scene/snapshot.h"

#include <atomic>

namespace scene {

template <typename T> class TripleBuffer {
  public:
    // Writer side.
    T &Back() { return buffers_[back_]; }
    void Publish() {
        const unsigned old = middle_.exchange(back_ | kDirty, std::memory_order_acq_rel);
        back_ = old & kIndexMask;
    }
    // Reader side. True if a newer buffer than at the previous call was taken.
    bool Acquire() {
        if ((middle_.load(std::memory_order_relaxed) & kDirty) == 0) {
            return false;
        }
        const unsigned old = middle_.exchange(front_, std::memory_order_acq_rel);
        front_ = old & kIndexMask;
        return true;
    }
    const T &Front() const { return buffers_[front_]; }

  private:
    static constexpr unsigned kDirty = 4;
    static constexpr unsigned kIndexMask = 3;
    T buffers_[3];
    std::atomic<unsigned> middle_{1}; // buffer 1 is the middle one, 0 is the writer's, 2 the reader's
    unsigned back_ = 0;               // writer thread only
    unsigned front_ = 2;              // reader thread only
};

using SnapshotExchange = TripleBuffer<Snapshot>;

} // namespace scene
