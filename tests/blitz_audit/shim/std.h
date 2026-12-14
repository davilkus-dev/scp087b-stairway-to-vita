// Stand-in for reference/blitz3d/blitz3d/std.h so that the unmodified Blitz3D engine sources (geom.h, collision.cpp,
// meshcollider.cpp, entity.cpp, object.cpp, animator.cpp, animation.cpp) compile on a plain host: no DirectX, no
// gxruntime. run_collision_audit.py copies those sources next to this file (reference/ is never edited).
#ifndef BLITZ_AUDIT_STD_H
#define BLITZ_AUDIT_STD_H

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <list>
#include <map>
#include <math.h>
#include <set>
#include <string>
#include <vector>

#ifdef INFINITY
#undef INFINITY // geom.h declares `const float INFINITY=10000000.0f`
#endif

using namespace std;

#define d_new new

struct gxRuntime {};
struct gxChannel {
    bool isPlaying() { return false; }
    void set3d(const float *, const float *) {}
};
struct gxSound {
    gxChannel *play3d(const float *, const float *) { return 0; }
};

#endif
