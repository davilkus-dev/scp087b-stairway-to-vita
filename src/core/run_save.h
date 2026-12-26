#pragma once

// The saved run (D-197, saving between floors): the bytes of its two files, the rule of the two slots and the copy the
// menu reads. Plain C++17, no Vita headers and no knowledge of what a run is: the state of the run is an opaque payload
// that game/run_snapshot.h writes and reads. The settings and the progress (core/save_data.h) are other files and are
// not touched by anything here, so a save of 1.0.0 or 1.1.0 stays as it is.
//
// THE FILE (little-endian, always kRunFileSize bytes, so that every write replaces the whole file):
//    0  char[4]  "S87R"
//    4  u16      version (kRunSaveVersion: raised whenever the payload, the map plan or an event changes what it means)
//    6  u16      header size (32)
//    8  u32      file size (kRunFileSize)
//   12  u32      CRC-32 of the whole file with these four bytes as zero
//   16  u32      sequence (every write adds one; the higher one is newer)
//   20  u16      payload size (0 for "no run")
//   22  u8       kind: 1 a run, 2 "no run" (a mark, see Drop)
//   23  u8       section, 24 u8 classic balance, 25 u8 zero, 26 u16 floor (what the menu shows), 28 u32 zero
//   32  payload, then zeros
//
// TWO FILES IN TURN (run_a.bin, run_b.bin). A run goes into the slot that is not the newest, so an interrupted or
// failed write leaves the save before it whole.
// REMOVING A RUN is a write too: a "no run" mark with the next sequence goes into the older slot, and from the moment it
// is stored the saved run is gone (the newest valid record says so); then the other slot gets one as well, so that no
// copy of the run stays on the card. Deleting two files would have a moment where the older of them is the newest save.

#include <cstddef>
#include <cstdint>

namespace core {

constexpr std::uint16_t kRunSaveVersion = 1;
constexpr std::size_t kRunHeaderSize = 32;
constexpr std::size_t kRunFileSize = 8192;
constexpr std::size_t kRunPayloadCapacity = kRunFileSize - kRunHeaderSize;
constexpr int kRunSlotCount = 2; // run_a.bin, run_b.bin

// What the menu says about a saved run without reading its payload.
struct RunInfo {
    std::uint8_t section = 0; // game::Section
    std::uint8_t classicBalance = 0;
    std::uint16_t floor = 0; // PlayerFloor at the save
};

enum class RunDecode { Run, NoRun, Damaged, OtherVersion };
const char *RunDecodeText(RunDecode status);

struct RunRecord {
    std::uint32_t sequence = 0;
    RunInfo info;
    std::size_t payloadSize = 0; // the payload is at file + kRunHeaderSize
};

// Writes kRunFileSize bytes into `file`. A null payload makes the "no run" mark. False if the payload is too large.
bool EncodeRunFile(const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize, std::uint32_t sequence,
                   std::uint8_t *file);
// Checks everything; `record` is written for Run and NoRun only.
RunDecode DecodeRunFile(const std::uint8_t *file, std::size_t size, RunRecord &record);

// Where the bytes live (platform/save_data.cpp on the Vita, a fake in the tests).
class RunStorage {
  public:
    enum class ReadStatus { Ok, Missing, Failed };
    virtual ~RunStorage() = default;
    virtual ReadStatus ReadRun(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) = 0;
    virtual bool WriteRun(int slot, const std::uint8_t *data, std::size_t size) = 0; // replaces the whole file
};

enum class RunLoad {
    None,        // no saved run, nothing to say
    Run,         // the newest valid record is a run
    Damaged,     // files are there and none can be read: tell the player once
    OtherVersion // files are there, whole, and written by another version of the game: tell the player once
};

// The rule of the two slots, synchronous: the platform runs it on its writer thread. `scratch` buffers are members so
// that no thread needs 16 KiB of stack.
class RunSlots {
  public:
    struct Report {
        RunStorage::ReadStatus read = RunStorage::ReadStatus::Missing;
        RunDecode decode = RunDecode::Damaged; // meaningful when read == Ok
        std::uint32_t sequence = 0;            // meaningful for Run and NoRun
        std::size_t bytes = 0;
    };

    // Reads both slots. For RunLoad::Run, `record` is filled and File() holds the bytes until the next call.
    RunLoad Load(RunStorage &storage, RunRecord &record);
    // Stores a run in the slot that is not the newest. On failure the newest slot is untouched and stays the newest.
    bool Store(RunStorage &storage, const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize);
    // Removes the run (see above). True once no slot of the card holds a run any more; false: call it again.
    bool Drop(RunStorage &storage);

    const std::uint8_t *File() const { return file_; }
    const Report &SlotReport(int slot) const { return reports_[slot]; }
    int CurrentSlot() const { return current_; }
    std::uint32_t Sequence() const { return sequence_; }
    int NextSlot() const { return current_ == 0 ? 1 : 0; }

  private:
    int current_ = -1;
    std::uint32_t sequence_ = 0;
    bool mayHoldRun_[kRunSlotCount] = {}; // the slot's file may hold a readable run
    Report reports_[kRunSlotCount];
    std::uint8_t file_[kRunFileSize];
    std::uint8_t other_[kRunFileSize];
};

// Whoever writes (platform::SaveData, its writer thread). Every call copies and returns at once.
class RunSaveSink {
  public:
    virtual ~RunSaveSink() = default;
    virtual void SubmitRun(const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize) = 0;
    virtual void SubmitRunDrop() = 0; // replaces a run that still waits to be written
    virtual bool RunWritePending() const = 0; // a submitted run is not on the card yet (the save icon); not for a drop
};

// The saved run as the game sees it, in memory: what Continue would load. Like core::Save(), it belongs to the
// SIMULATION thread after the boot. It never waits for the card.
class RunSaveState {
  public:
    // Boot, before the simulation thread runs. A run: its info and payload; else HasRun() is false. `notice` is what the
    // boot found, for the message on the menu (Damaged or OtherVersion), read once by TakeNotice.
    void Reset(RunLoad outcome, const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize);
    void SetSink(RunSaveSink *sink) { sink_ = sink; }

    bool HasRun() const { return size_ != 0; }
    const RunInfo &Info() const { return info_; }
    const std::uint8_t *Payload() const { return payload_; }
    std::size_t PayloadSize() const { return size_; }

    void Store(const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize);
    void Drop(); // nothing happens without a saved run
    bool Writing() const { return sink_ != nullptr && sink_->RunWritePending(); }
    RunLoad TakeNotice() {
        const RunLoad n = notice_;
        notice_ = RunLoad::None;
        return n;
    }

  private:
    RunSaveSink *sink_ = nullptr;
    RunInfo info_;
    std::size_t size_ = 0;
    RunLoad notice_ = RunLoad::None;
    std::uint8_t payload_[kRunPayloadCapacity];
};

RunSaveState &RunSave();

} // namespace core
