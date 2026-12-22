// t_dead assets TRICK3|ELEVATOR [k=v]: every place to stand in the dead end, exhaustively, after the event has started
#include "lab.h"
#include <cmath>
#include <cstdlib>
using namespace game;
static bool Setup(host::Core &g, int act, int seed, int &f) {
    Section sec;
    if (!lab::Find(act, seed, sec, f))
        return false;
    g.Start(sec, seed);
    lab::Isolate(g, f);
    auto &s = g.S();
    s.GameStarted = true;
    GameInput idle;
    for (int q = 0; q < 152; ++q)
        g.Tick(idle);
    s.Stamina = 230;
    g.Teleport(f);
    for (int q = 0; q < 30; ++q)
        g.Tick(idle);
    return true;
}
static void Put(host::Core &g, float x, float y, float z, float yaw) {
    auto c = g.S().collider;
    g.Sc().PositionEntity(c, x, y, z);
    g.Sc().ResetEntity(c);
    g.Sc().RotateEntity(c, 0, yaw, 0);
}
int main(int c, char **v) {
    host::Core g;
    g.Init(v[1]);
    int act = -1;
    for (int a = 1; a < kActCount; ++a)
        if (!strcmp(v[2], ActName(a)))
            act = a;
    for (int i = 3; i < c; ++i)
        tune::Set(v[i]);
    GameInput in, idle;
    int shown = 0;
    for (int seed = 1000; shown < 4 && seed < 1200; ++seed) {
        int f;
        if (!Setup(g, act, seed, f))
            continue;
        ++shown;
        const float FY = -1 - (f - 1) * 2.f;
        const bool ev = f % 2 == 0;
        int n = 0, ok = 0;
        float bm = 0, bx = 0, bz = 0, best = -1;
        // spots: relative to the dead end
        struct Spot {
            float x, z, yaw;
        };
        std::vector<Spot> sp;
        if (act == ACT_ELEVATOR) {
            for (float dx = -0.5; dx <= 0.501; dx += 0.1f)
                for (float dz = -0.9; dz <= 0.6; dz += 0.1f)
                    sp.push_back(ev ? Spot{4.5f + dx, -9.f - dz, 180} : Spot{3.5f + dx, 2.f + dz, 0});
        } else
            for (float x0 : {1.5f, -0.5f})
                for (float dz = 0; dz <= 2.4f; dz += 0.2f)
                    sp.push_back({x0, 3.8f + dz, 0});
        for (auto &p : sp)
            for (int pushOut = 0; pushOut < 3; ++pushOut) {
                if (!Setup(g, act, seed, f))
                    break;
                auto &s = g.S();
                if (act == ACT_TRICK3) {
                    Put(g, p.x, FY - 0.28f, 3.9f, 0);
                    g.Tick(idle);
                    if (s.FloorTimer(f) < 3)
                        continue;
                }
                Put(g, p.x, FY - 0.28f, p.z, p.yaw);
                for (int k = 0; k < 6; ++k)
                    g.Tick(idle);
                if (std::fabs(g.Y(s.collider) - (FY - 0.28f)) > 0.4f)
                    continue;
                if (act == ACT_ELEVATOR && s.FloorTimer(f) < 3)
                    continue;
                ++n;
                float mD = 99;
                in = idle;
                const float x0 = g.X(s.collider), z0 = g.Z(s.collider);
                for (int k = 0; k < 560 && s.KillTimer == 0; ++k) {
                    in = idle;
                    if (act == ACT_ELEVATOR) {
                        if (pushOut == 1)
                            in.forward = true;
                        if (pushOut == 2 && s.FloorTimer(f) >= 400) {
                            in.back = true;
                            in.sprint = true;
                        }
                    } else {
                        if (pushOut == 1)
                            in.forward = true;
                        if (pushOut == 2 && k > 20) {
                            in.back = true;
                            in.sprint = true;
                        }
                    }
                    g.Tick(in);
                    for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
                        auto &e = *s.enemies.Get(h);
                        mD = std::min(mD,
                                      std::hypot(g.X(e.collider) - g.X(s.collider), g.Z(e.collider) - g.Z(s.collider)));
                    }
                    if (s.FloorTimer(f) == 0)
                        break;
                }
                const bool live = s.KillTimer == 0;
                ok += live;
                if (live)
                    printf("  ok: floor %d from (%.2f %.2f) mode %d end (%.2f %.2f) minD %.2f\n", f, x0, z0, pushOut,
                           g.X(s.collider), g.Z(s.collider), mD);
            }
        printf("%s seed %d floor %d (%s): %d of %d survive\n", v[2], seed, f, ev ? "even" : "odd", ok, n);
    }
}
