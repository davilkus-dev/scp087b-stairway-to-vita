// how far from the player LIGHTS / RUN put the monster, for somebody who walks on or runs on
#include "lab.h"
#include <cmath>
#include <cstdlib>
using namespace game;
int main(int c, char **v) {
    host::Core g;
    g.Init(v[1]);
    for (const char *an : {"LIGHTS", "RUN"})
        for (int run = 0; run < 2; ++run)
            for (int par = 0; par < 2; ++par) {
                int act = -1;
                for (int a = 1; a < kActCount; ++a)
                    if (!strcmp(an, ActName(a)))
                        act = a;
                int n = 0;
                float sum = 0, mn = 99;
                for (int seed = 10000; n < 4 && seed < 10400; ++seed) {
                    Section sec;
                    int f;
                    if (!lab::Find(act, seed, sec, f) || f % 2 != par)
                        continue;
                    g.Start(sec, seed);
                    lab::Isolate(g, f);
                    auto &s = g.S();
                    s.GameStarted = true;
                    GameInput idle, in;
                    for (int k = 0; k < 152; ++k)
                        g.Tick(idle);
                    s.Stamina = 230;
                    g.Teleport(f);
                    auto cl = s.collider;
                    const float tx = par ? 7.5f : 0.5f, z = par ? -0.4f : -6.6f;
                    g.Sc().PositionEntity(cl, par ? 0.8f : 7.2f, -2.f * f + 0.73f, z);
                    g.Sc().ResetEntity(cl);
                    in.forward = true;
                    in.sprint = run;
                    bool got = false;
                    for (int k = 0; k < 900 && !got; ++k) {
                        if (std::fabs(tx - g.X(cl)) < 0.15f)
                            in.forward = false;
                        g.Sc().RotateEntity(cl, 0, tx > g.X(cl) ? -90 : 90, 0);
                        g.Tick(in);
                        for (int h = s.enemies.First(); h >= 0; h = s.enemies.Next(h)) {
                            auto &e = *s.enemies.Get(h);
                            float d = std::hypot(g.X(e.collider) - g.X(cl), g.Z(e.collider) - g.Z(cl));
                            sum += d;
                            mn = std::min(mn, d);
                            ++n;
                            got = true;
                            break;
                        }
                    }
                }
                printf("%s, %s, %s floors: appears %.2f units away (nearest %.2f, %d maps)\n", an,
                       run ? "running" : "walking", par ? "odd" : "even", n ? sum / n : 0, mn, n);
            }
}
