"""The Settings row "Classic balance" (D-195): the real Settings screen, menu toolkit and save data, compiled for the host.

Checked: the default is the rebalanced column; the row changes the setting from the main menu and it survives a restart
(written on leaving, read back from the save file); a save written before the row existed loads and gives rebalanced;
in the pause menu the row is grayed out, shows the run's state and nothing changes it. And Run::StartRun takes the run's
column from the setting (the source). Host only, nothing runs on a Vita.
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
CXX = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')

HARNESS = r'''
#include "app/screen_registry.h"
#include "core/save_data.h"
#include "core/string_table.h"
#include "engine/ui/screen.h"
#include "game/balance.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

struct Services : app::Services {
    bool inGame = false;
    void RequestPlay(game::Section) override {}
    debug::DebugAccess DebugApi() override { std::abort(); } // the Settings page does not ask for it
    bool Russian() const override { return false; }
    void SetRussian(bool) override {}
    void Log(const char *) override {}
    bool InGame() const override { return inGame; }
    void ResumeGame() override {}
    void QuitToMenu() override {}
};

// The save files: what the writer thread would put on the card.
struct Storage : core::SaveStorage {
    std::vector<std::uint8_t> file[2];
    core::ReadStatus Read(int slot, std::uint8_t *buffer, std::size_t capacity, std::size_t &got) override {
        got = file[slot].size() < capacity ? file[slot].size() : capacity;
        if (got == 0) return core::ReadStatus::Missing;
        std::memcpy(buffer, file[slot].data(), got);
        return core::ReadStatus::Ok;
    }
    bool Write(int slot, const std::uint8_t *data, std::size_t size) override {
        file[slot].assign(data, data + size);
        return true;
    }
};
static Storage storage;
static core::SaveSlots slots;
struct Sink : core::SaveSink {
    void Submit(const core::SavePayload &p) override { slots.Write(storage, p); }
};

static ui::Item *Row(ui::Screen &screen, int &index) {
    for (int i = 0; i < screen.page().ItemCount(); ++i) {
        if (screen.page().ItemAt(i).label == "ui.settings.classic") {
            index = i;
            return &screen.page().ItemAt(i);
        }
    }
    return nullptr;
}

static void Session(const char *name, bool inGame) {
    Services services;
    services.inGame = inGame;
    core::StringTable strings;
    ui::FontSet fonts;
    fonts.SetStandIn(14, 30, 11, 24);
    ui::ScreenStack stack;
    for (const app::RegisteredScreen &r : app::RegisteredScreens()) {
        stack.Register(r.id, [&services, r]() { return r.factory(services); });
    }
    ui::Context ctx{stack, strings, fonts};
    stack.Push("settings");
    stack.ApplyPending(ctx);
    int at = -1;
    ui::Item *row = Row(*stack.Top(), at);
    if (row == nullptr) {
        std::printf("NO ROW\n");
        return;
    }
    stack.Top()->page().SetFocus(at);
    auto show = [&](const char *when) {
        std::printf("%s %s setting=%d row=%d enabled=%d hint=%s column=%s\n", name, when,
                    core::Save().Settings().classicBalance, row->getBool() ? 1 : 0, row->enabled ? 1 : 0,
                    row->hint.c_str(), game::BalanceName(core::Save().Settings().classicBalance != 0));
    };
    auto tick = [&](const ui::UiEvents &e) {
        stack.Top()->Tick(ctx, e);
        stack.ApplyPending(ctx);
    };
    show("opened");
    ui::UiEvents confirm, right, left, cancel;
    confirm.confirm = true;
    right.steps = ui::kRight;
    left.steps = ui::kLeft;
    cancel.cancel = true;
    tick(confirm);
    show("confirm");
    tick(left);
    show("left");
    tick(right);
    show("right");
    tick(cancel); // leaves the page: the commit moment
}

// A new program: the settings come from the files again.
static void Restart(const char *name) {
    core::SaveSlots fresh;
    core::SavePayload payload;
    const core::LoadResult r = fresh.Load(storage, payload);
    core::Save().Reset(payload);
    std::printf("%s restart outcome=%d setting=%d column=%s\n", name, static_cast<int>(r.outcome),
                payload.settings.classicBalance, game::BalanceName(payload.settings.classicBalance != 0));
}

int main() {
    Sink sink;
    core::Save().SetSink(&sink);
    Restart("first");
    // a save from before the row: every other setting changed, byte 19 of the settings still zero (reserved)
    core::SavePayload old = core::DefaultPayload();
    old.settings.brightness = 100;
    old.settings.calibrationDone = 1;
    std::uint8_t bytes[core::kFileSize];
    core::EncodeSave(old, 7, bytes);
    std::printf("old byte19=%d\n", bytes[core::kHeaderSize + 19]);
    storage.file[0].assign(bytes, bytes + core::kFileSize);
    Restart("old");
    std::printf("old brightness=%d\n", core::Save().Settings().brightness);
    slots.Load(storage, old);
    Session("menu", false);
    Restart("on");
    Session("pause", true);
    Restart("still");
    return 0;
}
'''


@unittest.skipIf(CXX is None, 'no C++ compiler')
class ClassicBalanceSetting(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory(prefix='classic_') as tmp:
            src = Path(tmp) / 'main.cpp'
            src.write_text(HARNESS)
            exe = Path(tmp) / 'h'
            files = ['app/screens/settings_screen.cpp', 'app/screen_registry.cpp', 'engine/ui/screen.cpp',
                     'engine/ui/page.cpp', 'engine/assets/font_entry.cpp', 'core/string_table.cpp', 'core/save_data.cpp']
            cmd = [CXX, '-std=c++17', '-O1', f'-I{SRC}', str(src), *[str(SRC / f) for f in files], '-o', str(exe)]
            build = subprocess.run(cmd, capture_output=True, text=True)
            if build.returncode != 0:
                raise RuntimeError(build.stderr[-4000:])
            cls.lines = subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout.splitlines()

    def line(self, start):
        found = [x for x in self.lines if x.startswith(start + ' ')]
        self.assertEqual(len(found), 1, (start, self.lines))
        return dict(w.split('=') for w in found[0][len(start) + 1:].split(' '))

    def test_the_default_is_the_rebalanced_column(self):
        self.assertEqual(self.line('first restart')['column'], 'rebalanced')

    def test_an_old_save_loads_and_gives_rebalanced(self):
        self.assertIn('old byte19=0', self.lines)
        got = self.line('old restart')
        self.assertEqual((got['outcome'], got['setting'], got['column']), ('0', '0', 'rebalanced'))
        self.assertIn('old brightness=100', self.lines)

    def test_the_main_menu_changes_it_and_it_survives_a_restart(self):
        states = [self.line(f'menu {w}')['setting'] for w in ('opened', 'confirm', 'left', 'right')]
        self.assertEqual(states, ['0', '1', '0', '1'])
        self.assertEqual(self.line('menu opened')['enabled'], '1')
        self.assertEqual(self.line('menu opened')['hint'], 'ui.settings.classic.hint')
        got = self.line('on restart')
        self.assertEqual((got['setting'], got['column']), ('1', 'classic'))

    def test_in_a_run_the_row_is_grayed_out_shows_the_state_and_changes_nothing(self):
        for when in ('opened', 'confirm', 'left', 'right'):
            got = self.line(f'pause {when}')
            self.assertEqual((got['enabled'], got['row'], got['setting']), ('0', '1', '1'), when)
            self.assertEqual(got['hint'], 'ui.settings.classic.locked')
        self.assertEqual(self.line('still restart')['setting'], '1')

    def test_a_run_takes_its_column_from_the_setting_when_it_starts(self):
        run = (SRC / 'game/run.cpp').read_text(encoding='utf-8')
        start = run[run.index('void Run::Impl::StartRun'):run.index('// --- game.bb:887-934')]
        self.assertIn('const bool classic = core::Save().Settings().classicBalance != 0;', start)
        self.assertIn('state.balance = BalanceFor(classic);', start)
        self.assertLess(start.index('ResetState();'), start.index('state.balance ='))
        self.assertIn('balance=%s', start)                     # boot.log says which column the run uses
        self.assertEqual(run.count('state.balance ='), 1)      # nothing else changes it


if __name__ == '__main__':
    unittest.main()
