// t_phys assets < "seed floor" lines : takes the way that the room has without its neighbours and walks it with the
// real collider in the real map
#include "lab.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <queue>
using namespace game;
int main(int c, char **v) {
    host::Core g;
    g.Init(v[1]);
    nav::Graph G(g);
    nav::LoadMemo((std::string(v[1]) + "/memo/all.bin").c_str());
    int seed, f;
    while (scanf("%d %d", &seed, &f) == 2) {
        g.Start(getenv("SEC") ? Section::Lower : Section::Upper, seed);
        auto &s = g.S();
        s.GameStarted = true;
        GameInput idle, in;
        for (int k = 0; k < 152; ++k)
            g.Tick(idle);
        auto plan = s.plan;
        Room plain = f >= 140 ? Room::MapA2 : Room::Map;
        for (int k = 0; k <= 209; ++k)
            if (k != f - 1 && k != f)
                s.plan.floors[k].room = plain;
        G.Reset();
        s.plan = plan;
        const bool ev = f % 2 == 0;
        const float x = ev ? 7.2f : 0.78f, z = ev ? -6.55f : -0.3f, y = -2.f * f + 0.724f, X = ev ? 0.78f : 7.2f,
                    Z = ev ? -0.3f : -6.55f, Y = y - 2;
        int st = G.NodeAt(x, y, z);
        std::map<int, int> prev;
        std::map<int, float> D;
        std::priority_queue<std::pair<float, int>> q;
        D[st] = 0;
        prev[st] = -1;
        q.push({0, st});
        int end = -1;
        while (!q.empty() && D.size() < 20000) {
            auto [m, i] = q.top();
            q.pop();
            if (-m > D[i] + 1e-4f)
                continue;
            if (std::fabs(G.N(i).y - Y) < 0.35f && std::hypot(G.X(i) - X, G.Z(i) - Z) < 0.4f) {
                end = i;
                break;
            }
            G.Expand(i);
            for (int e = 0; e < 8; ++e) {
                int j = G.N(i).e[e].to;
                if (j < 0 || G.N(i).e[e].drop > 1.3f || G.N(j).y > y + 2.2f || G.N(j).y < Y - 1)
                    continue;
                float w = ((e & 1) ? 0.212f : 0.15f) * (G.Clear(j) < 0.5f ? 1.7f : 1.f);
                if (!D.count(j) || D[i] + w < D[j]) {
                    D[j] = D[i] + w;
                    prev[j] = i;
                    q.push({-D[j], j});
                }
            }
        }
        if (end < 0) {
            printf("seed %d floor %d: no way even alone\n", seed, f);
            continue;
        }
        std::vector<int> p;
        for (int i = end; i >= 0; i = prev[i])
            p.push_back(i);
        std::reverse(p.begin(), p.end());
        for (int k = 1; k < 210; ++k) {
            s.FloorActions(k) = 0;
            s.FloorTimer(k) = 0;
        }
        auto cl = s.collider;
        g.Sc().PositionEntity(cl, x, y, z);
        g.Sc().ResetEntity(cl);
        for (int k = 0; k < 20; ++k)
            g.Tick(idle);
        size_t pi = 0;
        int still = 0;
        bool ok = false;
        for (int k = 0; k < 4000; ++k) {
            while (pi + 1 < p.size() && std::hypot(G.X(p[pi]) - g.X(cl), G.Z(p[pi]) - g.Z(cl)) < 0.16f)
                ++pi;
            if (pi + 1 >= p.size() && std::hypot(G.X(p[pi]) - g.X(cl), G.Z(p[pi]) - g.Z(cl)) < 0.25f) {
                ok = true;
                break;
            }
            float ax = g.X(cl), az = g.Z(cl);
            g.Sc().RotateEntity(cl, 0, std::atan2(-(G.X(p[pi]) - ax), G.Z(p[pi]) - az) * 57.29578f, 0);
            in.forward = true;
            g.Tick(in);
            still = std::hypot(g.X(cl) - ax, g.Z(cl) - az) < 0.003f ? still + 1 : 0;
            if (still > 60 || s.KillTimer)
                break;
        }
        printf("seed %d floor %d->%d: %s at (%.2f %.2f %.2f)", seed, f, f + 1, ok ? "PASSES" : "BLOCKED", g.X(cl),
               g.Y(cl), g.Z(cl));
        if (!ok)
            for (int q = 0; q < g.W().CountCollisions(cl); ++q) {
                auto e = g.W().CollisionEntity(cl, q + 1);
                auto w = g.Sc().WorldTransform(e);
                int of = (int)std::lround(-w.v.y / 2) + 1;
                if (g.W().CollisionNY(cl, q + 1) < 0.7f)
                    printf(" | by floor %d %s n(%.1f %.1f %.1f)", of,
                           of >= 1 && of <= 209 ? RoomName(plan.floors[of - 1].room) : "?",
                           g.W().CollisionNX(cl, q + 1), g.W().CollisionNY(cl, q + 1), g.W().CollisionNZ(cl, q + 1));
            }
        puts("");
        fflush(stdout);
    }
}
