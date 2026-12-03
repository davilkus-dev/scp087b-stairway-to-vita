#pragma once

// The `pcm` pack entry (type 2, docs/ASSETS.md "Short sounds: pcm", D-128): a 16-byte header and interleaved
// little-endian int16 samples. Plain C++. The Python twin of the rules is tests/audio_engine_port.py.

#include "engine/assets/bytes.h"

#include <cstddef>
#include <cstdint>

namespace audio {

constexpr std::size_t kPcmHeaderBytes = 16;

struct PcmHeader {
    std::uint32_t rate = 0;           // Hz of the samples
    std::uint32_t frames = 0;         // one frame = one sample per channel
    std::uint8_t channels = 0;        // 1 or 2
    std::uint16_t sourceChannels = 0; // channels of the Ogg the entry was made from
    std::uint32_t sourceRate = 0;
};

// Checks the entry against the layout. `tocFrames` and `tocRate` are the TOC's meta0 and meta1 and must agree. Returns
// nullptr if the entry is good, else a short fixed text.
inline const char *ParsePcmEntry(const std::uint8_t *data, std::size_t size, std::uint32_t tocFrames,
                                 std::uint32_t tocRate, PcmHeader &out) {
    if (size < kPcmHeaderBytes) {
        return "pcm entry shorter than its header";
    }
    out.rate = assets::ReadU32(data);
    out.frames = assets::ReadU32(data + 4);
    out.channels = data[8];
    const std::uint8_t format = data[9];
    out.sourceChannels = assets::ReadU16(data + 10);
    out.sourceRate = assets::ReadU32(data + 12);
    if (format != 0) {
        return "pcm sample format is not signed 16-bit";
    }
    if (out.channels != 1 && out.channels != 2) {
        return "pcm channel count is not 1 or 2";
    }
    if (out.sourceChannels != 1 && out.sourceChannels != 2) {
        return "pcm source channel count is not 1 or 2";
    }
    if (out.frames == 0 || out.rate < 8000 || out.rate > 96000) {
        return "pcm frame count or sample rate out of range";
    }
    if (out.frames > (0x7FFFFFFFu - kPcmHeaderBytes) / (static_cast<std::uint32_t>(out.channels) * 2u)) {
        return "pcm frame count too large";
    }
    if (size != kPcmHeaderBytes + static_cast<std::size_t>(out.frames) * out.channels * 2u) {
        return "pcm entry size differs from its header";
    }
    if (out.frames != tocFrames || out.rate != tocRate) {
        return "pcm header differs from the table of contents";
    }
    return nullptr;
}

} // namespace audio
