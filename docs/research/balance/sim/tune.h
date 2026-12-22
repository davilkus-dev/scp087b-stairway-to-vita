#pragma once
// The balance numbers the overlay of the event headers reads (sim/overlay). Defaults = the game as it is in main.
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
inline float F(const char *k, float d) {
    return (float)G(k, d);
}
inline int I(const char *k, int d) {
    return (int)G(k, d);
}
void Set(const std::string &kv);
extern int hold;
extern int cnt, cnt2;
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
