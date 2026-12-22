// The game on a host computer (see core.cpp).
#pragma once
// The host game: the REAL game::Run (src/game/run.cpp) with real rooms; no renderer, no mixer.
#include "engine/audio/audio.h"
#include "engine/collision/world.h"
#include "engine/scene/scene.h"
#include "engine/scene/snapshot_exchange.h"
#include "game/act.h"
#include "game/floor_stack.h"
#include "game/game_input.h"
#include "game/generation.h"
#include "game/resources.h"
#include "game/run.h"
#include "game/state.h"
#include <functional>
#include <memory>
#include <string>
namespace host {
struct Core {
    audio::Engine audio;
    std::unique_ptr<game::Run> run;
    std::unique_ptr<scene::SnapshotExchange> ex;
    long ticks = 0;
    int everyNth = 1;
    bool Init(const std::string &assets);
    void Start(game::Section sec, int seed);
    void Tick(const game::GameInput &in);
    game::GameState &S();
    scene::Scene &Sc();
    collision::World &W();
    game::FloorStack &F();
    const game::GameResources &R();
    int Seed();
    bool SeqActive();
    int Fx(scene::EntityId);
    int Tex(scene::EntityId);
    bool Ok(scene::EntityId);
    void SeedRng(int seed);
    int RngState();
    // rebuild the scene floors after the plan was edited (used by the encounter lab)
    void RebuildFloors();
    void Teleport(int floor);
    float X(scene::EntityId e) { return Sc().EntityX(e, true); }
    float Y(scene::EntityId e) { return Sc().EntityY(e, true); }
    float Z(scene::EntityId e) { return Sc().EntityZ(e, true); }
    int LogLines = 0;
    std::function<void(const char *)> onLog;
};
} // namespace host
