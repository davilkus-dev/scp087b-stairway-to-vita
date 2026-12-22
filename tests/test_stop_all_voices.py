"""A14: leaving a run stops every sound of it (Engine::StopAllChannels, called by Run::Impl::TearDown).

The engine half is the REAL audio.cpp built for the host over a fake mixer (tests/audio_engine_host.py); the game half
(TearDown and the ways out) is pinned by text. Nothing here ran on a Vita.
"""
import unittest
from pathlib import Path

import audio_engine_host as host

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'


def text(rel):
    return (SRC / rel).read_text()


def body(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 0
    for i in range(brace, len(source)):
        depth += source[i] == '{'
        depth -= source[i] == '}'
        if depth == 0:
            return source[brace:i + 1]
    raise AssertionError(signature)


@unittest.skipIf(host.CXX is None, 'no host C++ compiler')
class TestEngine(unittest.TestCase):
    def test_every_channel_stops_and_the_menu_music_goes_on(self):
        host.run(r'''
            audio::Engine engine;
            Start(engine);
            CHECK(engine.LoadMenuMusic("p", 1, "m", *new platform::Log("m")));
            engine.SetMusic(audio::MusicMode::Menu);
            const float pos[3] = {1, 2, 3};
            const audio::ChannelId kept = engine.PlaySound(1);
            engine.LoopSound(1);
            engine.PlaySound(1);              // fire and forget: nothing holds the handle
            const audio::ChannelId positioned = engine.PlaySoundAt(2, pos);
            engine.EndTick();
            fake::step(3);
            CHECK(fake::sounding() == 4);     // three channels and one music voice
            CHECK(engine.StopAllChannels() == 3);
            CHECK(!engine.ChannelPlaying(kept));
            CHECK(!engine.ChannelPlaying(positioned));
            fake::step();                     // no EndTick: the menu sends none
            CHECK(fake::sounding() == 1);
            for (const auto &v : fake::voices) {
                CHECK(v.second.stopped == (v.second.source >= 0));
            }
            CHECK(engine.StopAllChannels() == 0);
            // the next run plays as before
            const audio::ChannelId again = engine.PlaySound(1);
            engine.EndTick();
            fake::step();
            CHECK(engine.ChannelPlaying(again));
            CHECK(fake::sounding() == 2);
        ''')

    def test_a_sound_requested_but_not_started_never_starts(self):
        host.run(r'''
            audio::Engine engine;
            Start(engine);
            const audio::ChannelId queued = engine.PlaySound(1); // not published: the control thread has not seen it
            CHECK(engine.StopAllChannels() == 1);
            CHECK(!engine.ChannelPlaying(queued));
            fake::step(2);
            engine.EndTick();                                    // the next run's first tick publishes the old command
            fake::step(2);
            CHECK(fake::plays == 0);
            const audio::ChannelId fresh = engine.PlaySound(1);  // the same slot table, a new play
            engine.EndTick();
            fake::step();
            CHECK(fake::plays == 1);
            CHECK(engine.ChannelPlaying(fresh));
        ''')

    def test_paused_voices_are_not_resumed_by_the_unpause_that_follows(self):
        host.run(r'''
            audio::Engine engine;
            Start(engine);
            engine.PlaySound(1);
            engine.EndTick();
            fake::step();
            engine.SetGamePaused(true);          // the pause screen
            fake::step();
            engine.StopAllChannels();            // Run::EndRun: TearDown ...
            engine.SetGamePaused(false);         // ... then the pause is lifted
            engine.EndTick();
            fake::step(3);
            CHECK(fake::sounding() == 0);
            for (const auto &v : fake::voices) {
                CHECK(v.second.resumes == 0);
            }
        ''')

    def test_a_published_play_from_before_the_stop_is_dropped_too(self):
        host.run(r'''
            audio::Engine engine;
            Start(engine);
            engine.PlaySound(1);
            engine.EndTick();                    // published, not yet drained
            engine.StopAllChannels();
            fake::step(2);
            CHECK(fake::sounding() == 0);
        ''')


class TestGame(unittest.TestCase):
    def test_tear_down_stops_everything_and_logs_the_number(self):
        run = text('game/run.cpp')
        tear = body(run, 'void Run::Impl::TearDown()')
        self.assertIn('audio.StopAllChannels()', tear)
        self.assertIn('run torn down: %u sounds stopped', tear)
        self.assertNotIn('audio.StopChannel(', tear)
        # both users of TearDown: a new run (the debug restart) and the end of a run (pause quit, death quit, credits)
        self.assertIn('TearDown();', body(run, 'void Run::Impl::StartRun('))
        end = body(run, 'void Run::EndRun()')
        self.assertLess(end.index('d.TearDown();'), end.index('d.audio.SetGamePaused(false);'))
        self.assertIn('d.audio.EndTick();', end)

    def test_the_pause_quit_does_not_resume_the_voices(self):
        step = body(text('game/run.cpp'), 'void Run::Impl::PauseStep(')
        quit_branch = body(step, 'if (pauseQuitFromMenu)')
        self.assertNotIn('SetGamePaused', quit_branch)

    def test_the_death_restart_is_untouched(self):
        # game.bb:5424-5426: RestartGame stops three channels and only those
        death = text('game/death_loop.h')
        self.assertNotIn('StopAllChannels', death)
        for channel in ('MusicChannel', 'SoundChannel', 'ChaseChannel'):
            self.assertIn(f'h.StopChannel(s.{channel});', death)


if __name__ == '__main__':
    unittest.main()
