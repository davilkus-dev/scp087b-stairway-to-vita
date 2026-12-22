// t_conn assets seed0 n : is there a way down through every floor (rooms only, no doors, no monsters)?
#include "lab.h"
#include <cmath>
#include <cstdlib>
#include <queue>
#include <sys/wait.h>
#include <unistd.h>
using namespace game;
int main(int c, char **v) {
    int s0 = atoi(v[2]), n = atoi(v[3]);
    setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    for (int p = 0; p < 4; ++p)
        if (fork() == 0) {
            host::Core g;
            g.Init(v[1]);
            nav::Graph G(g);
            const std::string md = std::string(v[1]) + "/memo";
            nav::LoadMemo((md + "/all.bin").c_str());
            for (int seed = s0 + p; seed < s0 + n; seed += 4) {
                g.Start(Section::Upper, seed);
                G.Reset();
                auto &s = g.S();
                int bad = 0;
                for (int f = 1; f <= 165; ++f) {
                    if ((f >= 91 && f <= 129) || (f >= 135 && f <= 143) || f >= 163)
                        continue;
                    const bool ev = f % 2 == 0;
                    const float x = ev ? 7.2f : 0.78f, z = ev ? -6.55f : -0.3f, y = -2.f * f + 0.724f;
                    const float X = ev ? 0.78f : 7.2f, Z = ev ? -0.3f : -6.55f, Y = y - 2;
                    int st = G.NodeAt(x, y, z);
                    std::priority_queue<std::pair<float, int>> q;
                    std::set<int> seen;
                    seen.insert(st);
                    q.push({0, st});
                    bool ok = false;
                    int k = 0;
                    float lx = 0, lz = 0, ly = 0, bd = 99;
                    while (!q.empty() && k < 14000) {
                        int i = q.top().second;
                        q.pop();
                        ++k;
                        G.Expand(i);
                        const float d = std::hypot(G.X(i) - X, G.Z(i) - Z);
                        if (std::fabs(G.N(i).y - Y) < 0.35f && d < 0.4f) {
                            ok = true;
                            break;
                        }
                        for (int e = 0; e < 8; ++e) {
                            int j = G.N(i).e[e].to;
                            if (j < 0 || G.N(i).e[e].drop > 1.3f || G.N(j).y > y + 2.2f || G.N(j).y < Y - 1 ||
                                seen.count(j))
                                continue;
                            seen.insert(j);
                            q.push({-(std::hypot(G.X(j) - X, G.Z(j) - Z) + 3 * std::fabs(G.N(j).y - Y)), j});
                        }
                    }
                    if (!ok) {
                        ++bad;
                        for (int i : seen) {
                            const float d = std::hypot(G.X(i) - X, G.Z(i) - Z) + std::fabs(G.N(i).y - Y);
                            if (d < bd) {
                                bd = d;
                                lx = G.X(i);
                                ly = G.N(i).y;
                                lz = G.Z(i);
                            }
                        }
                        printf("BAD seed %d floor %d->%d rooms -3..+2: ", seed, f, f + 1);
                        for (int q2 = f - 2; q2 <= f + 3; ++q2)
                            printf("%s ", q2 >= 1 ? RoomName(s.plan.floors[q2 - 1].room) + 4 : "-");
                        printf("| act %s %s cells %d closest (%.2f %.2f %.2f)\n", ActName(s.FloorActions(f)),
                               ActName(s.FloorActions(f + 1)), k, lx, ly, lz);
                    }
                }
                printf("SEED %d bad %d\n", seed, bad);
            }
            nav::SaveFresh((md + "/new." + std::to_string(getpid()) + ".bin").c_str());
            _exit(0);
        }
    int st;
    while (wait(&st) > 0) {
    }
}
