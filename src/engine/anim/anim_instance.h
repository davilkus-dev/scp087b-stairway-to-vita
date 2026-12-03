#pragma once

// The animation state of one entity made by LoadAnimMesh (M4 step 4.2, D-140 Proposed): what Blitz keeps in an
// `Animator` that is never advanced by itself. The game only calls SetAnimTime and AnimTime (Animate, ExtractAnimSeq
// and the rest are never called, docs/ASSETS.md), so the state is one float, `_time`, and the pose is a pure function
// of it. Ported from reference/blitz3d/blitz3d/animator.cpp, animation.cpp, entity.cpp (local and world transforms),
// meshmodel.cpp:239-247 (the bone matrix) and geom.h (Quat::slerpTo). All arithmetic is 32-bit float in Blitz's order
// (D-126: AnimTime is read by the game's logic, Animate2); the file is built with -ffp-contract=off.
//
// The bone matrices are computed lazily, when a pose is asked for after the time changed (Publish, simulation thread),
// so the two or three SetAnimTime calls of one Animate2 cost one pose, and a monster that is not drawn costs none.
// They are in the entity's own space: Blitz skins in world space with the entity's transform inside every bone matrix;
// here the entity's transform stays in the model matrix and the root of the node tree is the identity, which is the
// same product with the entity transform factored out (D-140 item 3).
//
// Plain C++17, no GL, no allocation after the model is built.

#include "engine/anim/skin_model.h"

namespace anim {

struct BonePalette {
    // Object k occupies floats [12k, 12k + 12): three rows of (x, y, z, w), so that for a vertex p
    //   p'.x = dot(row0, (p, 1)), p'.y = dot(row1, (p, 1)), p'.z = dot(row2, (p, 1)).
    // Row r is (i[r], j[r], k[r], v[r]) of the Blitz Transform  world(object) * inverseBind(object)  (matrix columns
    // i, j, k, translation v).
    float m[kMaxSkinObjects][kBoneFloats];
};

class AnimInstance {
  public:
    // bbLoadAnimMesh (bbblitz3d.cpp:562-572): animate(1, 0, 0, 0) -> `_seq_len` = the frame count, `_time` = 0, the
    // pose at time 0, the mode back to 0. `model` must outlive the instance.
    void Init(const SkinModel *model);
    bool Valid() const { return model_ != nullptr; }

    // bbSetAnimTime (bbblitz3d.cpp:1441-1448) -> Animator::setAnimTime (animator.cpp:137-154), sequence 0:
    // `_time = fmod(time, frames)`, plus `frames` if that is negative.
    void SetAnimTime(float time);
    // bbAnimTime (bbblitz3d.cpp:1495-1499) -> Animator::animTime: `_time`, exactly the float stored.
    float AnimTime() const { return time_; }
    // Increases with every SetAnimTime that was made since the pose was last built, so that a caller can tell.
    bool PoseStale() const { return stale_; }

    // The bone matrices for the current time, built now when the time changed since the last call. Returns true if a
    // pose was built by this call.
    bool Update();
    const BonePalette &Palette() const { return palette_; }
    const SkinModel &Model() const { return *model_; }

    // The pose of `time` without touching the instance state (the culling box and the tests). `time` is used as it is:
    // reduce it with ReduceTime first when it should behave like SetAnimTime.
    static void BuildPalette(const SkinModel &model, float time, BonePalette &out);
    // animator.cpp:145-151 on its own.
    static float ReduceTime(float time, unsigned frames);

  private:
    const SkinModel *model_ = nullptr;
    float time_ = 0;
    bool stale_ = true;
    BonePalette palette_;
};

// The culling box of a skinned model (M4 step 4.2, D-140 item 6), in the model's space: the rest-pose box of the
// vertices united with the posed box at every half frame 0, 0.5 .. frames - 0.5 of the animation (whole frames are not
// enough: between two keys the model swings out of the box of both, measured in tests/test_anim.py). A pose's box is
// the union of the transformed corners of each object's rest box (SkinObject::restMin), which contains every vertex
// that object moves, also a vertex with several bones (a weighted sum of points lies inside their hull). Blitz culls
// with the rest box alone (meshmodel.cpp:213-217), which the posed model leaves; EntityInView keeps the rest box
// (logic, D-139) and does not use this. A margin of 0.05 model units is added on every side. False when the model has
// no vertex.
bool ComputeAnimatedBox(const SkinModel &model, core::b3d::Vec3 &min, core::b3d::Vec3 &max);

} // namespace anim
