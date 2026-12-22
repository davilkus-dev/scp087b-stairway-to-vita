// how often each event is in a map (CreateMap of main, 4000 seeds) and how far apart the dangerous ones are
#include "game/act.h"
#include "game/generation.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace game;
int main() {
    static MapPlan p;
    const int N = 4000;
    static int maps[kActCount], cnt[kActCount], lo[kActCount], hi[kActCount];
    std::fill(lo, lo + kActCount, 999);
    const int D[] = {ACT_LIGHTS,        ACT_TRICK1,  ACT_TRICK2,        ACT_RUN,       ACT_RUN_2,      ACT_RUN_3,
                     ACT_RUN_4,         ACT_173,     ACT_WAIT,          ACT_BEHIND,    ACT_TRANSITION, ACT_MENTAL_TRAP,
                     ACT_ATTENTION,     ACT_GORIGHT, ACT_SUDDEN_ATTACK, ACT_MAZE,      ACT_ELEVATOR,   ACT_173_2,
                     ACT_BIGSTAIRSROOM, ACT_TRICK3,  ACT_HALLWAYTRAP,   ACT_ILLUSIONS, ACT_ILLUSIONS_2};
    double up = 0, lw = 0;
    std::vector<int> gap;
    for (int s = 1; s <= N; ++s) {
        core::blitz::Random r;
        r.Seed(s);
        r.Rand(500, 2000);
        CreateMap(r, Section::Upper, p);
        bool h[kActCount] = {};
        int last = 0;
        for (int i = 1; i <= 165; ++i) {
            int a = p.floorActions[i];
            if (!a || !p.floorTimer[i])
                continue;
            ++cnt[a];
            h[a] = true;
            lo[a] = std::min(lo[a], i);
            hi[a] = std::max(hi[a], i);
            bool d = std::find(std::begin(D), std::end(D), a) != std::end(D);
            if (d && i < 127) {
                (i <= 50 ? up : lw) += 1;
                gap.push_back(i - last);
                last = i;
            }
        }
        for (int a = 0; a < kActCount; ++a)
            maps[a] += h[a];
    }
    for (int a = 1; a < kActCount; ++a)
        if (cnt[a])
            printf("%s,%.3f,%.3f,%d,%d\n", ActName(a), (double)maps[a] / N, (double)cnt[a] / N, lo[a], hi[a]);
    std::sort(gap.begin(), gap.end());
    fprintf(stderr,
            "dangerous events: upper %.1f lower %.1f per map; gap between them median %d, 90%% %d, longest %d\n",
            up / N, lw / N, gap[gap.size() / 2], gap[gap.size() * 9 / 10], gap.back());
}
