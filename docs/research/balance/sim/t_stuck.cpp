// t_stuck assets section seed skill from step n [k=v]: a whole run, printing what is around the player from tick `from`
#include "lab.h"
#include <cmath>
#include <cstdlib>
using namespace game;
int main(int c, char **v) {
    host::Core g;
    g.Init(v[1]);
    Section sec = !strcmp(v[2], "upper") ? Section::Upper : !strcmp(v[2], "lower") ? Section::Lower : Section::Second;
    int seed = atoi(v[3]);
    long from = atol(v[5]);
    int step = atoi(v[6]), n = atoi(v[7]);
    for (int i = 8; i < c; ++i)
        tune::Set(v[i]);
    g.Start(sec, seed);
    nav::Graph G(g);
    nav::LoadMemo((std::string(v[1]) + "/memo/all.bin").c_str());
    G.Reset();
    auto &s = g.S();
    ai::Agent a(g, G, ai::ByName(v[4]), seed * 31u + seed);
    a.NewMap();
    for (long t = 0; t < from + (long)step * n; ++t) {
        g.Tick(a.Think());
        if (s.KillTimer > 0) {
            printf("dead %ld\n", t);
            break;
        }
        if (t >= from && (t - from) % step == 0) {
            printf("%ld fl %d %s FT %d pos %.2f %.2f %.2f %s |", t, s.PlayerFloor,
                   ActName(s.FloorActions(s.PlayerFloor)), s.FloorTimer(s.PlayerFloor), g.X(s.collider),
                   g.Y(s.collider), g.Z(s.collider), a.mode.c_str());
            for (int f = s.PlayerFloor - 1; f <= s.PlayerFloor + 2; ++f)
                printf(" %d:%s/%d", f, ActName(s.FloorActions(f)), s.FloorTimer(f));
            printf(" |");
            for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
                auto &e = *s.enemies.Get(h);
                if (std::fabs(g.Y(e.collider) - g.Y(s.collider)) < 6)
                    printf(" E(%.2f %.2f %.2f v%.3f)", g.X(e.collider), g.Y(e.collider), g.Z(e.collider), e.speed);
            }
            puts("");
        }
    }
}
