// widest way past a point: the largest distance d such that a walkable way down exists that never comes closer than d
// to the 173
#include "game/collision_types.h"
#include "lab.h"
#include <cmath>
#include <cstdlib>
#include <queue>
using namespace game;
int main(int c, char **v) {
    host::Core g;
    g.Init(v[1]);
    for (int i = 4; i < c; ++i)
        tune::Set(v[i]);
    int act = -1;
    for (int a = 1; a < kActCount; ++a)
        if (!strcmp(v[2], ActName(a)))
            act = a;
    int seeds = atoi(v[3]);
    nav::Graph G(g);
    int seen[2] = {0, 0};
    for (int seed = 1000; seed < 1000 + 400 && (seen[0] < seeds || seen[1] < seeds); ++seed) {
        Section sec;
        int f;
        if (!lab::Find(act, seed, sec, f) || seen[f & 1] >= seeds)
            continue;
        ++seen[f & 1];
        g.Start(sec, seed);
        GameInput in;
        for (int k = 0; k < 152; ++k)
            g.Tick(in);
        g.Teleport(f);
        for (int k = 0; k < 20; ++k)
            g.Tick(in);
        G.Reset();
        auto &s = g.S();
        auto *e = s.enemies.Get(s.EnemyRedmist);
        if (!e) {
            puts("no enemy");
            continue;
        }
        const float ex = g.X(e->collider), ey = g.Y(e->collider), ez = g.Z(e->collider);
        g.Teleport(f - 1);
        for (int k = 0; k < 20; ++k)
            g.Tick(in);
        int st = G.NodeAt(g.X(s.collider), g.Y(s.collider), g.Z(s.collider));
        auto D = [&](int i) {
            float dx = G.X(i) - ex, dy = G.N(i).y - ey, dz = G.Z(i) - ez;
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        };
        std::vector<float> best(400000, -1);
        std::vector<int> prev(400000, -1);
        std::priority_queue<std::pair<float, int>> q;
        best[st] = 99;
        q.push({99, st});
        int end = -1;
        const float yg = -1 - (f + 1 - 1) * 2 + 0.0f;
        while (!q.empty()) {
            auto [d, i] = q.top();
            q.pop();
            if (d < best[i])
                continue;
            if (G.N(i).y < yg - 0.2f) {
                end = i;
                break;
            }
            G.Expand(i);
            for (int k = 0; k < 8; ++k) {
                int j = G.N(i).e[k].to;
                if (j < 0)
                    continue;
                float nd = std::min(d, D(j));
                if (nd > best[j]) {
                    best[j] = nd;
                    prev[j] = i;
                    q.push({nd, j});
                }
            }
        }
        float len = 0;
        int at = end;
        float mx = 99;
        int mi = -1;
        int inside = 0, los = 0;
        for (int i = end; i >= 0; i = prev[i]) {
            if (D(i) < mx) {
                mx = D(i);
                mi = i;
            }
            if (D(i) < 2.3f) {
                ++inside;
                if (g.W().LinePick(ex, ey, ez, G.X(i) - ex, G.N(i).y + 0.58f - ey, G.Z(i) - ez) == scene::kNoEntity)
                    ++los;
            }
        }
        (void)len;
        (void)at;
        printf("%s seed %d floor %d (%s) 173 at %.2f %.2f: widest way passes at %.2f (trigger 2.3) at %.2f %.2f; %d "
               "cells of .15 inside the trigger, %d with line of sight\n",
               v[2], seed, f, f % 2 ? "odd" : "even", ex, ez, end >= 0 ? best[end] : -1, mi >= 0 ? G.X(mi) : 0,
               mi >= 0 ? G.Z(mi) : 0, inside, los);
    }
}
