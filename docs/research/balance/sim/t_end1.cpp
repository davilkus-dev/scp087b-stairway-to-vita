// t_end1 assets player n seed [trace] [k=v]: the endings by script (TWO=1: ending 2; RULE=0|1|2 and CONE=degrees change
// what the player knows and how careful it looks).
#include "ending.h"
#include <cstdlib>
int main(int c, char **v) {
    host::Core g;
    g.Init(v[1]);
    std::string sk = v[2];
    int n = atoi(v[3]), s0 = atoi(v[4]);
    bool two = getenv("TWO");
    bool tr = c > 5 && !strcmp(v[5], "trace");
    for (int i = 5; i < c; ++i)
        if (strchr(v[i], '='))
            tune::Set(v[i]);
    auto k = sk == "perfect" ? ai::EndPerfect() : sk == "expert" ? ai::EndExpert() : ai::EndAverage();
    if (getenv("RULE"))
        k.rule = atoi(getenv("RULE"));
    if (getenv("CONE"))
        k.cone = atof(getenv("CONE"));
    int w = 0;
    for (int i = 0; i < n; ++i) {
        auto r = two ? ai::PlayEnding2(g, s0 + i, k, s0 + i, tr) : ai::PlayEnding1(g, s0 + i, k, s0 + i, tr);
        w += r.won;
        printf("%s seed %d won %d dead %d killer %d ft %d ticks %ld trig %ld@%d %s pos %.1f %.1f minMental %.2f out "
               "%.0f phases",
               k.name, s0 + i, r.won, r.dead, r.killer, r.ft, r.ticks, r.trigTick, r.trigFt, r.why.c_str(), r.x, r.z,
               r.minMental, r.outMax);
        for (int p = 0; p < 11; ++p)
            printf(" %ld", r.t[p]);
        puts("");
    }
    printf("%s won %d/%d\n", k.name, w, n);
}
