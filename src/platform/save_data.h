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
//
// THE SAVED RUN (D-197, core/run_save.h) goes the same way through the same thread: run_a.bin and run_b.bin, always
// core::kRunFileSize bytes. Load() reads them too and fills core::RunSave(). The writer does the run's work BEFORE a
// waiting settings / progress write, so that a death removes the saved run first. A removal that fails is tried again:
// three times half a second apart, then at every later wake; a run that could not be stored is not (the save before it
// stays, the next safe point writes again). A removal that is still owed when a newer run arrives is settled by that
// run once it is stored (the newest record wins), and carried out if the store fails.

#include "core/run_save.h"
#include "core/save_data.h"
#include "platform/log.h"
#include "platform/thread.h"

namespace platform {

class SaveData final : public core::SaveSink, public core::RunSaveSink {
  public:
    SaveData();
    ~SaveData() override;
    SaveData(const SaveData &) = delete;
    SaveData &operator=(const SaveData &) = delete;

    // Boot, main thread, once. Initialises SceAppUtil, applies the developer marker file (below), reads both slots,
    // fills core::Save() (defaults on a first launch or when no slot is valid), connects it to this writer and starts
    // the writer thread. Logs to save.log. The caller shows the notice when the outcome is Damaged. The saved run's two
    // files are read as well (core::RunSave(), which keeps its own notice for the main menu); files that hold no readable
    // run are replaced by "no run" marks, so that the player is told once.
    core::LoadResult Load();

    // core::SaveSink: called by core::Save().Commit() on the simulation thread; copies, signals, returns.
    void Submit(const core::SavePayload &payload) override;

    // core::RunSaveSink: called by core::RunSave() on the simulation thread; copies, signals, returns.
    void SubmitRun(const core::RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize) override;
    void SubmitRunDrop() override;
    bool RunWritePending() const override; // any thread

    // Waits (at most about 2 s) for the pending and the running write, then stops the writer thread. Main thread, at
    // quit. Safe to call twice.
    void Flush();

  private:
    struct Impl;
    Impl *impl_;
};

} // namespace platform
