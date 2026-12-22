// See tune.h.
#include "tune.h"
#include <cstdlib>
namespace tune {
std::map<std::string, double> V;
game::Balance Column() {
    game::Balance b = game::BalanceFor(G("rebalanced", 0) == 0);
#define SIM_OVERRIDE(type, name, classic, rebalanced) b.name = static_cast<type>(G(#name, b.name));
    GAME_BALANCE_TABLE(SIM_OVERRIDE)
#undef SIM_OVERRIDE
    return b;
}
void Set(const std::string &kv) {
    auto p = kv.find('=');
    if (p != std::string::npos)
        V[kv.substr(0, p)] = std::atof(kv.c_str() + p + 1);
}
} // namespace tune
