// The game on a host computer: resources from the converted meshes, one Tick, the teleport of the debug menu.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <vector>
#define private public
#include "engine/scene/scene.h"
#include "game/run.h"
#undef private
#include "core.h"
#include "game/run.cpp"
#include "host.h"
#include "tune.h"
namespace host {
static void Sink(void *u, const char *l) {
    Core *c = (Core *)u;
    ++c->LogLines;
    if (c->onLog)
        c->onLog(l);
    if (verbose)
        std::fprintf(stderr, "[%ld] %s\n", c->ticks, l);
}
static render::ResourceSet g_set;
bool Core::Init(const std::string &assets) {
    static bool loaded = false;
    if (!loaded) {
        if (!LoadAssets(assets))
            return false;
        loaded = true;
    }
    {
        FILE *f = std::fopen((assets + "/sounds.txt").c_str(), "r");
        if (!f)
            return false;
        char line[400];
        while (std::fgets(line, sizeof line, f)) {
            double d;
            int n = 0;
            if (std::sscanf(line, "%lf %n", &d, &n) < 1)
                continue;
            std::string k(line + n);
            while (!k.empty() && (k.back() == '\n' || k.back() == '\r'))
                k.pop_back();
            audio.lengths[k] = d;
        }
        std::fclose(f);
    }
    run = std::make_unique<game::Run>();
    ex = std::make_unique<scene::SnapshotExchange>();
    static platform::Log log("x");
    game::RunSetup s;
    s.resources = &g_set;
    s.audio = &audio;
    s.exchange = ex.get();
    s.log = &log;
    s.sink = &Sink;
    s.sinkUser = this;
    s.updateWorldEveryNthTick = everyNth;
    if (!run->Init(s))
        return false;
    run->impl_->exchange = nullptr; // no renderer: nothing reads the snapshots
    return true;
}
void Core::Start(game::Section sec, int seed) {
    audio.StopAllChannels();
    audio.events.clear();
    ticks = 0;
    run->StartRun(sec, seed, true);
    run->impl_->state.balance = tune::Column(); // the column and the overrides of this trial
    run->SetUpdateWorldEveryNthTick(everyNth);
}
void Core::Tick(const game::GameInput &in) {
    run->Tick(in);
    ++ticks;
}
game::GameState &Core::S() {
    return run->impl_->state;
}
scene::Scene &Core::Sc() {
    return *run->impl_->scene;
}
collision::World &Core::W() {
    return *run->impl_->world;
}
game::FloorStack &Core::F() {
    return run->impl_->floors;
}
const game::GameResources &Core::R() {
    return run->impl_->res;
}
int Core::Fx(scene::EntityId e) {
    return Sc().entities_[e].brush.fx;
}
int Core::Tex(scene::EntityId e) {
    return Sc().entities_[e].texture[0];
}
bool Core::Ok(scene::EntityId e) {
    return e != scene::kNoEntity && Sc().Alive(e);
}
int Core::Seed() {
    return run->impl_->seed;
}
bool Core::SeqActive() {
    return run->impl_->seqActive;
}
void Core::SeedRng(int s) {
    run->impl_->rng.Seed(s);
}
void Core::RebuildFloors() {
    auto &d = *run->impl_;
    d.FreeFloorsOnly();
    d.FreeDoorAndLabel();
    d.BuildFloors();
}
void Core::Teleport(int f) {
    run->DebugJumpToFloor(f);
}
} // namespace host
