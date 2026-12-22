#include "game/sounds.h"

#include <cstdio>

namespace game {
namespace {

struct Loader {
    GameAudio &audio;
    Sounds &out;
    platform::Log &log;

    audio::SoundId Load2d(const char *path) {
        const audio::SoundId id = audio.LoadSound(path);
        Count(id, path);
        return id;
    }
    audio::SoundId Load3d(const char *path) {
        const audio::SoundId id = audio.Load3DSound(path);
        Count(id, path);
        return id;
    }
    void Count(audio::SoundId id, const char *path) {
        if (id != 0) {
            ++out.loaded;
        } else {
            ++out.missing;
            log.Write("GAME: sound %s is not in the packs (LoadSound answers 0, as Blitz does for a missing file)\n",
                      path);
        }
    }
};

} // namespace

void LoadGameSounds(GameAudio &audio, Sounds &out, platform::Log &log) {
    out = Sounds{};
    Loader l{audio, out, log};
    char path[96];
    auto numbered = [&](const char *format, int n) {
        std::snprintf(path, sizeof path, format, n);
        return path;
    };

    // game.bb:520-540
    for (int i = 0; i <= 3; ++i) {
        out.MonsterStepSFX[i] = l.Load3d(numbered("SFX\\Monsters\\step%d.ogg", i + 1));
    }
    for (int i = 0; i <= 7; ++i) {
        out.StepSFX[i] = l.Load3d(numbered("SFX\\Player\\step%d.ogg", i + 1));
        out.RunSFX[i] = l.Load3d(numbered("SFX\\Player\\run%d.ogg", i + 1));
        audio.SoundVolume(out.StepSFX[i], 0.6f);
        audio.SoundVolume(out.RunSFX[i], 0.6f);
    }
    for (int i = 0; i <= 2; ++i) {
        out.RunBreathSFX[i] = l.Load2d(numbered("SFX\\Player\\breath%d.ogg", i));
    }
    out.RunBreathSFX[3] = l.Load2d("SFX\\Player\\breath3.ogg");
    // 538-539: Global BreathChnl = RunBreathSFX(0), BreathChannel : BreathChannel = PlaySound(0) -> 0, nothing to do.

    out.loudstepsound = l.Load3d("SFX\\Events\\loudstep.ogg");
    for (int i = 0; i <= 5; ++i) {
        out.HorrorSFX[i] = l.Load2d(numbered("SFX\\Horror\\horror%d.ogg", i + 1));
    }
    out.DeathSFX = l.Load2d("SFX\\death.ogg");
    out.RoarSFX = l.Load2d("SFX\\Events\\roar.ogg");
    out.BreathSFX = l.Load2d("SFX\\Events\\breath.ogg");
    out.StoneSFX = l.Load2d("SFX\\Events\\stone.ogg");
    out.NoSFX = l.Load2d("SFX\\Monsters\\no.ogg");
    out.BehindSFX = l.Load2d("SFX\\Monsters\\behind.ogg");
    out.WaitSFX = l.Load2d("SFX\\Monsters\\wait.ogg");
    out.ColumnmoveSFX = l.Load2d("SFX\\Events\\columnmove.ogg");
    out.LightSFX = l.Load2d("SFX\\Events\\light.ogg");
    out.ActRadioSFX = l.Load2d("SFX\\Monsters\\act_radio6.ogg"); // missing in the original (docs/ORIGINAL_BUGS.md)
    out.DontlookSFXReverb = l.Load2d("SFX\\Monsters\\dontlook_reverb.ogg");
    out.DontlookSFX = l.Load2d("SFX\\Monsters\\dontlook.ogg");
    out.DamageSFX = l.Load2d("SFX\\Player\\damage.ogg");
    out.Crush1SFX = l.Load2d("SFX\\Events\\crush1.ogg");
    out.Crush2SFX = l.Load2d("SFX\\Events\\crush2.ogg");
    out.BellSFX = l.Load2d("SFX\\Events\\bell.ogg");
    out.EyeKillerSFX = l.Load2d("SFX\\Monsters\\eyekiller.ogg");
    out.TransitionSFX = l.Load2d("SFX\\Events\\transition.ogg");
    out.SpiderSFX = l.Load2d("SFX\\Other\\spider.ogg");

    // 569-577
    for (int i = 0; i <= 30; ++i) {
        out.AmbientSFX[i] = l.Load3d(numbered("SFX\\Ambients\\ambient%d.ogg", i + 1));
    }
    for (int i = 0; i <= 4; ++i) {
        out.RadioSFX[i] = l.Load2d(numbered("SFX\\Radio\\radio%d.ogg", i + 1));
    }

    // 579-593
    out.MusicIntro = l.Load2d("SFX\\Music\\The Beginning.ogg");
    out.MusicDeep = l.Load2d("SFX\\Music\\Deep Hell.ogg");
    out.MusicSecondArea = l.Load2d("SFX\\Music\\Ice Demon.ogg");
    out.MusicElevator = l.Load2d("SFX\\Music\\Elevator.ogg");
    out.Music = l.Load2d("SFX\\Music\\Gathering Darkness.ogg");
    out.ChaseSFX = l.Load2d("SFX\\Events\\chase.ogg");
    out.SoundSFX = l.Load3d("SFX\\Monsters\\dontlook.ogg");
    out.SoundSFXReverb = l.Load3d("SFX\\Monsters\\dontlook_reverb.ogg");
    // DEVIATION(D-181, OB-011): these two are the red-mist voice now (game.bb:3371-3372, 3417-3418). The game sets
    // their volume by distance itself (3373-3376, 3419-3422), so they are only panned: no second fade from the 3D
    // model.
    audio.SoundNoFalloff(out.SoundSFX);
    audio.SoundNoFalloff(out.SoundSFXReverb);
    out.RadioMusic = l.Load3d("SFX\\Radio\\radioMusic.ogg");
    out.FireOn = l.Load2d("SFX\\Events\\match.ogg");
    out.FireOff = l.Load2d("SFX\\Events\\fireout.ogg");
    out.TransisionSFX = l.Load2d("SFX\\Events\\transision.ogg"); // missing in the original

    out.GoRightSFX[0] = l.Load2d("SFX\\Monsters\\dontgoleft.ogg");
    out.GoRightSFX[1] = l.Load2d("SFX\\Monsters\\goright.ogg");
    out.GoRightSFX[2] = l.Load2d("SFX\\Monsters\\youwillstayforever.ogg");

    // 601-612
    out.BellEndingSFX = l.Load2d("SFX\\Events\\bellEnding.ogg");
    out.EscapeSFX = l.Load2d("SFX\\Music\\Escape.ogg");
    out.LastSecondsOfLifeSFX = l.Load2d("SFX\\Music\\Last Seconds Of Life.ogg");
    out.EndingSFX = l.Load2d("SFX\\Music\\Ending.ogg");
    out.RadioEndingSFX = l.Load2d("SFX\\Radio\\radioEnding.ogg");
    out.LightsOnSFX = l.Load2d("SFX\\Events\\lightsOn.ogg");
    out.PDExplosionSFX = l.Load2d("SFX\\PDExplosion.ogg");
    out.MetalSFX = l.Load2d("SFX\\Events\\metal.ogg");
    out.YouAreBraveSFX = l.Load2d("SFX\\Monsters\\youarebrave.ogg");
    out.AmbientCaveSFX = l.Load2d("SFX\\Events\\ambient_cave.ogg");

    // 732-733: the intro sounds. DEVIATION(D-183, OB-004): game.bb:730 loads them even when the intro is skipped (it tests the
    // undeclared `introskip`); the port leaves them out with `skipintro` on: the ids exist, the sounds are read by a later Play
    // that wants the intro (game/intro_assets.h, app/game_set.cpp).
    out.intro1SFX = l.Load2d("SFX\\intro1.ogg");
    out.intro2SFX = l.Load2d("SFX\\intro2.ogg");

    log.Write("GAME: sounds loaded=%u missing=%u (act_radio6.ogg and transision.ogg are missing in the original too)\n",
              out.loaded, out.missing);
}

} // namespace game
