#pragma once

// DEBUG ONLY (M4 step 4.2, D-140 Proposed): the animation view of the render test. It stands the animated enemy model
// (mental.b3d, scaled 0.15 as CreateEnemy does, game.bb:2018-2019) in a row on floor 0, each instance playing one of
// the game's Animate2 ranges at the speeds the game uses, one frozen at SetAnimTime 0 (game.bb:4760), and places
// spider.x as ACT_SPIDER does (game.bb:4428-4436). It exists to compare the walk, idle and other cycles, the scale, the
// textures and the skinning with the PC game by eye, and to measure the skinning time. It is a test harness, not game
// logic: which enemy plays which range is M5's.
//
// Pad (L + Triangle enters and leaves, the render test's key; the free camera keeps the sticks, L / R fly, Start and
// Select are the render test's):
//   Cross     pause / resume the Animate2 calls (a tick of the game's UpdateEnemies = one call per instance)
//   Circle    while paused: one tick forward
//   Square    the selected instance plays the next range of the table (walk 0.013, walk 0.035, idle, near, redmist,
//   slow,
//             frozen at 0), starting from the time it has
//   Left / Right  select the previous / next instance (the overlay shows which one)
//   Down      the selected instance gets the next of the five textures CreateEnemy is given
//   Up        the spider: place it as ACT_SPIDER does and run it (TranslateEntity 0.1 per tick)
//   Triangle  everything back to the start state (all times 0, ranges and textures as at the start)
//
// The scene and the entities are created hidden by Init and shown by Enter; nothing here touches the collision world.

#include "debug/log_queue.h"
#include "debug/test_input.h"
#include "engine/render/mesh.h"
#include "engine/scene/scene.h"

#include <cstdint>

namespace platform {
class Log;
}

namespace debug {

constexpr unsigned kAnimViewInstances = 8;

struct AnimHud {
    bool active = false, paused = false;
    unsigned selected = 0;
    struct Instance {
        const char *range = "";
        const char *texture = "";
        float time = 0;
    } instances[kAnimViewInstances];
    bool spiderRunning = false;
    float spiderX = 0;
    // The skinning time of the last second on the simulation thread (Scene::TakeSkinStats): total over the 60 publishes
    // divided by 60 (average per tick), the longest tick, and the poses built per second.
    std::uint32_t skinAvgUs = 0, skinMaxUs = 0, posesPerSecond = 0, animated = 0;
};

// The camera pose of the render test (it owns the camera and publishes the pose to the HUD).
struct AnimViewPose {
    float x = 0, y = 0, z = 0, yaw = 0, pitch = 0;
};

class AnimView {
  public:
    explicit AnimView(scene::Scene &scene) : scene_(scene) {}

    // The textures are those of game.bb:625-629 in the order mental, 173, eyekiller, clothwander, unknown
    // (kTextureNames in anim_view.cpp). False (logged) if the model could not be made.
    bool Init(const render::Mesh *mental, const render::Mesh *spider, const scene::TextureId (&textures)[5],
              platform::Log &log);
    bool Active() const { return active_; }
    // Shows everything and puts the camera in front of the row; Leave hides it and gives the camera back.
    void Enter(AnimViewPose &pose);
    void Leave(AnimViewPose &pose);
    // One 60 Hz tick while active. `pressed` is the render test's mask (Start and Select removed).
    void Tick(std::uint32_t pressed, LogQueue &queue);
    // Every Publish() of the render test (also while inactive): the skinning time of the second.
    void Publish(LogQueue &queue);
    void Fill(AnimHud &out);

  private:
    struct Instance {
        scene::EntityId entity = scene::kNoEntity;
        unsigned range = 0, texture = 0;
    };
    void ApplyRange(unsigned index, bool log, LogQueue &queue);
    void Reset(LogQueue &queue);
    void PlaceSpider();

    scene::Scene &scene_;
    scene::TextureId textures_[5] = {};
    Instance instances_[kAnimViewInstances];
    scene::EntityId spider_ = scene::kNoEntity;
    bool active_ = false, paused_ = false, spiderRunning_ = false, ready_ = false;
    unsigned selected_ = 0;
    AnimViewPose saved_;
    // skinning statistics of the last second
    std::uint32_t publishes_ = 0, poses_ = 0, maxNanos_ = 0;
    std::uint64_t totalNanos_ = 0;
    std::uint32_t lastAvgUs_ = 0, lastMaxUs_ = 0, lastPoses_ = 0, lastAnimated_ = 0;
};

} // namespace debug
