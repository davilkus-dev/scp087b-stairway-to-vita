#pragma once

// Channel handles and the mirrored channel state (plan section 4, D-141 items 3 and 4). Plain C++.
//
// Blitz hands out a gxChannel pointer for every PlaySound / EmitSound (gxaudio.cpp:146-171, 194-207) and asks FMOD
// whether the channel is still playing (gxaudio.cpp:33-35). Here the simulation thread owns a table of kChannelSlots
// records and answers ChannelPlaying itself, without ever calling SoLoud:
//
//   * PlaySound takes a free slot, gives it a new serial number and marks it live BEFORE the command is queued. So a
//     channel started in this tick reads as playing in this tick, whatever the audio thread has done so far.
//   * The audio thread writes the serial of a channel that has ended (finished or stopped) into the Mirror. The
//     simulation thread calls a channel finished when the Mirror holds exactly its serial, or when it stopped it
//     itself. The audio thread can only write a serial after it has processed that channel's Play command, so a
//     finished mark is always true.
//   * A slot is reused only when the simulation thread knows its channel is over, and the Stop command (if any) is
//     queued before the new Play, so the audio thread sees them in that order.
//   * A handle is (serial, slot); a handle whose serial is not the slot's current one is stale: ChannelPlaying false,
//     StopChannel and ChannelVolume do nothing. Serials are not reused for 8,388,607 channels (Blitz's own pointers
//     are reused after 4096).

#include "engine/audio/types.h"

#include <atomic>
#include <cstdint>

namespace audio {

// Written by the audio thread, read by the simulation thread.
class Mirror {
  public:
    void MarkEnded(unsigned slot, std::uint32_t serial) { ended_[slot].store(serial, std::memory_order_release); }
    std::uint32_t Ended(unsigned slot) const { return ended_[slot].load(std::memory_order_acquire); }

  private:
    std::atomic<std::uint32_t> ended_[kChannelSlots] = {}; // serial of the last channel that ended in the slot
};

// The simulation thread's records. Not thread-safe by itself: one thread.
class ChannelTable {
  public:
    explicit ChannelTable(const Mirror &mirror) : mirror_(mirror) {}

    struct Resolved {
        unsigned slot = 0;
        std::uint32_t serial = 0;
    };

    // A free slot with a new serial, marked live; 0 when every slot holds a live channel (counted).
    ChannelId Allocate(SoundId sound);
    // Undoes Allocate when the Play command could not be queued.
    void Release(ChannelId id);

    // True for a live channel (started, not stopped, not reported ended); fills `out`.
    bool Resolve(ChannelId id, Resolved &out) const;
    bool IsPlaying(ChannelId id) const {
        Resolved ignored;
        return Resolve(id, ignored);
    }
    // StopChannel: the channel is over for the simulation thread at once. True if it was live.
    bool MarkStopped(ChannelId id);
    // Engine::StopAllChannels (A14): every live channel is over for the simulation thread. Returns how many were live.
    unsigned StopAll();
    SoundId SoundOf(ChannelId id) const;

    unsigned LiveCount() const;
    std::uint32_t NoSlotCount() const { return noSlot_; }

  private:
    struct Record {
        std::uint32_t serial = 0;
        SoundId sound = 0;
        bool live = false;
    };
    bool LiveAt(unsigned slot) const { return records_[slot].live && mirror_.Ended(slot) != records_[slot].serial; }

    const Mirror &mirror_;
    Record records_[kChannelSlots];
    unsigned next_ = 0; // where the next search starts (round robin: a slot rests as long as possible)
    std::uint32_t serial_ = 0;
    std::uint32_t noSlot_ = 0;
};

inline ChannelId ChannelTable::Allocate(SoundId sound) {
    for (unsigned i = 0; i < kChannelSlots; ++i) {
        const unsigned slot = (next_ + i) % kChannelSlots;
        if (LiveAt(slot)) {
            continue;
        }
        next_ = (slot + 1) % kChannelSlots;
        serial_ = NextSerial(serial_);
        records_[slot].serial = serial_;
        records_[slot].sound = sound;
        records_[slot].live = true;
        return MakeChannelId(slot, serial_);
    }
    ++noSlot_;
    return 0;
}

inline void ChannelTable::Release(ChannelId id) {
    Resolved r;
    if (Resolve(id, r)) {
        records_[r.slot].live = false;
    }
}

inline bool ChannelTable::Resolve(ChannelId id, Resolved &out) const {
    if (id <= 0) {
        return false;
    }
    const unsigned slot = SlotOf(id);
    const std::uint32_t serial = SerialOf(id);
    if (serial == 0 || records_[slot].serial != serial || !LiveAt(slot)) {
        return false;
    }
    out.slot = slot;
    out.serial = serial;
    return true;
}

inline bool ChannelTable::MarkStopped(ChannelId id) {
    Resolved r;
    if (!Resolve(id, r)) {
        return false;
    }
    records_[r.slot].live = false;
    return true;
}

inline unsigned ChannelTable::StopAll() {
    unsigned stopped = 0;
    for (unsigned slot = 0; slot < kChannelSlots; ++slot) {
        if (LiveAt(slot)) {
            records_[slot].live = false;
            ++stopped;
        }
    }
    return stopped;
}

inline SoundId ChannelTable::SoundOf(ChannelId id) const {
    Resolved r;
    return Resolve(id, r) ? records_[r.slot].sound : 0;
}

inline unsigned ChannelTable::LiveCount() const {
    unsigned n = 0;
    for (unsigned slot = 0; slot < kChannelSlots; ++slot) {
        n += LiveAt(slot) ? 1u : 0u;
    }
    return n;
}

} // namespace audio
