#pragma once

// The skinned model that LoadAnimMesh returns, as Blitz holds it after loading (M4 step 4.2, D-140 Proposed): the node
// tree with the transforms read from the file, one record per animator object (the mesh and every BONE node, in the
// order of Blitz's `bones` vector) with its inverse bind transform, and the three key maps of every object. Built once
// from the skin section of a mesh entry (docs/ASSETS.md, "Skinned mesh"); shared and read-only afterwards: every enemy
// that uses the model has its own AnimInstance and nothing else. Plain C++17, no GL (layering rule 8).
//
// Python twin of the rules: tests/anim_port.py (and the older tests/skin_pose.py, doubles).

#include "core/b3d_geom.h"
#include "engine/assets/mesh_entry.h"

#include <cstdint>
#include <vector>

namespace anim {

// The vertex shader holds one 3 x 4 matrix per animator object: the mesh (object 0) and the bones. mental.b3d has 36
// objects. A model with more objects or nodes is rejected at load (D-015); the shader's uniform array has this size.
constexpr unsigned kMaxSkinObjects = 36;
constexpr unsigned kMaxSkinNodes = 64; // nodes of the tree (mental.b3d has 36)
constexpr unsigned kBoneFloats = 12;   // a 3 x 4 matrix, row after row (see AnimInstance::Bones)

// Entity::getLocalTform (entity.cpp:75-85): the matrix of the (normalised) rotation with its columns scaled, the
// position as translation. Shared by the pose evaluator and the renderer's static hierarchy (spider.x).
core::b3d::Transform LocalTransform(const core::b3d::Vec3 &position, const core::b3d::Vec3 &scale,
                                    const core::b3d::Quat &rotation);

// The transform of every node of a mesh entry below node 0, which the entity's own transform replaces (the game's
// PositionEntity, RotateEntity and ScaleEntity set the root's local transform, so the loaded one is gone): node 0 is the
// identity, every other node is parent * local (entity.cpp:111-114) with the loaded position, scale and normalised rotation.
// `out` gets one entry per node (view.nodeCount). For a collapsed mesh it is the identity; for spider.x it is the
// chain Root, Spider_Armature, Spider; for mental.b3d the identity (its vertices are in the root).
void NodeWorldTransforms(const assets::MeshView &view, std::vector<core::b3d::Transform> &out);

struct SkinNode {
    std::int16_t parent = -1; // -1 for node 0, always an earlier node otherwise
    core::b3d::Vec3 position, scale;
    core::b3d::Quat rotation;   // as loaded, normalised (entity.cpp:145-148)
    core::b3d::Transform local; // Entity::getLocalTform of the loaded values (entity.cpp:75-85)
};

struct VectorKey {
    std::int32_t frame = 0;
    core::b3d::Vec3 value;
};
struct RotationKey {
    std::int32_t frame = 0;
    core::b3d::Quat value; // not normalised (loader_b3d.cpp:241-244)
};

// One animator object (Animator::_objs[k], `bones[k]` of loader_b3d.cpp:304-308). A key track is a slice of the model's
// key arrays, sorted by frame with one key per frame (the order of Blitz's std::map<int, Quat>).
struct SkinObject {
    std::uint16_t node = 0;
    core::b3d::Transform inverseBind; // -getWorldTform() at load (meshmodel.cpp:198-209), stored by the converter
    std::uint32_t firstPosition = 0, positionCount = 0;
    std::uint32_t firstScale = 0, scaleCount = 0;
    std::uint32_t firstRotation = 0, rotationCount = 0;
    // The box of the rest-pose vertices that this object moves (a vertex counts for every object in its bone slots), in
    // the model's space; empty (hasVertices false) when no vertex uses the object. For the culling box only.
    bool hasVertices = false;
    core::b3d::Vec3 restMin, restMax;
};

class SkinModel {
  public:
    // Reads the node table and the skin section of `view` (already checked by assets::ParseMesh). False with `error`
    // set when the model cannot be animated by this engine (no skin section, more than kMaxSkinObjects objects).
    bool Build(const assets::MeshView &view, const char *&error);

    unsigned FrameCount() const { return frameCount_; } // Animator::_seqs[0].frames, the ANIM chunk's length
    unsigned ObjectCount() const { return static_cast<unsigned>(objects_.size()); }
    unsigned NodeCount() const { return static_cast<unsigned>(nodes_.size()); }
    const SkinNode &Node(unsigned n) const { return nodes_[n]; }
    const SkinObject &Object(unsigned k) const { return objects_[k]; }
    const VectorKey *PositionKeys() const { return positionKeys_.data(); }
    const VectorKey *ScaleKeys() const { return scaleKeys_.data(); }
    const RotationKey *RotationKeys() const { return rotationKeys_.data(); }
    // Rest-pose box of every vertex of the mesh (MeshModel::getBox); false if the mesh has no vertex.
    bool RestBox(core::b3d::Vec3 &min, core::b3d::Vec3 &max) const;
    // Bytes held in RAM by this model.
    std::uint32_t Bytes() const;

  private:
    void ReadVertexBoxes(const assets::MeshView &view);
    unsigned frameCount_ = 0;
    bool hasRestBox_ = false;
    core::b3d::Vec3 restMin_, restMax_;
    std::vector<SkinNode> nodes_;
    std::vector<SkinObject> objects_;
    std::vector<VectorKey> positionKeys_, scaleKeys_;
    std::vector<RotationKey> rotationKeys_;
};

} // namespace anim
