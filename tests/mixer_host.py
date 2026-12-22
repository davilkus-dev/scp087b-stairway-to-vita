"""The real src/engine/audio/mixer_soloud.cpp and stream_cache.cpp (and assets/pack.cpp) built for the host over a fake
SoLoud (tests/fake_soloud/) and a fake memory card that can stall or fail, for tests of the streamed sounds (D-187).

The packs are real ones (tools/assets/pack.py); the streams in them are a made-up format instead of Vorbis: a header,
then 16-bit words that count upwards, each standing for five samples in the menu track (141 kbit/s; the real one has
125) and four in the game sound (176 kbit/s; the richest real one has 150). The fake
decoder checks every word against its place in the file, so a wrong block is "garbage" and a short read is the "hang" the
package's WavStream would fall into.

The card's reads are counted by the thread that makes them: the MIXER (inside `mix()`, SoLoud's audio lock held), the
CONTROL thread (any other call of the test's), or the reader thread. The control and mixer threads never block in the fake
card, they are only counted; the reader thread blocks while the card is stalled.

Set AUDIO_SRC to another tree's src/ to run the same scenarios against it (the code before D-187 fails them).
Not a PC build of the game (D-110): these translation units only, to test their rules. Nothing here ran on a Vita.
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from assets import pack  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
HEADER = 4096
MENU = 'music/menu.ogg.stream'
CHASE = 'sfx/events/chase.ogg.2d'


def stream(words, per_word):
    body = b''.join(struct.pack('<H', i % 30000 + 1) for i in range(words))
    return (b'OggS' + struct.pack('<II', words * per_word, per_word)).ljust(HEADER, b'\0') + body


def write_packs(folder):
    menu = stream(400 * 1024, 5)   # 800 KiB, 46 s
    chase = stream(128 * 1024, 4)  # 256 KiB, 12 s
    pack.write_pack(folder / 'menu.pak', 'menu', [(MENU, pack.TYPE_RAW, menu, len(menu), 0, 0)])
    pack.write_pack(folder / 'game.pak', 'game', [(CHASE, pack.TYPE_OGG_STREAM, chase, len(chase), 44100, 1)])


HARNESS = r'''
#include "engine/assets/pack.h"
#include "engine/audio/mixer.h"
#include "platform/file_reader.h"
#include "platform/log.h"
#include "platform/runtime.h"
#include "platform/thread.h"

#include <soloud.h>
#include <soloud_wavstream.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); card::report(); std::fflush(stdout); std::_Exit(1); } } while (0)

namespace card {
thread_local bool inMixer = false;
thread_local bool isReader = false;
std::mutex lock;
std::condition_variable turn;
std::atomic<std::uint64_t> nowUs{1000000};
bool stalled = false, readerBlocked = false;
bool loading = false; // a load function is running: its reads are expected
int failIn = -1, failCount = 0; // the failIn-th read from now fails, and the failCount - 1 after it
std::uint64_t idle = 0;
int mixerReads = 0, controlReads = 0, readerReads = 0, allReads = 0;
int hang = 0, garbage = 0, openFailed = 0;
std::map<std::string, std::vector<unsigned char>> files;
std::vector<std::string> names;
bool readerRuns = false;

void report() {
    std::printf("card: mixer reads %d, control reads %d, reader reads %d; hang %d, garbage %d, open failed %d\n", mixerReads,
                controlReads, readerReads, hang, garbage, openFailed);
}
void stall(bool on) {
    std::lock_guard<std::mutex> l(lock);
    stalled = on;
    turn.notify_all();
}
void failFrom(int in, int count) {
    std::lock_guard<std::mutex> l(lock);
    failIn = in;
    failCount = count;
}
// One access of the card by the calling thread; false if this one fails.
bool access() {
    std::unique_lock<std::mutex> l(lock);
    if (!loading) {
        if (inMixer) {
            ++mixerReads;
        } else if (isReader) {
            ++readerReads;
        } else {
            ++controlReads;
        }
    }
    if (isReader) {
        readerBlocked = true;
        turn.notify_all();
        turn.wait(l, [] { return !stalled; });
        readerBlocked = false;
    }
    ++allReads;
    if (failIn > 0) {
        --failIn;
    }
    if (failIn == 0 && failCount > 0) {
        --failCount;
        return false;
    }
    return true;
}
// Waits until the reader thread has nothing left to do, or is stuck in a stalled read.
void settle() {
    std::unique_lock<std::mutex> l(lock);
    if (!readerRuns) {
        return;
    }
    const std::uint64_t mark = idle + 2;
    if (!turn.wait_for(l, std::chrono::seconds(20), [&] { return idle >= mark || (stalled && readerBlocked); })) {
        std::printf("FAIL the reader thread did not settle\n");
        std::_Exit(1);
    }
}
} // namespace card

namespace platform {
std::uint64_t MonotonicMicros() { return card::nowUs.load(); }
static std::thread *readerThread;
bool Thread::Start(const char *, int, ThreadEntry entry, void *user) {
    id_ = 1;
    card::readerRuns = true;
    readerThread = new std::thread([entry, user] {
        card::isReader = true;
        entry(user);
    });
    return true;
}
void Thread::Join() {
    if (id_ < 0) {
        return;
    }
    card::stall(false);
    readerThread->join();
    delete readerThread;
    card::readerRuns = false;
    id_ = -1;
}
void SleepMicros(std::uint32_t) {
    {
        std::lock_guard<std::mutex> l(card::lock);
        ++card::idle;
        card::turn.notify_all();
    }
    std::this_thread::sleep_for(std::chrono::microseconds(20));
}
int CurrentThreadId() { return 7; }
int PinThreadToCore(int, int) { return 1; }
int ThreadCoreMask(int) { return 1; }
bool MaskIsCore(int, int) { return true; }
Log::Log(const char *, Mode mode) : mode_(mode) {}
Log::~Log() = default;
void Log::Write(const char *, ...) {}
void Log::Flush() {}

FileReader::~FileReader() { Close(); }
void FileReader::Close() {
    fd_ = -1;
    size_ = 0;
}
bool FileReader::Open(const char *path) {
    Close();
    if (!card::access()) {
        return false;
    }
    for (std::size_t i = 0; i < card::names.size(); ++i) {
        if (card::names[i] == path) {
            fd_ = static_cast<int>(i);
            size_ = card::files[path].size();
            return true;
        }
    }
    return false;
}
bool FileReader::ReadAt(std::uint64_t offset, void *destination, std::size_t size) {
    if (!card::access()) {
        return false;
    }
    if (fd_ < 0 || offset + size > size_) {
        return false;
    }
    std::memcpy(destination, card::files[card::names[static_cast<std::size_t>(fd_)]].data() + offset, size);
    return true;
}
} // namespace platform

// --- the fake SoLoud -------------------------------------------------------------------------------------------------
namespace SoLoud {
struct FakeVoice {
    AudioSourceInstance *instance = nullptr;
    AudioSource *source = nullptr;
    bool paused = false;
    double time = 0.0;
    std::vector<float> last;
    int silent = 0, sounding = 0; // buffers
};
std::map<handle, FakeVoice> voices;
handle nextHandle = 1;
Soloud *engine = nullptr;

result Soloud::init(unsigned, unsigned, unsigned, unsigned, unsigned) { engine = this; return 0; }
void Soloud::deinit() {
    while (!voices.empty()) {
        stop(voices.begin()->first);
    }
}
handle Soloud::play(AudioSource &source, float, float, bool paused) {
    FakeVoice v;
    v.instance = source.createInstance(); // before the audio lock
    v.instance->mFlags = source.mLoop ? AudioSourceInstance::LOOPING : 0u;
    v.instance->mChannels = source.mChannels;
    v.source = &source;
    v.paused = paused;
    source.mSoloud = this;
    voices[nextHandle] = v;
    return nextHandle++;
}
void Soloud::stop(handle voice) {
    auto it = voices.find(voice);
    if (it != voices.end()) {
        delete it->second.instance;
        voices.erase(it);
    }
}
void Soloud::stopSource(AudioSource &source) {
    for (auto it = voices.begin(); it != voices.end();) {
        if (it->second.source == &source) {
            delete it->second.instance;
            it = voices.erase(it);
        } else {
            ++it;
        }
    }
}
AudioSource::~AudioSource() {
    if (mSoloud != nullptr) {
        mSoloud->stopSource(*this);
    }
}
void Soloud::setPause(handle voice, bool paused) {
    if (voices.count(voice)) {
        voices[voice].paused = paused;
    }
}
void Soloud::setLooping(handle voice, bool loop) {
    if (voices.count(voice)) {
        voices[voice].instance->mFlags = loop ? AudioSourceInstance::LOOPING : 0u;
    }
}
bool Soloud::isValidVoiceHandle(handle voice) { return voices.count(voice) != 0; }
unsigned Soloud::getActiveVoiceCount() { return static_cast<unsigned>(voices.size()); }
unsigned Soloud::getVoiceCount() { return static_cast<unsigned>(voices.size()); }
double Soloud::getStreamTime(handle voice) { return voices.count(voice) ? voices[voice].time : 0.0; }

result WavStream::loadFile(File *file) {
    unsigned char head[12];
    file->seek(0);
    if (file->read(head, 12) != 12 || std::memcmp(head, "OggS", 4) != 0) {
        return 1;
    }
    std::memcpy(&mSampleCount, head + 4, 4);
    std::memcpy(&mBits, head + 8, 4); // samples per word
    mDataOffset = 4096;
    mChannels = 1;
    mBaseSamplerate = 44100.0f;
    mOgg = 1;
    mStreamFile = file;
    // stb_vorbis_stream_length_in_samples: scans the last 64 KiB for the last page
    unsigned char scan[512];
    file->seek(static_cast<int>(file->length() > 65536 ? file->length() - 65536 : 0));
    while (file->read(scan, sizeof scan) == sizeof scan) {
    }
    return file->pos() == file->length() ? 0 : 1;
}
AudioSourceInstance *WavStream::createInstance() { return new WavStreamInstance(this); }

WavStreamInstance::WavStreamInstance(WavStream *parent) : mParent(parent), mFile(parent->mStreamFile) {
    unsigned char head[4096];
    mFile->seek(0);
    if (mFile->read(head, sizeof head) != sizeof head || std::memcmp(head, "OggS", 4) != 0) {
        ++card::openFailed;
    }
}
void WavStreamInstance::Rewind() {
    mFile->seek(static_cast<int>(mParent->mDataOffset));
    mOffset = 0;
    left_ = 0;
}
int WavStreamInstance::Next() {
    if (left_ == 0) {
        const unsigned at = mFile->pos();
        unsigned char word[2];
        if (mFile->read(word, 2) != 2) {
            return -1;
        }
        held_ = word[0] | (word[1] << 8);
        if (static_cast<unsigned>(held_) != ((at - mParent->mDataOffset) / 2) % 30000 + 1) {
            ++card::garbage;
        }
        left_ = mParent->mBits;
    }
    --left_;
    return held_;
}
void WavStreamInstance::getAudio(float *buffer, unsigned requested) {
    std::fill(buffer, buffer + static_cast<std::size_t>(mChannels) * requested, 0.0f);
    for (unsigned i = 0; i < requested; ++i) {
        if (mOffset >= mParent->mSampleCount) {
            if ((mFlags & LOOPING) == 0) {
                mOffset += requested - i;
                return;
            }
            Rewind();
        }
        const int v = Next();
        if (v < 0) {
            ++card::hang; // the real loop asks for the next frame here for ever
            return;
        }
        for (unsigned c = 0; c < mChannels; ++c) {
            buffer[c * requested + i] = static_cast<float>(v) / 32768.0f;
        }
        ++mOffset;
    }
}
bool WavStreamInstance::hasEnded() { return (mFlags & LOOPING) == 0 && mOffset >= mParent->mSampleCount; }
} // namespace SoLoud

// --- what the scenarios use ------------------------------------------------------------------------------------------
constexpr unsigned kBuffer = 512;

// One buffer of the mixer thread.
static void mix() {
    card::settle();
    card::nowUs += kBuffer * 1000000u / 44100u;
    card::inMixer = true;
    std::vector<SoLoud::handle> ended;
    for (auto &entry : SoLoud::voices) {
        SoLoud::FakeVoice &v = entry.second;
        if (v.paused) {
            continue;
        }
        v.last.assign(static_cast<std::size_t>(v.instance->mChannels) * kBuffer, 0.0f);
        v.instance->getAudio(v.last.data(), kBuffer);
        v.time += kBuffer / 44100.0;
        bool sound = false;
        for (float s : v.last) {
            CHECK(s >= 0.0f && s <= 30001.0f / 32768.0f); // never anything but the file's words, or silence
            sound = sound || s != 0.0f;
        }
        ++(sound ? v.sounding : v.silent);
        if (v.instance->hasEnded()) {
            ended.push_back(entry.first);
        }
    }
    card::inMixer = false;
    for (SoLoud::handle h : ended) {
        SoLoud::engine->stop(h);
    }
}
static void run(int buffers) {
    for (int i = 0; i < buffers; ++i) {
        mix();
    }
}
static int seconds(double s) { return static_cast<int>(s * 44100.0 / kBuffer); }
static int silent(audio::Voice v) { return SoLoud::voices.at(v).silent; }
static int sounding(audio::Voice v) { return SoLoud::voices.at(v).sounding; }
static void pauseAll(audio::Mixer &mixer, const std::vector<audio::Voice> &all, bool paused) {
    for (audio::Voice v : all) {
        mixer.SetPause(v, paused);
    }
}
static void clean() {
    CHECK(card::mixerReads == 0);
    CHECK(card::controlReads == 0);
    CHECK(card::hang == 0);
    CHECK(card::garbage == 0);
    CHECK(card::openFailed == 0);
}

struct World {
    platform::Log log{"t"};
    audio::Mixer mixer;
    int chase = -1;
    World() {
        card::loading = true;
        CHECK(mixer.Init(32, log));
        CHECK(mixer.MusicLoad(0, "menu.pak", 0, "music/menu.ogg.stream", false, log));
        CHECK(mixer.MusicLoad(1, "menu.pak", 0, "music/menu.ogg.stream", false, log));
        audio::SoundData data;
        data.stream = true;
        data.packPath = "game.pak";
        data.packId = 1;
        data.entryName = "sfx/events/chase.ogg.2d";
        audio::SourceInfo info;
        const char *error = nullptr;
        chase = mixer.CreateSource(data, info, error);
        CHECK(chase >= 0);
        card::settle();
        card::loading = false;
    }
    ~World() {
        card::stall(false);
        mixer.Shutdown();
    }
    audio::Voice menu(int slot = 0) { return mixer.MusicPlay(slot, 1.0f, false); }
    audio::Voice sfx(bool loop) {
        if (loop) {
            mixer.LoopSource(chase);
        }
        return mixer.Play(chase, 1.0f, 1.0f, 1.0f, false);
    }
};

// ---------------------------------------------------------------------------------------------------------------------
static void menu_stall() { // the card stands still for 3 s while the menu track plays
    World w;
    const audio::Voice v = w.menu();
    CHECK(v != 0);
    run(seconds(12));
    card::stall(true);
    run(seconds(3));
    card::stall(false);
    run(seconds(6));
    clean();
    CHECK(silent(v) == 0);
}

static void every_stall_point() { // 3 s of stall from any moment of the first 20 s
    for (int at = 0; at < seconds(20); at += 37) {
        World w;
        const audio::Voice v = w.menu();
        run(at);
        card::stall(true);
        run(seconds(3));
        card::stall(false);
        run(seconds(2));
        clean();
        CHECK(silent(v) == 0);
    }
}

static void long_stall() { // longer than what is read ahead: silence, then the voice goes on where it was
    World w;
    const audio::Voice v = w.menu();
    run(seconds(12));
    card::stall(true);
    run(seconds(20));
    CHECK(w.mixer.IsPlaying(v));
    const int quiet = silent(v), heard = sounding(v);
    CHECK(quiet > seconds(8));
    CHECK(heard > seconds(16)); // at least 4 s of the 20 came from RAM
    // the voice's time is what has been heard (the crossfade and the credits follow it)
    CHECK(w.mixer.VoiceTime(v) < (heard + 2) * kBuffer / 44100.0);
    CHECK(w.mixer.VoiceTime(v) > (heard - 2) * kBuffer / 44100.0);
    card::stall(false);
    run(1);
    const std::vector<float> &first = SoLoud::voices.at(v).last; // fades back in: the first buffer starts near silence
    CHECK(first[0] < 0.02f);
    run(seconds(10));
    clean();
    CHECK(silent(v) <= quiet + 1);
}

static void card_gone() { // every read fails for 20 s, then the card is back
    World w;
    const audio::Voice v = w.menu();
    run(seconds(8));
    card::failFrom(1, 1000000);
    run(seconds(20));
    CHECK(w.mixer.IsPlaying(v));
    CHECK(silent(v) > seconds(8));
    card::failFrom(-1, 0);
    run(seconds(2));
    const int quiet = silent(v);
    run(seconds(5));
    CHECK(silent(v) == quiet);
    clean();
}

// The whole of it once: the menu with its crossfade, a looping streamed sound started, doubled, paused, resumed.
static int tour() {
    World w;
    const int before = card::allReads;
    const audio::Voice menu = w.menu(0);
    run(seconds(6));
    const audio::Voice chase = w.sfx(true);
    CHECK(menu != 0 && chase != 0);
    run(seconds(4));
    const audio::Voice over = w.sfx(true);
    const audio::Voice next = w.menu(1); // the crossfade's second pass
    CHECK(over != 0 && next != 0);
    run(seconds(6));
    pauseAll(w.mixer, {menu, chase, over, next}, true);
    run(seconds(1));
    pauseAll(w.mixer, {menu, chase, over, next}, false);
    run(seconds(12));
    clean();
    for (audio::Voice v : {menu, chase, over, next}) {
        CHECK(w.mixer.IsPlaying(v));
        CHECK(silent(v) == 0);
    }
    return card::allReads - before;
}

static void every_failure_point() { // one read fails (the reopened pack works), or the reopening fails too: anywhere
    const int reads = tour();
    CHECK(reads > 15);
    for (int failures = 1; failures <= 2; ++failures) {
        for (int at = 1; at <= reads; ++at) {
            World w; // the reads of its load are not counted
            card::failFrom(at, failures);
            const audio::Voice menu = w.menu(0);
            run(seconds(6));
            const audio::Voice chase = w.sfx(true);
            run(seconds(4));
            const audio::Voice over = w.sfx(true);
            const audio::Voice next = w.menu(1);
            run(seconds(6));
            pauseAll(w.mixer, {menu, chase, over, next}, true);
            run(seconds(1));
            pauseAll(w.mixer, {menu, chase, over, next}, false);
            run(seconds(12));
            card::failFrom(-1, 0);
            clean();
            for (audio::Voice v : {menu, chase, over, next}) {
                CHECK(w.mixer.IsPlaying(v));
                CHECK(silent(v) == 0);
            }
        }
    }
}

static void start_during_stall() { // a streamed sound, a second voice of it and the menu start while the card stands
    World w;
    card::stall(true);
    const audio::Voice a = w.sfx(false);
    const audio::Voice b = w.sfx(false); // its lane is new, its ring empty: the head alone
    const audio::Voice m = w.menu();
    CHECK(a != 0 && b != 0 && m != 0);
    run(seconds(4.5));
    card::stall(false);
    run(seconds(5)); // (the sound is 12 s long and does not loop)
    clean();
    CHECK(silent(a) == 0 && silent(b) == 0 && silent(m) == 0);
}

static void crossfade_stall() { // the next pass starts while the card stands
    World w;
    const audio::Voice a = w.menu(0);
    run(seconds(30));
    card::stall(true);
    run(seconds(1));
    const audio::Voice b = w.menu(1);
    run(seconds(2));
    card::stall(false);
    run(seconds(8));
    clean();
    CHECK(silent(a) == 0 && silent(b) == 0);
}

static void loop_stall() { // the card stands still across a streamed sound's loop point (14 s), twice over
    for (double at : {9.0, 12.0, 13.5, 14.1, 26.0}) {
        World w;
        const audio::Voice v = w.sfx(true);
        run(seconds(at));
        card::stall(true);
        run(seconds(3));
        card::stall(false);
        run(seconds(20));
        clean();
        CHECK(w.mixer.IsPlaying(v));
        CHECK(silent(v) == 0);
    }
}

static void quick_trips() { // home and back eight times in a row, the card slow or failing around each
    World w;
    const audio::Voice menu = w.menu(), chase = w.sfx(true);
    run(seconds(5));
    for (int trip = 0; trip < 8; ++trip) {
        pauseAll(w.mixer, {menu, chase}, true);
        card::stall(true);
        run(seconds(0.3));
        card::failFrom(1, 1 + trip % 2);
        pauseAll(w.mixer, {menu, chase}, false);
        run(seconds(0.5));
        pauseAll(w.mixer, {menu, chase}, true);
        run(seconds(0.1));
        pauseAll(w.mixer, {menu, chase}, false);
        run(seconds(2));
        card::stall(false);
        run(seconds(1.5));
        card::failFrom(-1, 0);
    }
    clean();
    CHECK(silent(menu) == 0 && silent(chase) == 0);
}

// The owner's event: the process was frozen, on waking the mixer runs before anything has paused the voices, the handles
// may have gone stale and the card answers only after 2 to 5 s.
static void wake() {
    for (double stall : {2.0, 3.0, 4.0, 5.0}) {
        for (double at : {3.0, 11.0, 25.0}) {
            World w;
            const audio::Voice menu = w.menu(), chase = w.sfx(true);
            run(seconds(at));
            card::nowUs += 68000000;
            card::stall(true);
            card::failFrom(1, 1);
            run(seconds(0.3)); // still playing: nothing has seen the sleep yet
            pauseAll(w.mixer, {menu, chase}, true);
            run(seconds(0.1));
            pauseAll(w.mixer, {menu, chase}, false);
            run(seconds(stall - 0.3));
            card::stall(false);
            run(seconds(8));
            card::failFrom(-1, 0);
            clean();
            CHECK(silent(menu) == 0 && silent(chase) == 0);
        }
    }
}

static void stop_and_replay() { // lanes are reused without the card; a run-out sound ends as before
    World w;
    for (int i = 0; i < 6; ++i) {
        const audio::Voice v = w.sfx(false);
        CHECK(v != 0);
        run(seconds(3 + i));
        if (i % 2 == 0) {
            w.mixer.Stop(v);
        } else {
            run(seconds(14));
            CHECK(!w.mixer.IsPlaying(v));
        }
    }
    CHECK(w.mixer.GameStreams().lanes == 1);
    clean();
}

int main(int argc, char **argv) {
    const std::map<std::string, void (*)()> scenarios = {
        {"menu_stall", menu_stall},           {"every_stall_point", every_stall_point},
        {"long_stall", long_stall},           {"card_gone", card_gone},
        {"every_failure_point", every_failure_point},
        {"start_during_stall", start_during_stall},
        {"crossfade_stall", crossfade_stall}, {"loop_stall", loop_stall},
        {"quick_trips", quick_trips},         {"stop_and_replay", stop_and_replay},
        {"wake", wake},
    };
    CHECK(argc == 3);
    for (const char *name : {"menu.pak", "game.pak"}) {
        std::ifstream in(std::string(argv[1]) + "/" + name, std::ios::binary);
        card::files[name].assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        card::names.push_back(name);
        CHECK(!card::files[name].empty());
    }
    CHECK(scenarios.count(argv[2]) == 1);
    scenarios.at(argv[2])();
    std::printf("OK\n");
    return 0;
}
'''


class Harness:
    """The harness built once, with its packs; ``run(name)`` runs one scenario."""

    def __init__(self, src=None):
        src = Path(src or os.environ.get('AUDIO_SRC') or ROOT / 'src')
        self.tmp = tempfile.TemporaryDirectory()
        folder = Path(self.tmp.name)
        write_packs(folder)
        (folder / 'harness.cpp').write_text(HARNESS)
        sources = [folder / 'harness.cpp', src / 'engine/audio/mixer_soloud.cpp', src / 'engine/assets/pack.cpp']
        if (src / 'engine/audio/stream_cache.cpp').is_file():
            sources.append(src / 'engine/audio/stream_cache.cpp')
        self.exe = folder / 'harness'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter', '-pthread',
               f'-I{ROOT / "tests/fake_soloud"}', f'-I{src}', *map(str, sources), '-o', str(self.exe)]
        build = subprocess.run(cmd, capture_output=True, text=True)
        if build.returncode != 0:
            raise AssertionError('the host build failed:\n' + build.stderr)

    def run(self, scenario):
        result = subprocess.run([str(self.exe), self.tmp.name, scenario], capture_output=True, text=True, timeout=600)
        if result.returncode != 0 or 'OK' not in result.stdout:
            raise AssertionError(f'{scenario} failed ({result.returncode}):\n{result.stdout}{result.stderr}')

    def close(self):
        self.tmp.cleanup()
