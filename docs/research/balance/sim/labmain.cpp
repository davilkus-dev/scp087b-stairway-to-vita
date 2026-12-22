// lab enc <assets> <act name|all> <skill> <n> <seed0> [k=v ...]   -> csv lines on stdout, 4 processes
// lab run <assets> <upper|lower|second> <skill> <n> <seed0> <stopfloor> [k=v ...]
#include "lab.h"
#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>
using namespace game;
int main(int c, char **v) {
    std::string mode = v[1];
    int P = 4;
    if (getenv("PROCS"))
        P = atoi(getenv("PROCS"));
    const char *as = v[2];
    std::string what = v[3], skn = v[4];
    int n = atoi(v[5]), s0 = atoi(v[6]);
    const bool rn = mode == "run" || mode == "learn";
    int stop = rn ? atoi(v[7]) : 0;
    for (int i = rn ? 8 : 7; i < c; ++i)
        tune::Set(v[i]);
    int fps = (int)tune::G("everyNth", 1);
    setvbuf(stdout, nullptr, _IOLBF, 1 << 16);
    for (int p = 0; p < P; ++p) {
        if (getenv("PROF") || fork() == 0) {
            host::Core g;
            g.everyNth = fps;
            if (!g.Init(as))
                _exit(1);
            nav::Graph G(g);
            const std::string md = std::string(as) + "/memo";
            nav::LoadMemo((md + "/all.bin").c_str());
            std::vector<std::string> sks;
            {
                size_t b = 0;
                for (;;) {
                    size_t e = skn.find(',', b);
                    sks.push_back(skn.substr(b, e == std::string::npos ? e : e - b));
                    if (e == std::string::npos)
                        break;
                    b = e + 1;
                }
            }
            const int n0 = n;
            for (auto &one : sks) {
                int n = n0;
                {
                    size_t q = one.find(':');
                    if (q != std::string::npos) {
                        n = atoi(one.c_str() + q + 1);
                        one = one.substr(0, q);
                    }
                }
                ai::Skill sk = ai::ByName(one);
                if (mode == "any") { // is there any line of play that survives: up to `stop` tries of the near-perfect
                                     // player per map, different dice and margins
                    int act = -1;
                    for (int a = 1; a < kActCount; ++a)
                        if (what == ActName(a))
                            act = a;
                    int tries = (int)tune::G("tries", 12);
                    int done = 0;
                    for (int seed = s0; done < n && seed < s0 + n * 40; ++seed) {
                        Section sec;
                        int f;
                        if (!lab::Find(act, seed, sec, f))
                            continue;
                        ++done;
                        if ((done % P) != p)
                            continue;
                        int ok = 0, k = 0;
                        for (; k < tries; ++k) {
                            ai::Skill q = sk;
                            const float SF[4] = {0.05f, 0.12f, 0.2f, 0.3f};
                            q.safety = SF[k % 4];
                            q.decide = 0.15f * (k / 4);
                            auto t = lab::Encounter(g, G, act, seed, q, seed * 17 + k);
                            if (t.res == 0) {
                                ok = 1;
                                break;
                            }
                        }
                        printf("%s,any,%d,%d,%d,%d\n", what.c_str(), seed, f, ok, k + 1);
                    }
                } else if (mode == "enc") {
                    int act = -1;
                    for (int a = 1; a < kActCount; ++a)
                        if (what == ActName(a))
                            act = a;
                    int done = 0;
                    for (int seed = s0; done < n && seed < s0 + n * 40; ++seed) {
                        Section sec;
                        int f;
                        if (!lab::Find(act, seed, sec, f))
                            continue;
                        ++done;
                        if ((done % P) != p)
                            continue;
                        auto t = lab::Encounter(g, G, act, seed, sk, seed);
                        printf("%s,%s,%d,%d,%d,%ld,%ld,%ld,%ld,%ld,%.2f,%d,%.0f,%d,%s,%s,%.1f,%.1f\n", what.c_str(),
                               sk.name, t.seed, t.floor, t.res, t.ticks, t.trig, t.warn, t.death, t.threat, t.minD,
                               t.close, t.stam, t.fell, t.what.c_str(), ActName(t.actAt), t.dx, t.dz);
                    }
                } else if (mode == "learn") {
                    Section sec = what == "upper" ? Section::Upper : what == "lower" ? Section::Lower : Section::Second;
                    for (int k = p; k < n; k += P) {
                        auto r = lab::Learn(g, G, sec, s0 + k, s0 + k, stop, (int)tune::G("tries", 30));
                        printf("%s,learner,%d,%d,%d,", what.c_str(), s0 + k, r.done ? 0 : 1, r.tries);
                        for (size_t q = 0; q < r.floors.size(); ++q)
                            printf("%d:%s ", r.floors[q], r.killers[q] ? ActName(r.killers[q]) : "-");
                        puts("");
                    }
                } else {
                    Section sec = what == "upper" ? Section::Upper : what == "lower" ? Section::Lower : Section::Second;
                    for (int k = p; k < n; k += P) {
                        auto r = lab::WholeRun(g, G, sec, s0 + k, sk, s0 + k, stop);
                        printf("%s,%s,%d,%d,%d,%s,%ld,%ld,%d,%ld,%d,%ld,", what.c_str(), sk.name, r.seed, r.res,
                               r.floor, ActName(r.act), r.ticks, r.threat, r.close, r.longestCalm, r.fell, r.ghost);
                        for (auto &m : r.met)
                            printf("%d:%s ", m.first, ActName(m.second));
                        puts("");
                    }
                }
            }
            nav::SaveFresh((md + "/new." + std::to_string(getpid()) + ".bin").c_str());
            fflush(stdout);
            if (getenv("PROF"))
                exit(0);
            _exit(0);
        }
    }
    int st;
    while (wait(&st) > 0) {
    }
}
