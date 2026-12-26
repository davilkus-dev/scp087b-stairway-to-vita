#pragma once

// The state of a run as bytes (D-197, saving between floors): what core::RunSave() keeps as its opaque payload. Only for
// a place without a monster and outside every loop of its own (game/safe_point.h): that is what keeps it small, and
// exact: a run read back goes on as if the game had never been closed, tick for tick and random number for random number
// (tests/test_run_snapshot.py plays whole runs both ways and compares everything).
//
// WHAT IS IN IT
//   * the Globals of game.bb that outlive a tick (state.h), the random generator, the balance column;
//   * the whole map (MapPlan): the action and the timer of every floor, its room and its sign, and the glimpses that are
//     still there. The map is stored, not made again from its seed: after a death it comes from the middle of the random
//     sequence, and a later version may make maps differently;
//   * the player's collider to the bit (position, rotation, where its next sweep starts, the contacts of the last
//     UpdateWorld), the camera, fog and ambient light;
//   * what events have left standing: doors, buttons, blocks, the radio, the spider, and which of them the Globals name;
//   * the ends of the floor window (it has a memory of one floor, floor_window.h).
// WHAT IS NOT: enemies (there are none), sounds (the music starts again, by the game's own rule or, after the elevator, by
// `music`), the picture of the blur history, the settings of the player (the saved settings apply), the counters of the debug
// display. core::kRunSaveVersion must be raised when anything here, a Room, an ACT or the meaning of a timer changes.

#include "core/run_save.h"
#include "game/game_context.h"

#include <cstddef>
#include <cstdint>

namespace game {

// What Run keeps beside the GameContext.
struct RunExtras {
    std::int32_t seed = 0; // of the start of the run (the log)
    bool classic = false;  // the balance column
    scene::EntityId door = scene::kNoEntity, label = scene::kNoEntity; // CreateMap's pair
};

// Writes the run into `out`. 0 if it does not fit or holds something this format does not know (the caller logs it and
// does not save): never a half-written run.
std::size_t WriteRunSnapshot(GameContext &g, const RunExtras &extras, std::uint8_t *out, std::size_t capacity);

// Reads a run in two steps, because the scene's floors are built from the map in between:
//   ReadRunState   the Globals, the map and the random generator into `g` (whose state was reset by the caller) and `extras`;
//   ReadRunScene   after the floors, the door and the label were built: everything of the scene.
// Every value is checked before it is used; false: the payload does not hold together and the caller drops the run.
class RunSnapshotReader {
  public:
    RunSnapshotReader(const std::uint8_t *data, std::size_t size) : data_(data), size_(size) {}
    bool ReadRunState(GameContext &g, RunExtras &extras);
    bool ReadRunScene(GameContext &g, const RunExtras &extras);

  private:
    const std::uint8_t *data_;
    std::size_t size_;
    std::size_t at_ = 0;
};

} // namespace game
