#include "game/events/act_random_sound.h"

#include "game/events/small_events_host.h"

namespace game {

void ActRandomSoundPlayer(GameContext &g, const FloorEnv &env) {
    SmallEventsHost h(g);
    ActRandomSoundPlayerT(g.s, h, g.snd, env);
}

} // namespace game
