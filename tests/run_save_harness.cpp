// The C++ side of tests/test_run_save.py (D-197): src/core/run_save.cpp compiled for the host with a line protocol on
// stdin / stdout, as tests/save_data_harness.py does for the settings. `encode` and `decode` hand bytes to the Python
// side, which has its own encoder; the other commands are loops too long for a pipe (every byte, every cut, random
// sequences) and answer "ok <counts>" or "FAIL <what>" lines. The fake card below models a torn write.

#include "core/run_save.h"
#include "core/save_data.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace core;
using Bytes = std::vector<std::uint8_t>;

namespace {

int gFailures = 0;

void Fail(const std::string &what) {
    if (++gFailures <= 10) {
        std::printf("FAIL %s\n", what.c_str());
    }
}
#define CHECK(cond, what) ((cond) ? void(0) : Fail(std::string(what) + " [line " + std::to_string(__LINE__) + ": " #cond "]"))

std::string Hex(const std::uint8_t *p, std::size_t n) {
    static const char *digits = "0123456789abcdef";
    std::string s;
    for (std::size_t i = 0; i < n; ++i) {
        s += digits[p[i] >> 4];
        s += digits[p[i] & 15];
    }
    return s;
}

Bytes Unhex(const std::string &s) {
    const auto v = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    Bytes b;
    if (s == "-") {
        return b;
    }
    for (std::size_t i = 0; i + 1 < s.size(); i += 2) {
        b.push_back(static_cast<std::uint8_t>(v(s[i]) * 16 + v(s[i + 1])));
    }
    return b;
}

// The harness's own CRC-32 (table form), to re-seal files that were changed on purpose.
std::uint32_t TableCrc(const std::uint8_t *p, std::size_t n) {
    static std::uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            table[i] = c;
        }
        ready = true;
    }
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < n; ++i) {
        c = table[(c ^ p[i]) & 0xFFu] ^ (c >> 8);
    }
    return ~c;
}

void Set16(Bytes &b, std::size_t at, unsigned v) {
    b[at] = static_cast<std::uint8_t>(v);
    b[at + 1] = static_cast<std::uint8_t>(v >> 8);
}
void Set32(Bytes &b, std::size_t at, std::uint32_t v) {
    for (std::size_t i = 0; i < 4; ++i) {
        b[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
    }
}
unsigned At16(const Bytes &b, std::size_t at) { return static_cast<unsigned>(b[at]) | (static_cast<unsigned>(b[at + 1]) << 8); }
std::uint32_t At32(const Bytes &b, std::size_t at) { return At16(b, at) | (static_cast<std::uint32_t>(At16(b, at + 2)) << 16); }

// Recomputes the CRC over the file size the header names (when that is inside the buffer).
void Seal(Bytes &b) {
    if (b.size() < 16) {
        return;
    }
    const std::uint32_t n = At32(b, 8);
    if (n >= 16 && n <= b.size()) {
        Set32(b, 12, 0);
        Set32(b, 12, TableCrc(b.data(), n));
    }
}

// Decodes from a heap block of exactly `n` bytes, so that AddressSanitizer sees any read past the end.
RunDecode DecodeExact(const std::uint8_t *p, std::size_t n, RunRecord &record) {
    std::unique_ptr<std::uint8_t[]> block(new std::uint8_t[n]);
    if (n != 0) {
        std::memcpy(block.get(), p, n);
    }
    return DecodeRunFile(block.get(), n, record);
}

RunRecord Sentinel() {
    RunRecord r;
    r.sequence = 0xA5A5A5A5u;
    r.info = RunInfo{0xA5, 0xA5, 0xA5A5};
    r.payloadSize = 0xA5A5;
    return r;
}
bool Untouched(const RunRecord &r) {
    return r.sequence == 0xA5A5A5A5u && r.info.section == 0xA5 && r.info.classicBalance == 0xA5 &&
           r.info.floor == 0xA5A5 && r.payloadSize == 0xA5A5;
}

// --- the fake card ---------------------------------------------------------------------------------------------------

struct Tear {
    enum Mode { Mix, Trunc, Empty, Gone, Full };
    Mode mode = Full;
    std::size_t n = 0;
};
enum class Fault { None, FailNothing, FailPartial, FailWritten, Crash };
struct PowerCut {};

struct Card : RunStorage {
    std::optional<Bytes> file[kRunSlotCount];
    bool readFails[kRunSlotCount] = {};
    int writes = 0; // since Arm
    int faultAt = -1;
    Fault fault = Fault::None;
    Tear tear;

    void Arm(Fault f, int at, Tear t) {
        fault = f;
        faultAt = at;
        tear = t;
        writes = 0;
    }
    ReadStatus ReadRun(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) override {
        CHECK(slot >= 0 && slot < kRunSlotCount, "read slot");
        CHECK(capacity >= kRunFileSize, "read capacity");
        if (readFails[slot]) {
            return ReadStatus::Failed;
        }
        if (!file[slot]) {
            return ReadStatus::Missing;
        }
        got = std::min(file[slot]->size(), capacity);
        if (got != 0) {
            std::memcpy(buffer, file[slot]->data(), got);
        }
        return ReadStatus::Ok;
    }
    void Apply(int slot, const Bytes &fresh) {
        const std::size_t n = std::min(tear.n, fresh.size());
        Bytes out(fresh.begin(), fresh.begin() + static_cast<std::ptrdiff_t>(n));
        switch (tear.mode) {
        case Tear::Full:
            file[slot] = fresh;
            return;
        case Tear::Gone:
            file[slot].reset();
            return;
        case Tear::Empty:
            file[slot] = Bytes{};
            return;
        case Tear::Trunc:
            break;
        case Tear::Mix:
            if (file[slot] && file[slot]->size() > n) {
                out.insert(out.end(), file[slot]->begin() + static_cast<std::ptrdiff_t>(n), file[slot]->end());
            }
            break;
        }
        file[slot] = out;
    }
    bool WriteRun(int slot, const std::uint8_t *data, std::size_t size) override {
        CHECK(slot >= 0 && slot < kRunSlotCount, "write slot");
        CHECK(size == kRunFileSize, "a write replaces the whole file");
        const Bytes fresh(data, data + size);
        if (writes++ != faultAt || fault == Fault::None) {
            file[slot] = fresh;
            return true;
        }
        if (fault == Fault::FailNothing) {
            return false;
        }
        if (fault == Fault::FailWritten) {
            file[slot] = fresh;
            return false;
        }
        Apply(slot, fresh);
        if (fault == Fault::Crash) {
            throw PowerCut{};
        }
        return false;
    }
    bool HoldsReadableRun() const {
        for (const auto &f : file) {
            RunRecord r;
            if (f && DecodeRunFile(f->data(), f->size(), r) == RunDecode::Run) {
                return true;
            }
        }
        return false;
    }
};

// A saved run of the tests is known by its number; 0 is "no saved run".
Bytes PayloadOf(unsigned id, std::size_t size) {
    Bytes p(size);
    for (std::size_t i = 0; i < size; ++i) {
        p[i] = static_cast<std::uint8_t>(id * 37u + i * 11u + (i >> 8) + 1u);
    }
    if (size >= 4) {
        Set32(p, 0, id);
    }
    return p;
}
RunInfo InfoOf(unsigned id) {
    return RunInfo{static_cast<std::uint8_t>(id % 3), static_cast<std::uint8_t>(id & 1),
                   static_cast<std::uint16_t>(id * 7)};
}

struct Seen {
    RunLoad load = RunLoad::None;
    Bytes file; // the whole file of a run
    unsigned id = 0;
};

// What a fresh start of the game finds on the card. Checks that a run it returns is one of `sizes` byte for byte.
Seen Look(Card &card, const std::map<unsigned, std::size_t> &sizes) {
    auto slots = std::make_unique<RunSlots>();
    RunRecord record;
    Seen seen;
    seen.load = slots->Load(card, record);
    if (seen.load != RunLoad::Run) {
        return seen;
    }
    seen.file.assign(slots->File(), slots->File() + kRunFileSize);
    CHECK(record.payloadSize >= 4 && record.payloadSize <= kRunPayloadCapacity, "payload size");
    seen.id = At32(seen.file, kRunHeaderSize);
    const auto it = sizes.find(seen.id);
    if (it == sizes.end()) {
        Fail("a run that was never stored was loaded");
        return seen;
    }
    const Bytes want = PayloadOf(seen.id, it->second);
    CHECK(record.payloadSize == want.size(), "payload size of the run");
    CHECK(std::memcmp(seen.file.data() + kRunHeaderSize, want.data(), want.size()) == 0, "payload bytes");
    const RunInfo info = InfoOf(seen.id);
    CHECK(record.info.section == info.section && record.info.classicBalance == info.classicBalance &&
              record.info.floor == info.floor,
          "info");
    return seen;
}

bool StoreId(RunSlots &slots, Card &card, unsigned id, std::size_t size, std::map<unsigned, std::size_t> &sizes) {
    sizes[id] = size;
    const Bytes p = PayloadOf(id, size);
    return slots.Store(card, InfoOf(id), p.data(), p.size());
}

// --- every byte, every length, random bytes --------------------------------------------------------------------------

void Corrupt(const Bytes &good) {
    long tried = 0;
    RunRecord ref;
    const RunDecode want = DecodeRunFile(good.data(), good.size(), ref);
    CHECK(want == RunDecode::Run || want == RunDecode::NoRun, "the sample is valid");
    Bytes work = good;
    std::unique_ptr<std::uint8_t[]> block(new std::uint8_t[good.size()]);
    std::memcpy(block.get(), good.data(), good.size());
    for (std::size_t at = 0; at < good.size(); ++at) {
        const std::uint8_t patterns[] = {0x01, 0x80, 0xFF, static_cast<std::uint8_t>(1u << (at % 8)),
                                         static_cast<std::uint8_t>(0x5A)};
        for (const std::uint8_t x : patterns) {
            block[at] = static_cast<std::uint8_t>(good[at] ^ x);
            RunRecord r = Sentinel();
            const RunDecode got = DecodeRunFile(block.get(), good.size(), r);
            CHECK(got == RunDecode::Damaged, "flip at " + std::to_string(at) + " x=" + std::to_string(x) + " gave " +
                                                 RunDecodeText(got));
            CHECK(Untouched(r), "record written for a damaged file at " + std::to_string(at));
            block[at] = good[at];
            ++tried;
        }
    }
    std::printf("flips=%ld\n", tried);
}

void Truncate(const Bytes &good) {
    long tried = 0;
    for (std::size_t n = 0; n < good.size(); ++n) {
        RunRecord r = Sentinel();
        CHECK(DecodeExact(good.data(), n, r) == RunDecode::Damaged, "cut to " + std::to_string(n));
        CHECK(Untouched(r), "record written for a cut file");
        ++tried;
    }
    // Longer than the format: the bytes behind are not looked at (the card read stops at kRunFileSize anyway).
    for (const std::size_t extra : {std::size_t{1}, std::size_t{17}, std::size_t{8192}}) {
        Bytes longer = good;
        longer.insert(longer.end(), extra, 0xEE);
        RunRecord r, ref;
        CHECK(DecodeExact(longer.data(), longer.size(), r) == DecodeRunFile(good.data(), good.size(), ref), "longer");
        CHECK(r.sequence == ref.sequence && r.payloadSize == ref.payloadSize, "longer: the same record");
    }
    std::printf("cuts=%ld\n", tried);
}

void Fuzz(unsigned seed, int rounds) {
    std::mt19937 rng(seed);
    const auto pick = [&rng](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
    long counts[4] = {};
    const auto judge = [&counts](const Bytes &b, RunDecode want) {
        RunRecord r = Sentinel();
        const RunDecode got = DecodeExact(b.data(), b.size(), r);
        CHECK(got == want, std::string("fuzz: ") + RunDecodeText(got) + ", expected " + RunDecodeText(want));
        ++counts[static_cast<int>(got)];
        if (got == RunDecode::Run || got == RunDecode::NoRun) {
            CHECK(r.payloadSize <= kRunPayloadCapacity && (got == RunDecode::Run) == (r.payloadSize != 0),
                  "accepted nonsense");
            CHECK(r.sequence == At32(b, 16) && r.info.section == b[23] && r.info.classicBalance == b[24] &&
                      r.info.floor == At16(b, 26) && r.payloadSize == At16(b, 20),
                  "record differs from the header");
        } else {
            CHECK(Untouched(r), "record written for a refused file");
        }
    };
    // plain garbage, with and without the magic
    for (int i = 0; i < rounds; ++i) {
        const std::size_t n = pick(4) == 0 ? pick(48) : (pick(2) == 0 ? kRunFileSize : pick(2 * kRunFileSize));
        Bytes b(n);
        for (auto &c : b) {
            c = static_cast<std::uint8_t>(rng());
        }
        if (pick(2) == 0 && n >= 4) {
            std::memcpy(b.data(), "S87R", 4);
        }
        judge(b, RunDecode::Damaged);
    }
    // a random header with a right CRC, so that the version, size and kind checks are reached
    for (int i = 0; i < rounds; ++i) {
        const std::uint32_t sizes[] = {0, 15, 31, 32, 33, 4096, 8191, 8192, 8193, 0xFFFFFFFFu, pick(9000)};
        const std::size_t lengths[] = {32, 33, 4096, 8191, 8192, 8192, 8192, 8193};
        const std::size_t n = lengths[pick(8)];
        Bytes b(n);
        for (auto &c : b) {
            c = static_cast<std::uint8_t>(rng());
        }
        std::memcpy(b.data(), "S87R", 4);
        Set16(b, 4, pick(4) == 0 ? pick(65536) : kRunSaveVersion);
        Set16(b, 6, pick(5) == 0 ? pick(65536) : 32);
        Set32(b, 8, pick(3) == 0 ? sizes[pick(11)] : static_cast<std::uint32_t>(std::min<std::size_t>(n, 8192)));
        const unsigned payloads[] = {0, 0, 1, 2, 100, 8159, 8160, 8161, 8192, 65535};
        Set16(b, 20, payloads[pick(10)]);
        b[22] = static_cast<std::uint8_t>(pick(6) == 0 ? pick(256) : pick(4));
        Seal(b);
        const std::uint32_t fileSize = At32(b, 8);
        RunDecode want = RunDecode::Damaged;
        if (fileSize >= 32 && fileSize <= n) {
            const unsigned payload = At16(b, 20), kind = b[22];
            if (At16(b, 4) != kRunSaveVersion) {
                want = RunDecode::OtherVersion;
            } else if (At16(b, 6) == 32 && fileSize == 8192 && kind == 1 && payload >= 1 && payload <= 8160) {
                want = RunDecode::Run;
            } else if (At16(b, 6) == 32 && fileSize == 8192 && kind == 2 && payload == 0) {
                want = RunDecode::NoRun;
            }
        }
        judge(b, want);
    }
    for (int s = 0; s < 4; ++s) {
        CHECK(counts[s] > 0, "fuzz never reached outcome " + std::to_string(s));
    }
    std::printf("run=%ld norun=%ld damaged=%ld other=%ld\n", counts[0], counts[1], counts[2], counts[3]);
}

// --- another version -------------------------------------------------------------------------------------------------

Bytes Encoded(unsigned id, std::size_t size, std::uint32_t sequence) {
    Bytes f(kRunFileSize);
    const Bytes p = PayloadOf(id, size);
    CHECK(EncodeRunFile(InfoOf(id), size != 0 ? p.data() : nullptr, size, sequence, f.data()), "encode");
    return f;
}

void Version() {
    const Bytes run = Encoded(1, 100, 5), mark = Encoded(0, 0, 6);
    std::vector<Bytes> others;
    for (const unsigned v : {0u, 2u, 3u, 257u, 65535u}) {
        for (const std::uint32_t fileSize : {32u, 100u, 4096u, 8192u}) { // a future format may be smaller
            Bytes b = run;
            Set16(b, 4, v);
            Set32(b, 8, fileSize);
            Seal(b);
            b.resize(fileSize);
            RunRecord r = Sentinel();
            CHECK(DecodeExact(b.data(), b.size(), r) == RunDecode::OtherVersion,
                  "version " + std::to_string(v) + " size " + std::to_string(fileSize));
            CHECK(Untouched(r), "record written for another version");
            others.push_back(b);
        }
    }
    Bytes unsealed = run;
    Set16(unsealed, 4, 2);
    RunRecord r;
    CHECK(DecodeRunFile(unsealed.data(), unsealed.size(), r) == RunDecode::Damaged, "version without its CRC");

    Bytes garbage(100, 0x33);
    const auto load = [](std::optional<Bytes> a, std::optional<Bytes> b) {
        Card card;
        card.file[0] = a;
        card.file[1] = b;
        RunSlots slots;
        RunRecord record;
        return slots.Load(card, record);
    };
    for (const Bytes &o : others) {
        CHECK(load(o, o) == RunLoad::OtherVersion, "both other");
        CHECK(load(o, std::nullopt) == RunLoad::OtherVersion, "other + missing");
        CHECK(load(std::nullopt, o) == RunLoad::OtherVersion, "missing + other");
        CHECK(load(o, garbage) == RunLoad::OtherVersion, "other + damaged");
        CHECK(load(garbage, o) == RunLoad::OtherVersion, "damaged + other");
        CHECK(load(o, run) == RunLoad::Run, "other + run");
        CHECK(load(mark, o) == RunLoad::None, "mark + other");
    }
    // "the files are replaced by marks": Drop after such a load leaves no other-version file
    Card card;
    card.file[0] = others[7];
    card.file[1] = others[3];
    RunSlots slots;
    RunRecord record;
    CHECK(slots.Load(card, record) == RunLoad::OtherVersion, "load");
    CHECK(slots.Drop(card), "drop");
    CHECK(card.writes == 2, "two marks");
    for (const auto &f : card.file) {
        RunRecord m;
        CHECK(f && DecodeRunFile(f->data(), f->size(), m) == RunDecode::NoRun, "a mark in both");
    }
    CHECK(slots.Drop(card) && card.writes == 2, "nothing more to remove");
    std::printf("others=%zu\n", others.size());
}

// --- the slots -------------------------------------------------------------------------------------------------------

void Slots() {
    std::map<unsigned, std::size_t> sizes;
    Card card;
    RunSlots slots;
    RunRecord record;
    CHECK(slots.Load(card, record) == RunLoad::None && slots.CurrentSlot() == -1 && slots.NextSlot() == 0, "empty");
    CHECK(slots.Drop(card) && card.writes == 0, "nothing to drop on an empty card");
    CHECK(!slots.Store(card, InfoOf(1), nullptr, 10), "null payload");
    const Bytes big(kRunPayloadCapacity + 1, 1);
    CHECK(!slots.Store(card, InfoOf(1), big.data(), 0), "empty payload");
    CHECK(!slots.Store(card, InfoOf(1), big.data(), big.size()), "too large");
    CHECK(card.writes == 0, "refused stores write nothing");
    for (unsigned id = 1; id <= 4; ++id) {
        CHECK(StoreId(slots, card, id, 10 + id, sizes), "store");
        CHECK(slots.CurrentSlot() == static_cast<int>((id - 1) % 2) && slots.Sequence() == id, "in turn");
        CHECK(Look(card, sizes).id == id, "loaded");
    }
    card.writes = 0;
    CHECK(slots.Drop(card) && card.writes == 2 && slots.Sequence() == 6, "two marks");
    CHECK(Look(card, sizes).load == RunLoad::None && !card.HoldsReadableRun(), "gone");
    CHECK(slots.Drop(card) && card.writes == 2, "again: nothing");

    // a slot that cannot be read
    Card bad;
    bad.readFails[0] = bad.readFails[1] = true;
    RunSlots s2;
    CHECK(s2.Load(bad, record) == RunLoad::Damaged, "both unreadable");
    bad.readFails[0] = bad.readFails[1] = false;
    CHECK(s2.Drop(bad) && bad.writes == 2, "unreadable slots are replaced");
    Card half;
    RunSlots s3;
    CHECK(StoreId(s3, half, 10, 50, sizes) && StoreId(s3, half, 11, 50, sizes), "two");
    half.readFails[1] = true;
    RunSlots s4;
    CHECK(s4.Load(half, record) == RunLoad::Run && s4.CurrentSlot() == 0, "the readable one");
    half.readFails[1] = false;
    CHECK(s4.Drop(half) && !half.HoldsReadableRun(), "drop also removes the slot that could not be read");

    // equal sequences (cannot be written by the game): slot A
    Card tie;
    tie.file[0] = Encoded(20, 40, 9);
    tie.file[1] = Encoded(21, 40, 9);
    sizes[20] = sizes[21] = 40;
    CHECK(Look(tie, sizes).id == 20, "tie");
    std::printf("slots\n");
}

// --- the power goes out during a write -------------------------------------------------------------------------------

struct State {
    const char *name;
    Card card;
    unsigned visible = 0; // the run a start of the game finds
    bool existed = false; // a whole record is on the card
};

std::vector<State> States(std::map<unsigned, std::size_t> &sizes, std::size_t size) {
    std::vector<State> out;
    const auto add = [&](const char *name, auto build) {
        State st;
        st.name = name;
        auto slots = std::make_unique<RunSlots>();
        RunRecord r;
        slots->Load(st.card, r);
        build(*slots, st.card);
        st.card.Arm(Fault::None, -1, {});
        const Seen seen = Look(st.card, sizes);
        st.visible = seen.id;
        for (const auto &f : st.card.file) {
            if (f) {
                const RunDecode d = DecodeRunFile(f->data(), f->size(), r);
                st.existed = st.existed || d == RunDecode::Run || d == RunDecode::NoRun;
            }
        }
        out.push_back(st);
    };
    const auto store = [&](RunSlots &s, Card &c, unsigned id) { CHECK(StoreId(s, c, id, size, sizes), "setup"); };
    const Bytes junk(kRunFileSize, 0x77);
    add("empty card", [](RunSlots &, Card &) {});
    add("one run in A", [&](RunSlots &s, Card &c) { store(s, c, 101); });
    add("two runs, newest in B", [&](RunSlots &s, Card &c) { store(s, c, 101), store(s, c, 102); });
    add("newest in A", [&](RunSlots &s, Card &c) { store(s, c, 101), store(s, c, 102), store(s, c, 103); });
    add("two marks", [&](RunSlots &s, Card &c) { store(s, c, 101), CHECK(s.Drop(c), "setup"); });
    add("a mark and a run", [&](RunSlots &s, Card &c) {
        store(s, c, 101), CHECK(s.Drop(c), "setup"), store(s, c, 104);
    });
    add("a drop cut between its writes", [&](RunSlots &s, Card &c) {
        store(s, c, 101), store(s, c, 102);
        c.Arm(Fault::FailNothing, 1, {});
        CHECK(!s.Drop(c), "setup");
    });
    add("newest run, other damaged", [&](RunSlots &s, Card &c) { store(s, c, 101), store(s, c, 102), c.file[0] = junk; });
    add("newest damaged", [&](RunSlots &s, Card &c) { store(s, c, 101), store(s, c, 102), c.file[1] = junk; });
    add("only B", [&](RunSlots &s, Card &c) { store(s, c, 101), store(s, c, 102), c.file[0].reset(); });
    add("both damaged", [&](RunSlots &, Card &c) { c.file[0] = junk, c.file[1] = junk; });
    add("both empty files", [](RunSlots &, Card &c) { c.file[0] = Bytes{}, c.file[1] = Bytes{}; });
    return out;
}

std::vector<std::size_t> Lengths(bool every, std::size_t payload) {
    std::set<std::size_t> n;
    if (every) {
        for (std::size_t i = 0; i <= kRunFileSize; ++i) {
            n.insert(i);
        }
    } else {
        for (std::size_t i = 0; i <= 34; ++i) {
            n.insert(i);
        }
        for (const std::size_t i : {std::size_t{64}, std::size_t{256}, std::size_t{1024}, std::size_t{4096},
                                    std::size_t{8190}, std::size_t{8191}, std::size_t{8192}}) {
            n.insert(i);
        }
        for (const std::size_t i : {payload + 31, payload + 32, payload + 33}) {
            n.insert(std::min(i, kRunFileSize));
        }
    }
    return std::vector<std::size_t>(n.begin(), n.end());
}

long gCases = 0;

enum class Op { Store, Drop };

// One operation from a state, the power cut at its write `at` with the file left as `tear` says.
void Cut(const State &from, Op op, int at, Tear tear, std::map<unsigned, std::size_t> &sizes, std::size_t size,
         bool recover) {
    Card card = from.card;
    auto slots = std::make_unique<RunSlots>();
    RunRecord r;
    slots->Load(card, r);
    const Seen before = Look(card, sizes);
    card.Arm(Fault::Crash, at, tear);
    const unsigned fresh = 200;
    bool cut = false;
    try {
        if (op == Op::Store) {
            StoreId(*slots, card, fresh, size, sizes);
        } else {
            slots->Drop(card);
        }
    } catch (const PowerCut &) {
        cut = true;
    }
    if (!cut) {
        return; // the operation has no write of that number here
    }
    ++gCases;
    card.Arm(Fault::None, -1, {});
    const Seen after = Look(card, sizes);
    const std::string where = std::string(from.name) + (op == Op::Store ? ", Store" : ", Drop") + " write " +
                              std::to_string(at) + " mode " + std::to_string(tear.mode) + " n " +
                              std::to_string(tear.n);
    if (from.existed) {
        CHECK(after.load != RunLoad::Damaged && after.load != RunLoad::OtherVersion, where + ": a message");
    }
    if (op == Op::Store) {
        // the new one exactly when its file is whole, else what was there
        bool whole = false;
        for (const auto &f : card.file) {
            RunRecord m;
            whole = whole || (f && f->size() == kRunFileSize && DecodeRunFile(f->data(), f->size(), m) == RunDecode::Run &&
                              At32(*f, kRunHeaderSize) == fresh);
        }
        CHECK(after.id == (whole ? fresh : from.visible), where + ": loaded " + std::to_string(after.id));
        if (!whole && from.visible != 0) {
            CHECK(after.file == before.file, where + ": the old bytes");
        }
    } else if (at == 0 && from.visible != 0) {
        CHECK(after.id == from.visible || after.id == 0, where + ": loaded " + std::to_string(after.id));
        if (after.id != 0) {
            CHECK(after.file == before.file, where + ": the old bytes");
        }
    } else {
        CHECK(after.id == 0, where + ": a run came back: " + std::to_string(after.id));
    }
    if (!recover) {
        return;
    }
    // the next start goes on as usual
    Card later = card;
    auto next = std::make_unique<RunSlots>();
    next->Load(later, r);
    CHECK(StoreId(*next, later, 201, size, sizes) && Look(later, sizes).id == 201, where + ": store after it");
    later = card;
    next->Load(later, r);
    CHECK(next->Drop(later), where + ": drop after it");
    CHECK(Look(later, sizes).id == 0, where + ": still a run after the drop");
    CHECK(!later.HoldsReadableRun(), where + ": a copy of the run stays");
}

void Torn(bool every) {
    std::map<unsigned, std::size_t> sizes;
    const std::size_t dense[] = {kRunPayloadCapacity, 37};
    for (const std::size_t size : dense) {
        const std::vector<State> states = States(sizes, size);
        const std::vector<std::size_t> lengths = Lengths(false, size);
        for (const State &st : states) {
            for (const Op op : {Op::Store, Op::Drop}) {
                for (int at = 0; at < (op == Op::Drop ? 2 : 1); ++at) {
                    int i = 0;
                    for (const std::size_t n : lengths) {
                        const bool recover = (i++ % 5) == 0 || n >= 8191;
                        Cut(st, op, at, {Tear::Mix, n}, sizes, size, recover);
                        Cut(st, op, at, {Tear::Trunc, n}, sizes, size, recover);
                    }
                    Cut(st, op, at, {Tear::Empty, 0}, sizes, size, true);
                    Cut(st, op, at, {Tear::Gone, 0}, sizes, size, true);
                }
            }
        }
    }
    if (every) { // every single length, over two runs on the card
        const std::vector<State> states = States(sizes, kRunPayloadCapacity);
        for (const std::size_t n : Lengths(true, kRunPayloadCapacity)) {
            Cut(states[2], Op::Store, 0, {Tear::Mix, n}, sizes, kRunPayloadCapacity, false);
            Cut(states[2], Op::Drop, 0, {Tear::Mix, n}, sizes, kRunPayloadCapacity, false);
            Cut(states[2], Op::Drop, 1, {Tear::Mix, n}, sizes, kRunPayloadCapacity, false);
        }
    }
    std::printf("cases=%ld\n", gCases);
}

// --- long random sequences against a simple model --------------------------------------------------------------------

void Random(unsigned seed, int steps) {
    std::mt19937 rng(seed);
    const auto pick = [&rng](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
    std::map<unsigned, std::size_t> sizes;
    Card card;
    auto slots = std::make_unique<RunSlots>();
    RunRecord r;
    slots->Load(card, r);
    unsigned disk = 0; // what a start of the game would find now
    unsigned mem = 0;  // the newest write that was reported as done: what the running RunSlots goes by
    bool existed = false;
    unsigned nextId = 1;
    long stores = 0, drops = 0, failed = 0, cuts = 0, reloads = 0;
    for (int step = 0; step < steps && gFailures == 0; ++step) {
        const bool isDrop = pick(100) < 35;
        const unsigned kind = pick(100);
        const Fault fault = kind < 55   ? Fault::None
                            : kind < 65 ? Fault::FailNothing
                            : kind < 75 ? Fault::FailPartial
                            : kind < 85 ? Fault::FailWritten
                                        : Fault::Crash;
        Tear tear;
        tear.mode = pick(10) < 4 ? Tear::Mix : (pick(2) != 0 ? Tear::Trunc : static_cast<Tear::Mode>(pick(5)));
        tear.n = pick(3) == 0 ? pick(40) : (pick(2) != 0 ? 8192 - pick(4) : pick(8193));
        const int at = isDrop ? static_cast<int>(pick(2)) : 0;
        const std::size_t size = 4 + (pick(8) == 0 ? kRunPayloadCapacity - 4 : pick(600));
        card.Arm(fault, at, tear);
        const unsigned id = isDrop ? 0 : nextId++;
        bool done = false, cut = false;
        try {
            done = isDrop ? slots->Drop(card) : StoreId(*slots, card, id, size, sizes);
        } catch (const PowerCut &) {
            cut = true;
        }
        const bool hit = fault != Fault::None && card.writes > at;
        const int writes = card.writes;
        card.Arm(Fault::None, -1, {});
        const Seen seen = Look(card, sizes);
        const std::string where = "seed " + std::to_string(seed) + " step " + std::to_string(step) +
                                  (isDrop ? " Drop" : " Store") + " fault " + std::to_string(static_cast<int>(fault)) +
                                  " at " + std::to_string(at) + " writes " + std::to_string(writes) + " saw " +
                                  std::to_string(seen.id) + " disk " + std::to_string(disk) + " mem " +
                                  std::to_string(mem);
        if (existed) {
            CHECK(seen.load == RunLoad::Run || seen.load == RunLoad::None, where + ": a message");
        }
        if (!hit) {
            CHECK(done && !cut, where + ": no fault and not done");
            CHECK(seen.id == id, where);
            if (isDrop) {
                CHECK(!card.HoldsReadableRun(), where + ": a copy stays");
            }
            mem = id;
            existed = existed || writes > 0;
        } else {
            CHECK(!done, where + ": reported done");
            const bool secondMark = isDrop && at == 1; // the first mark is stored: nothing may bring a run back
            if (!isDrop && fault == Fault::FailWritten) {
                CHECK(seen.id == id, where);
            } else if (!isDrop && cut) {
                CHECK(seen.id == id || seen.id == disk || seen.id == mem, where);
            } else if (!isDrop) {
                CHECK(seen.id == disk || seen.id == mem, where);
            } else if (secondMark) {
                CHECK(seen.id == 0, where);
                mem = 0;
                existed = true;
            } else {
                CHECK(seen.id == 0 || seen.id == disk || seen.id == mem, where);
            }
            ++failed;
        }
        disk = seen.id;
        stores += !isDrop;
        drops += isDrop;
        if (cut || pick(100) < 4) { // the game starts again
            slots = std::make_unique<RunSlots>();
            const RunLoad l = slots->Load(card, r);
            CHECK((l == RunLoad::Run) == (disk != 0), where + ": reload");
            mem = disk;
            cuts += cut;
            ++reloads;
        } else if (isDrop && !done && pick(2) == 0) { // "false: call it again"
            CHECK(slots->Drop(card), where + ": second Drop");
            CHECK(Look(card, sizes).id == 0 && !card.HoldsReadableRun(), where + ": second Drop left a run");
            disk = mem = 0;
            existed = true;
        }
    }
    std::printf("stores=%ld drops=%ld failed=%ld cuts=%ld reloads=%ld\n", stores, drops, failed, cuts, reloads);
}

// A write that says it failed, at each write of Store and Drop and in each of its three shapes, from every state: the
// next Store or Drop ends right.
void Reported() {
    std::map<unsigned, std::size_t> sizes;
    const std::vector<State> states = States(sizes, 500);
    long cases = 0;
    const Tear tears[] = {{Tear::Mix, 1},      {Tear::Mix, 40},  {Tear::Mix, 8000}, {Tear::Trunc, 0},
                          {Tear::Trunc, 8191}, {Tear::Empty, 0}, {Tear::Gone, 0}};
    for (const State &st : states) {
        for (const Op op : {Op::Store, Op::Drop}) {
            for (int at = 0; at < 2; ++at) {
                for (const Fault fault : {Fault::FailNothing, Fault::FailPartial, Fault::FailWritten}) {
                    for (const Tear &tear : tears) {
                        for (const Op then : {Op::Store, Op::Drop}) {
                            Card card = st.card;
                            auto slots = std::make_unique<RunSlots>();
                            RunRecord r;
                            slots->Load(card, r);
                            card.Arm(fault, at, tear);
                            const bool done = op == Op::Store ? StoreId(*slots, card, 200, 500, sizes) : slots->Drop(card);
                            if (card.writes <= at) {
                                continue;
                            }
                            const std::string where = std::string(st.name) + " fault " +
                                                      std::to_string(static_cast<int>(fault)) + " at " +
                                                      std::to_string(at) + " tear " + std::to_string(tear.mode);
                            CHECK(!done, where + ": a failed write reported as done");
                            card.Arm(Fault::None, -1, {});
                            if (then == Op::Store) {
                                CHECK(StoreId(*slots, card, 201, 500, sizes), where + ": Store");
                                CHECK(Look(card, sizes).id == 201, where + ": Store not loaded");
                            } else {
                                CHECK(slots->Drop(card), where + ": Drop");
                                CHECK(Look(card, sizes).id == 0 && !card.HoldsReadableRun(), where + ": Drop left a run");
                                const int writes = card.writes;
                                CHECK(slots->Drop(card) && card.writes == writes, where + ": Drop writes again");
                            }
                            ++cases;
                        }
                    }
                }
            }
        }
    }
    // a card that fails every time: Drop stays false and finishes when the card works again
    Card card;
    RunSlots slots;
    CHECK(StoreId(slots, card, 1, 20, sizes) && StoreId(slots, card, 2, 20, sizes), "setup");
    for (int i = 0; i < 20; ++i) {
        card.Arm(Fault::FailNothing, 0, {});
        CHECK(!slots.Drop(card), "drop on a failing card");
        CHECK(Look(card, sizes).id == 2, "untouched");
        card.Arm(Fault::FailNothing, 0, {});
        CHECK(!StoreId(slots, card, 3, 20, sizes), "store on a failing card");
        CHECK(Look(card, sizes).id == 2, "untouched");
    }
    card.Arm(Fault::None, -1, {});
    CHECK(slots.Drop(card) && Look(card, sizes).id == 0 && !card.HoldsReadableRun(), "at last");
    std::printf("cases=%ld\n", cases);
}

// --- the copy in memory ----------------------------------------------------------------------------------------------

struct Sink : RunSaveSink {
    int runs = 0, drops = 0;
    bool pending = false;
    RunInfo info;
    Bytes payload;
    void SubmitRun(const RunInfo &i, const std::uint8_t *p, std::size_t n) override {
        ++runs;
        info = i;
        payload.assign(p, p + n);
    }
    void SubmitRunDrop() override { ++drops; }
    bool RunWritePending() const override { return pending; }
};

void Memory() {
    auto state = std::make_unique<RunSaveState>();
    const Bytes a = PayloadOf(1, kRunPayloadCapacity), b = PayloadOf(2, 33);
    const Bytes big(kRunPayloadCapacity + 1, 1);
    const auto holds = [&state](unsigned id, const Bytes &p) {
        return state->HasRun() && state->PayloadSize() == p.size() &&
               std::memcmp(state->Payload(), p.data(), p.size()) == 0 && state->Info().floor == InfoOf(id).floor &&
               state->Info().section == InfoOf(id).section &&
               state->Info().classicBalance == InfoOf(id).classicBalance;
    };
    const auto empty = [&state] {
        return !state->HasRun() && state->PayloadSize() == 0 && state->Info().floor == 0;
    };
    CHECK(empty() && !state->Writing() && state->TakeNotice() == RunLoad::None, "fresh");
    state->Store(InfoOf(1), a.data(), a.size()); // no sink yet: memory only
    CHECK(holds(1, a) && !state->Writing(), "without a sink");
    state->Drop();
    CHECK(empty(), "drop without a sink");

    Sink sink;
    state->SetSink(&sink);
    state->Drop();
    CHECK(sink.drops == 0, "no drop without a run");
    state->Store(InfoOf(2), b.data(), b.size());
    CHECK(sink.runs == 1 && sink.payload == b && sink.info.floor == InfoOf(2).floor && holds(2, b), "store");
    state->Store(InfoOf(3), nullptr, 4);
    state->Store(InfoOf(3), b.data(), 0);
    state->Store(InfoOf(3), big.data(), big.size());
    CHECK(sink.runs == 1 && holds(2, b), "refused stores change nothing");
    state->Store(InfoOf(1), a.data(), a.size());
    CHECK(sink.runs == 2 && sink.payload == a && holds(1, a), "replaced, full size");
    sink.pending = true;
    CHECK(state->Writing(), "writing");
    sink.pending = false;
    CHECK(!state->Writing(), "written");
    state->Drop();
    state->Drop();
    CHECK(sink.drops == 1 && empty(), "drop once");

    for (const RunLoad outcome : {RunLoad::None, RunLoad::Run, RunLoad::Damaged, RunLoad::OtherVersion}) {
        state->Store(InfoOf(2), b.data(), b.size());
        const int runs = sink.runs, drops = sink.drops;
        state->Reset(outcome, InfoOf(1), a.data(), a.size());
        CHECK(sink.runs == runs && sink.drops == drops, "Reset writes nothing");
        if (outcome == RunLoad::Run) {
            CHECK(holds(1, a), "Reset with a run");
        } else {
            CHECK(empty(), "Reset without a run");
        }
        const RunLoad notice = outcome == RunLoad::Damaged || outcome == RunLoad::OtherVersion ? outcome : RunLoad::None;
        CHECK(state->TakeNotice() == notice, "notice");
        CHECK(state->TakeNotice() == RunLoad::None, "only once");
        state->Drop();
        CHECK(sink.drops == drops + (outcome == RunLoad::Run ? 1 : 0), "Drop after Reset");
    }
    state->Reset(RunLoad::Run, InfoOf(1), nullptr, 5);
    CHECK(!state->HasRun(), "Reset with a null payload");
    state->Reset(RunLoad::Run, InfoOf(1), big.data(), big.size());
    CHECK(!state->HasRun(), "Reset with too much");
    state->Reset(RunLoad::Damaged, RunInfo{}, nullptr, 0);
    state->Reset(RunLoad::None, RunInfo{}, nullptr, 0);
    CHECK(state->TakeNotice() == RunLoad::None, "a later Reset clears the notice");
    CHECK(&RunSave() == &RunSave(), "one RunSave");
    std::printf("state\n");
}

// --- the saves of 1.0.0 and 1.1.0 ------------------------------------------------------------------------------------

static_assert(kFileSize == 137 && kVersion == 1, "the settings file of 1.0.0 / 1.1.0");

// One directory of files by name, seen through both interfaces, as savedata0: is.
struct Directory : SaveStorage, RunStorage {
    std::map<std::string, Bytes> files;
    static const char *SaveName(int slot) { return slot == 0 ? "save_a.bin" : "save_b.bin"; }
    static const char *RunName(int slot) { return slot == 0 ? "run_a.bin" : "run_b.bin"; }
    core::ReadStatus Read(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) override {
        const auto it = files.find(SaveName(slot));
        if (it == files.end()) {
            return core::ReadStatus::Missing;
        }
        got = std::min(it->second.size(), capacity);
        std::copy_n(it->second.data(), got, buffer);
        return core::ReadStatus::Ok;
    }
    bool Write(int slot, const std::uint8_t *data, std::size_t size) override {
        files[SaveName(slot)].assign(data, data + size);
        return true;
    }
    RunStorage::ReadStatus ReadRun(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) override {
        const auto it = files.find(RunName(slot));
        if (it == files.end()) {
            return RunStorage::ReadStatus::Missing;
        }
        got = std::min(it->second.size(), capacity);
        std::copy_n(it->second.data(), got, buffer);
        return RunStorage::ReadStatus::Ok;
    }
    bool WriteRun(int slot, const std::uint8_t *data, std::size_t size) override {
        files[RunName(slot)].assign(data, data + size);
        return true;
    }
};

// Loads the settings and progress; the answer is everything a start of the game takes from them.
std::string LoadSettings(Directory &dir) {
    SaveSlots slots;
    SavePayload payload;
    const LoadResult r = slots.Load(dir, payload);
    Bytes again(kFileSize);
    EncodeSave(payload, r.sequence, again.data());
    return std::to_string(static_cast<int>(r.outcome)) + " " + std::to_string(r.slot) + " " +
           std::to_string(r.sequence) + " " + Hex(again.data(), again.size());
}

void OldSaves(const Bytes &a, const Bytes &b) {
    Directory dir;
    dir.files["save_a.bin"] = a;
    dir.files["save_b.bin"] = b;
    const std::string before = LoadSettings(dir);
    const auto saves = [&dir] { return std::make_pair(dir.files["save_a.bin"], dir.files["save_b.bin"]); };
    const auto untouched = saves();
    const auto same = [&](const char *when) {
        CHECK(saves() == untouched, std::string("save files changed: ") + when);
        CHECK(LoadSettings(dir) == before, std::string("settings load differently: ") + when);
    };
    RunSlots slots;
    RunRecord r;
    CHECK(slots.Load(dir, r) == RunLoad::None, "an old card has no run and says nothing");
    CHECK(slots.Drop(dir) && dir.files.size() == 2, "and nothing is written for it");
    const Bytes p = PayloadOf(1, kRunPayloadCapacity);
    CHECK(slots.Store(dir, InfoOf(1), p.data(), p.size()), "store");
    same("one run");
    CHECK(slots.Store(dir, InfoOf(2), p.data(), 10), "store");
    same("two runs");
    CHECK(slots.Drop(dir), "drop");
    same("dropped");
    dir.files["run_a.bin"] = Bytes(100, 0x42);
    dir.files["run_b.bin"] = a; // a settings file under a run's name is not a run
    CHECK(slots.Load(dir, r) == RunLoad::Damaged, "run files damaged");
    same("damaged run files");
    // and the other way round: writing the settings leaves the runs alone
    CHECK(slots.Store(dir, InfoOf(3), p.data(), 10), "store");
    const Bytes runA = dir.files["run_a.bin"], runB = dir.files["run_b.bin"];
    SaveSlots settings;
    SavePayload payload;
    settings.Load(dir, payload);
    CHECK(settings.Write(dir, payload) && settings.Write(dir, payload), "settings written");
    CHECK(dir.files["run_a.bin"] == runA && dir.files["run_b.bin"] == runB, "runs changed by the settings");
    std::printf("%s\n", before.c_str());
}

} // namespace

int main() {
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;
        gFailures = 0;
        if (cmd == "encode") { // seq section classic floor payload-hex|- ("-": no payload, the mark)
            unsigned long seq = 0;
            unsigned section = 0, classic = 0, floor = 0;
            std::string hex;
            in >> seq >> section >> classic >> floor >> hex;
            const Bytes p = Unhex(hex);
            const RunInfo info{static_cast<std::uint8_t>(section), static_cast<std::uint8_t>(classic),
                               static_cast<std::uint16_t>(floor)};
            std::unique_ptr<std::uint8_t[]> out(new std::uint8_t[kRunFileSize]);
            std::memset(out.get(), 0xCC, kRunFileSize);
            const bool ok = EncodeRunFile(info, hex == "-" ? nullptr : p.data(), p.size(), static_cast<std::uint32_t>(seq),
                                          out.get());
            std::printf("%s\n", ok ? Hex(out.get(), kRunFileSize).c_str() : "refused");
        } else if (cmd == "decode") {
            std::string hex;
            in >> hex;
            const Bytes b = Unhex(hex);
            RunRecord r;
            const RunDecode d = DecodeExact(b.data(), b.size(), r);
            if (d == RunDecode::Run || d == RunDecode::NoRun) {
                std::printf("%s|%u|%u|%u|%u|%zu|%s\n", RunDecodeText(d), static_cast<unsigned>(r.sequence),
                            r.info.section, r.info.classicBalance, r.info.floor, r.payloadSize,
                            Hex(b.data() + kRunHeaderSize, r.payloadSize).c_str());
            } else {
                std::printf("%s\n", RunDecodeText(d));
            }
        } else {
            if (cmd == "corrupt" || cmd == "truncate") {
                std::string hex;
                in >> hex;
                cmd == "corrupt" ? Corrupt(Unhex(hex)) : Truncate(Unhex(hex));
            } else if (cmd == "fuzz") {
                unsigned seed = 0;
                int rounds = 0;
                in >> seed >> rounds;
                Fuzz(seed, rounds);
            } else if (cmd == "version") {
                Version();
            } else if (cmd == "slots") {
                Slots();
            } else if (cmd == "torn") {
                int every = 0;
                in >> every;
                Torn(every != 0);
            } else if (cmd == "random") {
                unsigned seed = 0;
                int steps = 0;
                in >> seed >> steps;
                Random(seed, steps);
            } else if (cmd == "reported") {
                Reported();
            } else if (cmd == "memory") {
                Memory();
            } else if (cmd == "oldsaves") {
                std::string a, b;
                in >> a >> b;
                OldSaves(Unhex(a), Unhex(b));
            } else {
                Fail("unknown command " + cmd);
            }
            std::printf(gFailures == 0 ? "ok\n" : "failed %d\n", gFailures);
        }
    }
    return 0;
}
