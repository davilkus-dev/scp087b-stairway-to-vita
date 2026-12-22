// how many maps have Map12 two floors above the big stairs (closed way)
#include "lab.h"
#include <cstdlib>
#include <map>
using namespace game;
int main(int c, char **v) {
    for (auto sec : {Section::Upper, Section::Lower}) {
        int n = 4000, b = 0, any = 0;
        std::string ex;
        std::map<int, int> at;
        for (int seed = 1; seed <= n; ++seed) {
            core::blitz::Random r;
            static MapPlan p;
            r.Seed(seed);
            r.Rand(500, 2000);
            CreateMap(r, sec, p);
            for (int f = 3; f <= 126; ++f)
                if (p.floorActions[f] == ACT_BIGSTAIRSROOM && p.floorTimer[f] > 0) {
                    ++any;
                    if (p.floors[f - 3].room == Room::Map12) {
                        ++b;
                        ++at[f];
                        if (at.size() + ex.size() < 120)
                            ex += " " + std::to_string(seed) + ":" + std::to_string(f);
                    }
                }
        }
        printf("%s: big stairs in %d of %d maps, sealed by map12 two floors above: %d (%.1f%%) e.g.%s\n",
               sec == Section::Upper ? "upper" : "lower", any, n, b, 100.0 * b / n, ex.c_str());
    }
}
