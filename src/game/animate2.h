#pragma once

// game.bb:2186-2190, `Animate2(ent, curr#, start, quit, speed#)`: the one animation routine of the game, written on the
// engine's SetAnimTime / AnimTime commands (M4 step 4.2, D-140 Proposed). It is game logic: AnimTime is read back by
// it, so every comparison and addition is a 32-bit float operation in the original's order. The caller passes `curr` as
// the call sites do (`AnimTime(enemy\obj)` read before the call, game.bb:1968-1971, 3397, 3607). `start` and `quit` are
// Blitz Int parameters, compared with the float time after the conversion to float.
//
// `Host` is anything with `void SetAnimTime(Entity, float)` and `float AnimTime(Entity)`: scene::Scene, or the host
// test's stand-in (tests/test_anim.py compiles it with the real anim::AnimInstance). A function template, not a class,
// so that the header needs nothing but <cstdint>.
//
// The game logic of M5 calls this from the enemy update (game.bb:1968-1971). It lives in src/game/ with the other code
// that is the game's, not the engine's (D-012).

namespace game {

template <typename Host, typename Entity>
inline void Animate2(Host &host, Entity ent, float curr, int start, int quit, float speed) {
    host.SetAnimTime(ent, curr + speed);                  // SetAnimTime ent, curr + speed
    if (host.AnimTime(ent) > static_cast<float>(quit)) {  // If AnimTime(ent) > quit Then
        host.SetAnimTime(ent, static_cast<float>(start)); //   SetAnimTime ent, start
    }
    if (host.AnimTime(ent) < static_cast<float>(start)) { // If AnimTime(ent) < start Then
        host.SetAnimTime(ent, static_cast<float>(quit));  //   SetAnimTime ent, quit
    }
}

} // namespace game
