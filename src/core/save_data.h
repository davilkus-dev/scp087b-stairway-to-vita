#pragma once

// Settings and progress as the game keeps them, and the bytes of the save file (M6 step 6.2, plan section 19, D-114,
// D-148 item 1). Plain C++17: no Vita headers. The Vita side (the system save data API, the writer thread, the dialog)
// is platform/save_data.h; this file is everything that can be proven on a host (tests/test_save_data.py).
//
// THE FILE (little-endian, fixed size 137 bytes, version 1). Written and read field by field at the offsets below;
// the C structs of plan section 19 are NEVER copied to or from the file (their fields are not aligned and sizeof would
// differ, D-148 item 1):
//
//   header  32 bytes      0  char[4]  "S087"
//                         4  u16      version (1)
//                         6  u16      headerSize (32)
//                         8  u32      payloadSize (105)
//                        12  u32      sequence (every write adds one; the higher one is newer)
//                        16  u32      CRC-32 of the payload (zlib / IEEE 802.3: reflected 0xEDB88320, init and final
//                                     xor 0xFFFFFFFF; Python zlib.crc32)
//                        20  u8[12]   reserved, zero
//   payload 105 bytes    32  settings (41 bytes), 73  progress (64 bytes); the offsets of every field are the kOff*
//                        constants of save_data.cpp and the table in docs/ARCHITECTURE.md "Save data". The LAST 31 bytes
//                        (file 106..136, reserved in the progress block before) are the multiplayer settings (D-200)
//
// Two files alternate (save_a.bin, save_b.bin): a write goes to the slot that is NOT the newest valid one, so a power
// loss in the middle of a write leaves the other slot whole. A load takes the valid slot with the higher sequence.

#include <cstddef>
#include <cstdint>

namespace core {

// --- what the game sees -----------------------------------------------------------------------------------------
enum class Language : std::uint8_t { Auto = 0, English = 1, Russian = 2 };
enum class PowerMode : std::uint8_t { Performance = 0, BatterySaver = 1 }; // D-108: 60 fps / 30 fps profile

struct SaveSettings {
    std::uint8_t language = 0;    // Language
    std::uint8_t powerMode = 0;   // PowerMode: the Mode setting of plan 15.3, replaces the M1 options.ini clock_profile
    std::uint8_t invertLookY = 0; // options.ini "invert mouse y" (game.bb:45)
    std::uint8_t skipIntro = 0;   // options.ini "skipintro" (game.bb:49)
    std::int16_t brightness = 80; // options.ini "brightness" = 80 (the shipped file), clamped 10..150 (game.bb:46)
    std::uint16_t gammaX100 = 100;   // display gamma 0.80..1.60 in hundredths (D-148 item 6); 1.00 = no change
    float lookSensitivity = 0.75f;   // options.ini "sensitivity" = 0.75; the game clamps 0.1..10 (game.bb:949)
    std::uint8_t deadZoneUnused = 0; // the dead zone is fixed since 2026-12-03; the byte stays so the layout is stable
    std::uint8_t volMaster = 100, volMusic = 100, volEffects = 100; // 0..100 percent
    std::uint8_t unlockAllSections = 0;                             // P-06
    std::uint8_t controlHintsShown = 0;                             // D-105: first-playthrough hints already shown
    std::uint8_t calibrationDone = 0;                               // first-launch gamma screen shown (post-port)
    // D-195: "Classic balance": the events use the original's numbers. A file written before the field existed has a
    // zero here (the reserved bytes are zero), which is the default, the rebalanced numbers.
    std::uint8_t classicBalance = 0;
};

struct SaveProgress {
    std::uint8_t reachedLowerSector = 0; // options.ini sector = "Lower" (game.bb:3646-3647)
    std::uint8_t reachedSecondArea = 0;  // options.ini area = "The Second" (game.bb:4040-4041)
    // INVARIANT (D-186): reachedSecondArea != 0 means reachedLowerSector != 0 (RepairProgress).
    std::uint8_t lastSection = 0; // 0 upper, 1 lower, 2 second (the menu's default)
    std::uint8_t introSeen = 0;
    std::uint32_t endingsSeen = 0; // bit 0 ENDING, bit 1 ENDING_2
    std::uint32_t deaths = 0, runsStarted = 0;
    std::uint32_t deepestFloor = 0;
};

// D-200: what the Multiplayer pages remember (options.ini "multiplayer": name, ip, scare cooldown; game.bb:226-236).
// All zero in a file written before the fields existed: no name yet, no address yet, the original's 30 seconds.
constexpr std::size_t kPlayerNameBytes = 24; // 12 characters (game.bb:214) of at most 2 bytes; no zero when full
struct SaveMultiplayer {
    char name[kPlayerNameBytes + 1] = {}; // UTF-8, always ends with a zero here; empty: the default name
    std::uint32_t address = 0;            // the last address joined by hand, a.b.c.d as (a << 24 | ... | d); 0: none
    std::uint16_t port = 0;
    std::uint8_t scareCooldown = 0; // seconds between two scares in a game we host, 5..240; 0: 30, the original's
};

struct SavePayload {
    SaveSettings settings;
    SaveProgress progress;
    SaveMultiplayer multiplayer;
};

bool operator==(const SaveSettings &a, const SaveSettings &b);
inline bool operator!=(const SaveSettings &a, const SaveSettings &b) {
    return !(a == b);
}
bool operator==(const SaveProgress &a, const SaveProgress &b);
inline bool operator!=(const SaveProgress &a, const SaveProgress &b) {
    return !(a == b);
}
bool operator==(const SaveMultiplayer &a, const SaveMultiplayer &b);
inline bool operator!=(const SaveMultiplayer &a, const SaveMultiplayer &b) {
    return !(a == b);
}

// The defaults of every field (the values above): what a first launch and a damaged save start with.
SavePayload DefaultPayload();
// The second area is only reached through the lower sector: an unlocked second area unlocks the lower sector (D-186).
// True if `progress` broke that and was repaired. Sanitize calls it.
bool RepairProgress(SaveProgress &progress);
// Clamps every field to its range (booleans to 0/1, enums to a known value, brightness 10..150, gamma 80..160,
// sensitivity 0.1..10 and a NaN to 0.75, volumes 0..100, lastSection 0..2, endingsSeen to its two bits; the player's
// name: valid UTF-8 without control characters, cut on a character; scareCooldown 0 or 5..240). A loaded
// file passes through it, so a value from a newer or corrupted-but-valid file never breaks the game.
void Sanitize(SavePayload &payload);

// --- the bytes -----------------------------------------------------------------------------------------------------
constexpr std::size_t kHeaderSize = 32;
constexpr std::size_t kSettingsSize = 41;
constexpr std::size_t kProgressSize = 64;
constexpr std::size_t kPayloadSize = kSettingsSize + kProgressSize; // 105
constexpr std::size_t kFileSize = kHeaderSize + kPayloadSize;       // 137
constexpr std::uint16_t kVersion = 1;

std::uint32_t Crc32(const std::uint8_t *data, std::size_t size);
// Writes the 137 bytes of `out` (header with `sequence` and the CRC, then the payload; reserved bytes zero).
void EncodeSave(const SavePayload &payload, std::uint32_t sequence, std::uint8_t out[kFileSize]);

enum class DecodeStatus { Ok, TooShort, BadMagic, BadVersion, BadHeaderSize, BadPayloadSize, BadCrc };
const char *DecodeStatusText(DecodeStatus status);
// Checks magic, version, header size, payload size and CRC; on Ok `payload` holds the sanitized fields and `sequence`
// the header's. `payload` and `sequence` are not touched on any other status. Bytes after kFileSize are ignored.
// `repaired` (optional, set on Ok only): the file broke the progress invariant (RepairProgress) and `payload` does not.
DecodeStatus DecodeSave(const std::uint8_t *data, std::size_t size, SavePayload &payload, std::uint32_t &sequence,
                        bool *repaired = nullptr);

// --- the two slots ------------------------------------------------------------------------------------------------
constexpr int kSlotCount = 2; // save_a.bin, save_b.bin

enum class ReadStatus { Ok, Missing, Failed }; // Missing: the file does not exist; Failed: any other error

// Where the bytes live (platform/save_data.cpp on the Vita, a fake in the host tests).
class SaveStorage {
  public:
    virtual ~SaveStorage() = default;
    // Reads up to `capacity` bytes of slot 0 (save_a.bin) or 1 (save_b.bin) and says how many came.
    virtual ReadStatus Read(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) = 0;
    // Replaces the whole file of the slot with `size` bytes. True if it is stored.
    virtual bool Write(int slot, const std::uint8_t *data, std::size_t size) = 0;
};

enum class LoadOutcome {
    Loaded,      // at least one slot was valid: payload = the one with the higher sequence
    FirstLaunch, // both files are missing: defaults, nothing to tell the player
    Damaged      // no valid slot and at least one file exists: defaults, tell the player once
};

struct SlotReport {
    ReadStatus read = ReadStatus::Missing;
    DecodeStatus decode = DecodeStatus::TooShort; // meaningful when read == Ok
    std::uint32_t sequence = 0;                   // meaningful when decode == Ok
    std::size_t bytes = 0;
    bool repaired = false; // meaningful when decode == Ok: the progress was repaired on load (D-186)
};

struct LoadResult {
    LoadOutcome outcome = LoadOutcome::FirstLaunch;
    int slot = -1;              // the slot the payload came from, -1 for the defaults
    std::uint32_t sequence = 0; // its sequence
    bool repaired = false;      // the payload was repaired: the caller writes it back once (D-186)
    SlotReport slots[kSlotCount];
};

// The A/B rule, synchronous (the platform wrapper runs Write on its writer thread). One instance per process.
class SaveSlots {
  public:
    // Reads both slots, takes the valid one with the higher sequence (equal sequences: slot A). `payload` gets the
    // defaults when no slot is valid. Remembers which slot is current.
    LoadResult Load(SaveStorage &storage, SavePayload &payload);
    // Encodes `payload` with the next sequence and stores it in the slot that is NOT current. On success that slot
    // becomes current. On failure nothing changes (the current slot stays whole; the next call tries the same slot).
    bool Write(SaveStorage &storage, const SavePayload &payload);

    int CurrentSlot() const { return current_; }
    std::uint32_t Sequence() const { return sequence_; }
    // The slot the next Write goes to.
    int NextSlot() const { return current_ == 0 ? 1 : 0; }

  private:
    int current_ = -1;
    std::uint32_t sequence_ = 0;
};

// --- the API of the rest of the game ----------------------------------------------------------------------------
// Whoever stores a committed copy (platform::SaveData hands it to its writer thread). Submit may be called from the
// simulation thread and must return quickly.
class SaveSink {
  public:
    virtual ~SaveSink() = default;
    virtual void Submit(const SavePayload &payload) = 0;
};

// The settings and progress in memory, with a dirty flag. After boot it belongs to the SIMULATION thread (the menus and
// the game run there): no locking. Setters change the memory and set `dirty` only when the value really changes;
// nothing is written until Commit(), which the callers place at the moments the plan names (leaving Settings, the
// progress events of the original, a run's start and end), never per frame.
class SaveState {
  public:
    const SaveSettings &Settings() const { return payload_.settings; }
    const SaveProgress &Progress() const { return payload_.progress; }
    const SavePayload &Payload() const { return payload_; }
    bool Dirty() const { return dirty_; }

    // Boot only (the load): replaces everything and clears the dirty flag.
    void Reset(const SavePayload &payload);
    void SetSink(SaveSink *sink) { sink_ = sink; }

    // Settings: the whole struct, sanitized.
    void SetSettings(const SaveSettings &settings);
    const SaveMultiplayer &Multiplayer() const { return payload_.multiplayer; }
    void SetMultiplayer(const SaveMultiplayer &multiplayer); // the whole struct, sanitized (D-200)

    // Progress; each marks dirty only when it changes something.
    void MarkReachedLowerSector();
    void MarkReachedSecondArea();
    void MarkEnding(unsigned bit); // 0 ENDING, 1 ENDING_2
    void MarkIntroSeen();
    void SetLastSection(unsigned section); // 0 upper, 1 lower, 2 second
    void CountRunStarted();
    void CountDeath();
    void NoteFloor(unsigned floor); // deepestFloor = max(deepestFloor, floor)

    // Marks the state dirty without changing it: the boot asks for a write after a first launch (creates the files) and
    // after a damaged load (replaces the damaged files, so the notice is not shown again).
    void RequestWrite() { Touch(); }

    // Hands a copy to the sink and clears the dirty flag, if there is something to write. False when clean (nothing is
    // written) or when there is no sink (the flag is then kept).
    bool Commit();

  private:
    void Touch() { dirty_ = true; }
    SavePayload payload_ = DefaultPayload();
    SaveSink *sink_ = nullptr;
    bool dirty_ = false;
};

// The one SaveState of the process. Boot loads it (main thread, before the simulation thread starts); then the
// simulation thread uses it.
SaveState &Save();

} // namespace core
