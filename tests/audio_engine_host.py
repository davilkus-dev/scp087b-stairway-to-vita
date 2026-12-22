"""The real src/engine/audio/audio.cpp built for the host over a fake mixer (no SoLoud, no Vita), for tests of the audio
control thread's behaviour. The control thread runs in LOCKSTEP: it blocks in platform::SleepMicros until the test calls
``step()``, so every run is deterministic. Time (MonotonicMicros) moves 4 ms per step.

The fake mixer records every voice (source, gains, paused, stopped); the fake sound bank has two sounds, ids 1 ("2d") and
2 ("3d"). ``build(source_dir, scenario)`` compiles the harness with one scenario's C++ body and runs it; the body uses
``CHECK(condition)``. Not a PC build of the game (D-110): only this one translation unit, to test its rules.
"""
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

FAKES = r'''
#include "engine/audio/audio.h"
#include "platform/runtime.h"

#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace fake {

struct VoiceState {
    int source = -1;      // -1 - slot for the music slots
    float volume = 0, left = 0, right = 0;
    bool paused = false, stopped = false, loop = false;
    int resumes = 0;      // SetPause(false) calls
    std::uint64_t startUs = 0;
};

std::mutex lock;
std::condition_variable turn;
int allowed = 0, slept = 0;
bool quit = false;
std::uint64_t nowUs = 1000;
std::map<audio::Voice, VoiceState> voices;
audio::Voice nextVoice = 1;
int plays = 0;
std::thread worker;

// one iteration of the control thread
void step(int n = 1) {
    for (int i = 0; i < n; ++i) {
        std::unique_lock<std::mutex> l(lock);
        nowUs += 4000;
        const int target = slept + 1;
        ++allowed;
        turn.notify_all();
        turn.wait(l, [&] { return slept >= target; });
    }
}
unsigned sounding() { // voices not stopped
    unsigned n = 0;
    for (const auto &v : voices) {
        n += v.second.stopped ? 0u : 1u;
    }
    return n;
}

} // namespace fake

namespace platform {
bool Thread::Start(const char *, int, ThreadEntry entry, void *user) {
    id_ = 1;
    fake::quit = false;
    fake::worker = std::thread([entry, user] { entry(user); });
    std::unique_lock<std::mutex> l(fake::lock);
    fake::turn.wait(l, [] { return fake::slept >= 1; });
    return true;
}
void Thread::Join() {
    if (id_ < 0) {
        return;
    }
    {
        std::unique_lock<std::mutex> l(fake::lock);
        fake::quit = true;
        fake::turn.notify_all();
    }
    fake::worker.join();
    id_ = -1;
}
void SleepMicros(std::uint32_t) {
    std::unique_lock<std::mutex> l(fake::lock);
    ++fake::slept;
    fake::turn.notify_all();
    fake::turn.wait(l, [] { return fake::allowed > 0 || fake::quit; });
    if (fake::allowed > 0) {
        --fake::allowed;
    }
}
int CurrentThreadId() { return 1; }
int PinThreadToCore(int, int) { return 1; }
int ThreadCoreMask(int) { return 1; }
bool MaskIsCore(int, int) { return true; }
std::uint64_t MonotonicMicros() { return fake::nowUs; }
Log::Log(const char *, Mode mode) : mode_(mode) {}
Log::~Log() = default;
void Log::Write(const char *, ...) {}
void Log::Flush() {}
FileReader::~FileReader() = default;
} // namespace platform

namespace assets {
Pack::~Pack() = default;
}

namespace audio {

struct Mixer::Impl {
    MixerShared shared;
};
Mixer::Mixer() : impl_(new Impl) {}
Mixer::~Mixer() = default;
bool Mixer::Init(unsigned, platform::Log &) { return true; }
void Mixer::Shutdown() {}
bool Mixer::Ready() const { return true; }
static Voice NewVoice(int source, float volume, float left, float right, bool paused) {
    const Voice v = fake::nextVoice++;
    fake::VoiceState s;
    s.source = source;
    s.volume = volume;
    s.left = left;
    s.right = right;
    s.paused = paused;
    s.startUs = fake::nowUs;
    fake::voices[v] = s;
    ++fake::plays;
    return v;
}
Voice Mixer::Play(int source, float volume, float left, float right, bool paused) { return NewVoice(source, volume, left, right, paused); }
void Mixer::Stop(Voice v) { fake::voices[v].stopped = true; }
bool Mixer::IsPlaying(Voice v) { return v != 0 && !fake::voices[v].stopped; }
void Mixer::SetGains(Voice v, float volume, float left, float right) {
    fake::voices[v].volume = volume;
    fake::voices[v].left = left;
    fake::voices[v].right = right;
}
void Mixer::SetPause(Voice v, bool paused) {
    fake::voices[v].paused = paused;
    fake::voices[v].resumes += paused ? 0 : 1;
}
void Mixer::LoopSource(int) {}
void Mixer::LoopVoice(int, Voice v) { fake::voices[v].loop = true; }
void Mixer::SetGlobalVolume(float) {}
unsigned Mixer::ActiveVoices() { return fake::sounding(); }
unsigned Mixer::VoiceCount() { return fake::sounding(); }
bool Mixer::MusicLoad(int, const char *, std::uint32_t, const char *, bool, platform::Log &) { return true; }
bool Mixer::MusicLoaded(int) const { return true; }
Voice Mixer::MusicPlay(int slot, float volume, bool paused) { return NewVoice(-1 - slot, volume, 1, 1, paused); }
MusicStats Mixer::MusicStatistics(int) const { return MusicStats{}; }
double Mixer::MusicLength(int) const { return 232.6; }
double Mixer::VoiceTime(Voice v) { return static_cast<double>(fake::nowUs - fake::voices[v].startUs) / 1.0e6; }
bool Mixer::VoiceStarved(Voice) const { return false; }
void Mixer::NoteResume() {}
MixerHealth Mixer::TakeHealth() { return MixerHealth{}; }
GameStreamStats Mixer::GameStreams() const { return GameStreamStats{}; }
bool Mixer::StreamStart(unsigned, unsigned, float, platform::Log &) { return false; }
void Mixer::StreamStop() {}
StreamStats Mixer::StreamStatistics() const { return StreamStats{}; }
const MixerShared &Mixer::Shared() const { return impl_->shared; }

void SoundBank::Begin() { count_ = 0; }
bool SoundBank::ReloadPack(assets::Pack &, unsigned, Mixer &, platform::Log &, ProgressHook, void *) { return true; }
bool SoundBank::Add(unsigned, const assets::Pack &, std::uint32_t entry, std::unique_ptr<std::uint8_t[]>, Mixer &) {
    SoundInfo &s = sounds_[count_++];
    std::snprintf(s.name, sizeof s.name, "sfx/%u", static_cast<unsigned>(entry));
    s.is3d = entry == 1;
    s.source = static_cast<int>(entry);
    return true;
}

} // namespace audio

// two sounds: 1 = 2D, 2 = 3D
static void Start(audio::Engine &engine) {
    static platform::Log log("t");
    static assets::Pack pack;
    CHECK(engine.Start(log));
    engine.BeginSoundLoad();
    engine.AddSound(0, pack, 0, nullptr);
    engine.AddSound(0, pack, 1, nullptr);
}
'''


def run(body, prelude=''):
    """Compiles and runs one scenario (the body of main); returns its standard output. Raises on a failed CHECK."""
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        source = tmp / 'harness.cpp'
        source.write_text(FAKES + prelude + '\nint main() {\n' + body + '\n    std::printf("OK\\n");\n    return 0;\n}\n')
        exe = tmp / 'harness'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wno-unused-parameter', '-pthread', f'-I{SRC}',
               str(source), str(SRC / 'engine/audio/audio.cpp'), '-o', str(exe)]
        build = subprocess.run(cmd, capture_output=True, text=True)
        if build.returncode != 0:
            raise AssertionError('the host build failed:\n' + build.stderr)
        result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
        if result.returncode != 0:
            raise AssertionError('the scenario failed:\n' + result.stdout + result.stderr)
        return result.stdout
