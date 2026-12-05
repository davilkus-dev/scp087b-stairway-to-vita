#pragma once

// The volume groups of the engine audio (M6 step 6.5, plan 15.3: Master, Music, Effects, D-152). Master is SoLoud's
// global volume (Engine::SetMasterVolume, D-141 item 7); the other two are a gain per sound that the engine multiplies
// into every channel's own volume. A sound belongs to a group by its pack entry name (normalised by path.h: lower case,
// `/`, `_` for a space, then `.2d` / `.3d`), so the game and the menus play their sounds exactly as before. Plain C++,
// no dependencies.
//
//   Music    every entry under `sfx/music/` (the original's "SFX\\Music\\" folder: the section music, the elevator, the
//            ending and escape tracks) or under `music/` (a track of the menu pack, step 6.4)
//   Effects  everything else (steps, voices, radio, ambient sounds, events, the menu's button sound)

#include <cstdint>
#include <cstring>

namespace audio {

enum class SoundGroup : std::uint8_t { Effects = 0, Music = 1 };
constexpr unsigned kSoundGroupCount = 2;

inline SoundGroup GroupOfSoundName(const char *name) {
    if (name == nullptr) {
        return SoundGroup::Effects;
    }
    return std::strncmp(name, "sfx/music/", 10) == 0 || std::strncmp(name, "music/", 6) == 0 ? SoundGroup::Music
                                                                                             : SoundGroup::Effects;
}

} // namespace audio
