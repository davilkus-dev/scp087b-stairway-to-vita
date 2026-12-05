#pragma once

// The save data on the Vita (M6 step 6.2, D-114, D-148 item 1, plan section 19): settings and progress through the
// system save data API (sceAppUtilSaveData*), so they show in Settings > Saved Data Management and in the system's
// backups. The layout, the CRC and the A/B rule are src/core/save_data.h (host-tested); this class is the system side.
// <psp2/...> headers are included in save_data.cpp only (layering rule 8).
//
// Threads. Load() runs on the main thread at boot, before the simulation thread exists. From then on the game talks to
// core::Save() (the in-memory state, simulation thread, no locks) and calls core::Save().Commit() at its commit
// moments; Commit hands a copy of the payload to Submit(), which only copies it under a short lock and wakes the WRITER
// THREAD
// ("save_writer", user core 0, the render thread's core: it sleeps in I/O, the simulation thread on core 1 never
// waits for a write). The writer encodes, writes the slot that is not the current one through
// sceAppUtilSaveDataDataSave, reads the file back and checks it, and logs one line to save.log. If more commits arrive
// while a write runs, only the newest payload is written next (coalesced). Flush() at quit waits for the last write.

#include "core/save_data.h"
#include "platform/log.h"
#include "platform/thread.h"

namespace platform {

class SaveData final : public core::SaveSink {
  public:
    SaveData();
    ~SaveData() override;
    SaveData(const SaveData &) = delete;
    SaveData &operator=(const SaveData &) = delete;

    // Boot, main thread, once. Initialises SceAppUtil, applies the developer marker file (below), reads both slots,
    // fills core::Save() (defaults on a first launch or when no slot is valid), connects it to this writer and starts
    // the writer thread. Logs to save.log. The caller shows the notice when the outcome is Damaged.
    core::LoadResult Load();

    // core::SaveSink: called by core::Save().Commit() on the simulation thread; copies, signals, returns.
    void Submit(const core::SavePayload &payload) override;

    // Waits (at most about 2 s) for the pending and the running write, then stops the writer thread. Main thread, at
    // quit. Safe to call twice.
    void Flush();

  private:
    struct Impl;
    Impl *impl_;
};

} // namespace platform
