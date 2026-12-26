#pragma once

// The Globals and Types of the original's multiplayer (server.bb:1-112), kept by the session and not by GameState: they
// live longer than one run and do not exist in solo. Names are the original's. The Globals that the solo code also
// reads (VisibilityTimer, PlayingAs, Act, isFlying, ChatOpened, MoveForw..., DirList, MemX...) stay in GameState.

#include "engine/scene/scene.h"
#include "net/messages.h"

#include <cstdint>

namespace game::mp {

enum : int { GAME_SOLO = 0, GAME_SERVER = 1, GAME_CLIENT = 2 };                                       // server.bb:4-6
enum : int { PLAYER_CLASSD = 0, PLAYER_MENTAL = 1, PLAYER_REDMIST = 2, PLAYER_EYEKILLER = 3 };        // 8-11
enum : int { RIGHTS_ADMIN = 0, RIGHTS_MONSTER = 1, RIGHTS_CLASSD = 2, RIGHTS_HOST = 3 };              // 13-16

constexpr int kSlots = net::kMaxPlayers;    // Players(0..31)
constexpr int kMaxHostedPlayers = 8;        // places of our own host, itself included (docs/research/multiplayer/DESIGN.md)
constexpr float kAnimStandTime = 301.0f;    // 52 AnimStandTime
constexpr int kDefaultScareCooldown = 60 * 60; // ticks; the owner of a game sets seconds (options.ini "scare cooldown")
constexpr std::uint32_t kAutoDisconnectMs = 30000; // options.ini "autodisconnect time" = 30

// Type Player (82-112). `used` stands for `Players(i) <> Null`.
struct Player {
    bool used = false;
    bool Connected = false;
    scene::EntityId Pivot = scene::kNoEntity;
    scene::EntityId Mesh = scene::kNoEntity; // GetChild(Pivot, 1); the host player has none (its Pivot is the collider)
    float FallSpeed = 0.0f;
    bool MLeft = false, MRight = false, MForw = false, MBack = false, MClick1 = false, MClick2 = false, MShift = false;
    net::Name Name;
    int DirList[net::kInputHistory] = {};
    float DirListAngle[net::kInputHistory] = {};
    int DirsToRead = 0;
    std::uint32_t LastMsgTime = 0;
    std::int32_t LastClientMsg = 0;
    std::int32_t LastChatMsgID = 0, LastRecvChatMsg = 0;
    int PlayingAs = PLAYER_CLASSD;
    int SpookCount = 0, SpookCooldown = 0;
    int VisibilityTimer = 0;
    std::int32_t LastSpookSent = 0;
    bool IsVisible = false;
    int KillTimer = 0;
    float Stamina = 0.0f;
    int Rights = RIGHTS_CLASSD;
    int Act = 0;
    bool IsFlying = false;
    int Red = 255, Green = 255, Blue = 0;
};

// Type ChatMessage (64-70); the list is oldest first, as For ... Each walks it.
struct ChatMessage {
    net::Line Txt;
    int R = 255, G = 255, B = 255;
    std::int32_t ID = 0;
    std::uint32_t Timer = 0; // the time it goes away (MilliSecs)
    std::uint32_t SendTo = 0; // bit i = SendTo[i]
    int Sender = -1;
};
constexpr int kMaxChat = 24;

struct MpState {
    int PlayState = GAME_SOLO;
    int ID = 0; // our slot
    int Rights = RIGHTS_CLASSD;
    int PlayerCount = 0;
    Player Players[kSlots];
    ChatMessage Chat[kMaxChat];
    int ChatCount = 0;
    std::int32_t MsgCount = 0, RecvChatID = 0;
    std::int32_t LastMsgID = 0, SentMsgID = 0;
    std::uint32_t LastServerMsgTime = 0; // a client's Players(0)\LastMsgTime
    bool Client_HighPacketLose = false;
    int SCARE_COOLDOWN = kDefaultScareCooldown;
    int SpookTimer = 0, SpookCooldown = 0, SpookCount = 0;
    std::int32_t LastRecvSpook = 0, LastSentSpook = 0;
    net::Name PlayerName;
    std::uint32_t nowMs = 0; // MilliSecs() of this tick
};

} // namespace game::mp
