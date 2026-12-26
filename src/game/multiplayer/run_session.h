#pragma once

// What game::Run asks of a multiplayer session (D-200). A null pointer means solo: every line then runs as before.
// Simulation thread only. The order of the calls in one tick is the original's (game.bb:852-1865 with
// PlayState <> GAME_SOLO); game/multiplayer/session_loop.h writes it down.

namespace game {

struct GameContext;
struct GameInput;

class RunSession {
  public:
    virtual ~RunSession() = default;
    // The host's map string to build the floors from, or nullptr: this side is the host and generates it.
    virtual const char *MapToBuild() const = 0;
    // The host's map after CreateMap, 272 digits: what the clients will get.
    virtual void MapBuilt(const char *mapString) = 0;
    // The floors stand and the collider is at the start place (game.bb:832-838, server.bb:447-479, 562-596).
    virtual void RunStarted(GameContext &g) = 0;
    // UpdateServer (server.bb:561-2041): the first thing of every tick. `in` may be changed (nothing moves while the
    // session's menu is open).
    virtual void UpdateServer(GameContext &g, GameInput &in) = 0;
    // game.bb:1269 `If KillTimer > 0 Then Kill()`: the host respawns, a client waits for the host.
    virtual void KillTick(GameContext &g) = 0;
    // Before the run's own entities are freed: the players' models go.
    virtual void RunEnds(GameContext &g) = 0;
    // True once the session is over (kicked, lost, closed): the run then asks to quit.
    virtual bool WantsToEnd() const = 0;
};

} // namespace game
