#include "game/floor_stack.h"

#include "game/floor_placement.h"

namespace game {

using core::b3d::Vec3;

int FloorStack::Find(int floornum) const {
    for (int i = 0; i < count_; ++i) {
        if (floors_[i].number == floornum) {
            return i;
        }
    }
    return -1;
}

bool FloorStack::AddFloor(scene::Scene &scene, const FloorRoom &room, int floornum) {
    if (count_ >= kMaxFloors || Find(floornum) >= 0 || room.mesh == nullptr) {
        return false;
    }
    const scene::EntityId entity = CreateFloorRoom(scene, room.mesh, floornum);
    if (entity == scene::kNoEntity) {
        return false;
    }
    Floor &f = floors_[count_++];
    f = Floor{};
    f.number = floornum;
    f.entity = entity;
    f.noFog = room.noFog;
    // The world box of the room: its eight corners through the placement transform (a half turn about y or none, so the
    // result is exact up to float rounding of the rotation).
    const core::b3d::Transform &t = scene.WorldTransform(entity);
    bool first = true;
    for (int n = 0; n < 8; ++n) {
        const Vec3 w = t * room.bounds.corner(n);
        if (first) {
            f.world.a = f.world.b = w;
            first = false;
            continue;
        }
        for (int c = 0; c < 3; ++c) {
            if (w[c] < f.world.a[c]) {
                f.world.a[c] = w[c];
            }
            if (w[c] > f.world.b[c]) {
                f.world.b[c] = w[c];
            }
        }
    }
    return true;
}

void FloorStack::SetNoFog(int floornum, bool noFog) {
    const int i = Find(floornum);
    if (i >= 0) {
        floors_[i].noFog = noFog;
    }
}

scene::EntityId FloorStack::EntityOf(int floornum) const {
    const int i = Find(floornum);
    return i >= 0 ? floors_[i].entity : scene::kNoEntity;
}

bool FloorStack::IsActive(int floornum) const {
    const int i = Find(floornum);
    return i >= 0 && floors_[i].active;
}

bool FloorStack::IsRenderCulled(int floornum) const {
    const int i = Find(floornum);
    return i >= 0 && floors_[i].culled;
}

void FloorStack::Update(scene::Scene &scene, const scene::ViewCull &view, int playerFloor) {
    window_.Update(playerFloor);
    FloorStats s;
    s.total = count_;
    s.windowLo = window_.Lo();
    s.windowHi = window_.Hi();
    for (int i = 0; i < count_; ++i) {
        Floor &f = floors_[i];
        scene::CullTarget target;
        target.depthTested = true;
        target.noFog = f.noFog;
        const bool fogLimited = view.UsesFogLimit(target);
        const bool reaches = view.SpanReaches(f.world.a.y, f.world.b.y, fogLimited);
        const bool inWindow = window_.Contains(f.number);

        const bool active = inWindow || reaches;
        if (active != f.active) {
            f.active = active;
            if (active) {
                scene.ShowEntity(f.entity);
            } else {
                scene.HideEntity(f.entity);
            }
        }
        if (!active) {
            ++s.windowHidden;
            continue;
        }
        ++s.active;
        if (!inWindow) {
            ++s.keptByReach;
        }

        bool culled = false;
        if (!reaches) {
            ++s.culledSpan;
            culled = true;
        } else {
            switch (view.TestBox(f.world, target)) {
            case scene::CullResult::OutsideFrustum:
                ++s.culledFrustum;
                culled = true;
                break;
            case scene::CullResult::BeyondFog:
                ++s.culledFog;
                culled = true;
                break;
            case scene::CullResult::Visible:
                ++s.drawn;
                break;
            }
        }
        if (culled != f.culled) {
            f.culled = culled;
            scene.SetRenderCulled(f.entity, culled);
        }
    }
    stats_ = s;
}

} // namespace game
