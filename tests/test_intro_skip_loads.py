"""OB-004 (D-183): the intro's sounds and pictures are not loaded when the intro is skipped.

The original's load block (game.bb:730-740) is run by tests/bb_interp.py, as written (it tests the undeclared `introskip`
and loads even with `skipintro` on) and repaired (tests/bb_fixes_4.py). The port's side is compiled for the host from the
real sources: the list of game/intro_assets.h, and engine/audio/sound_bank.cpp over a fake mixer for the deferred sounds.
The load of the pictures and the wiring are vitaGL / app code, checked as text. Not a PC build of the game (D-110); nothing
here ran on a Vita.
"""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
from assets import pack, paths, plan  # noqa: E402
from bb_interp import Interp  # noqa: E402
import bb_fixes_4  # noqa: E402

SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
FIRST, LAST = 730, 740  # ";Intro Initialization": If ... EndIf


def loads_of_the_block(source_lines, skipintro):
    """The files LoadSound / LoadImage are asked for by game.bb:730-740, as pack entry names."""
    program = [('<decl>', 1, 'Const GAME_SOLO = 0'), ('<decl>', 2, 'Global PlayState, skipintro')]
    program += [('game.bb', n, source_lines[n - 1]) for n in range(FIRST, LAST + 1)]
    loaded = []

    def load(suffix):
        def fn(name):
            loaded.append(paths.normalise(name.replace('\\', '/')) + suffix)
            return len(loaded)
        return fn

    it = Interp(program, extra_builtins=(('%LoadSound$file', load('.2d')), ('%LoadImage$file', load('.img')),
                                         ('%ScaleImage%image#x#y', lambda *a: 0),
                                         ('%GraphicsWidth', lambda: 960), ('%GraphicsHeight', lambda: 544)))
    it.set_global('skipintro', skipintro)
    it.run_main(select=lambda f, n: f == 'game.bb')
    return sorted(loaded)


def body(path, head):
    text = (SRC / path).read_text()
    start = text.index(head)
    return text[start:text.index('\n}\n', start)]


class TestTheOriginalAndTheRepair(unittest.TestCase):
    def test_the_original_loads_although_the_intro_is_skipped(self):
        original = bb_fixes_4.lines('game.bb')
        self.assertEqual(len(loads_of_the_block(original, 1)), 7)
        self.assertEqual(loads_of_the_block(original, 1), loads_of_the_block(original, 0))

    def test_the_repaired_line_loads_nothing_when_skipped(self):
        fixed = bb_fixes_4.repaired('game.bb')
        self.assertEqual(loads_of_the_block(fixed, 1), [])
        self.assertEqual(len(loads_of_the_block(fixed, 0)), 7)


@unittest.skipUnless(CXX, 'no C++ compiler on this host')
class TestThePortsList(unittest.TestCase):
    def test_the_skipped_entries_are_exactly_what_the_repaired_original_skips(self):
        items, _ = plan.build_plan()
        suffix = {'.ogg': '.2d', '.jpg': '.img', '.png': '.img'}
        names = sorted({(it.pack, it.path + suffix[Path(it.path).suffix]) for it in items
                        if Path(it.path).suffix in suffix})
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            (tmp / 'list.cpp').write_text('#include "game/intro_assets.h"\n#include <cstdio>\n'
                                          'int main(int c, char **v) { for (int i = 1; i < c; ++i) '
                                          'if (game::IsIntroEntry(v[i])) std::puts(v[i]); }\n')
            subprocess.run([CXX, '-std=c++17', '-Wall', '-Werror', '-I', str(SRC), '-o', str(tmp / 'list'),
                            str(tmp / 'list.cpp')], check=True)
            out = subprocess.run([str(tmp / 'list')] + [n for _, n in names], capture_output=True, text=True,
                                 check=True).stdout.split()
        skipped = loads_of_the_block(bb_fixes_4.repaired('game.bb'), 0)
        self.assertEqual(sorted(set(out)), skipped)
        for entry in skipped:  # all seven are language entries: in en.pak and in ru.pak, nowhere else
            self.assertEqual({p for p, n in names if n == entry}, {'en', 'ru'}, entry)


class TestWiring(unittest.TestCase):
    """The load happens on the console (vitaGL, the app flow): the rules are checked as text."""

    def test_the_flow_asks_for_the_intro_unless_skip_intro_is_on(self):
        flow = (SRC / 'app/app_flow.cpp').read_text()
        self.assertIn('const bool wantIntro = core::Save().Settings().skipIntro == 0;', flow)
        self.assertIn('const bool needIntro = !needLoad && wantIntro && !gameSet->IntroLoaded();', flow)
        self.assertLess(flow.index('gameSet->SetIntroWanted(wantIntro);'), flow.index('gameSet->Request(Russian());'))

    def test_the_first_load_leaves_the_intro_out(self):
        load = body('app/game_set.cpp', 'bool GameSet::Load(bool russian)')
        self.assertIn('hooks.skip = intro ? nullptr : &game::IsIntroEntry;', load)
        self.assertIn('AddDeferredSound(audio::kLanguagePackIndex, name)', load)
        step = body('app/game_set.cpp', 'void GameSet::RenderStep()')
        self.assertLess(step.index('SwitchLanguage(russian)'), step.index('LoadIntro()'))  # the new language's pack

    def test_the_resource_set_drops_the_jobs_before_the_loader_starts(self):
        run = body('engine/render/resource_set.cpp', 'bool ResourceSet::RunLoad(')
        self.assertLess(run.index('hooks.skip'), run.index('load_.graphicsBytes += size'))
        self.assertLess(run.index('jobs.erase'), run.index('RunFrames(jobs, options'))  # which starts the loader
        switch = body('engine/render/resource_set.cpp', 'bool ResourceSet::SwitchLanguage(')
        self.assertIn('slot->skipped', switch)  # a language switch does not load what was left out


HARNESS = r'''
#include "engine/audio/sound_bank.h"
#include "platform/file_reader.h"
#include "platform/runtime.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace platform {
std::uint64_t MonotonicMicros() { return 0; }
Log::Log(const char *, Mode mode) : mode_(mode) {}
Log::~Log() {}
void Log::Write(const char *format, ...) { va_list a; va_start(a, format); std::vprintf(format, a); va_end(a); }
void Log::Flush() {}
FileReader::~FileReader() { Close(); }
static std::FILE *files[8];
bool FileReader::Open(const char *path) {
    Close();
    for (int i = 0; i < 8; ++i) {
        if (!files[i]) {
            files[i] = std::fopen(path, "rb");
            if (!files[i]) return false;
            std::fseek(files[i], 0, SEEK_END);
            size_ = static_cast<std::uint64_t>(std::ftell(files[i]));
            fd_ = i;
            return true;
        }
    }
    return false;
}
void FileReader::Close() { if (fd_ >= 0) { std::fclose(files[fd_]); files[fd_] = nullptr; fd_ = -1; } size_ = 0; }
bool FileReader::ReadAt(std::uint64_t offset, void *to, std::size_t size) {
    return fd_ >= 0 && std::fseek(files[fd_], static_cast<long>(offset), SEEK_SET) == 0 && std::fread(to, 1, size, files[fd_]) == size;
}
} // namespace platform

static int sources = 0, replaced = 0;
static char lastData[64];
namespace audio {
struct Mixer::Impl {};
Mixer::Mixer() = default;
Mixer::~Mixer() = default;
int Mixer::CreateSource(const SoundData &d, SourceInfo &info, const char *&) {
    std::snprintf(lastData, sizeof lastData, "%.*s", static_cast<int>(d.bytes), reinterpret_cast<const char *>(d.data));
    info.rate = 44100;
    info.channels = 2;
    return sources++;
}
bool Mixer::ReplaceSource(int, const SoundData &, bool, SourceInfo &info, const char *&) { ++replaced; info.channels = 2; return true; }
void Mixer::LoopSource(int) {}
} // namespace audio

// The three calls of a language reload, as the loader's worker makes them: every sound entry of the new pack, once.
static bool Swap(audio::SoundBank &bank, assets::Pack &pack, audio::Mixer &mixer, platform::Log &log) {
    if (!bank.BeginReload(pack, 2, log)) return false;
    for (std::uint32_t i = 0; i < pack.EntryCount(); ++i) {
        std::unique_ptr<std::uint8_t[]> blob(new std::uint8_t[pack.At(i)->dataSize]);
        if (pack.Read(i, blob.get(), pack.At(i)->dataSize) != assets::Status::Ok) return false;
        if (!bank.Reload(2, pack, i, std::move(blob), mixer)) return false;
    }
    return bank.EndReload(log, 0);
}

int main(int, char **argv) {
    platform::Log log("t");
    assets::Pack en, ru;
    CHECK(en.Open(argv[1], 2u) == assets::Status::Ok);
    CHECK(ru.Open(argv[2], 3u) == assets::Status::Ok);
    audio::Mixer mixer;
    static audio::SoundBank bank;
    bank.Begin();
    std::unique_ptr<std::uint8_t[]> blob(new std::uint8_t[en.At(en.Find("sfx/a.ogg.2d"))->dataSize]);
    CHECK(en.Read(en.Find("sfx/a.ogg.2d"), blob.get(), en.At(en.Find("sfx/a.ogg.2d"))->dataSize) == assets::Status::Ok);
    CHECK(bank.Add(2, en, en.Find("sfx/a.ogg.2d"), std::move(blob), mixer));
    CHECK(bank.AddDeferred(2, "sfx/intro1.ogg.2d"));
    CHECK(bank.End(log, 0));
    const audio::SoundId id = bank.Find("SFX\\intro1.ogg", false);
    CHECK(id != 0);                                  // the game gets its id at InitGame
    CHECK(sources == 1);                             // nothing of the deferred sound was made
    CHECK(bank.Info(id)->source == -1 && bank.Info(id)->deferred && bank.Info(id)->ramBytes == 0);
    CHECK(Swap(bank, ru, mixer, log));               // a language switch does not load it
    CHECK(replaced == 1 && sources == 1 && bank.Info(id)->deferred);
    CHECK(bank.LoadDeferred(ru, 2, mixer, log));     // a later Play that wants the intro: from the current language
    CHECK(sources == 2 && std::strcmp(lastData, "ru intro") == 0);
    CHECK(bank.Find("SFX\\intro1.ogg", false) == id);
    CHECK(bank.Info(id)->source == 1 && !bank.Info(id)->deferred && bank.Info(id)->ramBytes == 8);
    CHECK(bank.LoadDeferred(ru, 2, mixer, log) && sources == 2); // nothing left to load
    CHECK(Swap(bank, en, mixer, log) && replaced == 3); // from now on it is swapped like the rest
    std::puts("OK");
}
'''


@unittest.skipUnless(CXX, 'no C++ compiler on this host')
class TestDeferredSounds(unittest.TestCase):
    def test_a_deferred_sound_keeps_its_id_and_loads_later(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            for language in ('en', 'ru'):
                items = [(name, 3, data, len(data), 0, 0) for name, data in
                         (('sfx/a.ogg.2d', f'{language} a'.encode()), ('sfx/intro1.ogg.2d', f'{language} intro'.encode()))]
                pack.write_pack(tmp / f'{language}.pak', language, items)
            (tmp / 'bank.cpp').write_text(HARNESS)
            subprocess.run([CXX, '-std=c++17', '-I', str(SRC), '-o', str(tmp / 'bank'), str(tmp / 'bank.cpp'),
                            str(SRC / 'engine/audio/sound_bank.cpp'), str(SRC / 'engine/assets/pack.cpp')], check=True)
            run = subprocess.run([str(tmp / 'bank'), str(tmp / 'en.pak'), str(tmp / 'ru.pak')], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertTrue(run.stdout.rstrip().endswith('OK'), run.stdout)


if __name__ == '__main__':
    unittest.main()
