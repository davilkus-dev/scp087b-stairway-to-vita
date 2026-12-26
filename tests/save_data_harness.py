"""The C++ side of tests/test_save_data.py (M6 step 6.2): src/core/save_data.cpp compiled for the host with a line
protocol on stdin / stdout. src/core is plain C++ (no Vita headers), so the real file, not a copy, is what the Python
side checks against its own independent encoder (struct + zlib.crc32). The game itself is never built for a host
(D-110); this harness is for the one plain-C++ module, as tests/events_harness_53.py is for the event templates.

Commands (one per line; every answer is one line):
  crc <hex>                              -> the CRC-32 of the bytes
  defaults                               -> the fields of DefaultPayload()
  encode <seq> <23 field numbers>        -> the 137 bytes as hex (fields in FIELDS order, floats as IEEE bit patterns)
  decode <hex>                           -> status=<text> seq=<n> then the 23 fields
  sanitize <23 field numbers>            -> the fields after Sanitize
  load <A> <B>                           -> outcome=.. slot=.. seq=.. then the 23 fields (A, B: hex, '-' missing, '!' failed)
  slots <A> <B> <w1,w2,..>               -> load, then one writes: each w is ok or fail; prints "write n slot=S ok=0|1
                                            seq=N" per write (deaths of the payload = n) and the final A= / B= hex
  repair <A> <B>                         -> load, write back if repaired (as platform::SaveData::Load), load again:
                                            "repaired=R lower=L second=S" for each of the two loads
  second                                 -> MarkReachedSecondArea on a fresh state, then on one already there
  state                                  -> the scripted SaveState run (dirty flag and Commit counts), see main()
"""

import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")

# The order of the numbers in encode / decode / sanitize / defaults.
FIELDS = ["language", "powerMode", "invertLookY", "skipIntro", "brightness", "gammaX100", "lookSensitivityBits",
          "deadZoneUnused", "volMaster", "volMusic", "volEffects", "unlockAllSections", "controlHintsShown",
          "calibrationDone", "classicBalance", "reachedLowerSector", "reachedSecondArea", "lastSection", "introSeen", "endingsSeen",
          "deaths", "runsStarted", "deepestFloor"]

HARNESS = r'''
#include "core/save_data.h"
#include <cstdio>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using namespace core;

static std::string Hex(const std::uint8_t *d, std::size_t n) {
    static const char *h = "0123456789abcdef";
    std::string s;
    for (std::size_t i = 0; i < n; ++i) { s += h[d[i] >> 4]; s += h[d[i] & 15]; }
    return s;
}
static std::vector<std::uint8_t> Unhex(const std::string &s) {
    std::vector<std::uint8_t> v;
    for (std::size_t i = 0; i + 1 < s.size(); i += 2) v.push_back((std::uint8_t)std::stoi(s.substr(i, 2), nullptr, 16));
    return v;
}
static std::uint32_t Bits(float f) { std::uint32_t b; std::memcpy(&b, &f, 4); return b; }
static float FromBits(std::uint32_t b) { float f; std::memcpy(&f, &b, 4); return f; }
static std::string Fields(const SavePayload &p) {
    const SaveSettings &s = p.settings; const SaveProgress &g = p.progress;
    std::ostringstream o;
    o << (int)s.language << ' ' << (int)s.powerMode << ' ' << (int)s.invertLookY << ' ' << (int)s.skipIntro << ' '
      << s.brightness << ' ' << s.gammaX100 << ' ' << Bits(s.lookSensitivity) << ' ' << (int)s.deadZoneUnused << ' '
      << (int)s.volMaster << ' ' << (int)s.volMusic << ' ' << (int)s.volEffects << ' ' << (int)s.unlockAllSections
      << ' ' << (int)s.controlHintsShown << ' ' << (int)s.calibrationDone << ' ' << (int)s.classicBalance << ' ' << (int)g.reachedLowerSector << ' '
      << (int)g.reachedSecondArea << ' ' << (int)g.lastSection << ' ' << (int)g.introSeen << ' ' << g.endingsSeen
      << ' ' << g.deaths << ' ' << g.runsStarted << ' ' << g.deepestFloor;
    return o.str();
}
static SavePayload ReadFields(std::istream &in) {
    long long v[23];
    for (int i = 0; i < 23; ++i) in >> v[i];
    SavePayload p;
    SaveSettings &s = p.settings; SaveProgress &g = p.progress;
    s.language = (std::uint8_t)v[0]; s.powerMode = (std::uint8_t)v[1]; s.invertLookY = (std::uint8_t)v[2];
    s.skipIntro = (std::uint8_t)v[3]; s.brightness = (std::int16_t)v[4]; s.gammaX100 = (std::uint16_t)v[5];
    s.lookSensitivity = FromBits((std::uint32_t)v[6]); s.deadZoneUnused = (std::uint8_t)v[7];
    s.volMaster = (std::uint8_t)v[8]; s.volMusic = (std::uint8_t)v[9]; s.volEffects = (std::uint8_t)v[10];
    s.unlockAllSections = (std::uint8_t)v[11]; s.controlHintsShown = (std::uint8_t)v[12];
    s.calibrationDone = (std::uint8_t)v[13]; s.classicBalance = (std::uint8_t)v[14]; g.reachedLowerSector = (std::uint8_t)v[15];
    g.reachedSecondArea = (std::uint8_t)v[16]; g.lastSection = (std::uint8_t)v[17]; g.introSeen = (std::uint8_t)v[18];
    g.endingsSeen = (std::uint32_t)v[19]; g.deaths = (std::uint32_t)v[20]; g.runsStarted = (std::uint32_t)v[21];
    g.deepestFloor = (std::uint32_t)v[22];
    return p;
}

struct Fake : SaveStorage {
    std::vector<std::uint8_t> file[2];
    ReadStatus status[2] = {ReadStatus::Missing, ReadStatus::Missing};
    std::vector<bool> writeOk; std::size_t writes = 0; int lastSlot = -1;
    ReadStatus Read(int slot, std::uint8_t *buf, std::size_t cap, std::size_t &got) override {
        got = 0;
        if (status[slot] != ReadStatus::Ok) return status[slot];
        got = file[slot].size() < cap ? file[slot].size() : cap;
        std::memcpy(buf, file[slot].data(), got);
        return ReadStatus::Ok;
    }
    bool Write(int slot, const std::uint8_t *d, std::size_t n) override {
        lastSlot = slot;
        const bool ok = writes < writeOk.size() ? (bool)writeOk[writes] : true;
        ++writes;
        if (ok) { file[slot].assign(d, d + n); status[slot] = ReadStatus::Ok; }
        return ok;
    }
    void Set(int slot, const std::string &s) {
        if (s == "-") status[slot] = ReadStatus::Missing;
        else if (s == "!") status[slot] = ReadStatus::Failed;
        else { status[slot] = ReadStatus::Ok; file[slot] = Unhex(s); }
    }
};
static const char *Outcome(LoadOutcome o) {
    return o == LoadOutcome::Loaded ? "loaded" : (o == LoadOutcome::FirstLaunch ? "first" : "damaged");
}

struct CountSink : SaveSink {
    int submits = 0; SavePayload last;
    void Submit(const SavePayload &p) override { ++submits; last = p; }
};

int main() {
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;
        if (cmd == "crc") {
            std::string h; in >> h; const auto b = Unhex(h);
            std::printf("%u\n", Crc32(b.data(), b.size()));
        } else if (cmd == "defaults") {
            std::printf("%s\n", Fields(DefaultPayload()).c_str());
        } else if (cmd == "encode") {
            unsigned seq; in >> seq; const SavePayload p = ReadFields(in);
            std::uint8_t out[kFileSize]; EncodeSave(p, seq, out);
            std::printf("%s\n", Hex(out, kFileSize).c_str());
        } else if (cmd == "decode") {
            std::string h; in >> h; const auto b = Unhex(h);
            SavePayload p; std::uint32_t seq = 0;
            const DecodeStatus st = DecodeSave(b.data(), b.size(), p, seq);
            std::printf("status=%s seq=%u %s\n", DecodeStatusText(st), seq, st == DecodeStatus::Ok ? Fields(p).c_str() : "");
        } else if (cmd == "mp_encode") { // D-200: name bytes in hex ("-": none), address, port, seconds
            std::string h; unsigned address, port, seconds; in >> h >> address >> port >> seconds;
            SavePayload p; const auto b = Unhex(h == "-" ? "" : h);
            std::memcpy(p.multiplayer.name, b.data(), b.size() < kPlayerNameBytes ? b.size() : kPlayerNameBytes);
            p.multiplayer.address = address; p.multiplayer.port = (std::uint16_t)port;
            p.multiplayer.scareCooldown = (std::uint8_t)seconds;
            std::uint8_t out[kFileSize]; EncodeSave(p, 1, out);
            std::printf("%s\n", Hex(out, kFileSize).c_str());
        } else if (cmd == "mp_decode") {
            std::string h; in >> h; const auto b = Unhex(h);
            SavePayload p; std::uint32_t seq = 0;
            const DecodeStatus st = DecodeSave(b.data(), b.size(), p, seq);
            const SaveMultiplayer &m = p.multiplayer;
            std::printf("%s [%s] %u %u %u\n", DecodeStatusText(st),
                        Hex((const std::uint8_t *)m.name, std::strlen(m.name)).c_str(), (unsigned)m.address,
                        (unsigned)m.port, (unsigned)m.scareCooldown);
        } else if (cmd == "mp_state") {
            SaveState st; SaveMultiplayer m = st.Multiplayer(); st.SetMultiplayer(m);
            const int before = st.Dirty(); m.port = 8730; st.SetMultiplayer(m);
            std::printf("%d %d\n", before, st.Dirty() ? 1 : 0);
        } else if (cmd == "sanitize") {
            SavePayload p = ReadFields(in); Sanitize(p);
            std::printf("%s\n", Fields(p).c_str());
        } else if (cmd == "load" || cmd == "slots") {
            std::string a, b, w; in >> a >> b;
            Fake fake; fake.Set(0, a); fake.Set(1, b);
            if (cmd == "slots") {
                in >> w; std::stringstream ws(w); std::string item;
                while (std::getline(ws, item, ',')) fake.writeOk.push_back(item == "ok");
            }
            SaveSlots slots; SavePayload p;
            const LoadResult r = slots.Load(fake, p);
            std::printf("outcome=%s slot=%d seq=%u %s\n", Outcome(r.outcome), r.slot, r.sequence, Fields(p).c_str());
            if (cmd == "slots") {
                for (std::size_t i = 0; i < fake.writeOk.size(); ++i) {
                    SavePayload q = p; q.progress.deaths = (std::uint32_t)i + 1;
                    const bool ok = slots.Write(fake, q);
                    std::printf("write %zu slot=%d ok=%d seq=%u current=%d\n", i + 1, fake.lastSlot, ok ? 1 : 0,
                                slots.Sequence(), slots.CurrentSlot());
                }
                for (int s = 0; s < 2; ++s)
                    std::printf("%c=%s\n", s == 0 ? 'A' : 'B', fake.status[s] == ReadStatus::Ok ? Hex(fake.file[s].data(), fake.file[s].size()).c_str() : "-");
            }
        } else if (cmd == "repair") {
            std::string a, b; in >> a >> b;
            Fake fake; fake.Set(0, a); fake.Set(1, b);
            for (int boot = 0; boot < 2; ++boot) {
                SaveSlots slots; SavePayload p;
                const LoadResult r = slots.Load(fake, p);
                std::printf("repaired=%d slot=%d lower=%d second=%d%c", r.repaired ? 1 : 0, r.slot,
                            p.progress.reachedLowerSector, p.progress.reachedSecondArea, boot == 0 ? ' ' : '\n');
                if (boot == 0 && r.repaired) { fake.writeOk.push_back(true); slots.Write(fake, p); }
            }
        } else if (cmd == "second") {
            SaveState st; CountSink sink; st.SetSink(&sink);
            st.MarkReachedSecondArea();
            std::printf("lower=%d second=%d commit=%d ", st.Progress().reachedLowerSector, st.Progress().reachedSecondArea,
                        st.Commit() ? 1 : 0);
            st.MarkReachedSecondArea();
            std::printf("again=%d\n", st.Commit() ? 1 : 0);
        } else if (cmd == "state") {
            // A scripted run: every line is "<step> dirty=<0|1> commit=<0|1> submits=<n>".
            SaveState st; CountSink sink;
            auto step = [&](const char *name, bool commit) {
                const bool did = commit ? st.Commit() : false;
                std::printf("%s dirty=%d commit=%d submits=%d\n", name, st.Dirty() ? 1 : 0, did ? 1 : 0, sink.submits);
            };
            step("fresh", false);
            step("commit-clean-no-sink", true);
            st.SetSink(&sink);
            step("commit-clean", true);
            st.MarkReachedLowerSector(); step("lower", false);
            step("commit", true);
            st.MarkReachedLowerSector(); step("lower-again", false);
            st.MarkEnding(0); st.MarkEnding(0); st.MarkEnding(1); st.MarkEnding(7); step("endings", false);
            st.NoteFloor(5); st.NoteFloor(3); st.NoteFloor(9); step("floors", false);
            step("commit2", true);
            SaveSettings s = st.Settings(); st.SetSettings(s); step("settings-same", false);
            s.brightness = 500; s.gammaX100 = 5; st.SetSettings(s); step("settings-clamped", false);
            std::printf("brightness=%d gamma=%d deepest=%u endings=%u\n", st.Settings().brightness, st.Settings().gammaX100, st.Progress().deepestFloor, st.Progress().endingsSeen);
            st.CountRunStarted(); st.CountDeath(); st.SetLastSection(2); st.SetLastSection(9); st.MarkIntroSeen(); st.MarkReachedSecondArea();
            step("misc", false);
            std::printf("runs=%u deaths=%u last=%d intro=%d second=%d\n", st.Progress().runsStarted, st.Progress().deaths, st.Progress().lastSection, st.Progress().introSeen, st.Progress().reachedSecondArea);
            step("commit3", true);
            std::printf("submitted deaths=%u runs=%u\n", sink.last.progress.deaths, sink.last.progress.runsStarted);
            st.RequestWrite(); step("request", false);
            SavePayload loaded = DefaultPayload(); loaded.progress.deaths = 4;
            st.CountDeath(); st.Reset(loaded); step("reset", false);
        }
        std::fflush(stdout);
    }
    return 0;
}
'''


def build(workdir):
    """Compile the harness into `workdir`; returns the executable path (raises RuntimeError with the compiler output)."""
    workdir = Path(workdir)
    source = workdir / "save_data_harness.cpp"
    source.write_text(HARNESS)
    exe = workdir / "save_data_harness"
    cmd = [CXX, "-std=c++17", "-O1", "-Wall", "-Wextra", f"-I{SRC}", str(source), str(SRC / "core" / "save_data.cpp"),
           "-o", str(exe)]
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(result.stderr[-6000:])
    return exe


def run(exe, lines):
    """Feed command lines, return the answer lines."""
    result = subprocess.run([str(exe)], input="\n".join(lines) + "\n", capture_output=True, text=True, check=True)
    return result.stdout.splitlines()
