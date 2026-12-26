#include "core/save_data.h"

#include <cmath>
#include <cstring>

namespace core {
namespace {

// Offsets inside the FILE. Settings start at kHeaderSize, progress at kHeaderSize + kSettingsSize.
constexpr std::size_t kSettingsAt = kHeaderSize;
constexpr std::size_t kProgressAt = kHeaderSize + kSettingsSize;

// Header fields (offset from the start of the file).
constexpr std::size_t kOffMagic = 0, kOffVersion = 4, kOffHeaderSize = 6, kOffPayloadSize = 8, kOffSequence = 12,
                      kOffCrc = 16, kOffHeaderReserved = 20;
// Settings fields (offset from kSettingsAt); reserved bytes 20..40.
constexpr std::size_t kSLanguage = 0, kSPowerMode = 1, kSInvertLookY = 2, kSSkipIntro = 3, kSBrightness = 4,
                      kSGamma = 6, kSLookSensitivity = 8, kSDeadZoneUnused = 12, kSVolMaster = 13, kSVolMusic = 14,
                      kSVolEffects = 15, kSUnlockAll = 16, kSControlHints = 17, kSCalibration = 18,
                      kSClassicBalance = 19;
// Progress fields (offset from kProgressAt); reserved bytes 20..32.
constexpr std::size_t kPReachedLower = 0, kPReachedSecond = 1, kPLastSection = 2, kPIntroSeen = 3, kPEndings = 4,
                      kPDeaths = 8, kPRuns = 12, kPDeepest = 16;
// Multiplayer fields (D-200): the last 31 bytes of the payload, offset from kProgressAt too.
constexpr std::size_t kMScareCooldown = 33, kMName = 34, kMAddress = kMName + kPlayerNameBytes, kMPort = kMAddress + 4;
static_assert(kMPort + 2 == kProgressSize, "the multiplayer fields end with the payload");

constexpr char kMagic[4] = {'S', '0', '8', '7'};

void Put16(std::uint8_t *p, std::uint16_t v) {
    p[0] = static_cast<std::uint8_t>(v);
    p[1] = static_cast<std::uint8_t>(v >> 8);
}
void Put32(std::uint8_t *p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        p[i] = static_cast<std::uint8_t>(v >> (8 * i));
    }
}
std::uint16_t Get16(const std::uint8_t *p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}
std::uint32_t Get32(const std::uint8_t *p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
std::uint32_t FloatBits(float f) {
    std::uint32_t bits;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}
float BitsFloat(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

// Cuts `name` at the first byte that is not part of a printable UTF-8 character of one or two bytes (the menu font has
// ASCII and Cyrillic) or that has no room for the whole character, and clears the rest.
void SanitizeName(char (&name)[kPlayerNameBytes + 1]) {
    std::size_t n = 0;
    while (n < kPlayerNameBytes) {
        const unsigned char c = static_cast<unsigned char>(name[n]);
        if (c >= 0x20 && c < 0x7F) {
            ++n;
        } else if (c >= 0xC2 && c < 0xE0 && n + 1 < kPlayerNameBytes &&
                   (static_cast<unsigned char>(name[n + 1]) & 0xC0) == 0x80) {
            n += 2;
        } else {
            break;
        }
    }
    std::memset(name + n, 0, sizeof(name) - n);
}

} // namespace

bool operator==(const SaveSettings &a, const SaveSettings &b) {
    return a.language == b.language && a.powerMode == b.powerMode && a.invertLookY == b.invertLookY &&
           a.skipIntro == b.skipIntro && a.brightness == b.brightness && a.gammaX100 == b.gammaX100 &&
           FloatBits(a.lookSensitivity) == FloatBits(b.lookSensitivity) && a.deadZoneUnused == b.deadZoneUnused &&
           a.volMaster == b.volMaster && a.volMusic == b.volMusic && a.volEffects == b.volEffects &&
           a.unlockAllSections == b.unlockAllSections && a.controlHintsShown == b.controlHintsShown &&
           a.calibrationDone == b.calibrationDone && a.classicBalance == b.classicBalance;
}

bool operator==(const SaveProgress &a, const SaveProgress &b) {
    return a.reachedLowerSector == b.reachedLowerSector && a.reachedSecondArea == b.reachedSecondArea &&
           a.lastSection == b.lastSection && a.introSeen == b.introSeen && a.endingsSeen == b.endingsSeen &&
           a.deaths == b.deaths && a.runsStarted == b.runsStarted && a.deepestFloor == b.deepestFloor;
}

bool operator==(const SaveMultiplayer &a, const SaveMultiplayer &b) {
    return std::strcmp(a.name, b.name) == 0 && a.address == b.address && a.port == b.port &&
           a.scareCooldown == b.scareCooldown;
}

SavePayload DefaultPayload() {
    return SavePayload{}; // the member initialisers of the structs are the defaults
}

bool RepairProgress(SaveProgress &progress) {
    if (progress.reachedSecondArea != 0 && progress.reachedLowerSector == 0) {
        progress.reachedLowerSector = 1;
        return true;
    }
    return false;
}

void Sanitize(SavePayload &payload) {
    SaveSettings &s = payload.settings;
    if (s.language > static_cast<std::uint8_t>(Language::Russian)) {
        s.language = 0;
    }
    if (s.powerMode > static_cast<std::uint8_t>(PowerMode::BatterySaver)) {
        s.powerMode = 0;
    }
    s.invertLookY = s.invertLookY != 0;
    s.skipIntro = s.skipIntro != 0;
    s.brightness = static_cast<std::int16_t>(s.brightness < 10 ? 10 : (s.brightness > 150 ? 150 : s.brightness));
    s.gammaX100 = static_cast<std::uint16_t>(s.gammaX100 < 80 ? 80 : (s.gammaX100 > 160 ? 160 : s.gammaX100));
    if (!std::isfinite(s.lookSensitivity)) {
        s.lookSensitivity = SaveSettings{}.lookSensitivity;
    } else {
        s.lookSensitivity = s.lookSensitivity < 0.1f ? 0.1f : (s.lookSensitivity > 10.0f ? 10.0f : s.lookSensitivity);
    }
    s.volMaster = s.volMaster > 100 ? 100 : s.volMaster;
    s.volMusic = s.volMusic > 100 ? 100 : s.volMusic;
    s.volEffects = s.volEffects > 100 ? 100 : s.volEffects;
    s.unlockAllSections = s.unlockAllSections != 0;
    s.controlHintsShown = s.controlHintsShown != 0;
    s.calibrationDone = s.calibrationDone != 0;
    s.classicBalance = s.classicBalance != 0;
    SaveProgress &p = payload.progress;
    p.reachedLowerSector = p.reachedLowerSector != 0;
    p.reachedSecondArea = p.reachedSecondArea != 0;
    p.lastSection = p.lastSection > 2 ? 0 : p.lastSection;
    p.introSeen = p.introSeen != 0;
    p.endingsSeen &= 3u;
    RepairProgress(p);
    SaveMultiplayer &m = payload.multiplayer;
    SanitizeName(m.name);
    if (m.scareCooldown != 0) {
        m.scareCooldown = m.scareCooldown < 5 ? 5 : (m.scareCooldown > 240 ? 240 : m.scareCooldown);
    }
}

std::uint32_t Crc32(const std::uint8_t *data, std::size_t size) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

void EncodeSave(const SavePayload &payload, std::uint32_t sequence, std::uint8_t out[kFileSize]) {
    std::memset(out, 0, kFileSize);
    std::uint8_t *s = out + kSettingsAt;
    const SaveSettings &st = payload.settings;
    s[kSLanguage] = st.language;
    s[kSPowerMode] = st.powerMode;
    s[kSInvertLookY] = st.invertLookY;
    s[kSSkipIntro] = st.skipIntro;
    Put16(s + kSBrightness, static_cast<std::uint16_t>(st.brightness));
    Put16(s + kSGamma, st.gammaX100);
    Put32(s + kSLookSensitivity, FloatBits(st.lookSensitivity));
    s[kSDeadZoneUnused] = st.deadZoneUnused;
    s[kSVolMaster] = st.volMaster;
    s[kSVolMusic] = st.volMusic;
    s[kSVolEffects] = st.volEffects;
    s[kSUnlockAll] = st.unlockAllSections;
    s[kSControlHints] = st.controlHintsShown;
    s[kSCalibration] = st.calibrationDone;
    s[kSClassicBalance] = st.classicBalance;
    std::uint8_t *p = out + kProgressAt;
    const SaveProgress &pr = payload.progress;
    p[kPReachedLower] = pr.reachedLowerSector;
    p[kPReachedSecond] = pr.reachedSecondArea;
    p[kPLastSection] = pr.lastSection;
    p[kPIntroSeen] = pr.introSeen;
    Put32(p + kPEndings, pr.endingsSeen);
    Put32(p + kPDeaths, pr.deaths);
    Put32(p + kPRuns, pr.runsStarted);
    Put32(p + kPDeepest, pr.deepestFloor);
    const SaveMultiplayer &mp = payload.multiplayer;
    p[kMScareCooldown] = mp.scareCooldown;
    std::memcpy(p + kMName, mp.name, kPlayerNameBytes);
    Put32(p + kMAddress, mp.address);
    Put16(p + kMPort, mp.port);

    std::memcpy(out + kOffMagic, kMagic, sizeof(kMagic));
    Put16(out + kOffVersion, kVersion);
    Put16(out + kOffHeaderSize, static_cast<std::uint16_t>(kHeaderSize));
    Put32(out + kOffPayloadSize, static_cast<std::uint32_t>(kPayloadSize));
    Put32(out + kOffSequence, sequence);
    Put32(out + kOffCrc, Crc32(out + kHeaderSize, kPayloadSize));
    (void)kOffHeaderReserved; // bytes 20..31 stay zero
}

const char *DecodeStatusText(DecodeStatus status) {
    switch (status) {
    case DecodeStatus::Ok:
        return "ok";
    case DecodeStatus::TooShort:
        return "too short";
    case DecodeStatus::BadMagic:
        return "bad magic";
    case DecodeStatus::BadVersion:
        return "unknown version";
    case DecodeStatus::BadHeaderSize:
        return "bad header size";
    case DecodeStatus::BadPayloadSize:
        return "bad payload size";
    case DecodeStatus::BadCrc:
        return "CRC mismatch";
    }
    return "?";
}

DecodeStatus DecodeSave(const std::uint8_t *data, std::size_t size, SavePayload &payload, std::uint32_t &sequence,
                        bool *repaired) {
    if (size < kHeaderSize) {
        return DecodeStatus::TooShort;
    }
    if (std::memcmp(data + kOffMagic, kMagic, sizeof(kMagic)) != 0) {
        return DecodeStatus::BadMagic;
    }
    if (Get16(data + kOffVersion) != kVersion) {
        return DecodeStatus::BadVersion;
    }
    if (Get16(data + kOffHeaderSize) != kHeaderSize) {
        return DecodeStatus::BadHeaderSize;
    }
    if (Get32(data + kOffPayloadSize) != kPayloadSize) {
        return DecodeStatus::BadPayloadSize;
    }
    if (size < kFileSize) {
        return DecodeStatus::TooShort;
    }
    if (Get32(data + kOffCrc) != Crc32(data + kHeaderSize, kPayloadSize)) {
        return DecodeStatus::BadCrc;
    }
    SavePayload out;
    const std::uint8_t *s = data + kSettingsAt;
    SaveSettings &st = out.settings;
    st.language = s[kSLanguage];
    st.powerMode = s[kSPowerMode];
    st.invertLookY = s[kSInvertLookY];
    st.skipIntro = s[kSSkipIntro];
    st.brightness = static_cast<std::int16_t>(Get16(s + kSBrightness));
    st.gammaX100 = Get16(s + kSGamma);
    st.lookSensitivity = BitsFloat(Get32(s + kSLookSensitivity));
    st.deadZoneUnused = s[kSDeadZoneUnused];
    st.volMaster = s[kSVolMaster];
    st.volMusic = s[kSVolMusic];
    st.volEffects = s[kSVolEffects];
    st.unlockAllSections = s[kSUnlockAll];
    st.controlHintsShown = s[kSControlHints];
    st.calibrationDone = s[kSCalibration];
    st.classicBalance = s[kSClassicBalance];
    const std::uint8_t *p = data + kProgressAt;
    SaveProgress &pr = out.progress;
    pr.reachedLowerSector = p[kPReachedLower];
    pr.reachedSecondArea = p[kPReachedSecond];
    pr.lastSection = p[kPLastSection];
    pr.introSeen = p[kPIntroSeen];
    pr.endingsSeen = Get32(p + kPEndings);
    pr.deaths = Get32(p + kPDeaths);
    pr.runsStarted = Get32(p + kPRuns);
    pr.deepestFloor = Get32(p + kPDeepest);
    SaveMultiplayer &mp = out.multiplayer;
    mp.scareCooldown = p[kMScareCooldown];
    std::memcpy(mp.name, p + kMName, kPlayerNameBytes);
    mp.address = Get32(p + kMAddress);
    mp.port = Get16(p + kMPort);
    if (repaired != nullptr) {
        *repaired = pr.reachedSecondArea != 0 && pr.reachedLowerSector == 0; // as read, before Sanitize repairs it
    }
    Sanitize(out);
    payload = out;
    sequence = Get32(data + kOffSequence);
    return DecodeStatus::Ok;
}

// --- SaveSlots -----------------------------------------------------------------------------------------------------

LoadResult SaveSlots::Load(SaveStorage &storage, SavePayload &payload) {
    LoadResult result;
    SavePayload decoded[kSlotCount];
    bool anyFile = false;
    for (int slot = 0; slot < kSlotCount; ++slot) {
        SlotReport &report = result.slots[slot];
        std::uint8_t buffer[kFileSize + 16];
        std::size_t got = 0;
        report.read = storage.Read(slot, buffer, sizeof(buffer), got);
        report.bytes = got;
        if (report.read == ReadStatus::Missing) {
            continue;
        }
        anyFile = true;
        if (report.read != ReadStatus::Ok) {
            continue;
        }
        report.decode = DecodeSave(buffer, got, decoded[slot], report.sequence, &report.repaired);
    }
    int best = -1;
    for (int slot = 0; slot < kSlotCount; ++slot) {
        const SlotReport &report = result.slots[slot];
        if (report.read != ReadStatus::Ok || report.decode != DecodeStatus::Ok) {
            continue;
        }
        if (best < 0 || report.sequence > result.slots[best].sequence) { // equal: the first (A) stays
            best = slot;
        }
    }
    if (best >= 0) {
        result.outcome = LoadOutcome::Loaded;
        result.slot = best;
        result.sequence = result.slots[best].sequence;
        result.repaired = result.slots[best].repaired;
        payload = decoded[best];
        current_ = best;
        sequence_ = result.sequence;
    } else {
        result.outcome = anyFile ? LoadOutcome::Damaged : LoadOutcome::FirstLaunch;
        payload = DefaultPayload();
        current_ = -1;
        sequence_ = 0;
    }
    return result;
}

bool SaveSlots::Write(SaveStorage &storage, const SavePayload &payload) {
    const int target = NextSlot();
    const std::uint32_t sequence = sequence_ + 1;
    std::uint8_t bytes[kFileSize];
    EncodeSave(payload, sequence, bytes);
    if (!storage.Write(target, bytes, sizeof(bytes))) {
        return false;
    }
    current_ = target;
    sequence_ = sequence;
    return true;
}

// --- SaveState ------------------------------------------------------------------------------------------------------

void SaveState::Reset(const SavePayload &payload) {
    payload_ = payload;
    Sanitize(payload_);
    dirty_ = false;
}

void SaveState::SetSettings(const SaveSettings &settings) {
    SavePayload next = payload_;
    next.settings = settings;
    Sanitize(next);
    if (next.settings != payload_.settings) {
        payload_.settings = next.settings;
        Touch();
    }
}

void SaveState::SetMultiplayer(const SaveMultiplayer &multiplayer) {
    SavePayload next = payload_;
    next.multiplayer = multiplayer;
    Sanitize(next);
    if (next.multiplayer != payload_.multiplayer) {
        payload_.multiplayer = next.multiplayer;
        Touch();
    }
}

void SaveState::MarkReachedLowerSector() {
    if (payload_.progress.reachedLowerSector == 0) {
        payload_.progress.reachedLowerSector = 1;
        Touch();
    }
}

void SaveState::MarkReachedSecondArea() {
    // D-186: the lower sector comes with it (game.bb:4041 writes the area only; the original has no locks)
    if (payload_.progress.reachedSecondArea == 0 || payload_.progress.reachedLowerSector == 0) {
        payload_.progress.reachedSecondArea = 1;
        payload_.progress.reachedLowerSector = 1;
        Touch();
    }
}

void SaveState::MarkEnding(unsigned bit) {
    if (bit > 1) {
        return;
    }
    const std::uint32_t mask = 1u << bit;
    if ((payload_.progress.endingsSeen & mask) == 0) {
        payload_.progress.endingsSeen |= mask;
        Touch();
    }
}

void SaveState::MarkIntroSeen() {
    if (payload_.progress.introSeen == 0) {
        payload_.progress.introSeen = 1;
        Touch();
    }
}

void SaveState::SetLastSection(unsigned section) {
    if (section <= 2 && payload_.progress.lastSection != section) {
        payload_.progress.lastSection = static_cast<std::uint8_t>(section);
        Touch();
    }
}

void SaveState::CountRunStarted() {
    if (payload_.progress.runsStarted != 0xFFFFFFFFu) {
        ++payload_.progress.runsStarted;
        Touch();
    }
}

void SaveState::CountDeath() {
    if (payload_.progress.deaths != 0xFFFFFFFFu) {
        ++payload_.progress.deaths;
        Touch();
    }
}

void SaveState::NoteFloor(unsigned floor) {
    if (floor > payload_.progress.deepestFloor) {
        payload_.progress.deepestFloor = floor;
        Touch();
    }
}

bool SaveState::Commit() {
    if (!dirty_ || sink_ == nullptr) {
        return false;
    }
    sink_->Submit(payload_);
    dirty_ = false;
    return true;
}

SaveState &Save() {
    static SaveState state;
    return state;
}

} // namespace core
