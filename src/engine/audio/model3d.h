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
// Assumptions (FMOD 3 is not in the repository):
//   A1 minimum distance 1.0 and maximum 1e9 (FMOD 3's documented defaults);
//   A2 attenuation by the inverse-distance law with the rolloff factor: gain = min / (min + rolloff x (d - min)) for
//      d > min, 1 inside (FMOD 3 documents "1.0 = real world, 6 dB per doubling");
//   A3 stereo panning from the lateral direction only: s = dot(direction, right) in -1..1, no front / back cue, with
//      the "balance" law: the far channel is reduced linearly, the near channel stays at 1, so the centre is full
//      volume on both channels (as FSOUND_SetPan 128 leaves a mono sample on both speakers); this differs from SoLoud's
//      own equal-power pan, which is 3 dB down at the centre, and is why the engine sets the two channel volumes
//      itself (setPanAbsolute);
//   A4 the distance factor divides the distance (units per metre): the game passes 1;
//   A5 doppler is not applied: the velocity Blitz passes is per UpdateWorld (elapsed 1.0), so even 1 unit per tick
//      changes the pitch by 1/340 = 0.3 % (5 cents) at most (speed of sound 340, FMOD's default), below what is heard.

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
    float left = 1.0f;        // 0..1 per-channel gain of the balance law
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

// A3: s in -1 (full left) .. +1 (full right).
inline void Balance(float s, float &left, float &right) {
    s = s < -1.0f ? -1.0f : (s > 1.0f ? 1.0f : s);
    left = s > 0.0f ? 1.0f - s : 1.0f;
    right = s < 0.0f ? 1.0f + s : 1.0f;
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
    Balance(s, g.left, g.right);
    return g;
}

} // namespace audio
