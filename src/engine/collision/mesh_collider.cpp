#include "engine/collision/mesh_collider.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace collision {

using core::b3d::Box;
using core::b3d::Line;
using core::b3d::Matrix;
using core::b3d::Transform;
using core::b3d::Vec3;

bool MeshCollider::Build(const SurfaceSource *surfaces, unsigned surfaceCount) {
    verts_.clear();
    tris_.clear();
    nodes_.clear();
    leafTris_.clear();
    vertexBox_.clear();

    std::uint64_t totalVerts = 0, totalTris = 0;
    for (unsigned s = 0; s < surfaceCount; ++s) {
        totalVerts += surfaces[s].vertexCount;
        totalTris += surfaces[s].triangleCount;
    }
    if (totalVerts > 0x7fffffffu || totalTris > 0x7fffffffu) {
        return false;
    }
    verts_.reserve(static_cast<std::size_t>(totalVerts));
    tris_.reserve(static_cast<std::size_t>(totalTris));

    // meshmodel.cpp:138-155: per surface the triangles first (with the vertex offset of the surfaces before it), then
    // its vertices.
    for (unsigned s = 0; s < surfaceCount; ++s) {
        const SurfaceSource &src = surfaces[s];
        const std::int32_t offset = static_cast<std::int32_t>(verts_.size());
        for (std::uint32_t j = 0; j < src.triangleCount; ++j) {
            Tri q;
            for (int k = 0; k < 3; ++k) {
                const std::uint32_t v = src.indices[j * 3 + k];
                if (v >= src.vertexCount) {
                    verts_.clear();
                    tris_.clear();
                    vertexBox_.clear();
                    return false;
                }
                q.v[k] = static_cast<std::int32_t>(v) + offset;
            }
            q.surface = static_cast<std::int32_t>(s);
            q.index = j;
            tris_.push_back(q);
        }
        for (std::uint32_t j = 0; j < src.vertexCount; ++j) {
            const Vec3 p(src.positions[j * 3], src.positions[j * 3 + 1], src.positions[j * 3 + 2]);
            verts_.push_back(p);
            vertexBox_.update(p); // MeshModel::getBox
        }
    }

    // The rejection of Collide is exact only for a triangle whose plane is not rounding noise: twice its area at least
    // 5% of the square of its longest edge (about 20:1 at the most). The others are always handed to
    // Collision::TriangleCollide when their box overlaps the sweep box, as in the reference.
    for (Tri &t : tris_) {
        const Vec3 &v0 = verts_[static_cast<std::size_t>(t.v[0])];
        const Vec3 &v1 = verts_[static_cast<std::size_t>(t.v[1])];
        const Vec3 &v2 = verts_[static_cast<std::size_t>(t.v[2])];
        const Vec3 e0 = v1 - v0, e1 = v2 - v1, e2 = v0 - v2;
        const float longest2 = std::fmax(e0.dot(e0), std::fmax(e1.dot(e1), e2.dot(e2)));
        const float cross2 = e0.cross(v2 - v0).dot(e0.cross(v2 - v0)); // |2 * area|^2
        t.robust = cross2 >= 0.05f * 0.05f * longest2 * longest2;      // NaN and zero area: false
    }

    // meshcollider.cpp:37-52: the centre of each triangle, then the tree over all triangles in order.
    std::vector<Vec3> centres;
    std::vector<std::int32_t> ts;
    centres.reserve(tris_.size());
    ts.reserve(tris_.size());
    for (std::size_t k = 0; k < tris_.size(); ++k) {
        const Vec3 &v0 = verts_[static_cast<std::size_t>(tris_[k].v[0])];
        const Vec3 &v1 = verts_[static_cast<std::size_t>(tris_[k].v[1])];
        const Vec3 &v2 = verts_[static_cast<std::size_t>(tris_[k].v[2])];
        centres.push_back((v0 + v1 + v2) / 3);
        ts.push_back(static_cast<std::int32_t>(k));
    }
    CreateNode(ts, centres);
    return true;
}

// meshcollider.cpp:125-133
Box MeshCollider::NodeBox(const std::vector<std::int32_t> &tris) const {
    Box box;
    for (std::size_t k = 0; k < tris.size(); ++k) {
        const Tri &t = tris_[static_cast<std::size_t>(tris[k])];
        for (int j = 0; j < 3; ++j) {
            box.update(verts_[static_cast<std::size_t>(t.v[j])]);
        }
    }
    return box;
}

// meshcollider.cpp:135-182 (createLeaf and createNode). Nodes are stored in the order they are created, so the root is
// node 0; a node's box is made before its children, as in the original.
std::int32_t MeshCollider::CreateNode(const std::vector<std::int32_t> &tris, const std::vector<Vec3> &centres) {
    const std::int32_t self = static_cast<std::int32_t>(nodes_.size());
    nodes_.emplace_back();
    nodes_[static_cast<std::size_t>(self)].box = NodeBox(tris);

    if (tris.size() <= static_cast<std::size_t>(kMaxLeafTriangles)) {
        Node &leaf = nodes_[static_cast<std::size_t>(self)];
        leaf.first = static_cast<std::uint32_t>(leafTris_.size());
        leaf.count = static_cast<std::uint32_t>(tris.size());
        leafTris_.insert(leafTris_.end(), tris.begin(), tris.end());
        bool robust = true;
        for (std::int32_t k : tris) {
            robust = robust && tris_[static_cast<std::size_t>(k)].robust;
        }
        nodes_[static_cast<std::size_t>(self)].robust = robust;
        return self;
    }

    // find longest axis (`max==height` wins over width, `max==depth` over height only when height is not the max)
    const Box box = nodes_[static_cast<std::size_t>(self)].box;
    float max = box.width();
    if (box.height() > max) {
        max = box.height();
    }
    if (box.depth() > max) {
        max = box.depth();
    }
    int axis = 0;
    if (max == box.height()) {
        axis = 1;
    } else if (max == box.depth()) {
        axis = 2;
    }

    // sort by axis: std::multimap<float,int> keeps equal keys in insertion order, which a stable sort reproduces.
    std::vector<std::pair<float, std::int32_t>> axisMap;
    axisMap.reserve(tris.size());
    for (std::size_t k = 0; k < tris.size(); ++k) {
        axisMap.emplace_back(centres[static_cast<std::size_t>(tris[k])][axis], tris[k]);
    }
    std::stable_sort(axisMap.begin(), axisMap.end(),
                     [](const std::pair<float, std::int32_t> &a, const std::pair<float, std::int32_t> &b) {
                         return a.first < b.first;
                     });

    // left node: the first half, then the right node: the rest
    std::vector<std::int32_t> newTris;
    newTris.reserve(axisMap.size());
    std::size_t it = 0;
    for (std::size_t k = axisMap.size() / 2; k--; ++it) {
        newTris.push_back(axisMap[it].second);
    }
    const std::int32_t left = CreateNode(newTris, centres);
    newTris.clear();
    for (; it != axisMap.size(); ++it) {
        newTris.push_back(axisMap[it].second);
    }
    const std::int32_t right = CreateNode(newTris, centres);
    nodes_[static_cast<std::size_t>(self)].left = left;
    nodes_[static_cast<std::size_t>(self)].right = right;
    nodes_[static_cast<std::size_t>(self)].robust =
        nodes_[static_cast<std::size_t>(left)].robust && nodes_[static_cast<std::size_t>(right)].robust;
    return self;
}

namespace {

constexpr float kPruneMargin = 0.01f; // 1 cm on top of the radius: far above the rounding of the float arithmetic

// Does the ray `o + d * t`, t <= 1, touch `box` grown by `margin` on every side? The slab method. A direction component
// that is exactly 0 is a slab the ray stays in or out of; NaN anywhere answers "no", as the box overlap test of the
// caller does for the same values.
bool RayTouchesBox(const Vec3 &o, const Vec3 &d, const Box &box, float margin) {
    float tmin = -3.0e38f, tmax = 3.0e38f;
    for (int k = 0; k < 3; ++k) {
        const float lo = box.a[k] - margin, hi = box.b[k] + margin;
        if (d[k] == 0.0f) {
            if (!(o[k] >= lo && o[k] <= hi)) {
                return false;
            }
        } else {
            const float inv = 1.0f / d[k];
            float t1 = (lo - o[k]) * inv, t2 = (hi - o[k]) * inv;
            if (t1 > t2) {
                std::swap(t1, t2);
            }
            if (t1 > tmin) {
                tmin = t1;
            }
            if (t2 < tmax) {
                tmax = t2;
            }
            if (!(tmin <= tmax)) {
                return false;
            }
        }
    }
    return tmin <= 1.0f;
}

} // namespace

// meshcollider.cpp:66-77
template <bool kPrune>
bool MeshCollider::CollideImpl(const Line &line, float radius, const Transform &tform, Collision &curr,
                               QueryStats &stats) const {
    if (nodes_.empty()) {
        return false;
    }
    // create local box
    Box box(line);
    box.expand(radius);
    const Transform inv = tform.inverse();
    const Box localBox = inv * box; // -t * box
    LocalRay ray;
    if (kPrune) {
        // The sweep in the mesh's space. The world ball of radius R is inside the ball of radius R * ||M|| there (M =
        // the linear part of the inverse); ||M|| <= sqrt(largest column sum * largest row sum) of the absolute values.
        const Matrix &m = inv.m;
        const float col = std::fmax(std::fabs(m.i.x) + std::fabs(m.i.y) + std::fabs(m.i.z),
                                    std::fmax(std::fabs(m.j.x) + std::fabs(m.j.y) + std::fabs(m.j.z),
                                              std::fabs(m.k.x) + std::fabs(m.k.y) + std::fabs(m.k.z)));
        const float row = std::fmax(std::fabs(m.i.x) + std::fabs(m.j.x) + std::fabs(m.k.x),
                                    std::fmax(std::fabs(m.i.y) + std::fabs(m.j.y) + std::fabs(m.k.y),
                                              std::fabs(m.i.z) + std::fabs(m.j.z) + std::fabs(m.k.z)));
        const float norm = std::sqrt(col * row);
        ray.o = inv * line.o;
        ray.d = inv.m * line.d;
        ray.margin = (radius + kPruneMargin) * norm * 1.001f;
        ray.valid = std::isfinite(norm) && std::isfinite(ray.margin) && std::isfinite(ray.o.x) &&
                    std::isfinite(ray.o.y) && std::isfinite(ray.o.z) && std::isfinite(ray.d.x) &&
                    std::isfinite(ray.d.y) && std::isfinite(ray.d.z);
    }
    return CollideNode<kPrune>(localBox, line, radius, tform, ray, curr, stats, 0);
}

bool MeshCollider::Collide(const Line &line, float radius, const Transform &tform, Collision &curr,
                           QueryStats &stats) const {
    return CollideImpl<true>(line, radius, tform, curr, stats);
}

bool MeshCollider::CollideReference(const Line &line, float radius, const Transform &tform, Collision &curr,
                                    QueryStats &stats) const {
    return CollideImpl<false>(line, radius, tform, curr, stats);
}

// meshcollider.cpp:79-122
template <bool kPrune>
bool MeshCollider::CollideNode(const Box &lineBox, const Line &line, float radius, const Transform &tform,
                               const LocalRay &ray, Collision &curr, QueryStats &stats, std::int32_t nodeIndex) const {
    const Node &node = nodes_[static_cast<std::size_t>(nodeIndex)];
    if (!lineBox.overlaps(node.box)) {
        return false;
    }
    if (kPrune && ray.valid && node.robust && !RayTouchesBox(ray.o, ray.d, node.box, ray.margin)) {
        ++stats.nodesPruned; // no triangle of this subtree can be hit: every one lies inside the node's box
        return false;
    }

    bool hit = false;
    if (!node.count) {
        if (node.left >= 0) {
            hit |= CollideNode<kPrune>(lineBox, line, radius, tform, ray, curr, stats,
                                       node.left); // `|=`: both sides always run
        }
        if (node.right >= 0) {
            hit |= CollideNode<kPrune>(lineBox, line, radius, tform, ray, curr, stats, node.right);
        }
        return hit;
    }

    stats.leafTriangles += node.count;

    for (std::uint32_t k = 0; k < node.count; ++k) {
        const Tri &tri = tris_[static_cast<std::size_t>(leafTris_[node.first + k])];
        const Vec3 &t0 = verts_[static_cast<std::size_t>(tri.v[0])];
        const Vec3 &t1 = verts_[static_cast<std::size_t>(tri.v[1])];
        const Vec3 &t2 = verts_[static_cast<std::size_t>(tri.v[2])];

        // tri box
        Box triBox(t0);
        triBox.update(t1);
        triBox.update(t2);
        if (!triBox.overlaps(lineBox)) {
            continue;
        }
        if (kPrune && ray.valid && tri.robust && !RayTouchesBox(ray.o, ray.d, triBox, ray.margin)) {
            ++stats.trianglesPruned;
            continue;
        }

        ++stats.trianglesTested;
        if (!curr.TriangleCollide(line, radius, tform * t0, tform * t1, tform * t2)) {
            continue;
        }

        curr.surface = tri.surface;
        curr.index = tri.index;

        hit = true;
    }
    return hit;
}

std::uint32_t MeshCollider::Bytes() const {
    return static_cast<std::uint32_t>(verts_.size() * sizeof(Vec3) + tris_.size() * sizeof(Tri) +
                                      nodes_.size() * sizeof(Node) + leafTris_.size() * sizeof(std::int32_t));
}

} // namespace collision
