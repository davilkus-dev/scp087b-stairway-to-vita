"""OB-045 (D-195, both balances): a monster that outlived its event goes once the player is two floors further.

src/game/leftover_enemies.h is compiled for the host and run over made-up states: it takes away only what no event can
reach any more, never a monster whose event still runs from where the player is, and leaves no variable naming a removed
enemy. CreateEnemy (enemy_loop.h) notes the floor and event; UpdateFloors says which one is running, and Run prunes
after it (the sources). Every part A event of the dispatcher is classed. Host only, nothing runs on a Vita.
"""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

HARNESS = r'''
#include "game/leftover_enemies.h"
#include <cstdio>
#include <new>
using namespace game;

static GameState s;

static void Reset() {
    s.~GameState();
    new (&s) GameState();
}
static int Make(int floor, int act) {
    const int h = s.enemies.Create();
    s.enemies.Get(h)->homeFloor = floor;
    s.enemies.Get(h)->homeAct = act;
    return h;
}
static void Prune(const char *name, int player) {
    s.PlayerFloor = player;
    int removed = 0;
    RemoveLeftoverEnemies(s, [&](int h) {
        ++removed;
        s.enemies.Delete(h);
    });
    std::printf("%s player=%d removed=%d left=%d curr=%d redmist=%d\n", name, player, removed, s.enemies.Size(),
                s.CurrEnemy, s.EnemyRedmist);
}

int main() {
    // a 173 that its trick never takes away
    Reset();
    s.plan.floorTimer[21] = 2;
    s.CurrEnemy = Make(21, ACT_TRICK1);
    Prune("trick_same", 21);
    Prune("trick_one", 22);
    Prune("trick_back", 19);
    Prune("trick_two", 23);
    // the running RUN: its mental stays however far the player gets
    Reset();
    s.plan.floorTimer[30] = 200;
    s.CurrEnemy = Make(30, ACT_RUN);
    Prune("run_running", 40);
    s.plan.floorTimer[30] = 0;
    Prune("run_over", 40);
    // two events and one CurrEnemy: the first one's mental is forgotten and goes, the second one's stays
    Reset();
    s.plan.floorTimer[30] = 200;
    s.plan.floorTimer[44] = 5;
    Make(30, ACT_RUN);
    s.CurrEnemy = Make(44, ACT_LIGHTS);
    Prune("forgotten", 45);
    // the transition's hunter, long past its floor
    Reset();
    s.plan.floorTimer[50] = 400;
    s.CurrEnemy = Make(50, ACT_TRANSITION);
    Prune("transition", 90);
    // the first ending's two, after the player was sent to the second area
    Reset();
    s.plan.floorTimer[127] = 5000;
    s.EnemyMental = Make(127, ACT_ENDING);
    s.EnemyRedmist = Make(127, ACT_ENDING);
    Prune("ending", 140);
    // the pair of GORIGHT: the event runs only on its floor, whatever its FloorTimer says
    Reset();
    s.plan.floorTimer[60] = 4100;
    s.EnemyRedmist = Make(60, ACT_GORIGHT);
    s.CurrEnemy = Make(60, ACT_GORIGHT);
    Prune("goright", 62);
    // SUDDEN_ATTACK only counts with the player on its floor
    Reset();
    s.plan.floorTimer[70] = 200;
    s.CurrEnemy = Make(70, ACT_SUDDEN_ATTACK);
    Prune("sudden", 72);
    // the debug spawner's enemies belong to no event
    Reset();
    s.CurrEnemy = Make(-1, 0);
    Prune("debug", 100);
    for (int a = 1; a < kActCount; ++a) {
        std::printf("RUNS %d %d\n", a, EventRunsFromAnyFloor(a) ? 1 : 0);
    }
    return 0;
}
'''


@unittest.skipIf(CXX is None, 'no C++ compiler')
class LeftoverEnemies(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory(prefix='leftover_') as tmp:
            src = Path(tmp) / 'h.cpp'
            src.write_text(HARNESS)
            exe = Path(tmp) / 'h'
            build = subprocess.run([CXX, '-std=c++17', '-O1', '-Wall', '-Wextra', f'-I{SRC}', str(src), '-o', str(exe)],
                                   capture_output=True, text=True)
            if build.returncode != 0:
                raise RuntimeError(build.stderr[-4000:])
            out = subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout.splitlines()
        cls.cases = {line.split(' ')[0]: dict(w.split('=') for w in line.split(' ')[1:])
                     for line in out if not line.startswith('RUNS ')}
        cls.runs = {int(line.split()[1]): line.split()[2] == '1' for line in out if line.startswith('RUNS ')}

    def removed(self, name):
        return int(self.cases[name]['removed']), int(self.cases[name]['left'])

    def test_it_goes_two_floors_further_and_not_before(self):
        for name in ('trick_same', 'trick_one', 'trick_back'):
            self.assertEqual(self.removed(name), (0, 1), name)
        self.assertEqual(self.removed('trick_two'), (1, 0))
        self.assertEqual(self.cases['trick_two']['curr'], '-1')      # no variable names a removed enemy

    def test_never_while_its_event_runs_from_any_floor(self):
        for name in ('run_running', 'transition'):
            self.assertEqual(self.removed(name), (0, 1), name)
        self.assertEqual(self.removed('ending'), (0, 2))
        self.assertEqual(self.removed('run_over'), (1, 0))

    def test_the_forgotten_one_of_two_events_goes(self):
        # player on 45: the first event's mental is 15 floors behind and nothing names it; the second's is one floor behind
        self.assertEqual(self.removed('forgotten'), (1, 1))

    def test_the_pair_of_goright_goes(self):
        self.assertEqual(self.removed('goright'), (2, 0))
        self.assertEqual(self.cases['goright']['redmist'], '-1')

    def test_events_of_the_players_floor_only_and_the_debug_spawner(self):
        self.assertEqual(self.removed('sudden'), (1, 0))
        self.assertEqual(self.removed('debug'), (0, 1))

    def test_every_part_a_event_is_classed(self):
        text = (SRC / 'game/update_floors.cpp').read_text(encoding='utf-8')
        part_a = text[:text.index('Part B, game.bb')]
        cases = re.findall(r'case (ACT_\w+):\s+// \d+-\d+', part_a)
        act = (SRC / 'game/act.h').read_text(encoding='utf-8')
        ids = {m.group(1): int(m.group(2)) for m in re.finditer(r'(ACT_\w+) = (\d+)', act)}
        from_anywhere = {c for c in cases if self.runs[ids[c]]}
        self.assertEqual(set(cases) - from_anywhere,
                         {'ACT_ELEVATOR_START', 'ACT_LIGHT', 'ACT_BROKENROOM', 'ACT_SUDDEN_ATTACK', 'ACT_ILLUSIONS',
                          'ACT_ILLUSIONS_2'})
        # and no event of part B alone is taken for one that runs from anywhere
        self.assertEqual({a for a, yes in self.runs.items() if yes}, {ids[c] for c in from_anywhere})

    def test_the_wiring(self):
        floors = (SRC / 'game/update_floors.cpp').read_text(encoding='utf-8')
        self.assertEqual(floors.count('s.eventFloor = i;'), 1)
        self.assertEqual(floors.count('s.eventFloor = s.PlayerFloor;'), 1)
        self.assertEqual(floors.count('s.eventFloor = -1;'), 2)
        loop = (SRC / 'game/enemy_loop.h').read_text(encoding='utf-8')
        self.assertIn('enemy.homeFloor = s.eventFloor;', loop)
        run = (SRC / 'game/run.cpp').read_text(encoding='utf-8')
        after = run[run.index('void Run::Impl::AfterFloors'):]
        self.assertLess(after.index('PruneLeftoverEnemies(g);'), after.index('UpdateGlimpses(g);'))
        self.assertNotIn('Rand', (SRC / 'game/leftover_enemies.h').read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main()
