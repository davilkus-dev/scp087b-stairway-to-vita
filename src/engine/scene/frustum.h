#pragma once

// View frustum with six planes, ported from reference/blitz3d/blitz3d/frustum.h/.cpp (M3 step 3.3).
// Plain C++ (no GL). The vertex order and plane construction are those of frustum.cpp:5-54, so a
// conservative cull gives the same answer as Blitz3D.

#include "core/b3d_geom.h"

namespace scene {

struct Box {
    core::b3d::Vec3 a, b;
    // geom.h:361-363: corner n has x from b if bit 0 is set, y from b if bit 1, z from b if bit 2.
    core::b3d::Vec3 corner(int n) const {
        return core::b3d::Vec3(((n & 1) ? b : a).x, ((n & 2) ? b : a).y, ((n & 4) ? b : a).z);
    }
    bool empty() const { return b.x < a.x || b.y < a.y || b.z < a.z; } // geom.h:355-357
};

class Frustum {
  public:
    Frustum() = default;
    // Camera-space frustum of a perspective camera: near plane `nr`, far plane `fr`, near-plane size w x h
    // (frustum.cpp:8-20).
    Frustum(float nr, float fr, float w, float h);
    // The same frustum moved by `t` (frustum.cpp:22-27).
    Frustum(const Frustum &f, const core::b3d::Transform &t);

    // False if all `cnt` points are outside one plane (frustum.cpp:29-36). Conservative: true does not mean
    // visible.
    bool cull(const core::b3d::Vec3 *v, int cnt) const;
    bool cull(const Box &b) const; // frustum.cpp:38-42

    // The eight corners (near plane first, then the far plane: top-left, top-right, bottom-right, bottom-left each),
    // in the space the frustum was built in. M3 step 3.4 uses them for the vertical reach of a camera (view_cull.h).
    static constexpr int kCornerCount = 8;
    const core::b3d::Vec3 &Corner(int n) const { return verts_[n]; }

  private:
    enum {
        kVertTlNear,
        kVertTrNear,
        kVertBrNear,
        kVertBlNear,
        kVertTlFar,
        kVertTrFar,
        kVertBrFar,
        kVertBlFar,
        kVertEye
    };
    enum { kPlaneTop, kPlaneLeft, kPlaneBottom, kPlaneRight, kPlaneNear, kPlaneFar }; // frustum.h:13-15
    void MakePlanes();
    core::b3d::Vec3 verts_[9];
    core::b3d::Plane planes_[6];
};

} // namespace scene
