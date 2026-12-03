#pragma once

// The 3D sound model (M4 step 4.3, D-141 Proposed): what FMOD 3 does with a channel's 3D attributes, as far as the
// repository shows or documents it, and where it does not, an assumption listed in D-141 for the owner's ear test.
// Plain C++ (inline, float): the audio control thread runs it once per drained tick for every positioned channel; the
// host tests (tests/test_audio_engine.py) check the same formulas at sample distances.
//
// What the Blitz source fixes (reference/blitz3d):
//   * the listener is the Listener entity's world position, forward (+z axis of its world matrix, normalised) and up
//     (+y axis, normalised) (listener.cpp:25-34); the game parents it to the camera (game.bb:478);
//   * the defaults are rolloff 1, doppler 1, distance 1 (bbblitz3d.cpp:2144) and are handed to
//     FSOUND_3D_SetRolloffFactor / DopplerFactor / DistanceFactor (gxaudio.cpp:242-246);
//   * a channel's position is its entity's world position (object.cpp:146, 158), the velocity the entity's velocity
//     per UpdateWorld (object.cpp:75-78);
//   * Blitz never calls FSOUND_Sample_SetMinMaxDistance (grep over bbruntime and gxruntime: no hit).
// What the "FMOD 3.75 API reference" says (checked by the maintainer; FMOD itself is not in the repository), and what
// it does not:
//   A1 minimum distance 1.0, maximum 1e9: documented defaults. Confirmed.
//   A2 attenuation: documented for rolloff 1 as full volume inside the minimum distance and min / distance beyond it,
//      constant beyond the maximum. min / (min + rolloff x (d - min)) is that law at rolloff 1; **the general rolloff
//      formula is not documented** (the game passes 1).
//   A3 stereo panning is CONSTANT POWER in FMOD's software engine ("middle: 71% to left, 71% to right"; added in 3.6):
//      left = cos((s + 1) pi / 4), right = sin((s + 1) pi / 4), s = -1..1 (centre 0.7071 on each side, -3 dB). How
//      FMOD turns a 3D direction into s is not documented: the engine takes the lateral component of the direction to
//      the source (dot with the listener's right vector), front and back mirrored (no front / back cue). That curve is
//      the remaining assumption for the ear test.
//   A4 the distance factor is units per metre (default 1); minimum and maximum distance are in user units. With factor
//   1
//      nothing changes; the game passes 1. Here the factor divides the distance.
//   A5 doppler: FMOD applies it to software 3D channels (default factor 1, 340 m/s, velocities in units PER SECOND).
//   Blitz
//      passes the velocity per UpdateWorld (elapsed 1.0, object.cpp:75-78) and FMOD reads it as per second, so even 1
//      unit per tick is 1/340 = 0.3 % (5 cents): the shift stays tiny. Doppler is therefore left off.
// 2D playback is full volume on both speakers (A9: samples default to FSOUND_STEREOPAN), so a 2D mono sound is 3 dB
// louder at the centre than the same 3D sound straight ahead; that is the documented behaviour, not a bug of this port.

#include <cmath>

namespace audio {

struct ListenerPose {
    float pos[3] = {0, 0, 0};
    float forward[3] = {0, 0, 1}; // listener.cpp:30 (a default, until the first RenderWorld, is the unit pose)
    float up[3] = {0, 1, 0};
};

struct Model3dOptions {
    float rolloff = 1.0f;       // CreateListener roll (bbblitz3d.cpp:2144 default 1)
    float distanceScale = 1.0f; // CreateListener dist
    float minDistance = 1.0f;   // A1
    float maxDistance = 1.0e9f; // A1
};

struct Gains3d {
    float attenuation = 1.0f; // 0..1, multiplies the channel volume
    float left = 1.0f;        // 0..1 per-channel gain of the constant-power pan law (A3)
    float right = 1.0f;
};

// A2 and A4. `distance` is in game units.
inline float Attenuation(float distance, const Model3dOptions &o) {
    const float d = distance / o.distanceScale;
    if (d <= o.minDistance) {
        return 1.0f;
    }
    const float clamped = d > o.maxDistance ? o.maxDistance : d;
    return o.minDistance / (o.minDistance + o.rolloff * (clamped - o.minDistance));
}

// A3: constant-power pan, s in -1 (full left) .. +1 (full right).
inline void Pan(float s, float &left, float &right) {
    constexpr float kQuarterPi = 0.78539816339f;
    s = s < -1.0f ? -1.0f : (s > 1.0f ? 1.0f : s);
    left = std::cos((s + 1.0f) * kQuarterPi);
    right = std::sin((s + 1.0f) * kQuarterPi);
}

inline Gains3d Compute3d(const ListenerPose &l, const float source[3], const Model3dOptions &o) {
    const float dx = source[0] - l.pos[0];
    const float dy = source[1] - l.pos[1];
    const float dz = source[2] - l.pos[2];
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    // right = up x forward (Blitz and Direct3D are left handed: +x is to the right when +z is ahead and +y is up)
    const float rx = l.up[1] * l.forward[2] - l.up[2] * l.forward[1];
    const float ry = l.up[2] * l.forward[0] - l.up[0] * l.forward[2];
    const float rz = l.up[0] * l.forward[1] - l.up[1] * l.forward[0];
    const float rightLength = std::sqrt(rx * rx + ry * ry + rz * rz);
    float s = 0.0f;
    if (distance > 1.0e-6f && rightLength > 1.0e-6f) {
        s = (dx * rx + dy * ry + dz * rz) / (distance * rightLength);
    }
    Gains3d g;
    g.attenuation = Attenuation(distance, o);
    Pan(s, g.left, g.right);
    return g;
}

} // namespace audio
