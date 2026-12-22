// See tune.h.
#include "tune.h"
#include <cstdlib>
namespace tune {
std::map<std::string, double> V;
int hold = 0;
int cnt = 0, cnt2 = 0;
void Set(const std::string &kv) {
    auto p = kv.find('=');
    if (p != std::string::npos)
        V[kv.substr(0, p)] = std::atof(kv.c_str() + p + 1);
}
} // namespace tune
