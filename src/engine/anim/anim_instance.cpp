#include "engine/anim/anim_instance.h"

#include <cmath>

namespace anim {

using core::b3d::Quat;
using core::b3d::Transform;
using core::b3d::Vec3;

namespace {

constexpr float kEpsilon = core::b3d::kEpsilon; // geom.h:17

// std::map<int, Quat>::upper_bound((int)time) over a sorted slice: the index of the first key whose frame is greater.
// (int)time truncates toward zero. A time that is not a number gives 0 (the conversion is undefined in C++; no game
// path produces one).
template <typename Key> unsigned UpperBound(const Key *keys, unsigned count, float time) {
    const int frame = time == time ? static_cast<int>(time) : 0;
    unsigned lo = 0, hi = count;
    while (lo < hi) {
        const unsigned mid = lo + (hi - lo) / 2;
        if (keys[mid].frame > frame) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return lo;
}

// Animation::Rep::getLinearValue (animation.cpp:22-34). `count` > 0 (the callers test numPositionKeys() first).
Vec3 SampleLinear(const VectorKey *keys, unsigned count, float time) {
    const unsigned next = UpperBound(keys, count, time);
    if (next == 0) {
        return keys[0].value; // time below the first key: the first key's value
    }
    const unsigned curr = next - 1;
    if (next == count) {
        return keys[curr].value; // beyond the last key
    }
    const float delta =
        (time - static_cast<float>(keys[curr].frame)) / static_cast<float>(keys[next].frame - keys[curr].frame);
    return (keys[next].value - keys[curr].value) * delta + keys[curr].value;
}

Quat Scaled(const Quat &q, float f) { // geom.h:200-202
    return Quat(q.w * f, q.v * f);
}
Quat Added(const Quat &a, const Quat &b) { // geom.h:191-193
    return Quat(a.w + b.w, a.v + b.v);
}

// Quat::slerpTo (geom.h:221-232).
Quat SlerpTo(const Quat &from, const Quat &to, float a) {
    Quat t = to;
    float d = from.dot(to), b = 1 - a;
    if (d < 0) {
        t.w = -t.w;
        t.v = -t.v;
        d = -d;
    }
    if (d < 1 - kEpsilon) {
        const float om = acosf(d);
        const float si = sinf(om);
        a = sinf(a * om) / si;
        b = sinf(b * om) / si;
    }
    return Added(Scaled(from, b), Scaled(t, a));
}

// Animation::Rep::getSlerpValue (animation.cpp:36-48).
Quat SampleRotation(const RotationKey *keys, unsigned count, float time) {
    const unsigned next = UpperBound(keys, count, time);
    if (next == 0) {
        return keys[0].value;
    }
    const unsigned curr = next - 1;
    if (next == count) {
        return keys[curr].value;
    }
    const float delta =
        (time - static_cast<float>(keys[curr].frame)) / static_cast<float>(keys[next].frame - keys[curr].frame);
    return SlerpTo(keys[curr].value, keys[next].value, delta);
}

} // namespace

float AnimInstance::ReduceTime(float time, unsigned frames) {
    // animator.cpp:146 `_time = fmod(time, _seq_len)` (the result of fmod is exact), :151 `if (_time < 0) _time +=
    // _seq_len`.
    float t = static_cast<float>(std::fmod(static_cast<double>(time), static_cast<double>(frames)));
    if (t < 0) {
        t += static_cast<float>(frames);
    }
    return t;
}

void AnimInstance::Init(const SkinModel *model) {
    model_ = model;
    time_ = 0; // animate(1, 0, 0, 0): `_time = _speed >= 0 ? 0 : _seq_len` (animator.cpp:165)
    stale_ = true;
}

void AnimInstance::SetAnimTime(float time) {
    if (model_ == nullptr) {
        return;
    }
    time_ = ReduceTime(time, model_->FrameCount());
    stale_ = true;
}

bool AnimInstance::Update() {
    if (model_ == nullptr || !stale_) {
        return false;
    }
    BuildPalette(*model_, time_, palette_);
    stale_ = false;
    return true;
}

void AnimInstance::BuildPalette(const SkinModel &model, float time, BonePalette &out) {
    // The node transforms at `time` (Animator::updateAnim, animator.cpp:82-99): an object takes the sampled value of
    // each kind it has keys for, the other kinds keep the loaded value; the rotation is normalised
    // (entity.cpp:145-148). World transform = parent world * local (entity.cpp:111-114), with the root as the identity
    // (see the header).
    const unsigned nodeCount = model.NodeCount();
    const unsigned objectCount = model.ObjectCount();
    Transform world[kMaxSkinNodes];
    Transform local[kMaxSkinNodes];
    for (unsigned n = 0; n < nodeCount; ++n) {
        local[n] = model.Node(n).local;
    }
    for (unsigned k = 1; k < objectCount; ++k) { // object 0 has no keys (SkinModel::Build)
        const SkinObject &o = model.Object(k);
        if ((o.positionCount | o.scaleCount | o.rotationCount) == 0) {
            continue;
        }
        const SkinNode &node = model.Node(o.node);
        Vec3 position = node.position, scale = node.scale;
        Quat rotation = node.rotation;
        if (o.positionCount != 0) {
            position = SampleLinear(model.PositionKeys() + o.firstPosition, o.positionCount, time);
        }
        if (o.scaleCount != 0) {
            scale = SampleLinear(model.ScaleKeys() + o.firstScale, o.scaleCount, time);
        }
        if (o.rotationCount != 0) {
            rotation = SampleRotation(model.RotationKeys() + o.firstRotation, o.rotationCount, time).normalized();
        }
        local[o.node] = LocalTransform(position, scale, rotation);
    }
    for (unsigned n = 0; n < nodeCount; ++n) {
        const int parent = model.Node(n).parent;
        world[n] = parent < 0 ? Transform() : world[parent] * local[n];
    }
    for (unsigned k = 0; k < objectCount; ++k) {
        const SkinObject &o = model.Object(k);
        // meshmodel.cpp:245: renderTform(object) * inverseBind(object); matrix columns i, j, k, translation v.
        const Transform t = world[o.node] * o.inverseBind;
        float *m = out.m[k];
        m[0] = t.m.i.x;
        m[1] = t.m.j.x;
        m[2] = t.m.k.x;
        m[3] = t.v.x;
        m[4] = t.m.i.y;
        m[5] = t.m.j.y;
        m[6] = t.m.k.y;
        m[7] = t.v.y;
        m[8] = t.m.i.z;
        m[9] = t.m.j.z;
        m[10] = t.m.k.z;
        m[11] = t.v.z;
    }
    for (unsigned k = objectCount; k < kMaxSkinObjects; ++k) { // unused rows: identity, never read
        float *m = out.m[k];
        for (unsigned c = 0; c < kBoneFloats; ++c) {
            m[c] = (c == 0 || c == 5 || c == 10) ? 1.0f : 0.0f;
        }
    }
}

bool ComputeAnimatedBox(const SkinModel &model, Vec3 &min, Vec3 &max) {
    if (!model.RestBox(min, max)) {
        return false;
    }
    // The box of a pose is the box of boxes and the poses are half a frame apart; mental.b3d's vertices measured at 0.1
    // frame steps leave this box by at most 0.0064 units (tests/test_anim.py), so a margin of 0.05 holds with room.
    constexpr float kMargin = 0.05f;
    BonePalette palette;
    for (unsigned step = 0; step < model.FrameCount() * 2; ++step) {
        AnimInstance::BuildPalette(model, static_cast<float>(step) * 0.5f, palette);
        for (unsigned k = 0; k < model.ObjectCount(); ++k) {
            const SkinObject &o = model.Object(k);
            if (!o.hasVertices) {
                continue;
            }
            const float *m = palette.m[k];
            for (unsigned corner = 0; corner < 8; ++corner) {
                const float x = (corner & 1) ? o.restMax.x : o.restMin.x;
                const float y = (corner & 2) ? o.restMax.y : o.restMin.y;
                const float z = (corner & 4) ? o.restMax.z : o.restMin.z;
                const Vec3 p(m[0] * x + m[1] * y + m[2] * z + m[3], m[4] * x + m[5] * y + m[6] * z + m[7],
                             m[8] * x + m[9] * y + m[10] * z + m[11]);
                min = Vec3(std::fmin(min.x, p.x), std::fmin(min.y, p.y), std::fmin(min.z, p.z));
                max = Vec3(std::fmax(max.x, p.x), std::fmax(max.y, p.y), std::fmax(max.z, p.z));
            }
        }
    }
    min = Vec3(min.x - kMargin, min.y - kMargin, min.z - kMargin);
    max = Vec3(max.x + kMargin, max.y + kMargin, max.z + kMargin);
    return true;
}

} // namespace anim
