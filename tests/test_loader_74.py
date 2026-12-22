"""M7 step 7.4 (D-156): text checks of the loader thread's wiring.

The C++ is never run on a host in the repository (no PC build, D-110); these tests keep the rules of D-156 from being lost by an edit:
one reader thread on core 1, the read pump gone, no vitaGL / Vita header / log in the loader, the sound set-up off the log, every new
source in CMake. The queue itself was exercised by a throwaway host harness (not in the repository) described in the PR.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'


def text(name):
    return (SRC / name).read_text()


def function_body(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 0
    for i in range(brace, len(source)):
        if source[i] == '{':
            depth += 1
        elif source[i] == '}':
            depth -= 1
            if depth == 0:
                return source[brace:i + 1]
    raise AssertionError(signature)


class TestReadPumpIsGone(unittest.TestCase):
    def test_no_pump_anywhere(self):
        for path in SRC.rglob('*'):
            if path.suffix not in ('.cpp', '.h'):
                continue
            body = path.read_text()
            code = re.sub(r'//[^\n]*', '', body)
            self.assertNotIn('SetReadPump', code, path)
            self.assertNotIn('ReadPump', code, path)
            self.assertNotIn('RunPump', code, path)

    def test_file_reader_reads_in_whole_requests(self):
        cpp = text('platform/file_reader.cpp')
        self.assertIn('kRequestBytes', cpp)
        self.assertNotIn('kPumpRequestBytes', cpp)
        self.assertNotIn('threadmgr', cpp)


class TestLoaderRules(unittest.TestCase):
    HEADER = text('engine/assets/pack_loader.h')
    CPP = text('engine/assets/pack_loader.cpp')

    def test_layering(self):
        for source in (self.HEADER, self.CPP):
            for include in re.findall(r'#include\s+[<"]([^>"]+)[>"]', source):
                self.assertFalse(include.startswith(('psp2', 'vita', 'soloud', 'GL', 'EGL')), include)
            self.assertNotIn('vitaGL', re.sub(r'//[^\n]*', '', source))

    def test_loader_never_writes_the_log(self):
        # platform::Log is not thread safe: the loader thread and the sound handler it calls report through Error() / returns
        self.assertNotIn('Log', re.sub(r'//[^\n]*', '', self.CPP))
        add = function_body(text('engine/audio/sound_bank.cpp'), 'bool SoundBank::Add(')
        self.assertNotIn('log', add.lower())

    def test_requests_are_at_most_one_mebibyte_and_check_the_pause_between_them(self):
        body = function_body(self.CPP, 'bool PackLoader::ReadEntry(')
        self.assertIn('FileReader::kRequestBytes', body)
        self.assertLess(body.index('Gate('), body.index('ReadPart('))

    def test_jobs_follow_the_order_of_the_data_in_the_file(self):
        body = function_body(self.CPP, 'void AppendJobs(')
        self.assertIn('dataOffset', body)

    def test_publish_is_a_release_store_after_the_slot_is_written(self):
        body = function_body(self.CPP, 'void PackLoader::Run()')
        self.assertLess(body.index('slot.end = end;'), body.index('published_.store(publishedByLoader_, std::memory_order_release)'))
        self.assertLess(body.index('stats_.readerMicros'), body.index('readDone_.store(true, std::memory_order_release)'))
        # the worker (D-194): prepared after its work, finished after the reader's last write and its own
        work = function_body(self.CPP, 'void PackLoader::Work()')
        self.assertLess(work.index('options_.direct('), work.index('prepared_.store(done, std::memory_order_release)'))
        self.assertLess(work.index('stats_.totalMicros'), work.index('finished_.store(true, std::memory_order_release)'))
        self.assertLess(work.index('!readDone_.load(std::memory_order_acquire)) {\n        platform::SleepMicros'),
                        work.index('finished_.store(true, std::memory_order_release)'))

    def test_the_worker_runs_below_the_reader_and_off_the_audio_core(self):
        start = function_body(self.CPP, 'bool PackLoader::Start(')
        self.assertIn('worker_.StartBackground("pack_worker", options_.core', start)
        self.assertIn('thread_.Start("pack_loader", options_.core', start)
        # the render thread only makes GL objects of a mesh the worker prepared
        resource = text('engine/render/resource_set.cpp')
        self.assertIn('UploadMesh(*prepared', function_body(resource, 'ResourceSet::LoadStatus ResourceSet::Consume('))
        self.assertIn('PrepareMesh(', function_body(resource, 'const char *ResourceSet::PrepareThunk('))
        mesh = text('engine/render/mesh.cpp')
        self.assertNotRegex(function_body(mesh, 'bool PrepareMesh('), r'\bgl[A-Z]')

    def test_one_loader_core_and_a_fixed_ring(self):
        resource = text('engine/render/resource_set.cpp')
        self.assertRegex(resource, r'constexpr int kLoaderCore = 1;')
        self.assertRegex(resource, r'constexpr std::size_t kStagingBytes = 4u \* 1024 \* 1024;')
        # the ring is made once in Start, never in a frame or per entry
        self.assertEqual(self.CPP.count('new (std::nothrow) std::uint8_t[capacity_ + kAlign]'), 1)

    def test_the_audio_core_is_not_used_for_loading(self):
        game_set = text('app/game_set.cpp')
        self.assertNotIn('Start("game_sounds", 2', game_set)
        self.assertNotRegex(game_set, r'thread_\.Start')


class TestWiring(unittest.TestCase):
    def test_boot_loads_the_menu_set_with_hooks(self):
        main = text('main.cpp')
        self.assertIn('menuResources.LoadMenu(bootLog, menuHooks)', main)
        self.assertIn('menuHooks.paused = &BootAppPaused', main)
        self.assertNotIn('SetReadPump', main)

    def test_game_set_hands_frames_and_pause_to_the_loader(self):
        cpp = text('app/game_set.cpp')
        for needle in ('hooks.frame = &GameSet::FrameThunk', 'hooks.paused = &GameSet::PausedThunk', 'hooks.user = this',
                       'LoaderStats()'):
            self.assertIn(needle, cpp)

    def test_frame_loop_has_no_frame_rate_gate_of_its_own(self):
        cpp = text('app/game_set.cpp')
        self.assertNotIn('kMinFrameGapUs', cpp)
        body = function_body(cpp, 'void GameSet::Frame(')
        self.assertIn('PresentLoading();', body)
        self.assertIn('kGapLogUs', body)

    def test_boot_sequence_presents_every_step(self):
        # the 30 ms gate belonged to the read pump (M7 step 7.4): the splashes and the loading screen present every vsync
        cpp = text('app/boot_sequence.cpp')
        self.assertNotIn('kMinFrameGapUs', cpp)
        self.assertNotIn('void BootSequence::Step(bool', cpp)

    def test_first_play_still_hands_phycont_to_vitagl(self):
        self.assertIn('ProvidePhycontMemory(bytes)', text('app/game_set.cpp'))

    def test_new_source_is_listed_once(self):
        cmake = (ROOT / 'CMakeLists.txt').read_text()
        self.assertEqual(cmake.count('src/engine/assets/pack_loader.cpp'), 1)


if __name__ == '__main__':
    unittest.main()
