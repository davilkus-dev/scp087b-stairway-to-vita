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

void FloorStack::SetSignResources(const SignResources &resources, const assets::FontView *fontView) {
    signs_ = resources;
    signFont_ = fontView;
}

bool FloorStack::AddFloor(scene::Scene &scene, const FloorRoom &room, int floornum, const char *signText) {
    int slot = -1;
    for (int i = 0; i < count_; ++i) { // a slot RemoveFloor left empty (M5 step 5.4)
        if (floors_[i].number < 0) {
            slot = i;
            break;
        }
    }
    if ((slot < 0 && count_ >= kMaxFloors) || Find(floornum) >= 0 || room.mesh == nullptr) {
        return false;
    }
    const scene::EntityId entity = CreateFloorRoom(scene, room.mesh, room.geometry, floornum);
    if (entity == scene::kNoEntity) {
        return false;
    }
    // DEVIATION(D-191): which of two rooms wins where their faces share a plane (drawing only; the original flickers).
    core::DepthLayer layer;
    layer.floor = static_cast<std::int16_t>(room.depthLayered ? floornum : core::kNoDepthFloor);
    layer.patch = room.depthPatch;
    scene.SetDepthLayer(entity, layer);
    Floor &f = floors_[slot >= 0 ? slot : count_++];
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
    // The sign (game.bb:2056-2117): its cube is at PlaceSign with half the side of 2 * kSignScale / 2 = kSignScale,
    // unrotated (the original turns the room of an odd floor, never the sign), and the floor's box grows to hold it.
    if (signs_.Ready() && signFont_ != nullptr && FloorHasSign(floornum)) {
        f.signText.font = signs_.font;
        f.signText.canvasWidth = kSignCanvasSize;
        f.signText.canvasHeight = kSignCanvasSize;
        if (signText != nullptr) {
            LayoutSignText(*signFont_, signText, f.signText);
        }
        f.sign = CreateFloorSign(scene, signs_, floornum, &f.signText);
        if (f.sign != scene::kNoEntity) {
            // D-191: its room's layer, and in front of the wall up to the far plane (10 mm there).
            layer.patch = nullptr;
            layer.units = core::kOnWallDepthUnits;
            scene.SetDepthLayer(f.sign, layer);
            const SignPlacement p = PlaceSign(floornum);
            const Vec3 lo(p.x - kSignScale, p.y - kSignScale, p.z - kSignScale);
            const Vec3 hi(p.x + kSignScale, p.y + kSignScale, p.z + kSignScale);
            for (int c = 0; c < 3; ++c) {
                if (lo[c] < f.world.a[c]) {
                    f.world.a[c] = lo[c];
                }
                if (hi[c] > f.world.b[c]) {
                    f.world.b[c] = hi[c];
                }
            }
        }
    }
    return true;
}

bool FloorStack::SetSignText(int floornum, const char *signText) {
    const int i = Find(floornum);
    if (i < 0 || floors_[i].sign == scene::kNoEntity || signFont_ == nullptr) {
        return false;
    }
    draw2d::CanvasText &t = floors_[i].signText;
    t.count = 0;
    t.truncated = false;
    if (signText != nullptr) {
        LayoutSignText(*signFont_, signText, t);
    }
    return true;
}

scene::EntityId FloorStack::SignOf(int floornum) const {
    const int i = Find(floornum);
    return i >= 0 ? floors_[i].sign : scene::kNoEntity;
}

const draw2d::CanvasText *FloorStack::SignTextOf(int floornum) const {
    const int i = Find(floornum);
    return i >= 0 && floors_[i].sign != scene::kNoEntity ? &floors_[i].signText : nullptr;
}

void FloorStack::SetNoFog(int floornum, bool noFog) {
    const int i = Find(floornum);
    if (i >= 0) {
        floors_[i].noFog = noFog;
    }
}

bool FloorStack::RemoveFloor(scene::Scene &scene, int floornum) {
    const int i = Find(floornum);
    if (i < 0) {
        return false;
    }
    if (floors_[i].sign != scene::kNoEntity) {
        scene.FreeEntity(floors_[i].sign);
    }
    scene.FreeEntity(floors_[i].entity);
    floors_[i] = Floor{};
    floors_[i].number = -1; // an empty slot: Find never matches it, Update and Clear skip it
    floors_[i].entity = scene::kNoEntity;
    return true;
}

void FloorStack::Clear(scene::Scene &scene) {
    for (int i = 0; i < count_; ++i) {
        if (floors_[i].number < 0) {
            continue;
        }
        if (floors_[i].sign != scene::kNoEntity) {
            scene.FreeEntity(floors_[i].sign); // FreeEntity room\sign
        }
        scene.FreeEntity(floors_[i].entity); // FreeEntity room\mesh
        floors_[i] = Floor{};
    }
    count_ = 0;
    window_ = FloorWindow{};
    stats_ = FloorStats{};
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

void FloorStack::Follow(scene::Scene &scene, int playerFloor) {
    window_.Update(playerFloor);
    for (int i = 0; i < count_; ++i) {
        Floor &f = floors_[i];
        if (f.number < 0 || f.active || !window_.Contains(f.number)) {
            continue;
        }
        f.active = true;
        scene.ShowEntity(f.entity);
        if (f.sign != scene::kNoEntity) {
            scene.ShowEntity(f.sign);
        }
    }
}

void FloorStack::Update(scene::Scene &scene, const scene::ViewCull &view, int playerFloor) {
    window_.Update(playerFloor);
    FloorStats s;
    s.windowLo = window_.Lo();
    s.windowHi = window_.Hi();
    for (int i = 0; i < count_; ++i) {
        Floor &f = floors_[i];
        if (f.number < 0) {
            continue; // an empty slot (RemoveFloor)
        }
        ++s.total;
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
                if (f.sign != scene::kNoEntity) {
                    scene.ShowEntity(f.sign); // the sign follows its floor (D-136, D-138)
                }
            } else {
                scene.HideEntity(f.entity);
                if (f.sign != scene::kNoEntity) {
                    scene.HideEntity(f.sign);
                }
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
            if (f.sign != scene::kNoEntity) {
                scene.SetRenderCulled(f.sign, culled);
            }
        }
    }
    stats_ = s;
}

} // namespace game
