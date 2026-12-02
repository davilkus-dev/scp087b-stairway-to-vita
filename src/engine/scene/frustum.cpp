#include "engine/scene/frustum.h"

namespace scene {

using core::b3d::Plane;
using core::b3d::Transform;
using core::b3d::Vec3;

Frustum::Frustum(float nr, float fr, float w, float h) {
    verts_[kVertTlNear] = Vec3(w * -.5f, h * +.5f, nr);
    verts_[kVertTrNear] = Vec3(w * +.5f, h * +.5f, nr);
    verts_[kVertBrNear] = Vec3(w * +.5f, h * -.5f, nr);
    verts_[kVertBlNear] = Vec3(w * -.5f, h * -.5f, nr);
    float t = fr / nr;
    verts_[kVertTlFar] = verts_[kVertTlNear] * t;
    verts_[kVertTrFar] = verts_[kVertTrNear] * t;
    verts_[kVertBrFar] = verts_[kVertBrNear] * t;
    verts_[kVertBlFar] = verts_[kVertBlNear] * t;
    verts_[kVertEye] = Vec3();
    MakePlanes();
}

Frustum::Frustum(const Frustum &f, const Transform &t) {
    for (int k = 0; k < 9; ++k) {
        verts_[k] = t * f.verts_[k];
    }
    MakePlanes();
}

bool Frustum::cull(const Vec3 *v, int cnt) const {
    for (int n = 0; n < 6; ++n) {
        int k;
        for (k = 0; k < cnt && planes_[n].distance(v[k]) < 0; ++k) {
        }
        if (k == cnt) {
            return false;
        }
    }
    return true;
}

bool Frustum::cull(const Box &b) const {
    Vec3 v[8];
    for (int k = 0; k < 8; ++k) {
        v[k] = b.corner(k);
    }
    return cull(v, 8);
}

void Frustum::MakePlanes() {
    planes_[kPlaneTop] = Plane(verts_[kVertEye], verts_[kVertTrFar], verts_[kVertTlFar]);
    planes_[kPlaneLeft] = Plane(verts_[kVertEye], verts_[kVertTlFar], verts_[kVertBlFar]);
    planes_[kPlaneBottom] = Plane(verts_[kVertEye], verts_[kVertBlFar], verts_[kVertBrFar]);
    planes_[kPlaneRight] = Plane(verts_[kVertEye], verts_[kVertBrFar], verts_[kVertTrFar]);
    planes_[kPlaneNear] = Plane(verts_[kVertTrNear], verts_[kVertTlNear], verts_[kVertBlNear]);
    planes_[kPlaneFar] = Plane(verts_[kVertTlFar], verts_[kVertTrFar], verts_[kVertBrFar]);
    if (planes_[kPlaneNear].distance(verts_[kVertEye]) > 0) {
        for (int k = 0; k < 6; ++k) {
            planes_[k] = -planes_[k];
        }
    }
}

} // namespace scene
