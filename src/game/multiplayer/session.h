#pragma once

// One multiplayer session, host or client, over any net::Transport (D-200). Plain C++, simulation thread only, no
// allocation after construction. It owns the players and the chat (MpState), speaks to each peer in the wire the peer
// understands (classic_wire for an original game, ee_wire for ours) and runs the original's UpdateServer
// (update_server.h) once per tick of the run.
//
//   app: Host() or Join() -> Pump() every tick, in every state of the app -> Phase() Ready -> the app starts the run
//   (Run::SetSession) -> the run calls the RunSession functions -> WantsToEnd() / End() -> Close()

#include "game/multiplayer/mp_state.h"
#include "game/multiplayer/repairs.h"
#include "game/multiplayer/run_session.h"
#include "net/random.h"
#include "net/transport.h"

#include <cstdint>
#include <memory>

namespace game::mp {

enum class Phase : std::uint8_t {
    Idle,
    Opening, // the transport is not ready yet
    Joining, // waiting for the host's answer and its map
    Ready,   // the app may start the run
    Playing,
    Over     // End() says why
};
enum class EndReason : std::uint8_t {
    None, Left, Kicked, HostClosed, LostConnection, NoAnswer, Full, WrongVersion, NewerProtocol, Transport
};

struct HostOptions {
    net::Name playerName;
    int maxPlayers = kMaxHostedPlayers;
    int scareCooldownSeconds = 30; // options.ini "scare cooldown"
};

// One player as the menus and the player list show them.
struct PlayerRow {
    bool present = false, self = false, dead = false, originalGame = false;
    net::Name name;
    int rights = RIGHTS_CLASSD, playingAs = PLAYER_CLASSD, floor = 0;
    int pingMs = -1; // -1: not known
};

class Session final : public RunSession {
  public:
    explicit Session(net::RandomFn random);
    ~Session() override;

    // --- the app
    void Host(net::Transport &transport, const HostOptions &options, std::uint32_t nowMs);
    void Join(net::Transport &transport, const net::Address &host, const net::Name &playerName, std::uint32_t nowMs);
    // Every tick in every state of the app, before the run's tick: receives, answers, joins, keeps alive.
    void Pump(std::uint32_t nowMs);
    // Says goodbye and frees the peers. The transport stays the caller's.
    void Close();

    Phase CurrentPhase() const;
    EndReason End() const;
    const char *HostVersion() const;  // WrongVersion: what the host runs ("v4.0")
    bool IsHost() const;
    bool WithOriginalGame() const;    // an original program is (or was) in this session: the switches of repairs.h
    const MpState &State() const;
    PlayerRow Row(int slot) const;    // 0..31
    bool LosingPackets() const;       // "High packet lose detected"
    int SecondsWithoutHost(std::uint32_t nowMs) const; // a client: 0 while it hears the host

    // --- the player's menu (game.bb:1307-1800); each checks the rights as the original's buttons do
    void SendChat(const char *utf8);
    void ChooseAct(int act);          // ACT_FLASH, ACT_WALK ...; 0 = back to Class D
    void Kick(int slot);
    void SetRights(int slot, int rights);
    void TeleportTo(int slot);
    void ToggleFly();                 // Space (server.bb:602)
    void SetMenuOpen(bool open);      // the pad is the menu's: the player stands still, the world goes on
    void SetChatOpen(bool open);

    // --- the run
    const char *MapToBuild() const override;
    void MapBuilt(const char *mapString) override;
    void RunStarted(GameContext &g) override;
    void UpdateServer(GameContext &g, GameInput &in) override;
    void KillTick(GameContext &g) override;
    void RunEnds(GameContext &g) override;
    bool WantsToEnd() const override;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace game::mp
