#pragma once

// Handles of the engine audio module (M4 step 4.3, D-141 Proposed). Plain C++: no SoLoud, no Vita headers.

#include <cstdint>

namespace audio {

// A loaded sound. 0 is "no sound": Blitz's LoadSound returns 0 when the file cannot be loaded and PlaySound(0) returns
// 0 (bbaudio.cpp:57-61); the entries of the packs are numbered from 1.
using SoundId = std::int32_t;
// A channel handle, what PlaySound / EmitSound return and ChannelPlaying / ChannelVolume / StopChannel take. 0 is "no
// channel" (bbaudio.cpp:71-74, 91-94, 101-103). A positive 31-bit value: bits 8..30 are a serial number that is never
// handed out twice in a row of 8,388,607 channels, bits 0..7 the slot of the channel table. A handle whose serial no
// longer matches its slot is stale and behaves as a finished channel (docs/DECISIONS.md D-141 item 4).
using ChannelId = std::int32_t;

constexpr unsigned kChannelSlots = 256; // channels that can be live or just finished at one time
constexpr unsigned kSlotBits = 8;       // log2(kChannelSlots)
constexpr std::uint32_t kSerialMask = 0x7FFFFF;
constexpr unsigned kMaxSounds = 256; // the English / Russian game set has 112 sound uses (docs/ASSETS.md)

constexpr ChannelId MakeChannelId(unsigned slot, std::uint32_t serial) {
    return static_cast<ChannelId>(((serial & kSerialMask) << kSlotBits) | slot);
}
constexpr unsigned SlotOf(ChannelId id) {
    return static_cast<unsigned>(id) & (kChannelSlots - 1);
}
constexpr std::uint32_t SerialOf(ChannelId id) {
    return (static_cast<std::uint32_t>(id) >> kSlotBits) & kSerialMask;
}
// Blitz hands the volume to FMOD as `volume * 255.0f` converted to an int parameter (gxaudio.cpp:25, gxsound.cpp:43):
// the float is truncated toward zero. FMOD's range is 0..255; a value outside it is clamped here (assumption A7,
// D-141: the game's own ChannelVolume(..., 25.0 / (dist * dist)) at game.bb:3373 exceeds 1 close to the enemy).
constexpr std::uint8_t ToVolume255(float volume) {
    const float scaled = volume * 255.0f;
    if (!(scaled > 0.0f)) { // also NaN
        return 0;
    }
    return scaled >= 255.0f ? std::uint8_t{255} : static_cast<std::uint8_t>(static_cast<int>(scaled));
}

// Serials start at 1 and skip 0 when they wrap, so a handle is never 0.
constexpr std::uint32_t NextSerial(std::uint32_t serial) {
    return (serial & kSerialMask) == kSerialMask ? 1u : (serial & kSerialMask) + 1u;
}

} // namespace audio
