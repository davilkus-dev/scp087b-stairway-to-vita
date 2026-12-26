#include "core/run_save.h"

#include "core/save_data.h" // Crc32

#include <cstring>

namespace core {
namespace {

constexpr char kMagic[4] = {'S', '8', '7', 'R'};
constexpr std::size_t kOffVersion = 4, kOffHeaderSize = 6, kOffFileSize = 8, kOffCrc = 12, kOffSequence = 16,
                      kOffPayloadSize = 20, kOffKind = 22, kOffSection = 23, kOffClassic = 24, kOffFloor = 26;
constexpr std::uint8_t kKindRun = 1, kKindNoRun = 2;

void Put16(std::uint8_t *p, unsigned v) {
    p[0] = static_cast<std::uint8_t>(v);
    p[1] = static_cast<std::uint8_t>(v >> 8);
}
void Put32(std::uint8_t *p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        p[i] = static_cast<std::uint8_t>(v >> (8 * i));
    }
}
unsigned Get16(const std::uint8_t *p) {
    return static_cast<unsigned>(p[0]) | (static_cast<unsigned>(p[1]) << 8);
}
std::uint32_t Get32(const std::uint8_t *p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

} // namespace

const char *RunDecodeText(RunDecode status) {
    switch (status) {
    case RunDecode::Run:
        return "a run";
    case RunDecode::NoRun:
        return "no run";
    case RunDecode::Damaged:
        return "damaged";
    case RunDecode::OtherVersion:
        return "other version";
    }
    return "?";
}

bool EncodeRunFile(const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize, std::uint32_t sequence,
                   std::uint8_t *file) {
    if (payload == nullptr) {
        payloadSize = 0;
    } else if (payloadSize == 0 || payloadSize > kRunPayloadCapacity) {
        return false;
    }
    std::memset(file, 0, kRunFileSize);
    std::memcpy(file, kMagic, sizeof kMagic);
    Put16(file + kOffVersion, kRunSaveVersion);
    Put16(file + kOffHeaderSize, kRunHeaderSize);
    Put32(file + kOffFileSize, kRunFileSize);
    Put32(file + kOffSequence, sequence);
    Put16(file + kOffPayloadSize, static_cast<unsigned>(payloadSize));
    file[kOffKind] = payload != nullptr ? kKindRun : kKindNoRun;
    if (payload != nullptr) {
        file[kOffSection] = info.section;
        file[kOffClassic] = info.classicBalance;
        Put16(file + kOffFloor, info.floor);
        std::memcpy(file + kRunHeaderSize, payload, payloadSize);
    }
    Put32(file + kOffCrc, Crc32(file, kRunFileSize)); // the field is still zero
    return true;
}

RunDecode DecodeRunFile(const std::uint8_t *file, std::size_t size, RunRecord &record) {
    if (size < kRunHeaderSize || std::memcmp(file, kMagic, sizeof kMagic) != 0) {
        return RunDecode::Damaged;
    }
    const std::uint32_t fileSize = Get32(file + kOffFileSize);
    const unsigned version = Get16(file + kOffVersion);
    if (fileSize < kRunHeaderSize || fileSize > size) {
        return RunDecode::Damaged; // cut short, or the field itself is damaged
    }
    static const std::uint8_t kZero[4] = {};
    // CRC-32 of the file with its own field as zero, without a copy: it is computed in one pass over three parts
    std::uint32_t crc = 0xFFFFFFFFu;
    const auto feed = [&crc](const std::uint8_t *data, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) {
            crc ^= data[i];
            for (int bit = 0; bit < 8; ++bit) {
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
        }
    };
    feed(file, kOffCrc);
    feed(kZero, sizeof kZero);
    feed(file + kOffCrc + 4, fileSize - kOffCrc - 4);
    if (Get32(file + kOffCrc) != ~crc) {
        return RunDecode::Damaged;
    }
    if (version != kRunSaveVersion) {
        return RunDecode::OtherVersion; // whole, and not ours to read
    }
    const std::uint8_t kind = file[kOffKind];
    const std::size_t payloadSize = Get16(file + kOffPayloadSize);
    if (Get16(file + kOffHeaderSize) != kRunHeaderSize || fileSize != kRunFileSize ||
        payloadSize > kRunPayloadCapacity || (kind != kKindRun && kind != kKindNoRun) ||
        (kind == kKindRun) != (payloadSize != 0)) {
        return RunDecode::Damaged;
    }
    record.sequence = Get32(file + kOffSequence);
    record.info.section = file[kOffSection];
    record.info.classicBalance = file[kOffClassic];
    record.info.floor = static_cast<std::uint16_t>(Get16(file + kOffFloor));
    record.payloadSize = payloadSize;
    return kind == kKindRun ? RunDecode::Run : RunDecode::NoRun;
}

RunLoad RunSlots::Load(RunStorage &storage, RunRecord &record) {
    current_ = -1;
    sequence_ = 0;
    RunRecord best;
    bool bestIsRun = false, damaged = false, otherVersion = false;
    for (int slot = 0; slot < kRunSlotCount; ++slot) {
        Report &r = reports_[slot];
        r = Report{};
        std::size_t got = 0;
        r.read = storage.ReadRun(slot, other_, kRunFileSize, got);
        r.bytes = got;
        // a slot that could not be read or that holds another version's file is overwritten by Drop as well
        mayHoldRun_[slot] = r.read != RunStorage::ReadStatus::Missing;
        if (r.read != RunStorage::ReadStatus::Ok) {
            damaged = damaged || r.read == RunStorage::ReadStatus::Failed;
            continue;
        }
        RunRecord rec;
        r.decode = DecodeRunFile(other_, got, rec);
        if (r.decode == RunDecode::Damaged || r.decode == RunDecode::OtherVersion) {
            damaged = damaged || r.decode == RunDecode::Damaged;
            otherVersion = otherVersion || r.decode == RunDecode::OtherVersion;
            continue;
        }
        r.sequence = rec.sequence;
        mayHoldRun_[slot] = r.decode == RunDecode::Run;
        if (current_ < 0 || rec.sequence > sequence_) {
            current_ = slot;
            sequence_ = rec.sequence;
            best = rec;
            bestIsRun = r.decode == RunDecode::Run;
            std::memcpy(file_, other_, kRunFileSize);
        }
    }
    if (current_ >= 0) {
        if (!bestIsRun) {
            return RunLoad::None;
        }
        record = best;
        return RunLoad::Run;
    }
    return otherVersion ? RunLoad::OtherVersion : (damaged ? RunLoad::Damaged : RunLoad::None);
}

bool RunSlots::Store(RunStorage &storage, const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize) {
    if (payload == nullptr || !EncodeRunFile(info, payload, payloadSize, sequence_ + 1, file_)) {
        return false;
    }
    const int target = NextSlot();
    mayHoldRun_[target] = true; // also after a failure: what is there now is not known
    if (!storage.WriteRun(target, file_, kRunFileSize)) {
        return false;
    }
    current_ = target;
    ++sequence_;
    return true;
}

bool RunSlots::Drop(RunStorage &storage) {
    // The older slot first: until its mark is stored the newest record is still the whole run, afterwards it is the mark.
    for (int pass = 0; pass < kRunSlotCount; ++pass) {
        const int target = NextSlot(); // the first mark makes the other slot the next one
        // The first mark is needed even over an empty slot while the other one holds a run; nothing is needed when
        // neither can hold one.
        if (!mayHoldRun_[0] && !mayHoldRun_[1]) {
            return true;
        }
        if (pass == 1 && !mayHoldRun_[target]) {
            continue;
        }
        EncodeRunFile(RunInfo{}, nullptr, 0, sequence_ + 1, file_);
        if (!storage.WriteRun(target, file_, kRunFileSize)) {
            mayHoldRun_[target] = true;
            return false;
        }
        mayHoldRun_[target] = false;
        current_ = target;
        ++sequence_;
    }
    return !mayHoldRun_[0] && !mayHoldRun_[1];
}

// --- RunSaveState --------------------------------------------------------------------------------------------------

void RunSaveState::Reset(RunLoad outcome, const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize) {
    size_ = 0;
    info_ = RunInfo{};
    notice_ = outcome == RunLoad::Damaged || outcome == RunLoad::OtherVersion ? outcome : RunLoad::None;
    if (outcome == RunLoad::Run && payload != nullptr && payloadSize <= kRunPayloadCapacity) {
        std::memcpy(payload_, payload, payloadSize);
        size_ = payloadSize;
        info_ = info;
    }
}

void RunSaveState::Store(const RunInfo &info, const std::uint8_t *payload, std::size_t payloadSize) {
    if (payload == nullptr || payloadSize == 0 || payloadSize > kRunPayloadCapacity) {
        return;
    }
    std::memcpy(payload_, payload, payloadSize);
    size_ = payloadSize;
    info_ = info;
    if (sink_ != nullptr) {
        sink_->SubmitRun(info_, payload_, size_);
    }
}

void RunSaveState::Drop() {
    if (size_ == 0) {
        return;
    }
    size_ = 0;
    info_ = RunInfo{};
    if (sink_ != nullptr) {
        sink_->SubmitRunDrop();
    }
}

RunSaveState &RunSave() {
    static RunSaveState state;
    return state;
}

} // namespace core
