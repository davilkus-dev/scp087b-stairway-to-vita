#include "debug/anim_view.h"

#include "game/animate2.h"
#include "platform/log.h"

#include <cstdio>

namespace debug {

namespace {

using scene::EntityId;
using scene::kNoEntity;

// The ranges of game.bb's Animate2 calls (line, start, quit, speed). The walk speed is `10 * enemy\speed` in 32-bit
// float (game.bb:1968) for the speeds CreateEnemy callers set: 0.013 (3006, 3106, ...) and 0.035 (3158, 3207, ...).
struct Range {
    const char *label;
    int start, quit;
    float speed;
    bool frozen; // SetAnimTime(obj, 0) and no Animate2 (game.bb:4760, 4796)
};
const Range kRanges[] = {
    {"walk 0-14 speed 0.013 (1968)", 0, 14, 10.0f * 0.013f, false},
    {"walk 0-14 speed 0.035 (1968)", 0, 14, 10.0f * 0.035f, false},
    {"idle 205-299 @0.08 (1969)", 205, 299, 0.08f, false},
    {"near 32-44 @0.2 (1971)", 32, 44, 0.2f, false},
    {"redmist 206-250 @0.05 (3397)", 206, 250, 0.05f, false},
    {"slow 88-94 @0.018 (3607)", 88, 94, 0.018f, false},
    {"frozen SetAnimTime 0 (4760)", 0, 0, 0.0f, true},
};
constexpr unsigned kRangeCount = sizeof(kRanges) / sizeof(kRanges[0]);

// The five textures CreateEnemy is given (game.bb:625-629, 2037; counts of the call sites in docs/ASSETS.md).
const char *const kTextureNames[5] = {"mental 29x", "173 21x", "eyekiller 2x", "clothwander 16x", "unknown 1x"};

// The start state: one instance per range, the textures spread over the five. Two rows of four, at the game's scale.
constexpr unsigned kStartRange[kAnimViewInstances] = {0, 1, 2, 3, 4, 5, 6, 2};
constexpr unsigned kStartTexture[kAnimViewInstances] = {0, 0, 3, 1, 1, 0, 4, 2};

// Floor 0 (map0.x) is walkable at y = -2.0 for x -3..1, z -2..1 (measured on the converted mesh). CreateEnemy puts the
// model's origin 0.4 below the pivot's centre, which rests 0.5 above the floor (game.bb:2024-2025, 1958): 0.1 above it.
constexpr float kFloorY = -2.0f;
constexpr float kEnemyY = kFloorY + 0.1f;
constexpr float kRowX[2] = {-0.6f, 0.4f};
constexpr float kRowZ[4] = {-1.6f, -0.8f, 0.0f, 0.8f};
constexpr float kEnemyYaw =
    90.0f; // +Z is the model's front (UpdateEnemies points the pivot at the camera); 90 faces -X

// ACT_SPIDER (game.bb:4428-4436): PositionEntity spider, EndX, FloorY - 0.95, FloorZ (0.07 above the floor that FloorY
// is 1.02 above), RotateEntity 0, 270, 0, ScaleEntity 0.001, then TranslateEntity 0.1, 0, 0 every tick.
constexpr float kSpiderStart[3] = {-2.2f, kFloorY + 0.07f, -0.4f};
constexpr float kSpiderStopX = 2.0f;

// The camera: in front of the row from the start view's side, looking along +X and a little down.
constexpr float kCameraPose[5] = {-3.0f, -0.9f, -0.4f, -90.0f, 12.0f};

} // namespace

bool AnimView::Init(const render::Mesh *mental, const render::Mesh *spider, const scene::TextureId (&textures)[5],
                    platform::Log &log) {
    for (unsigned i = 0; i < 5; ++i) {
        textures_[i] = textures[i];
    }
    if (mental == nullptr || spider == nullptr || mental->skinModel == nullptr) {
        log.Write("ANIM_VIEW: FAIL mental.b3d is not a skinned mesh or spider.x is missing\n");
        return false;
    }
    for (unsigned i = 0; i < kAnimViewInstances; ++i) {
        Instance &in = instances_[i];
        in.entity = scene_.LoadAnimMesh(mental, mental->skinModel.get());
        if (in.entity == kNoEntity) {
            log.Write("ANIM_VIEW: FAIL LoadAnimMesh %u: no entity or animator left\n", i);
            return false;
        }
        scene_.ScaleEntity(in.entity, 0.15f, 0.15f, 0.15f); // game.bb:2019
        scene_.PositionEntity(in.entity, kRowX[i / 4], kEnemyY, kRowZ[i % 4]);
        scene_.RotateEntity(in.entity, 0.0f, kEnemyYaw, 0.0f);
        scene_.HideEntity(in.entity);
        in.range = kStartRange[i];
        in.texture = kStartTexture[i];
    }
    spider_ = scene_.LoadAnimMesh(spider, nullptr); // game.bb:4428: no animator (spider.x has no animation)
    if (spider_ == kNoEntity) {
        log.Write("ANIM_VIEW: FAIL LoadAnimMesh of the spider\n");
        return false;
    }
    PlaceSpider();
    scene_.HideEntity(spider_);
    ready_ = true;
    log.Write("ANIM_VIEW: ready instances=%u spider=1 animators=%d (pool %d)\n", kAnimViewInstances,
              scene_.TakeSkinStats().animated, scene::kMaxAnimInstances);
    return true;
}

void AnimView::PlaceSpider() {
    scene_.PositionEntity(spider_, kSpiderStart[0], kSpiderStart[1], kSpiderStart[2]);
    scene_.RotateEntity(spider_, 0.0f, 270.0f, 0.0f);
    scene_.ScaleEntity(spider_, 0.001f, 0.001f, 0.001f);
}

void AnimView::Enter(AnimViewPose &pose) {
    if (!ready_ || active_) {
        return;
    }
    saved_ = pose;
    pose.x = kCameraPose[0];
    pose.y = kCameraPose[1];
    pose.z = kCameraPose[2];
    pose.yaw = kCameraPose[3];
    pose.pitch = kCameraPose[4];
    active_ = true;
    paused_ = false;
    selected_ = 0;
    spiderRunning_ = false;
    for (unsigned i = 0; i < kAnimViewInstances; ++i) {
        scene_.ShowEntity(instances_[i].entity);
        scene_.EntityTexture(instances_[i].entity, textures_[instances_[i].texture]);
        scene_.SetAnimTime(instances_[i].entity, 0.0f);
    }
    PlaceSpider();
    scene_.ShowEntity(spider_);
}

void AnimView::Leave(AnimViewPose &pose) {
    if (!active_) {
        return;
    }
    active_ = false;
    for (unsigned i = 0; i < kAnimViewInstances; ++i) {
        scene_.HideEntity(instances_[i].entity);
    }
    scene_.HideEntity(spider_);
    pose = saved_;
}

void AnimView::ApplyRange(unsigned index, bool log, LogQueue &queue) {
    Instance &in = instances_[index];
    if (kRanges[in.range].frozen) {
        scene_.SetAnimTime(in.entity, 0.0f);
    }
    if (log) {
        queue.Push("ANIM_VIEW: instance %u range %s texture %s time %.3f", index, kRanges[in.range].label,
                   kTextureNames[in.texture], static_cast<double>(scene_.AnimTime(in.entity)));
    }
}

void AnimView::Reset(LogQueue &queue) {
    for (unsigned i = 0; i < kAnimViewInstances; ++i) {
        instances_[i].range = kStartRange[i];
        instances_[i].texture = kStartTexture[i];
        scene_.EntityTexture(instances_[i].entity, textures_[instances_[i].texture]);
        scene_.SetAnimTime(instances_[i].entity, 0.0f);
    }
    PlaceSpider();
    spiderRunning_ = false;
    paused_ = false;
    queue.Push("ANIM_VIEW: reset: all times 0, start ranges and textures, spider placed");
}

void AnimView::Tick(std::uint32_t pressed, LogQueue &queue) {
    if (!active_) {
        return;
    }
    bool step = false;
    if ((pressed & kButtonCross) != 0) {
        paused_ = !paused_;
        queue.Push("ANIM_VIEW: %s", paused_ ? "paused" : "running");
    }
    if ((pressed & kButtonCircle) != 0 && paused_) {
        step = true;
    }
    if ((pressed & kButtonLeft) != 0) {
        selected_ = (selected_ + kAnimViewInstances - 1) % kAnimViewInstances;
        queue.Push("ANIM_VIEW: selected %u", selected_);
    }
    if ((pressed & kButtonRight) != 0) {
        selected_ = (selected_ + 1) % kAnimViewInstances;
        queue.Push("ANIM_VIEW: selected %u", selected_);
    }
    if ((pressed & kButtonSquare) != 0) {
        Instance &in = instances_[selected_];
        in.range = (in.range + 1) % kRangeCount;
        ApplyRange(selected_, true, queue);
    }
    if ((pressed & kButtonDown) != 0) {
        Instance &in = instances_[selected_];
        in.texture = (in.texture + 1) % 5;
        scene_.EntityTexture(in.entity, textures_[in.texture]);
        ApplyRange(selected_, true, queue);
    }
    if ((pressed & kButtonUp) != 0) {
        PlaceSpider();
        spiderRunning_ = true;
        queue.Push("ANIM_VIEW: spider placed at %.2f %.2f %.2f, running", static_cast<double>(kSpiderStart[0]),
                   static_cast<double>(kSpiderStart[1]), static_cast<double>(kSpiderStart[2]));
    }
    if ((pressed & kButtonTriangle) != 0) {
        Reset(queue);
    }

    if (!paused_ || step) {
        // UpdateEnemies (game.bb:1968-1971): Animate2(enemy\obj, AnimTime(enemy\obj), start, quit, speed)
        for (unsigned i = 0; i < kAnimViewInstances; ++i) {
            const Range &r = kRanges[instances_[i].range];
            if (!r.frozen) {
                game::Animate2(scene_, instances_[i].entity, scene_.AnimTime(instances_[i].entity), r.start, r.quit,
                               r.speed);
            }
        }
        if (step) {
            queue.Push("ANIM_VIEW: step: times %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f",
                       static_cast<double>(scene_.AnimTime(instances_[0].entity)),
                       static_cast<double>(scene_.AnimTime(instances_[1].entity)),
                       static_cast<double>(scene_.AnimTime(instances_[2].entity)),
                       static_cast<double>(scene_.AnimTime(instances_[3].entity)),
                       static_cast<double>(scene_.AnimTime(instances_[4].entity)),
                       static_cast<double>(scene_.AnimTime(instances_[5].entity)),
                       static_cast<double>(scene_.AnimTime(instances_[6].entity)),
                       static_cast<double>(scene_.AnimTime(instances_[7].entity)));
        }
    }
    if (spiderRunning_ && !paused_) {
        scene_.TranslateEntity(spider_, 0.1f, 0.0f, 0.0f); // game.bb:4439
        if (scene_.EntityX(spider_) > kSpiderStopX) {
            spiderRunning_ = false;
            queue.Push("ANIM_VIEW: spider stopped at x %.2f", static_cast<double>(scene_.EntityX(spider_)));
        }
    }
}

void AnimView::Publish(LogQueue &queue) {
    const scene::Scene::SkinStats s = scene_.TakeSkinStats();
    poses_ += s.poses;
    totalNanos_ += s.totalNanos;
    if (s.maxPublishNanos > maxNanos_) {
        maxNanos_ = s.maxPublishNanos;
    }
    if (++publishes_ >= 60) {
        lastAvgUs_ = static_cast<std::uint32_t>(totalNanos_ / 60 / 1000);
        lastMaxUs_ = maxNanos_ / 1000;
        lastPoses_ = poses_;
        lastAnimated_ = s.animated;
        if (active_) {
            queue.Push("ANIM_VIEW: second: poses=%u skin_us_avg_per_tick=%u skin_us_max_tick=%u animators=%u paused=%d",
                       lastPoses_, lastAvgUs_, lastMaxUs_, lastAnimated_, paused_ ? 1 : 0);
        }
        publishes_ = 0;
        poses_ = 0;
        maxNanos_ = 0;
        totalNanos_ = 0;
    }
}

void AnimView::Fill(AnimHud &out) {
    out.active = active_;
    out.paused = paused_;
    out.selected = selected_;
    for (unsigned i = 0; i < kAnimViewInstances; ++i) {
        out.instances[i].range = kRanges[instances_[i].range].label;
        out.instances[i].texture = kTextureNames[instances_[i].texture];
        out.instances[i].time = ready_ ? scene_.AnimTime(instances_[i].entity) : 0.0f;
    }
    out.spiderRunning = spiderRunning_;
    out.spiderX = ready_ ? scene_.EntityX(spider_) : 0.0f;
    out.skinAvgUs = lastAvgUs_;
    out.skinMaxUs = lastMaxUs_;
    out.posesPerSecond = lastPoses_;
    out.animated = lastAnimated_;
}

} // namespace debug
