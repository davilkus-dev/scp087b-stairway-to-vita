#pragma once

// The small helpers of game.bb that are plain maths (plan 6, SOURCE_MAP "core/blitz_math"): min#, max#, even, and the
// arithmetic of Distance2#. Header only, plain C++17, 32-bit floats, no allocation. M5 step 5.1.

#include <cmath>

namespace core::blitz {

// game.bb:1870-1872 Function min#(n1#, n2#): If n1 < n2 Then Return n1 Else Return n2. (Equal values return n2; for the
// floats of the game that is the same value. A NaN returns n2.)
inline float Min(float n1, float n2) {
    return n1 < n2 ? n1 : n2;
}

// game.bb:1874-1876 Function max#(n1#, n2#): If n1 > n2 Then Return n1 Else Return n2.
inline float Max(float n1, float n2) {
    return n1 > n2 ? n1 : n2;
}

// game.bb:1878-1880 Function even(n): If n Mod 2 = 0 Then Return n Else Return n+1. Mod keeps the dividend's sign, as
// C++.
inline int Even(int n) {
    return n % 2 == 0 ? n : n + 1;
}

// game.bb:5341-5346 Function Distance2#(x1#, y1#, z1#): the distance from the point to the player's collider, which the
// caller passes as (cx, cy, cz) = (EntityX(collider), EntityY(collider), EntityZ(collider)). Sqr is the float square
// root (bbruntime/bbmath.cpp), every operation rounded to 32 bits.
inline float Distance2(float x1, float y1, float z1, float cx, float cy, float cz) {
    const float vxcomp = std::fabs(x1 - cx);
    const float vycomp = std::fabs(y1 - cy);
    const float vzcomp = std::fabs(z1 - cz);
    const float sum = vxcomp * vxcomp + vycomp * vycomp + vzcomp * vzcomp;
    return std::sqrt(sum);
}

} // namespace core::blitz
