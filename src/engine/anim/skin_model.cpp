#include "engine/anim/skin_model.h"

#include "engine/assets/bytes.h"

#include <cmath>

namespace anim {

using core::b3d::Matrix;
using core::b3d::Quat;
using core::b3d::Transform;
using core::b3d::Vec3;

Transform LocalTransform(const Vec3 &position, const Vec3 &scale, const Quat &rotation) {
    Transform t;
    t.m = Matrix(rotation);
    t.m.i *= scale.x;
    t.m.j *= scale.y;
    t.m.k *= scale.z;
    t.v = position;
    return t;
}

void NodeWorldTransforms(const assets::MeshView &view, std::vector<Transform> &out) {
    out.assign(view.nodeCount, Transform());
    for (unsigned n = 1; n < view.nodeCount; ++n) {
        const assets::MeshNodeRecord r = view.Node(n);
        const Quat rotation = Quat(r.rotation[0], Vec3(r.rotation[1], r.rotation[2], r.rotation[3])).normalized();
        const Transform local = LocalTransform(Vec3(r.position[0], r.position[1], r.position[2]),
                                               Vec3(r.scale[0], r.scale[1], r.scale[2]), rotation);
        out[n] = out[static_cast<std::size_t>(r.parent)] * local; // a parent always has a smaller index (ParseMesh)
    }
}

bool SkinModel::Build(const assets::MeshView &view, const char *&error) {
    *this = SkinModel();
    error = nullptr;
    if (view.skin.offset == 0 || view.loadKind != 1) {
        error = "the entry has no skin section";
        return false;
    }
    if (view.skin.objectCount == 0 || view.skin.objectCount > kMaxSkinObjects) {
        error = "more animator objects than the skinned shader holds";
        return false;
    }
    if (view.nodeCount > kMaxSkinNodes) {
        error = "more nodes than the pose evaluator holds";
        return false;
    }
    if (view.skin.frameCount == 0) {
        error = "the animation has no frames";
        return false;
    }

    nodes_.resize(view.nodeCount);
    for (unsigned n = 0; n < view.nodeCount; ++n) {
        const assets::MeshNodeRecord r = view.Node(n);
        SkinNode &node = nodes_[n];
        node.parent = r.parent;
        node.position = Vec3(r.position[0], r.position[1], r.position[2]);
        node.scale = Vec3(r.scale[0], r.scale[1], r.scale[2]);
        // loader_b3d.cpp:290-293: setLocalRotation normalises the quaternion of the file.
        node.rotation = Quat(r.rotation[0], Vec3(r.rotation[1], r.rotation[2], r.rotation[3])).normalized();
        node.local = LocalTransform(node.position, node.scale, node.rotation);
    }

    frameCount_ = view.skin.frameCount;
    const std::uint8_t *base = view.data + view.skin.offset;
    const std::uint8_t *records = base + assets::kMeshSkinHeaderBytes;
    const std::uint8_t *positions =
        records + static_cast<std::size_t>(view.skin.objectCount) * assets::kMeshSkinObjectBytes;
    const std::uint8_t *scales = positions + static_cast<std::size_t>(view.skin.positionKeys) * 16;
    const std::uint8_t *rotations = scales + static_cast<std::size_t>(view.skin.scaleKeys) * 16;

    objects_.resize(view.skin.objectCount);
    for (unsigned k = 0; k < view.skin.objectCount; ++k) {
        const std::uint8_t *r = records + static_cast<std::size_t>(k) * assets::kMeshSkinObjectBytes;
        SkinObject &o = objects_[k];
        o.node = assets::ReadU16(r);
        if (o.node >= view.nodeCount || (k == 0 && o.node != 0)) {
            error = "an animator object names a node that does not exist";
            return false;
        }
        // The inverse bind transform: i, j, k, v (geom.h:262-263 layout, docs/ASSETS.md).
        float f[12];
        for (unsigned c = 0; c < 12; ++c) {
            f[c] = assets::ReadF32(r + 4 + 4 * c);
        }
        o.inverseBind.m = Matrix(Vec3(f[0], f[1], f[2]), Vec3(f[3], f[4], f[5]), Vec3(f[6], f[7], f[8]));
        o.inverseBind.v = Vec3(f[9], f[10], f[11]);
        o.firstPosition = assets::ReadU32(r + 52);
        o.positionCount = assets::ReadU32(r + 56);
        o.firstScale = assets::ReadU32(r + 60);
        o.scaleCount = assets::ReadU32(r + 64);
        o.firstRotation = assets::ReadU32(r + 68);
        o.rotationCount = assets::ReadU32(r + 72);
        if (static_cast<std::uint64_t>(o.firstPosition) + o.positionCount > view.skin.positionKeys ||
            static_cast<std::uint64_t>(o.firstScale) + o.scaleCount > view.skin.scaleKeys ||
            static_cast<std::uint64_t>(o.firstRotation) + o.rotationCount > view.skin.rotationKeys) {
            error = "a key track runs past the key array";
            return false;
        }
        if (k == 0 && (o.positionCount | o.scaleCount | o.rotationCount) != 0) {
            // The entity's own transform replaces the root's (PositionEntity, ScaleEntity, RotateEntity); keys on it
            // would need the world matrix of Blitz's root, which this engine does not build. The shipped model has
            // none.
            error = "the mesh object has animation keys";
            return false;
        }
    }

    ReadVertexBoxes(view);

    positionKeys_.resize(view.skin.positionKeys);
    for (std::size_t n = 0; n < positionKeys_.size(); ++n) {
        const std::uint8_t *p = positions + n * 16;
        positionKeys_[n].frame = static_cast<std::int32_t>(assets::ReadU32(p));
        positionKeys_[n].value = Vec3(assets::ReadF32(p + 4), assets::ReadF32(p + 8), assets::ReadF32(p + 12));
    }
    scaleKeys_.resize(view.skin.scaleKeys);
    for (std::size_t n = 0; n < scaleKeys_.size(); ++n) {
        const std::uint8_t *p = scales + n * 16;
        scaleKeys_[n].frame = static_cast<std::int32_t>(assets::ReadU32(p));
        scaleKeys_[n].value = Vec3(assets::ReadF32(p + 4), assets::ReadF32(p + 8), assets::ReadF32(p + 12));
    }
    rotationKeys_.resize(view.skin.rotationKeys);
    for (std::size_t n = 0; n < rotationKeys_.size(); ++n) {
        const std::uint8_t *p = rotations + n * 20;
        rotationKeys_[n].frame = static_cast<std::int32_t>(assets::ReadU32(p));
        rotationKeys_[n].value = Quat(assets::ReadF32(p + 4),
                                      Vec3(assets::ReadF32(p + 8), assets::ReadF32(p + 12), assets::ReadF32(p + 16)));
    }
    return true;
}

// The rest-pose box of the whole mesh and, per animator object, of the vertices it moves (see SkinObject::restMin).
// The bone numbers of a vertex are its first four skin bytes after `skinOffset` (D-130): 1-based object numbers, 255 =
// empty slot; slot 0 empty means no bone, the vertex follows object 0 (surface.cpp:127-148).
void SkinModel::ReadVertexBoxes(const assets::MeshView &view) {
    const auto include = [](SkinObject &o, const Vec3 &p) {
        if (!o.hasVertices) {
            o.hasVertices = true;
            o.restMin = o.restMax = p;
            return;
        }
        o.restMin = Vec3(std::fmin(o.restMin.x, p.x), std::fmin(o.restMin.y, p.y), std::fmin(o.restMin.z, p.z));
        o.restMax = Vec3(std::fmax(o.restMax.x, p.x), std::fmax(o.restMax.y, p.y), std::fmax(o.restMax.z, p.z));
    };
    for (unsigned s = 0; s < view.surfaceCount; ++s) {
        const assets::MeshSurfaceRecord surface = view.Surface(s);
        for (std::uint32_t v = 0; v < surface.vertexCount; ++v) {
            const std::uint8_t *vertex =
                view.data + surface.vertexOffset + static_cast<std::size_t>(v) * surface.stride;
            const Vec3 p(assets::ReadF32(vertex), assets::ReadF32(vertex + 4), assets::ReadF32(vertex + 8));
            if (!hasRestBox_) {
                hasRestBox_ = true;
                restMin_ = restMax_ = p;
            } else {
                restMin_ = Vec3(std::fmin(restMin_.x, p.x), std::fmin(restMin_.y, p.y), std::fmin(restMin_.z, p.z));
                restMax_ = Vec3(std::fmax(restMax_.x, p.x), std::fmax(restMax_.y, p.y), std::fmax(restMax_.z, p.z));
            }
            const std::uint8_t *bones = vertex + surface.skinOffset;
            if (bones[0] == 255) {
                include(objects_[0], p);
                continue;
            }
            for (unsigned n = 0; n < 4 && bones[n] != 255; ++n) {
                if (bones[n] < objects_.size()) { // checked by the converter's reader; skip a stray number
                    include(objects_[bones[n]], p);
                }
            }
        }
    }
}

bool SkinModel::RestBox(Vec3 &min, Vec3 &max) const {
    min = restMin_;
    max = restMax_;
    return hasRestBox_;
}

std::uint32_t SkinModel::Bytes() const {
    return static_cast<std::uint32_t>(nodes_.size() * sizeof(SkinNode) + objects_.size() * sizeof(SkinObject) +
                                      positionKeys_.size() * sizeof(VectorKey) + scaleKeys_.size() * sizeof(VectorKey) +
                                      rotationKeys_.size() * sizeof(RotationKey));
}

} // namespace anim
