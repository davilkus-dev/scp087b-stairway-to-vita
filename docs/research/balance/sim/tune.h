#pragma once
// What the simulator can be told on its command line (k=v). The balance numbers are the game's own table
// (src/game/balance.h): the classic column, or the rebalanced one with rebalanced=1, and any field by its name on top,
// e.g. rebalanced=1 runSpeed=0.030. The other keys steer the simulator itself (tries, neigh, go, everyNth, orig...).
#include "game/balance.h"

#include <cmath>
#include <map>
#include <string>
namespace tune {
extern std::map<std::string, double> V;
inline double G(const char *k, double d) {
    if (V.empty())
        return d;
    auto it = V.find(k);
    return it == V.end() ? d : it->second;
}
game::Balance Column(); // the numbers of this trial
void Set(const std::string &kv);
inline bool Or(const char *k) {
    return !V.empty() && G(k, G("orig", 0)) != 0;
}
inline float OX(float x) {
    return Or("origX") ? std::nearbyint(x) : x;
} // OB-015: StartX / EndX as the original's Ints (8 and 0)
inline float LP(float x) {
    return Or("origL") ? std::nearbyint(x) : x;
} // OB-017: the last seen place as Ints
} // namespace tune
