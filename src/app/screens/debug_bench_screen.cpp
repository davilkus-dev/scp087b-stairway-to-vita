// BENCH(D-155): TEMPORARY. The page of the debug menu that starts the clock / MSAA benchmark (debug/bench/benchmark.h). It is also the confirmation: it says how many
// runs the matrix has and how long they take before anything starts. Reverted with the benchmark.

#include "app/screens/debug_screen_util.h"
#include "debug/bench/benchmark.h"

namespace {

class DebugBenchScreen : public ui::Screen {
  public:
    explicit DebugBenchScreen(app::Services &) {}

    void OnPush(ui::Context &ctx) override {
        stack_ = &ctx.stack;
        debug::bench::Benchmark &bench = debug::bench::Benchmark::Instance();
        // The clock steps are found by setting and reading back each one (about 4 s the first time): the screen waits for it.
        const bool prepared = bench.Prepare();
        debug_menu::WidePage(page_);
        page_.SetTitle("BENCHMARK (temporary, D-155)");
        page_.SetSubtitle(prepared ? "Fixed heavy scene, frame rate unlocked, every clock combination." : "Could not prepare the benchmark: read bench.log.");
        for (int i = 0; prepared && i < bench.PlanLineCount(); ++i) {
            page_.AddLabel(bench.PlanLine(i));
        }
        page_.AddLabel("Plug in the charger. The pad is not read while it runs.");
        page_.AddLabel("Abort: hold L + R + Select + Cross for half a second.");
        page_.AddLabel("Results: ux0:data/DAVG00087/bench.csv and bench.log. Cut the matrix with bench.ini.");
        ui::Item &start = page_.AddButton("YES - start the benchmark now", [this]() {
            debug::bench::Benchmark::Instance().Start();
            stack_->Clear(); // the menu closes; the run goes on and the benchmark drives it
        });
        start.enabledIf = []() { return debug::bench::Benchmark::Instance().CanStart(); };
        start.hint = "Needs a running game: press Play, then open the debug menu.";
        page_.AddButton("Cancel", [this]() { stack_->Pop(); });
        page_.UseDefaultPrompts(true);
    }

  private:
    ui::ScreenStack *stack_ = nullptr;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<DebugBenchScreen>(services);
}
const app::ScreenRegistrar kRegister("debug_bench", &Make);

} // namespace
