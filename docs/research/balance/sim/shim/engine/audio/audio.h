#pragma once
// HOST SHIM of engine/audio/audio.h: same Blitz commands, no mixer. It keeps what decides game logic (is a channel
// still playing: from the real length of the .ogg) and what a player could hear (which sound, where, how loud, when).
#include "engine/audio/model3d.h"
#include "engine/audio/types.h"
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace platform {
class Log;
}
namespace audio {
struct HeardSound {
    std::string name;
    bool positional = false;
    float x = 0, y = 0, z = 0;
    float volume = 1;
    long tick = 0;
    ChannelId ch = 0;
};
struct QueueStats {
    unsigned highWater = 0;
};
struct EngineStats {
    unsigned liveChannels = 0;
    std::uint32_t plays = 0, noSlot = 0, refused = 0, staleCalls = 0;
    QueueStats queue;
    std::uint32_t drains = 0, commands = 0, playFailed = 0, activeVoices = 0, voices = 0, pauseChanges = 0;
};
struct CommandQueue {
    static constexpr unsigned kCapacity = 1;
};
class Engine {
  public:
    EngineStats Stats() const { return {}; }
    struct Def {
        std::string name;
        bool is3d = false;
        double seconds = 0;
        bool loop = false;
        float volume = 1;
        bool falloff = true;
    };
    struct Chan {
        bool live = false;
        std::uint32_t serial = 0;
        SoundId sound = 0;
        long start = 0;
        float volume = 1;
        float pos[3] = {};
        bool positional = false;
    };
    std::map<std::string, double> lengths;
    std::vector<Def> defs{Def{}};
    Chan ch[kChannelSlots];
    long tick = 0;
    std::uint32_t serial = 1;
    std::vector<HeardSound> events; // sounds started since the last Drain
    bool record = true;
    static std::string Norm(const char *p) {
        std::string s;
        for (; *p; ++p)
            s += *p == '\\' ? '/' : (char)tolower(*p);
        return s;
    }
    SoundId Get(const char *path, bool d3) {
        std::string n = Norm(path);
        auto it = lengths.find(n);
        if (it == lengths.end())
            return 0;
        for (size_t i = 1; i < defs.size(); ++i)
            if (defs[i].name == n && defs[i].is3d == d3)
                return (SoundId)i;
        Def d;
        d.name = n;
        d.is3d = d3;
        d.seconds = it->second;
        defs.push_back(d);
        return (SoundId)defs.size() - 1;
    }
    SoundId LoadSound(const char *p) { return Get(p, false); }
    SoundId Load3DSound(const char *p) { return Get(p, true); }
    void SoundVolume(SoundId s, float v) {
        if (s)
            defs[s].volume = v;
    }
    void SoundNoFalloff(SoundId s) {
        if (s)
            defs[s].falloff = false;
    }
    void LoopSound(SoundId s) {
        if (s)
            defs[s].loop = true;
    }
    bool Live(const Chan &c) const {
        return c.live && (defs[c.sound].loop || (tick - c.start) < (long)std::ceil(defs[c.sound].seconds * 60.0));
    }
    ChannelId Start(SoundId s, const float *pos) {
        if (!s)
            return 0;
        for (unsigned k = 0; k < kChannelSlots; ++k)
            if (!Live(ch[k])) {
                Chan &c = ch[k];
                c = Chan{};
                c.live = true;
                serial = NextSerial(serial);
                c.serial = serial;
                c.sound = s;
                c.start = tick;
                c.volume = defs[s].volume;
                if (pos) {
                    c.positional = defs[s].is3d;
                    for (int i = 0; i < 3; ++i)
                        c.pos[i] = pos[i];
                }
                const ChannelId id = MakeChannelId(k, serial);
                if (record) {
                    HeardSound h;
                    h.name = defs[s].name;
                    h.positional = c.positional;
                    h.x = c.pos[0];
                    h.y = c.pos[1];
                    h.z = c.pos[2];
                    h.volume = c.volume;
                    h.tick = tick;
                    h.ch = id;
                    events.push_back(h);
                }
                return id;
            }
        return 0;
    }
    Chan *Find(ChannelId id) {
        if (id <= 0)
            return nullptr;
        Chan &c = ch[SlotOf(id)];
        return (c.live && (c.serial & kSerialMask) == SerialOf(id)) ? &c : nullptr;
    }
    ChannelId PlaySound(SoundId s) { return Start(s, nullptr); }
    ChannelId PlaySoundAt(SoundId s, const float p[3]) { return Start(s, p); }
    void StopChannel(ChannelId id) {
        if (Chan *c = Find(id))
            c->live = false;
    }
    bool ChannelPlaying(ChannelId id) {
        Chan *c = Find(id);
        return c && Live(*c);
    }
    void ChannelVolume(ChannelId id, float v) {
        if (Chan *c = Find(id))
            c->volume = v < 0 ? 0 : (v > 1 ? 1 : v);
    }
    bool SetChannelPosition(ChannelId id, const float p[3]) {
        if (Chan *c = Find(id)) {
            for (int i = 0; i < 3; ++i)
                c->pos[i] = p[i];
            return true;
        }
        return false;
    }
    void SetListener(const ListenerPose &) {}
    void SetListenerOptions(float, float, float) {}
    unsigned StopAllChannels() {
        unsigned n = 0;
        for (auto &c : ch) {
            if (Live(c))
                ++n;
            c.live = false;
        }
        return n;
    }
    void EndTick() { ++tick; }
    void SetGamePaused(bool) {}
};
} // namespace audio
