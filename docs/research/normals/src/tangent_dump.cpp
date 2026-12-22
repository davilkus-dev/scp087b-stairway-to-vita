// stdin: nv nt, positions, uvs, indices (text) -> stdout: tangent bytes as integers. Uses the game's own header.
#include "core/tangent_basis.h"
#include <cstdio>
int main() {
    unsigned nv, nt;
    if (std::scanf("%u %u", &nv, &nt) != 2) return 1;
    std::vector<float> p(3 * nv), uv(2 * nv);
    std::vector<std::uint16_t> ix(3 * nt);
    for (auto &v : p) if (std::scanf("%f", &v) != 1) return 1;
    for (auto &v : uv) if (std::scanf("%f", &v) != 1) return 1;
    for (auto &v : ix) if (std::scanf("%hu", &v) != 1) return 1;
    std::vector<std::uint8_t> out(core::kTangentBytes * nv);
    core::TangentBasis(p.data(), uv.data(), nv, ix.data(), nt, out.data());
    for (auto b : out) std::printf("%d ", b);
}
