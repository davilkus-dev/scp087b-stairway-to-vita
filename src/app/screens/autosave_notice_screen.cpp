// The notice at every launch (D-197): the save icon and what it means, on black, before the main menu can be used. AppFlow
// pushes it over the main menu once, as the topmost of the launch's screens (on a first launch the display gamma
// calibration comes after it). It closes by itself after about 4 s; the enter button, the back button, Start or a tap
// close it sooner, but not in its first half second, so that a press meant for the splash does not take it away unread.
// It is silent: AppFlow::MusicWanted starts the menu music when it is gone.

#include "app/app_state.h"
#include "app/save_icon.h"
#include "app/screen_registry.h"

namespace {

constexpr int kShowTicks = 250;   // 4.2 s with the fades
constexpr int kNoSkipTicks = 30;  // 0.5 s
constexpr int kFadeTicks = 15;    // at both ends
constexpr int kIconY = 176, kTextY = 272, kTextWidth = 700;

class AutosaveNoticeScreen : public ui::Screen {
  public:
    explicit AutosaveNoticeScreen(app::Services &) {}

    void Tick(ui::Context &ctx, const ui::UiEvents &events) override {
        const bool pressed = events.confirm || events.cancel || events.start || events.touch.pressed;
        if (pressed && ticks_ >= kNoSkipTicks && ticks_ < kShowTicks - kFadeTicks) {
            ticks_ = kShowTicks - kFadeTicks; // it fades out as it would have
        }
        if (++ticks_ >= kShowTicks) {
            ctx.stack.Pop();
        }
    }
    void OnCancel(ui::Context &) override {}

    void Draw(ui::DrawList &out, ui::Context &ctx) override {
        out.Fill(0, 0, ui::kScreenWidth, ui::kScreenHeight, ui::Color{0, 0, 0, 255});
        const int left = kShowTicks - ticks_;
        const int step = ticks_ < left ? ticks_ : left;
        const float fade = step >= kFadeTicks ? 1.0f : static_cast<float>(step < 0 ? 0 : step) / kFadeTicks;
        const auto alpha = [fade](float level) { return static_cast<std::uint8_t>(255.0f * fade * level); };
        constexpr int kSize = app::SaveIcon::kSize;
        out.Picture(ui::ImageId::SaveIcon, (ui::kScreenWidth - kSize) / 2, kIconY, kSize, kSize,
                    ui::Color{255, 255, 255, alpha(app::SaveIcon::Pulse(ticks_))});
        ui::WrappedText text;
        ui::Wrap(ctx.fonts, ui::FontId::Small, ctx.Text("ui.autosave.text"), kTextWidth, text);
        const int lineHeight = ctx.fonts.Height(ui::FontId::Small) + 4;
        for (int i = 0; i < text.count; ++i) {
            const int width = ctx.fonts.Width(ui::FontId::Small, text.line[i]);
            out.Text(ui::FontId::Small, (ui::kScreenWidth - width) / 2, kTextY + i * lineHeight, text.line[i],
                     ui::Color{215, 215, 215, alpha(1.0f)});
        }
    }

  private:
    int ticks_ = 0;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<AutosaveNoticeScreen>(services);
}
const app::ScreenRegistrar kRegister(app::kAutosaveNoticeScreen, &Make);

} // namespace
