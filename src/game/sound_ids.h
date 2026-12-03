#pragma once

// Every sound handle of game.bb:517-615 (the SFX block) plus the two intro sounds of 733-734, loaded through the engine
// audio (LoadSound / Load3DSound with the original path strings, D-128). The names are the original's, so a port of an
// event reads `g.snd.StoneSFX` where the .bb has `StoneSFX`. M5 step 5.1.
//
// Array sizes follow `Dim A(n)` (n + 1 slots) even where the original fills fewer: StepSFX(8) is loaded for 0..7,
// RunBreathSFX(3) for 0..3, AmbientSFX(31) for 0..30, HorrorSFX(5) for 0..5, RadioSFX(5) for 0..4, GoRightSFX(3) for
// 0..2. A sound whose file is absent in the packs is 0, like Blitz's LoadSound of a missing file: act_radio6.ogg (556,
// ActRadioSFX) and transision.ogg (593, TransisionSFX); PlaySound(0) returns 0.

#include "engine/audio/types.h"

namespace game {

struct Sounds {
    audio::SoundId StepSFX[9] = {}, MonsterStepSFX[5] = {}, RunSFX[9] = {}, RunBreathSFX[4] = {};
    audio::SoundId loudstepsound = 0;
    audio::SoundId HorrorSFX[6] = {};
    audio::SoundId DeathSFX = 0, RoarSFX = 0, BreathSFX = 0, StoneSFX = 0, NoSFX = 0, BehindSFX = 0, WaitSFX = 0;
    audio::SoundId ColumnmoveSFX = 0, LightSFX = 0, ActRadioSFX = 0, DontlookSFXReverb = 0, DontlookSFX = 0;
    audio::SoundId DamageSFX = 0, Crush1SFX = 0, Crush2SFX = 0, BellSFX = 0, EyeKillerSFX = 0, TransitionSFX = 0;
    audio::SoundId SpiderSFX = 0;
    audio::SoundId AmbientSFX[32] = {}, RadioSFX[6] = {};
    audio::SoundId MusicIntro = 0, MusicDeep = 0, MusicSecondArea = 0, MusicElevator = 0, Music = 0;
    audio::SoundId ChaseSFX = 0, SoundSFX = 0, SoundSFXReverb = 0, RadioMusic = 0;
    audio::SoundId FireOn = 0, FireOff = 0, TransisionSFX = 0;
    audio::SoundId GoRightSFX[4] = {};
    audio::SoundId BellEndingSFX = 0, EscapeSFX = 0, LastSecondsOfLifeSFX = 0, EndingSFX = 0, RadioEndingSFX = 0;
    audio::SoundId LightsOnSFX = 0, PDExplosionSFX = 0, MetalSFX = 0, YouAreBraveSFX = 0, AmbientCaveSFX = 0;
    audio::SoundId intro1SFX = 0, intro2SFX = 0; // game.bb:733-734 (the intro is step 5.4)
    unsigned loaded = 0, missing = 0;            // for the log: LoadSound calls that found / did not find an entry
};

} // namespace game
