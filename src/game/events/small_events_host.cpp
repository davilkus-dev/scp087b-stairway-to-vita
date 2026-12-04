#include "game/events/small_events_host.h"

namespace game {

// game.bb:4428 `spider = LoadAnimMesh("GFX\map\spider.x")`: a static hierarchy with no animator (D-140), so the skin
// model is null.
scene::EntityId SmallEventsHost::LoadSpider() {
    if (g_.res.spiderMesh == nullptr) {
        return scene::kNoEntity;
    }
    return g_.scene.LoadAnimMesh(g_.res.spiderMesh, nullptr);
}

// game.bb:5174 `Radio = LoadMesh("GFX\map\radio.x")`: a model with the mesh's collider (EntityType Radio, hit_map
// follows).
scene::EntityId SmallEventsHost::LoadRadio() {
    if (g_.res.radioMesh == nullptr) {
        return scene::kNoEntity;
    }
    const scene::EntityId e = g_.scene.CreateModel(g_.res.radioMesh);
    if (e != scene::kNoEntity) {
        g_.scene.SetModelGeometry(e, g_.res.radioGeometry);
    }
    return e;
}

void SmallEventsHost::NullObject(int line) {
    // One line per source line and run of the process: the events call this every tick while the condition holds.
    static int reported[64];
    static int count = 0;
    for (int k = 0; k < count; ++k) {
        if (reported[k] == line) {
            return;
        }
    }
    if (count < 64) {
        reported[count++] = line;
    }
    g_.log.Write(
        "GAME: event touched a deleted enemy at game.bb:%d (the original stops there; the statement is skipped)", line);
}

} // namespace game
