#pragma once

// The command queue from the simulation thread (core 1) to the audio control thread (core 2): a fixed-size lock-free
// single-producer single-consumer ring (plan section 4 "Audio commands", D-116, D-141 item 5). Plain C++.
//
// The producer pushes the commands of one tick and publishes them together with Publish() at the end of the tick, so
// the consumer always applies whole ticks: the listener and the sources it is measured against come from the same
// tick. Nothing blocks and nothing allocates. When the ring is full the push fails and is counted, never silent: a
// failed control command is reported to the caller (PlaySound then returns 0, like Blitz when FMOD has no free
// channel, gxaudio.cpp:196-197), and position updates are dropped first (they are repeated every tick) so that a
// burst of them can never starve a Play or Stop.

#include "engine/audio/types.h"

#include <atomic>
#include <cstdint>

namespace audio {

enum class Op : std::uint8_t {
    Play,      // slot, serial, sound, volume255; flags: kPlayHasPosition + v[0..2] the position, kPlayNoFalloff
    Stop,      // slot, serial
    Volume,    // slot, serial, volume255 (ChannelVolume)
    Position,  // slot, serial, v[0..2] (an emitter that moved)
    Listener,  // v[0..2] position, v[3..5] forward, v[6..8] up (Listener::renderListener)
    LoopSound, // sound: LoopSound (loop mode of the sample)
    Options,   // v[0] rolloff factor, v[1] doppler scale, v[2] distance scale (CreateListener's arguments)
};

constexpr std::uint8_t kPlayHasPosition = 1; // Play: the sound is positioned (EmitSound) at v[0..2]
constexpr std::uint8_t kPlayNoFalloff = 2;   // Play: pan only, no distance attenuation (Engine::SoundNoFalloff)

struct Command {
    Op op = Op::Stop;
    std::uint8_t volume255 = 0; // 0..255 as FSOUND_SetVolume takes it (gxaudio.cpp:25)
    std::uint8_t flags = 0;
    std::uint8_t reserved = 0;
    std::uint16_t slot = 0;
    std::uint16_t epoch = 0; // Play: the stop generation it was requested in (Engine::StopAllChannels, A14)
    std::uint32_t serial = 0;
    SoundId sound = 0;
    float v[9] = {};
};
static_assert(sizeof(Command) == 52, "a command is 52 bytes: 512 of them are 26 KiB");

struct QueueStats {
    std::uint32_t pushed = 0;           // commands accepted
    std::uint32_t highWater = 0;        // most commands waiting at once
    std::uint32_t overflows = 0;        // control commands refused because the ring was full
    std::uint32_t positionsDropped = 0; // position updates refused because the ring was nearly full
};

class CommandQueue {
  public:
    static constexpr unsigned kCapacity = 512;         // power of two
    static constexpr unsigned kPositionHeadroom = 128; // free slots a position update must leave for control commands

    // --- producer: the simulation thread only --------------------------------------------------------------------
    bool Push(const Command &command) { return PushChecked(command, 1); }
    bool PushPosition(const Command &command) {
        if (PushChecked(command, kPositionHeadroom)) {
            return true;
        }
        positionsDropped_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    // Makes everything pushed so far visible to the consumer.
    void Publish() { published_.store(head_, std::memory_order_release); }

    // --- consumer: the audio control thread only -------------------------------------------------------------------
    // Takes the oldest published command.
    bool Pop(Command &out) {
        const std::uint32_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == published_.load(std::memory_order_acquire)) {
            return false;
        }
        out = slots_[tail & (kCapacity - 1)];
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }
    bool HasPublished() const {
        return tail_.load(std::memory_order_relaxed) != published_.load(std::memory_order_acquire);
    }

    QueueStats Stats() const {
        QueueStats s;
        s.pushed = pushed_.load(std::memory_order_relaxed);
        s.highWater = highWater_.load(std::memory_order_relaxed);
        s.overflows = overflows_.load(std::memory_order_relaxed);
        s.positionsDropped = positionsDropped_.load(std::memory_order_relaxed);
        return s;
    }

  private:
    // `reserve` free slots must remain after this push (1 = the push needs one slot).
    bool PushChecked(const Command &command, unsigned reserve) {
        const std::uint32_t used = head_ - tail_.load(std::memory_order_acquire);
        if (kCapacity - used < reserve) {
            if (reserve == 1) {
                overflows_.fetch_add(1, std::memory_order_relaxed);
            }
            return false;
        }
        slots_[head_ & (kCapacity - 1)] = command;
        ++head_;
        pushed_.fetch_add(1, std::memory_order_relaxed);
        if (used + 1 > highWater_.load(std::memory_order_relaxed)) {
            highWater_.store(used + 1, std::memory_order_relaxed);
        }
        return true;
    }

    Command slots_[kCapacity];
    std::uint32_t head_ = 0; // producer only: the next slot to write
    std::atomic<std::uint32_t> published_{0};
    std::atomic<std::uint32_t> tail_{0};
    std::atomic<std::uint32_t> pushed_{0};
    std::atomic<std::uint32_t> highWater_{0};
    std::atomic<std::uint32_t> overflows_{0};
    std::atomic<std::uint32_t> positionsDropped_{0};
};

} // namespace audio
