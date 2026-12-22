"""A16 and A17 (D-186): the debug menu never refuses without a word, and the pause it puts away comes back.

The real rules (src/game/debug_rules.cpp with the generation and the event tables, all plain C++) are compiled for the
host and asked: every action in every state of the run, every set piece and small event from every floor of every section,
every floor jump. For each "another section would do it" the offered section is generated as a run would and the action is
asked again from its start floor: a yes must succeed. The wiring that needs the scene, the pad and the screens (run.cpp,
app_flow.cpp, the debug screens) is held by text checks. Nothing here runs on a Vita.
"""
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
sys.path.insert(0, str(ROOT / 'tools'))
import check_strings  # noqa: E402
from assets import cli, mesh, paths, plan  # noqa: E402

CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

HARNESS = r'''
#include "core/blitz_primitives.h"
#include "game/debug_rules.h"
#include "game/events/event_debug.h"
#include "game/generation.h"
#include "game/player_floor.h"
#include "game/run_start.h"
#include <cstdio>
#include <cstring>
using namespace game;

static MapPlan plans[kSectionCount], work;

static const Section kSections[kSectionCount] = {Section::Upper, Section::Lower, Section::Second};
static const DebugAction kActions[] = {DebugAction::Noclip, DebugAction::JumpToFloor, DebugAction::SpawnEnemy,
    DebugAction::Kill, DebugAction::ForceEvent, DebugAction::ForceSetPiece, DebugAction::JumpToEnding,
    DebugAction::Advance, DebugAction::PlayIntro, DebugAction::Skip};
static const char *const kActionNames[] = {"noclip", "jump", "spawn", "kill", "event", "piece", "ending", "advance",
    "intro", "skip"};

static void Generate(int seed) {
    for (int s = 0; s < kSectionCount; ++s) {
        core::blitz::Random rng;
        rng.Seed(seed * 7919);
        plans[s] = MapPlan{};
        CreateMap(rng, kSections[s], plans[s]);
    }
}
static bool Has(Section s, int floor) { return plans[static_cast<int>(s)].floors[floor].room != Room::None; }

int main() {
    // the refusals and their string keys
    for (int r = 0; r < static_cast<int>(DebugRefusal::kCount); ++r) {
        std::printf("KEY %d %s\n", r, DebugRefusalKey(static_cast<DebugRefusal>(r)));
    }
    // what the run is doing: one fact at a time
    for (int a = 0; a < 10; ++a) {
        const char *facts[] = {"none", "unready", "intro", "sequence", "death", "dying", "noclip", "nokill"};
        for (int f = 0; f < 8; ++f) {
            DebugFacts x;
            x.ready = f != 1;
            x.intro = f == 2; x.sequence = f == 3; x.deathScreen = f == 4;
            x.dying = f == 5; x.noclip = f == 6; x.noKill = f == 7;
            std::printf("PHASE %s %s %d\n", kActionNames[a], facts[f], static_cast<int>(PhaseRefusal(kActions[a], x)));
        }
    }
    // the floors each section builds, and the start floors
    int floorMismatch = 0;
    for (int seed = 1; seed <= 40; ++seed) {
        Generate(seed);
        for (int s = 0; s < kSectionCount; ++s) {
            for (int n = 0; n <= kFloorAmount; ++n) {
                floorMismatch += SectionHasFloor(kSections[s], n) != Has(kSections[s], n);
            }
        }
    }
    std::printf("FLOORS mismatch=%d\n", floorMismatch);
    std::printf("START %d %d %d\n", PlayerFloorAtY(-1.0f) == SectionStartFloor(Section::Upper),
                PlayerFloorAtY(kLowerY) == SectionStartFloor(Section::Lower),
                PlayerFloorAtY(kSecondY + 0.1f) == SectionStartFloor(Section::Second));

    // the owner's case: ending 2 from a first-area run; ending 1 from the second area
    Generate(3);
    for (int s = 0; s < kSectionCount; ++s) {
        for (int k = 8; k <= 9; ++k) {
            const Section sec = kSections[s];
            const SetPiecePlace at = PlaceSetPiece(k, sec, SectionStartFloor(sec) + 3);
            const DebugReply reply = WithRetry(at.refusal, SetPieceRetrySection(k, sec), sec);
            std::printf("ENDING %d %d refusal=%d floor=%d retry=%d here=%d\n", k - 7, s, static_cast<int>(at.refusal),
                        at.floor, reply.retrySection, reply.retryHere ? 1 : 0);
        }
    }

    // every set piece and small event from every floor of every section: a yes to the offered section must succeed
    int pieces = 0, pieceRetries = 0, pieceBad = 0, pieceNoAnswer = 0, pieceFalls = 0;
    int events = 0, eventRetries = 0, eventBad = 0, eventNoAnswer = 0;
    for (int seed = 1; seed <= 12; ++seed) {
        Generate(seed);
        for (int s = 0; s < kSectionCount; ++s) {
            const Section sec = kSections[s];
            for (int player = 0; player <= kEndingSceneFloor; ++player) {
                for (int k = 0; k < kEventPresetCount; ++k) {
                    const SetPiecePlace at = PlaceSetPiece(k, sec, player);
                    ++pieces;
                    if (at.refusal == DebugRefusal::None) {
                        continue;
                    }
                    const int retry = SetPieceRetrySection(k, sec);
                    const int action = EventPresetAt(k).action; // the two that drop the player to death (A22)
                    if (action == ACT_ELEVATOR_END || action == ACT_NOTHING) {
                        ++pieceFalls;
                        pieceBad += at.refusal != DebugRefusal::FallsToDeath || retry >= 0;
                        continue;
                    }
                    if (retry < 0) { ++pieceNoAnswer; continue; }
                    ++pieceRetries;
                    const SetPiecePlace again = PlaceSetPiece(k, kSections[retry], SectionStartFloor(kSections[retry]));
                    pieceBad += again.refusal != DebugRefusal::None || !Has(kSections[retry], again.floor);
                }
                for (int k = 0; k < kDebugEventCount; ++k) {
                    work = plans[s];
                    const ForcedEvent f = ForceEventOnPlan(work, player, k);
                    ++events;
                    if (f.ok) {
                        continue;
                    }
                    const int retry = SmallEventRetrySection(k, sec);
                    if (retry < 0) { ++eventNoAnswer; continue; }
                    ++eventRetries;
                    work = plans[retry];
                    eventBad += !ForceEventOnPlan(work, SectionStartFloor(kSections[retry]), k).ok;
                }
            }
        }
    }
    std::printf("PIECES asked=%d retries=%d bad=%d none=%d falls=%d\n", pieces, pieceRetries, pieceBad, pieceNoAnswer, pieceFalls);
    std::printf("EVENTS asked=%d retries=%d bad=%d none=%d\n", events, eventRetries, eventBad, eventNoAnswer);

    // every floor jump of every section
    Generate(5);
    int jumps = 0, jumpBad = 0;
    for (int s = 0; s < kSectionCount; ++s) {
        const Section sec = kSections[s];
        for (int to = -10; to <= kFloorAmount; ++to) {
            const int floor = to < 0 ? 0 : (to > kEndingSceneFloor ? kEndingSceneFloor : to);
            const bool shaft = floor > 0 && plans[s].floors[floor - 1].room == Room::MapNothing;
            const DebugReply r = CheckFloorJump(sec, 141, to, Has(sec, floor), shaft);
            ++jumps;
            const bool anywhere = Has(Section::Upper, floor) || Has(Section::Lower, floor) || Has(Section::Second, floor);
            bool survivable = false;
            for (int k = 0; k < kSectionCount; ++k) survivable |= Has(kSections[k], floor) && !FloorJumpFalls(kSections[k], floor);
            if (r.Ok()) jumpBad += !Has(sec, floor) || shaft || FloorJumpFalls(sec, floor);
            else if (r.refusal == DebugRefusal::FloorNotInRun) jumpBad += r.retrySection < 0 || !Has(kSections[r.retrySection], floor) || FloorJumpFalls(kSections[r.retrySection], floor);
            else if (r.refusal == DebugRefusal::FallsToDeath) jumpBad += !anywhere || (Has(sec, floor) ? !(shaft || FloorJumpFalls(sec, floor)) : survivable);
            else jumpBad += r.refusal != DebugRefusal::NoSuchFloor || anywhere;
        }
    }
    std::printf("JUMPS asked=%d bad=%d\n", jumps, jumpBad);
    const DebugReply top = CheckFloorJump(Section::Upper, 0, -1, true, false), bottom = CheckFloorJump(Section::Upper, 200, 201, true, false);
    const DebugReply low = CheckFloorJump(Section::Lower, 49, 48, false, false);
    // the owner's four (A22), and a shaft that a forced event made
    for (int to : {128, 129, 164, 165}) {
        std::printf("SHAFT %d %d %d\n", to, static_cast<int>(CheckFloorJump(Section::Upper, 1, to, true, false).refusal),
                    static_cast<int>(CheckFloorJump(Section::Second, 141, to, to >= 164, false).refusal));
    }
    std::printf("FORCED %d\n", static_cast<int>(CheckFloorJump(Section::Upper, 1, 61, true, true).refusal));
    std::printf("EDGES %d %d low=%d,%d,%d\n", static_cast<int>(top.refusal), static_cast<int>(bottom.refusal),
                static_cast<int>(low.refusal), low.retrySection, low.retryHere ? 1 : 0);

    // only a refusal for the place offers a restart
    const DebugReply dying = WithRetry(DebugRefusal::Dying, 0, Section::Upper);
    const DebugReply below = WithRetry(DebugRefusal::NoFloorBelow, 0, Section::Upper);
    std::printf("RETRY dying=%d below=%d,%d\n", dying.retrySection, below.retrySection, below.retryHere ? 1 : 0);

    // the pause that the menu puts away
    {
        HeldPause p; bool paused = false;
        std::printf("PAUSE play hold=%d return=%d paused=%d\n", p.Hold(paused), p.Return(paused), paused);
        paused = true;
        const bool hold = p.Hold(paused);
        std::printf("PAUSE menu hold=%d paused=%d held=%d", hold, paused, p.Held());
        const bool again = p.Hold(paused); // the menu opened a second time (the test scene was up): still held
        const bool back = p.Return(paused);
        std::printf(" again=%d held=%d return=%d paused=%d once=%d\n", again, again || !back, back, paused, p.Return(paused));
        p.Hold(paused);
        const bool drop = p.Drop(), dropTwice = p.Drop();
        const bool after = p.Return(paused);
        std::printf("PAUSE action drop=%d twice=%d return=%d paused=%d\n", drop, dropTwice, after, paused);
        paused = true; p.Hold(paused); p.Reset();
        const bool reset = p.Return(paused);
        std::printf("PAUSE newrun return=%d paused=%d\n", reset, paused);
    }
    return 0;
}
'''


def compile_and_run():
    with tempfile.TemporaryDirectory(prefix='debugrules_') as tmp:
        src = Path(tmp) / 'h.cpp'
        src.write_text(HARNESS)
        exe = Path(tmp) / 'h'
        cmd = [CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', '-ffp-contract=off', f'-I{SRC}', str(src),
               str(SRC / 'game' / 'debug_rules.cpp'), str(SRC / 'game' / 'event_floors.cpp'),
               str(SRC / 'game' / 'events' / 'event_debug.cpp'), str(SRC / 'game' / 'generation.cpp'),
               str(SRC / 'game' / 'act.cpp'), str(SRC / 'core' / 'blitz_primitives.cpp'), '-o', str(exe)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            raise RuntimeError(r.stderr[-4000:])
        return subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout.splitlines()


# DebugRefusal in the order of the header
NAMES = ['None', 'NotReady', 'Intro', 'Sequence', 'DeathScreen', 'Dying', 'Noclip', 'MilestoneNoKill', 'NeedsSecondArea',
         'NeedsFirstArea', 'NoFloorBelow', 'FloorNotInRun', 'NoSuchFloor', 'FallsToDeath', 'IntroNotLoaded', 'NothingToSkip',
         'NoRunningEvent', 'EventNotReady', 'EventPastLast', 'MilestoneBusy', 'NoEnemy', 'NoRoomForEnemy', 'NoTestScene',
         'NoRunToReturn', 'ViewFailed', 'Failed']


class TestTheRules(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if CXX is None:
            raise unittest.SkipTest('no host C++ compiler')
        cls.out = compile_and_run()

    def lines(self, head):
        return [line.split()[1:] for line in self.out if line.split()[0] == head]

    def test_every_refusal_has_a_text_in_both_languages(self):
        header = (SRC / 'game' / 'debug_rules.h').read_text(encoding='utf-8')
        enum = header[header.index('enum class DebugRefusal'):]
        declared = re.findall(r'^\s+(\w+),', enum[:enum.index('};')], re.M)
        self.assertEqual(declared, NAMES)  # kCount, the last one, has no comma
        en = check_strings.parse((ROOT / 'assets/strings/en.txt').read_bytes())
        ru = check_strings.parse((ROOT / 'assets/strings/ru.txt').read_bytes())
        keys = self.lines('KEY')
        self.assertEqual(len(keys), len(NAMES))
        for row in keys[1:]:
            self.assertIn(row[1], en, NAMES[int(row[0])])
            self.assertIn(row[1], ru, NAMES[int(row[0])])

    def test_what_the_run_is_doing(self):
        got = {}
        for action, fact, refusal in self.lines('PHASE'):
            got.setdefault(action, {})[fact] = NAMES[int(refusal)]
        refused = {action: {f: r for f, r in facts.items() if r != 'None'} for action, facts in got.items()}
        unready = {'unready': 'NotReady'}
        screens = {'sequence': 'Sequence', 'death': 'DeathScreen'}
        piece = dict(unready, intro='Intro', dying='Dying', **screens)
        self.assertEqual(refused, {
            'noclip': dict(unready, intro='Intro', **screens),
            'jump': dict(unready, dying='Dying', **screens),
            'spawn': dict(unready, **screens),
            'kill': dict(unready, dying='Dying', noclip='Noclip', nokill='MilestoneNoKill', **screens),
            'event': dict(unready, dying='Dying', **screens),
            'piece': piece, 'ending': piece, 'advance': piece,
            'intro': dict(unready, sequence='Sequence'),
            'skip': unready,
        })

    def test_the_sections_build_the_floors_the_rules_say(self):
        self.assertEqual(self.lines('FLOORS'), [['mismatch=0']])
        self.assertEqual(self.lines('START'), [['1', '1', '1']])

    def test_ending_2_from_the_first_area_asks_for_the_second(self):
        rows = {(int(r[0]), int(r[1])): dict(p.split('=') for p in r[2:]) for r in self.lines('ENDING')}
        second = str(NAMES.index('NeedsSecondArea'))
        first = str(NAMES.index('NeedsFirstArea'))
        for section in (0, 1):
            self.assertEqual(rows[(2, section)], {'refusal': second, 'floor': '-1', 'retry': '2', 'here': '0'})
            self.assertEqual(rows[(1, section)]['floor'], '127')
        self.assertEqual(rows[(2, 2)]['floor'], '163')
        self.assertEqual(rows[(1, 2)], {'refusal': first, 'floor': '-1', 'retry': '0', 'here': '0'})

    def test_every_offered_restart_works(self):
        for head in ('PIECES', 'EVENTS'):
            (row,) = self.lines(head)
            values = {k: int(v) for k, v in (p.split('=') for p in row)}
            self.assertGreater(values['retries'], 100, head)
            self.assertEqual((values['bad'], values['none']), (0, 0), head)
            if head == 'PIECES':  # ELEVATOR_END and NOTHING: refused from every floor of every section of every map
                self.assertEqual(values['falls'], 12 * 3 * 201 * 2)

    def test_floor_jumps(self):
        (row,) = self.lines('JUMPS')
        self.assertEqual(row[1], 'bad=0')
        no_floor = str(NAMES.index('NoSuchFloor'))
        not_in_run = NAMES.index('FloorNotInRun')
        self.assertEqual(self.lines('EDGES'), [[no_floor, no_floor, f'low={not_in_run},0,0']])
        falls = str(NAMES.index('FallsToDeath'))
        self.assertEqual(self.lines('SHAFT'), [[n, falls, falls] for n in ('128', '129', '164', '165')])
        self.assertEqual(self.lines('FORCED'), [[falls]])

    def test_only_a_refusal_for_the_place_offers_a_restart(self):
        self.assertEqual(self.lines('RETRY'), [['dying=-1', 'below=0,1']])

    def test_the_pause_put_away(self):
        self.assertEqual([' '.join(r) for r in self.lines('PAUSE')], [
            'play hold=0 return=0 paused=0',
            'menu hold=1 paused=0 held=1 again=0 held=0 return=1 paused=1 once=0',
            'action drop=1 twice=0 return=0 paused=0',
            'newrun return=0 paused=0',
        ])


# Every floor's landing point, dropped on: the real TeleportToFloor (death_loop.h), the real collision (engine/collision,
# engine/scene) on the room meshes of the original, placed as CreateFloor places them, and the fall rule of
# player_loop.h (game.bb:1216-1246). The harness prints the jumps that kill; FloorJumpFalls must name exactly those.
DROP_HARNESS = r'''
#include "engine/assets/bytes.h"
#include "engine/assets/mesh_entry.h"
#include "engine/collision/mesh_collider.h"
#include "engine/collision/world.h"
#include "engine/scene/scene.h"
#include "game/collision_types.h"
#include "game/death_loop.h"
#include "game/debug_rules.h"
#include "game/event_floors.h"
#include "game/floor_placement.h"
#include "game/generation.h"
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
using namespace game;

static std::map<std::string, std::unique_ptr<collision::MeshCollider>> colliders;

struct Host {
    scene::Scene &scene;
    void EntityType(scene::EntityId e, int type) { scene.EntityType(e, type); }
    void PositionEntity(scene::EntityId e, float x, float y, float z) { scene.PositionEntity(e, x, y, z); }
};

static bool Load(const char *list) {
    std::ifstream in(list);
    std::string name, path;
    unsigned meta0 = 0, meta1 = 0;
    while (in >> name >> path >> meta0 >> meta1) {
        std::ifstream file(path, std::ios::binary);
        std::vector<unsigned char> data((std::istreambuf_iterator<char>(file)), {});
        assets::Entry entry{};
        entry.type = 4;
        entry.dataSize = static_cast<std::uint32_t>(data.size());
        entry.meta0 = meta0;
        entry.meta1 = meta1;
        assets::MeshView view;
        if (assets::ParseMesh(entry, data.data(), data.size(), view) != assets::ParseStatus::Ok) return false;
        std::vector<std::vector<float>> positions(view.surfaceCount);
        std::vector<std::vector<std::uint16_t>> indices(view.surfaceCount);
        std::vector<collision::SurfaceSource> sources(view.surfaceCount);
        for (unsigned i = 0; i < view.surfaceCount; ++i) {
            const assets::MeshSurfaceRecord r = view.Surface(i);
            for (unsigned v = 0; v < r.vertexCount; ++v)
                for (int c = 0; c < 3; ++c) positions[i].push_back(assets::ReadF32(data.data() + r.vertexOffset + v * r.stride + 4 * c));
            for (unsigned k = 0; k < r.triangleCount * 3; ++k) indices[i].push_back(assets::ReadU16(data.data() + r.indexOffset + 2 * k));
            sources[i].positions = positions[i].data();
            sources[i].vertexCount = r.vertexCount;
            sources[i].indices = indices[i].data();
            sources[i].triangleCount = r.triangleCount;
        }
        auto collider = std::make_unique<collision::MeshCollider>();
        if (collider->Build(sources.data(), view.surfaceCount)) colliders[name] = std::move(collider);
        else colliders[name] = nullptr; // an empty mesh (mapnothing)
    }
    return !colliders.empty();
}

// Does TeleportToFloor(num) on the rooms of `plan` kill? -1: a room has no mesh.
static int Drop(const MapPlan &plan, int num) {
    auto scene = std::make_unique<scene::Scene>();
    auto world = std::make_unique<collision::World>(*scene);
    SetupCollisions(*world);
    for (int f = num > 6 ? num - 6 : 0; f < num + 10 && f <= kEndingSceneFloor; ++f) {
        if (plan.floors[f].room == Room::None) continue;
        const auto found = colliders.find(RoomName(plan.floors[f].room));
        if (found == colliders.end()) { std::printf("NO MESH %s\n", RoomName(plan.floors[f].room)); return -1; }
        if (!found->second) continue;
        const scene::EntityId room = scene->CreatePivot();
        scene::ModelGeometry geometry;
        geometry.collider = found->second.get();
        geometry.restBox = found->second->VertexBox();
        geometry.hasRestBox = true;
        scene->SetModelGeometry(room, geometry);
        scene->EntityType(room, hit_map);
        const FloorPlacement p = PlaceFloor(f);
        if (p.turnYaw != 0.0f) scene->TurnEntity(room, 0.0f, p.turnYaw, 0.0f);
        scene->PositionEntity(room, p.x, p.y, p.z);
    }
    static GameState state;
    state.collider = scene->CreatePivot();
    scene->EntityRadius(state.collider, state.ColliderXRadius, state.ColliderYRadius);
    Host host{*scene};
    TeleportToFloor(state, host, num);
    float speed = 0.0f;
    bool dead = false;
    int onFloor = 0;
    for (int tick = 0; tick < 600 && !dead && onFloor < 30; ++tick) {
        speed -= 0.004f;
        scene->MoveEntity(state.collider, 0.0f, speed, 0.0f);
        bool floor = false;
        for (int i = 1; i <= world->CountCollisions(state.collider); ++i)
            floor |= world->CollisionY(state.collider, i) < scene->EntityY(state.collider) - 0.1f;
        if (speed < -0.18f) dead = true;
        if (floor) {
            if (speed < -0.11f) dead = true;
            speed = 0.0f;
            ++onFloor;
        }
        world->UpdateWorld();
    }
    return dead ? 1 : 0;
}

// The set pieces (game/debug_events.cpp forces them): every floor a force can choose, with the preset's room swapped in
// at the floor above as the force does it.
static void DropSetPieces(const MapPlan &plan, Section section, int &drops) {
    static MapPlan forced;
    for (int k = 0; k < kEventPresetCount; ++k) {
        const EventPreset &p = EventPresetAt(k);
        if (p.secondArea != IsSecondArea(section)) continue;
        std::set<int> floors;
        for (int from = 0; from <= kEndingSceneFloor; ++from) {
            const int f = p.fixedFloor != 0 ? p.fixedFloor : NextLegalEventFloor(p.action, from + 1);
            if (f >= 0 && EventFloorLegal(p.action, f) && f + 2 <= kFloorAmount - 1 && SectionHasFloor(section, f))
                floors.insert(f);
        }
        const bool refused = PlaceSetPiece(k, section, SectionStartFloor(section)).refusal == DebugRefusal::FallsToDeath;
        for (const int f : floors) {
            if (plan.floors[f].room == Room::None) continue; // the force refuses
            forced = plan;
            forced.floors[f - 1].room = p.room;
            const int dead = Drop(forced, f);
            ++drops;
            std::printf("PIECE|%s|%d|%d|%d\n", p.name, f, dead, refused ? 1 : 0);
        }
    }
}

int main(int, char **argv) {
    if (!Load(argv[1])) return 1;
    const Section sections[kSectionCount] = {Section::Upper, Section::Lower, Section::Second};
    static MapPlan plan;
    int drops = 0;
    for (int s = 0; s < kSectionCount; ++s) {
        for (int seed = 1; seed <= 6; ++seed) {
            core::blitz::Random rng;
            rng.Seed(seed * 7919);
            plan = MapPlan{};
            CreateMap(rng, sections[s], plan);
            for (int num = 0; num <= kEndingSceneFloor; ++num) {
                if (plan.floors[num].room == Room::None) continue;
                const int dead = Drop(plan, num);
                if (dead < 0) return 1;
                ++drops;
                if ((dead == 1) != FloorJumpFalls(sections[s], num)) std::printf("WRONG section %d floor %d seed %d dead %d\n", s, num, seed, dead);
            }
            if (seed <= 2) DropSetPieces(plan, sections[s], drops);
        }
    }
    std::printf("DROPS %d\n", drops);
    return 0;
}
'''

DROP_SOURCES = ['engine/collision/mesh_collider.cpp', 'engine/collision/collision.cpp', 'engine/collision/world.cpp',
                'engine/scene/scene.cpp', 'engine/scene/brush.cpp', 'engine/scene/camera.cpp', 'engine/scene/frustum.cpp',
                'engine/anim/anim_instance.cpp', 'engine/anim/skin_model.cpp', 'engine/assets/mesh_entry.cpp',
                'game/debug_rules.cpp', 'game/event_floors.cpp', 'game/events/event_debug.cpp', 'game/floor_placement.cpp',
                'game/generation.cpp', 'game/act.cpp', 'core/blitz_primitives.cpp']


class EveryTexture(frozenset):
    """The converter checks a model's texture names against the packed textures; the drop only needs the triangles."""

    def __contains__(self, name):
        return True


@unittest.skipUnless(CXX and plan.GAME_DIR.is_dir(), 'needs a host C++ compiler and reference/original')
class TestTheJumpsThatKill(unittest.TestCase):
    def test_the_refused_floors_are_exactly_the_ones_that_kill(self):
        disk = frozenset(cli._media_files(plan.GAME_DIR))
        on_disk = {paths.normalise(p.relative_to(plan.GAME_DIR).as_posix()): p
                   for p in plan.GAME_DIR.rglob('*') if p.is_file()}
        table = read('game/generation.cpp')
        table = table[table.index('kRoomNames[] = {'):]
        names = re.findall(r'"(gfx/[^"]+)"', table[:table.index('};')])
        self.assertGreaterEqual(len(names), 40)
        with tempfile.TemporaryDirectory(prefix='drop_') as tmp:
            tmp = Path(tmp)
            lines = []
            for n, name in enumerate(names):
                file = on_disk[name]
                entry = mesh.convert_bytes(file.read_bytes(), file.relative_to(plan.GAME_DIR).as_posix(), 'LoadMesh',
                                           EveryTexture(), disk)
                (tmp / f'{n}.m').write_bytes(entry['data'])
                lines.append(f"{name} {tmp / f'{n}.m'} {entry['meta0']} {entry['meta1']}")
            (tmp / 'list').write_text('\n'.join(lines) + '\n')
            (tmp / 'h.cpp').write_text(DROP_HARNESS)
            exe = tmp / 'h'
            cmd = [CXX, '-std=c++17', '-O1', '-ffp-contract=off', f'-I{SRC}', str(tmp / 'h.cpp')]
            cmd += [str(SRC / s) for s in DROP_SOURCES] + ['-o', str(exe)]
            r = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr[-4000:])
            done = subprocess.run([str(exe), str(tmp / 'list')], capture_output=True, text=True)
            out = done.stdout
            self.assertEqual(done.returncode, 0, out[-2000:] + done.stderr[-2000:])
        self.assertNotIn('WRONG', out)
        self.assertNotIn('NO MESH', out)
        self.assertRegex(out, r'DROPS \d{3,}')
        # the set pieces (OPEN_ITEMS A22): ELEVATOR_END and NOTHING drop the player to death on every floor they could be
        # forced to, and they are exactly the ones the menu refuses
        pieces = [line.split('|') for line in out.splitlines() if line.startswith('PIECE|')]
        names_seen = {p[1] for p in pieces}
        self.assertEqual(len(names_seen), 11, names_seen)
        deadly = {'ELEVATOR_END', 'NOTHING'}
        for _, name, floor, dead, refused in pieces:
            self.assertEqual((dead, refused), ('1', '1') if name in deadly else ('0', '0'), f'{name} on floor {floor}')


def read(rel):
    return (SRC / rel).read_text(encoding='utf-8')


def body(text, signature):
    start = text.index(signature)
    return text[start:text.index('\n}\n', start)]


def member(text, signature):
    start = text.index(signature)
    return text[start:text.index('\n    }\n', start)]


class TestTheRunAnswers(unittest.TestCase):
    COMMANDS = ('DebugJumpToFloor', 'DebugSpawnEnemy', 'DebugKill', 'DebugForceSetPiece', 'DebugJumpToEnding',
                'DebugAdvanceEvent', 'DebugPlayIntro', 'DebugSkipSequence', 'DebugForceEvent', 'DebugSetNoclip')

    def test_no_debug_command_of_the_run_is_void(self):
        run = read('game/run.cpp')
        for name in self.COMMANDS:
            self.assertRegex(run, rf'\nDebugReply Run::{name}\(', name)
            text = body(run, f'DebugReply Run::{name}(')
            self.assertNotRegex(text, r'\breturn;', f'{name} returns without an answer')

    def test_the_tools_that_change_the_world_end_a_held_pause(self):
        run = read('game/run.cpp')
        for name in ('DebugJumpToFloor', 'DebugSpawnEnemy', 'DebugKill', 'DebugForceSetPiece', 'DebugAdvanceEvent',
                     'DebugPlayIntro', 'DebugForceEvent'):
            self.assertIn('DropHeldPause();', body(run, f'DebugReply Run::{name}('), name)
        # noclip is a mode, not an event: the pause comes back with it
        self.assertNotIn('DropHeldPause', body(run, 'DebugReply Run::DebugSetNoclip('))
        self.assertIn('heldPause.Reset();', body(run, 'void Run::Impl::StartRun('))
        self.assertIn('heldPause.Reset();', body(run, 'void Run::EndRun()'))

    def test_the_voices_stay_paused_while_a_pause_is_held(self):
        run = read('game/run.cpp')
        self.assertIn('d.audio.SetGamePaused(suspended || d.state.IsPaused || d.heldPause.Held());', run)
        self.assertIn('d.audio.SetGamePaused(true);', body(run, 'bool Run::DebugReturnPause()'))
        hold = body(run, 'bool Run::DebugHoldPause()')
        for forbidden in ('SetGamePaused', 'PublishFrame', 'pauseBlur.Reset', 'EndPause', 'Tick('):
            self.assertNotIn(forbidden, hold)  # no sound, no frame and no jump of the blur between the two menus


class TestTheFlow(unittest.TestCase):
    flow = read('app/app_flow.cpp')

    def before(self, text, first, second):
        self.assertLess(text.index(first), text.index(second), f'{first} must come before {second}')

    def test_the_run_is_frozen_before_the_pause_is_left(self):
        text = member(self.flow, 'void OpenDebugMenu(')
        self.before(text, 'FreezeRun(true)', 'DebugHoldPause()')
        self.assertIn('state == AppState::Pause', text)

    def test_the_pause_is_back_before_the_run_is_let_go(self):
        self.before(member(self.flow, 'void CloseDebugMenu('), 'ReturnHeldPause(api)', 'FreezeRun(false)')
        self.assertIn('api.tools.TestMode()', member(self.flow, 'bool ReturnHeldPause('))

    def test_select_start(self):
        start = self.flow.index('if (event == debug::ComboEvent::Disable)')
        text = self.flow[start:self.flow.index('if (event == debug::ComboEvent::Enable && canOpen', start)]
        self.before(text, 'host.DebugDisable()', 'CloseDebugMenu(api)')
        self.assertIn('return wasOpen || back;', text)
        disable = body(read('debug/render_test.cpp'), 'void RenderTest::Impl::DisableDebug()')
        self.assertNotIn('FreezeRun', disable)
        self.assertNotIn('menuOpen = false', disable)

    def test_a_suspend_does_not_pause_the_test_scene(self):
        text = body(self.flow, 'void AppFlow::OnResume()')
        self.assertIn('d.host.RunPhase() == game::Run::Phase::Playing', text)
        self.assertIn('!d.host.DebugApi().state.menuOpen', text)


class TestTheScreensShowTheAnswer(unittest.TestCase):
    REPLIES = ('SetNoclip', 'JumpToFloor', 'SpawnEnemy', 'KillPlayer', 'ForceEvent', 'ForceSetPiece', 'JumpToEnding',
               'AdvanceEvent', 'PlayIntro', 'SkipSequence', 'EnterTestMode', 'LeaveTestMode', 'SetView')

    def test_no_screen_throws_an_answer_away(self):
        for path in sorted((SRC / 'app' / 'screens').glob('debug_*.cpp')):
            text = path.read_text(encoding='utf-8')
            for name in self.REPLIES:
                for match in re.finditer(rf'tools\.{name}\(', text):
                    statement = text[max(text.rfind(c, 0, match.start()) for c in ';{}') + 1:match.start()]
                    self.assertTrue('return' in statement or 'Answer(' in statement,
                                    f'{path.name}: the answer of {name} is not shown')

    def test_a_notice_has_one_button_and_a_question_two(self):
        helper = read('app/screens/debug_screen_util.h')
        self.assertIn('spec.no.clear();', helper)
        self.assertIn('tools.RestartThen(section, request);', helper)
        dialog = read('engine/ui/screen.cpp')
        self.assertIn('if (!spec_.no.empty()) {', dialog)
        self.assertIn('page_.SetFocus(spec_.focusYes || spec_.no.empty() ? 0 : 1);', dialog)

    def test_the_action_waits_for_the_new_runs_first_tick(self):
        host = read('debug/render_test.cpp')
        tick = body(host, 'void RenderTest::Impl::TickRun(')
        self.assertLess(tick.index('gameRun->Tick(gin);'), tick.index('CarryOutPending();'))
        then = body(host, 'void RenderTest::Impl::RestartThen(')
        self.assertLess(then.index('StartGameRun('), then.index('pendingRequest = then;'))


if __name__ == '__main__':
    unittest.main()
