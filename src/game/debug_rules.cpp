#include "game/debug_rules.h"

#include "game/act.h"
#include "game/event_floors.h"
#include "game/events/event_debug.h"

namespace game {
namespace {

// game.bb:2459-2537 (the actions, the timers) and 2562-2760 (the rooms). The room is the one the original builds at the
// floor ABOVE the event's: `Select FloorActions(i+1)` builds floor i.
const EventPreset kPresets[kEventPresetCount] = {
    {"ELEVATOR_START", ACT_ELEVATOR_START, 1, Room::MapElevator, 92, false},   // 2487, 2620
    {"ELEVATOR", ACT_ELEVATOR, 1, Room::Elevator, 0, false},                   // 2464, 2594
    {"ELEVATOR_END", ACT_ELEVATOR_END, 1, Room::MapElevatorEnd, 126, false},   // 2490, 2622
    {"173_2", ACT_173_2, 1, Room::Map22, 0, false},                            // 2469, 2576, 2602
    {"BIGSTAIRSROOM", ACT_BIGSTAIRSROOM, 1, Room::Map16, 0, false},            // 2506, 2600
    {"TRANSITION", ACT_TRANSITION, 1, Room::MapTransition, 50, false},         // 2484, 2614
    {"ILLUSIONS", ACT_ILLUSIONS, 1, Room::Map3A2, 0, true},                    // 2518, 2705
    {"ILLUSIONS_2", ACT_ILLUSIONS_2, 1, Room::Map4A2, 0, true},                // 2526, 2707
    {"ENDING (first area)", ACT_ENDING, 1, Room::MapEnding, 127, false},       // 2494, 2608
    {"ENDING_2 (second area)", ACT_ENDING_2, 1, Room::MapEndingA2, 163, true}, // 2530, 2713
    {"NOTHING", ACT_NOTHING, 2, Room::MapNothing, 0, false},                   // 2496, 2610
};

// `current` first, then the three sections in order.
template <class Fits> int FirstSection(Section current, const Fits &fits) {
    if (fits(current)) {
        return static_cast<int>(current);
    }
    for (int i = 0; i < kSectionCount; ++i) {
        if (fits(static_cast<Section>(i))) {
            return i;
        }
    }
    return -1;
}

} // namespace

const char *DebugRefusalKey(DebugRefusal refusal) {
    switch (refusal) {
    case DebugRefusal::None:
    case DebugRefusal::kCount:
        return "";
    case DebugRefusal::NotReady:
        return "ui.debug.why.not_ready";
    case DebugRefusal::Intro:
        return "ui.debug.why.intro";
    case DebugRefusal::Sequence:
        return "ui.debug.why.sequence";
    case DebugRefusal::DeathScreen:
        return "ui.debug.why.death";
    case DebugRefusal::Dying:
        return "ui.debug.why.dying";
    case DebugRefusal::Noclip:
        return "ui.debug.why.noclip";
    case DebugRefusal::MilestoneNoKill:
        return "ui.debug.why.no_kill";
    case DebugRefusal::NeedsSecondArea:
        return "ui.debug.why.needs_second";
    case DebugRefusal::NeedsFirstArea:
        return "ui.debug.why.needs_first";
    case DebugRefusal::NoFloorBelow:
        return "ui.debug.why.below";
    case DebugRefusal::FloorNotInRun:
        return "ui.debug.why.not_in_run";
    case DebugRefusal::NoSuchFloor:
        return "ui.debug.why.no_floor";
    case DebugRefusal::FallsToDeath:
        return "ui.debug.why.falls";
    case DebugRefusal::IntroNotLoaded:
        return "ui.debug.why.intro_assets";
    case DebugRefusal::NothingToSkip:
        return "ui.debug.why.nothing_to_skip";
    case DebugRefusal::NoRunningEvent:
        return "ui.debug.why.no_event";
    case DebugRefusal::EventNotReady:
        return "ui.debug.why.not_set_up";
    case DebugRefusal::EventPastLast:
        return "ui.debug.why.past_last";
    case DebugRefusal::MilestoneBusy:
        return "ui.debug.why.busy";
    case DebugRefusal::NoEnemy:
        return "ui.debug.why.no_enemy";
    case DebugRefusal::NoRoomForEnemy:
        return "ui.debug.why.no_room";
    case DebugRefusal::NoTestScene:
        return "ui.debug.why.no_scene";
    case DebugRefusal::NoRunToReturn:
        return "ui.debug.why.no_run_back";
    case DebugRefusal::ViewFailed:
        return "ui.debug.why.view";
    case DebugRefusal::Failed:
        return "ui.debug.why.failed";
    }
    return "ui.debug.why.failed";
}

DebugRefusal PhaseRefusal(DebugAction action, const DebugFacts &f) {
    if (!f.ready) {
        return DebugRefusal::NotReady;
    }
    // what each action cannot do without losing its effect (or saying nothing, as before D-186)
    bool intro = false, sequence = true, death = true, dying = false, kill = false;
    switch (action) {
    case DebugAction::Noclip:
        intro = true;
        break;
    case DebugAction::JumpToFloor: // during the intro the jump stays: the run starts there
    case DebugAction::ForceEvent:
        dying = true; // the restart of the death would undo it
        break;
    case DebugAction::SpawnEnemy:
        break;
    case DebugAction::Kill:
        dying = true;
        kill = true;
        break;
    case DebugAction::ForceSetPiece:
    case DebugAction::JumpToEnding:
    case DebugAction::Advance:
        intro = true;
        dying = true;
        break;
    case DebugAction::PlayIntro:
        death = false;
        break;
    case DebugAction::Skip:
    case DebugAction::None:
        return DebugRefusal::None;
    }
    if (intro && f.intro) {
        return DebugRefusal::Intro;
    }
    if (sequence && f.sequence) {
        return DebugRefusal::Sequence;
    }
    if (death && f.deathScreen) {
        return DebugRefusal::DeathScreen;
    }
    if (dying && f.dying) {
        return DebugRefusal::Dying;
    }
    if (kill && f.noclip) {
        return DebugRefusal::Noclip;
    }
    if (kill && f.noKill) {
        return DebugRefusal::MilestoneNoKill;
    }
    return DebugRefusal::None;
}

int SectionStartFloor(Section section) {
    // PlayerFloorAtY of the three start heights (game/run_start.h): -1, -98.5, -280.4
    return section == Section::Upper ? 0 : (section == Section::Lower ? 49 : kSecondAreaFirstFloor);
}

bool SectionHasFloor(Section section, int floor) {
    if (floor == kEndingSceneFloor) {
        return true; // 2742
    }
    if (floor >= kSecondAreaFirstFloor) {
        return floor <= kLastSecondAreaFloor; // every section builds the second area (2701)
    }
    if (IsSecondArea(section)) {
        return false;
    }
    return floor >= (IsLowerSector(section) ? 49 : 0) && floor <= kLastFirstAreaFloor;
}

bool FloorJumpFalls(Section section, int floor) {
    switch (floor) {
    case 0:
    case 126:
    case 128:
    case 129:
    case 140:
    case 164:
    case 165:
        return true;
    case 49:
        return IsLowerSector(section);
    default:
        return false;
    }
}

DebugReply CheckFloorJump(Section section, int from, int to, bool inPlan, bool shaftBelow) {
    DebugReply out;
    const int floor = to < 0 ? 0 : (to > kEndingSceneFloor ? kEndingSceneFloor : to);
    if (floor == from && to != from) {
        out.refusal = DebugRefusal::NoSuchFloor; // up from the top floor, down from the last
        return out;
    }
    if (inPlan) {
        if (shaftBelow || FloorJumpFalls(section, floor)) {
            out.refusal = DebugRefusal::FallsToDeath;
        }
        return out;
    }
    // another section is offered only if the jump works there
    const int retry = FirstSection(section, [floor](Section s) { return SectionHasFloor(s, floor) && !FloorJumpFalls(s, floor); });
    if (retry < 0) {
        const bool anywhere = FirstSection(section, [floor](Section s) { return SectionHasFloor(s, floor); }) >= 0;
        out.refusal = anywhere ? DebugRefusal::FallsToDeath : DebugRefusal::NoSuchFloor;
        return out;
    }
    return WithRetry(DebugRefusal::FloorNotInRun, retry, section);
}

const EventPreset &EventPresetAt(int k) {
    return kPresets[(k % kEventPresetCount + kEventPresetCount) % kEventPresetCount];
}

SetPiecePlace PlaceSetPiece(int k, Section section, int playerFloor) {
    const EventPreset &p = EventPresetAt(k);
    SetPiecePlace out;
    // These two are rooms only, and a forced one puts the player over nothing: the elevator's end room has no floor at
    // the landing point of floor 126, NOTHING is an empty shaft (OPEN_ITEMS A22, as the floor jumps to 126, 128, 129,
    // 164 and 165). No run of any section helps, so no restart is offered.
    if (p.action == ACT_ELEVATOR_END || p.action == ACT_NOTHING) {
        out.refusal = DebugRefusal::FallsToDeath;
        return out;
    }
    if (p.secondArea != IsSecondArea(section)) {
        out.refusal = p.secondArea ? DebugRefusal::NeedsSecondArea : DebugRefusal::NeedsFirstArea;
        return out;
    }
    // the floor: the event's own, or the first one below the player that CreateMap could give it
    const int f = p.fixedFloor != 0 ? p.fixedFloor : NextLegalEventFloor(p.action, playerFloor + 1);
    if (f < 0 || !EventFloorLegal(p.action, f) || f + 2 > kFloorAmount - 1) {
        out.refusal = DebugRefusal::NoFloorBelow;
        return out;
    }
    if (!SectionHasFloor(section, f)) {
        out.refusal = DebugRefusal::FloorNotInRun;
        return out;
    }
    out.floor = f;
    return out;
}

int SetPieceRetrySection(int k, Section current) {
    return FirstSection(
        current, [k](Section s) { return PlaceSetPiece(k, s, SectionStartFloor(s)).refusal == DebugRefusal::None; });
}

int SmallEventRetrySection(int index, Section current) {
    return FirstSection(current, [index](Section s) {
        const ForcedEvent at = PlaceForcedEvent(SectionStartFloor(s), index);
        return at.ok && SectionHasFloor(s, at.landingFloor) && SectionHasFloor(s, at.eventFloor);
    });
}

DebugReply WithRetry(DebugRefusal refusal, int retrySection, Section current) {
    DebugReply out;
    out.refusal = refusal;
    const bool place = refusal == DebugRefusal::NeedsSecondArea || refusal == DebugRefusal::NeedsFirstArea ||
                       refusal == DebugRefusal::NoFloorBelow || refusal == DebugRefusal::FloorNotInRun;
    if (place && retrySection >= 0) {
        out.retrySection = retrySection;
        out.retryHere = retrySection == static_cast<int>(current);
    }
    return out;
}

} // namespace game
