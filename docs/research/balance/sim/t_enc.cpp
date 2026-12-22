// t_enc assets act skill nth step [k=v]: one encounter with a sparse trace
#include "lab.h"
#include <cmath>
#include <cstdlib>
using namespace game;
int main(int c, char **v) {
    host::Core g;
    g.Init(v[1]);
    int act = -1;
    for (int a = 1; a < kActCount; ++a)
        if (!strcmp(v[2], ActName(a)))
            act = a;
    auto sk = ai::ByName(v[3]);
    int nth = atoi(v[4]), step = atoi(v[5]);
    long from = 0, to = 100000;
    for (int i = 6; i < c; ++i) {
        if (!strncmp(v[i], "from", 4))
            from = atol(v[i] + 4);
        else if (!strncmp(v[i], "to", 2))
            to = atol(v[i] + 2);
        else
            tune::Set(v[i]);
    }
    nav::Graph G(g);
    int k = 0;
    for (int seed = getenv("SEED") ? atoi(getenv("SEED")) : 1000;; ++seed) {
        Section sec;
        int f;
        if (!lab::Find(act, seed, sec, f))
            continue;
        if (k++ < nth)
            continue;
        g.Start(sec, seed);
        lab::Isolate(g, f);
        auto &s = g.S();
        s.GameStarted = true;
        GameInput idle;
        for (int q = 0; q < 152; ++q)
            g.Tick(idle);
        std::mt19937 r(seed * 7919u + seed);
        s.Stamina = std::uniform_real_distribution<float>(60, 230)(r);
        g.Teleport(f - 1);
        g.Sc().RotateEntity(s.collider, 0, (f - 1) % 2 ? -90 : 90, 0);
        G.Reset();
        ai::Agent a(g, G, sk, seed * 31u + seed);
        a.NewMap();
        for (int q = 0; q < 20; ++q)
            g.Tick(idle);
        g.audio.events.clear();
        printf("seed %d floor %d room %s\n", seed, f, RoomName(s.plan.floors[f - 1].room));
        for (long t = 0; t < 7200 && t < to; ++t) {
            a.trace = getenv("TR") && t >= from;
            g.Tick(a.Think());
            if (t >= from && t % step == 0) {
                printf("%ld fl %d FT %d pos %.2f %.2f %.2f yaw %.0f st %.0f %s warn %ld %s |", t, s.PlayerFloor,
                       s.FloorTimer(f), g.X(s.collider), g.Y(s.collider), g.Z(s.collider), g.Sc().EntityYaw(s.collider),
                       s.Stamina, a.mode.c_str(), a.firstWarn, a.warnWhat.c_str());
                for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
                    auto &e = *s.enemies.Get(h);
                    if (std::fabs(g.Y(e.collider) - g.Y(s.collider)) < 5)
                        printf(" E(%.2f %.2f %.2f v%.3f)", g.X(e.collider), g.Y(e.collider), g.Z(e.collider), e.speed);
                }
                puts("");
            }
            if (s.KillTimer > 0) {
                printf("DEAD %ld floor %d pos %.2f %.2f %.2f\n", t, s.PlayerFloor, g.X(s.collider), g.Y(s.collider),
                       g.Z(s.collider));
                break;
            }
            if (s.PlayerFloor > f + 1) {
                printf("passed %ld\n", t);
                break;
            }
        }
        return 0;
    }
}
