#pragma once

// THE RULES OF THE DEBUG TOOLS (D-186; OPEN_ITEMS A16, A17): when an action of the debug menu cannot be carried out,
// why, and in which section a new run would make it work; the pause screen put away while the debug menu is up. DEBUG
// ONLY, no game.bb logic of its own: the floors and presets are what CreateMap makes (game/event_floors.h,
// game/generation.h). Plain C++, no scene: tests/test_debug_rules.py runs it on the host.
//
// No action refuses without an answer: every debug command of game::Run returns a DebugReply, and the menu shows its
// reason (src/app/screens/debug_screen_util.h).

#include "game/generation.h"
#include "game/section.h"

#include <cstdint>

namespace game {

enum class DebugAction : std::uint8_t {
    None,
    Noclip, // switching it ON (switching off is never refused)
    JumpToFloor,
    SpawnEnemy,
    Kill,
    ForceEvent,    // one of the small floor events
    ForceSetPiece, // one of the set-piece presets
    JumpToEnding,
    Advance, // the next milestone
    PlayIntro,
    Skip,
};

enum class DebugRefusal : std::uint8_t {
    None,
    NotReady,        // no run is going
    Intro,           // the "SCP done" screen or the intro is up
    Sequence,        // an ending's white-out or the credits play
    DeathScreen,     // the death screen is up
    Dying,           // KillTimer > 0
    Noclip,          // kill: noclip cannot die
    MilestoneNoKill, // kill: the milestone chain keeps the player alive
    NeedsSecondArea,
    NeedsFirstArea,
    NoFloorBelow,  // no floor of CreateMap's range for the event below the player
    FloorNotInRun, // this run's map does not have the floor
    NoSuchFloor,   // no run of any section has it
    IntroNotLoaded,
    NothingToSkip,
    NoRunningEvent,
    EventNotReady,
    EventPastLast,
    MilestoneBusy,
    NoEnemy,
    NoRoomForEnemy,
    NoTestScene,
    NoRunToReturn,
    ViewFailed,
    Failed, // boot.log says more
    kCount
};

// The string-table key (strings/en.txt, ru.txt) of the reason shown on screen; "" for None.
const char *DebugRefusalKey(DebugRefusal refusal);

struct DebugReply {
    DebugRefusal refusal = DebugRefusal::None;
    int retrySection = -1;  // >= 0: a new run of this Section carries the action out (the menu asks first)
    bool retryHere = false; // that section is the one of the run now: only a restart is needed
    bool Ok() const { return refusal == DebugRefusal::None; }
};

// What a command carries out, to do it again after a restart in another section. `arg`: the floor, the index of the
// small event or of the set piece, or the ending (1, 2).
struct DebugRequest {
    DebugAction action = DebugAction::None;
    int arg = 0;
};

// The state of the run that decides.
struct DebugFacts {
    bool ready = false;
    bool intro = false;
    bool sequence = false; // white-out or credits
    bool deathScreen = false;
    bool dying = false;
    bool noclip = false;
    bool noKill = false; // the milestone chain's
};

// Refusals that come from what the run is doing, whatever the section.
DebugRefusal PhaseRefusal(DebugAction action, const DebugFacts &facts);

// PlayerFloor at the start of a run of `section` (game.bb:805-827).
int SectionStartFloor(Section section);
// Does the map of a run of `section` have a room on `floor` (game.bb:2543-2742)?
bool SectionHasFloor(Section section, int floor);

// A jump from floor `from` to floor `to` (not yet clamped to 0..kEndingSceneFloor). `inPlan`: the run's map has the
// clamped floor. `section`: the run's.
DebugReply CheckFloorJump(Section section, int from, int to, bool inPlan);

// --- the set pieces (game/debug_events.h forces them)
constexpr int kEventPresetCount = 11;

struct EventPreset {
    const char *name; // "ELEVATOR_START" ...
    int action;       // FloorActions(f)
    int timer;        // FloorTimer(f) as CreateMap writes it (NOTHING: 2)
    Room room;        // the room the original builds for the floor ABOVE the event's (game.bb:2562-2760: Select
                      // FloorActions(i+1))
    int fixedFloor;   // the event's own floor in the original (50, 92, 126, 127, 163), or 0: a floor of its range
    bool secondArea;  // a second-area event (CreateMap 2510-2541)
};

const EventPreset &EventPresetAt(int k);

// Where preset `k` can be forced in a run of `section` with the player on `playerFloor`.
struct SetPiecePlace {
    DebugRefusal refusal = DebugRefusal::None;
    int floor = -1; // the event's floor when refusal is None
};
SetPiecePlace PlaceSetPiece(int k, Section section, int playerFloor);

// The section whose new run can force preset `k` / small event `index` from its start; `current` is tried first. -1:
// none.
int SetPieceRetrySection(int k, Section current);
int SmallEventRetrySection(int index, Section current);
// Fills the retry fields of a reply that was refused for the place (area, floor); other refusals stay as they are.
DebugReply WithRetry(DebugRefusal refusal, int retrySection, Section current);

// --- the pause screen put away while the debug menu is up (A16)
// Opening the menu over the pause screen leaves the game's own pause (the menu holds the run itself), so that every
// tool works as from play; closing it brings the pause back, unless a tool moved the player or changed the world
// meanwhile: then the game goes on, and the result is seen.
class HeldPause {
  public:
    bool Hold(bool &paused) { // the menu opens: true if there was a pause to put away
        if (!paused) {
            return false;
        }
        paused = false;
        held_ = true;
        return true;
    }
    bool Drop() { // an action ends it for good: true if one was held (the caller then finishes it as a resume does)
        const bool was = held_;
        held_ = false;
        return was;
    }
    bool Return(bool &paused) { // the menu is closed: true if the pause is back
        if (!held_) {
            return false;
        }
        held_ = false;
        paused = true;
        return true;
    }
    bool Held() const { return held_; }
    void Reset() { held_ = false; } // a new run, or the run ended

  private:
    bool held_ = false;
};

} // namespace game
