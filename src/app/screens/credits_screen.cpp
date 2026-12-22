// The Credits and licences screen (M6 step 6.4, D-151; plan 15.1, D-120): the credits of the original game and of this
// port and the third-party licences, from THIRD_PARTY_NOTICES.md and the e-manual's Credits and Licences pages
// (tools/manual/en.txt, ru.txt), in both languages. A column of text that scrolls with the D-pad or the left stick (2
// lines per step, repeating while held) and by dragging a finger; a thin bar at the right shows where it is. Only what
// the repository states is here: a credit or licence that is still open (docs/HANDOVER.md "Licensing") is left out.
//
// Not the credits of the game's ending (game.bb:4294-4357): that is a state of the run.

#include "app/screen_registry.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

enum class Kind { Heading, Paragraph };
struct Block {
    Kind kind;
    const char *key;
};

// The order of the screen. Every key is in both string tables (tests/test_ui_screens.py checks the literals).
constexpr Block kBlocks[] = {
    {Kind::Heading, "ui.credits.h.original"},
    {Kind::Paragraph, "ui.credits.p.original1"},
    {Kind::Paragraph, "ui.credits.p.original2"},
    {Kind::Paragraph, "ui.credits.p.original3"},
    {Kind::Paragraph, "ui.credits.p.original.cb"}, // D-192: the sources docs/LICENCE_REPORT.md identified
    {Kind::Paragraph, "ui.credits.p.original.ru"},
    {Kind::Paragraph, "ui.credits.p.original.voices"},
    {Kind::Heading, "ui.credits.h.port"},
    {Kind::Paragraph, "ui.credits.p.port1"},
    {Kind::Paragraph, "ui.credits.p.port2"},
    {Kind::Heading, "ui.credits.h.music"},
    {Kind::Paragraph, "ui.credits.p.music"}, // D-192; "Your Call" is the broken-room radio's song (D-190)
    {Kind::Paragraph, "ui.credits.p.music.menu"}, // M7 (D-159): the main menu's music
    {Kind::Heading, "ui.credits.h.licences"},
    {Kind::Paragraph, "ui.credits.p.lic.port"},
    {Kind::Paragraph, "ui.credits.p.lic.scp"},
    {Kind::Paragraph, "ui.credits.p.lic.blitz"},
    {Kind::Paragraph, "ui.credits.p.lic.soloud"},
    {Kind::Paragraph, "ui.credits.p.lic.vitagl"},
    {Kind::Paragraph, "ui.credits.p.lic.font"},
    {Kind::Paragraph, "ui.credits.p.lic.signfont"},
    {Kind::Paragraph, "ui.credits.p.lic.vitasdk"},
    {Kind::Paragraph, "ui.credits.p.lic.texts"},
    {Kind::Heading, "ui.credits.h.legal"},
    {Kind::Paragraph, "ui.credits.p.legal1"},
    {Kind::Paragraph, "ui.credits.p.legal2"},
    {Kind::Paragraph, "ui.credits.p.legal3"},
};

constexpr int kTextLeft = 80, kTextWidth = 800;
constexpr int kViewTop = 84, kViewBottom = 488;
constexpr int kParagraphGap = 6, kHeadingGap = 18; // space above a paragraph's first line / a heading
constexpr int kLinePixels = 28;                    // a finger's drag of this many pixels is one line
constexpr int kLinesPerStep = 2;
constexpr ui::Color kHeadingColor{255, 255, 255, 255};
constexpr ui::Color kTextColor{205, 205, 205, 255};
constexpr ui::Color kBarTrack{56, 56, 64, 255};
constexpr ui::Color kBarThumb{210, 210, 210, 255};

struct Line {
    ui::FontId font;
    int before;          // free space above the line (not counted when the line is the first one in view)
    int height;          // the font's line height
    std::string text;
};

class CreditsScreen : public ui::Screen {
  public:
    explicit CreditsScreen(app::Services &) {}

    void OnPush(ui::Context &ctx) override {
        page_.SetTitle("ui.credits.title");
        page_.SetPrompts({{"ui.prompt.scroll", ui::PromptAction::None}, {"ui.prompt.back", ui::PromptAction::Cancel}});
        Build(ctx);
    }
    void OnResume(ui::Context &ctx) override { Build(ctx); }

    void Tick(ui::Context &ctx, const ui::UiEvents &events) override {
        int delta = 0;
        if ((events.steps & ui::kUp) != 0) {
            delta -= kLinesPerStep;
        }
        if ((events.steps & ui::kDown) != 0) {
            delta += kLinesPerStep;
        }
        // a finger dragging the text up scrolls down (touch is optional, D-113)
        if (events.touch.pressed) {
            dragY_ = events.touch.y;
        } else if (events.touch.down) {
            const int lines = (dragY_ - events.touch.y) / kLinePixels;
            if (lines != 0) {
                delta += lines;
                dragY_ -= lines * kLinePixels;
            }
        }
        scroll_ = std::max(0, std::min(scroll_ + delta, maxScroll_));
        Screen::Tick(ctx, events); // the Back prompt and the cancel button
    }

    void Draw(ui::DrawList &out, ui::Context &ctx) override {
        page_.Draw(out, ctx);
        int y = kViewTop;
        for (std::size_t i = static_cast<std::size_t>(scroll_); i < lines_.size(); ++i) {
            const Line &line = lines_[i];
            y += i == static_cast<std::size_t>(scroll_) ? 0 : line.before;
            if (y + line.height > kViewBottom) {
                break;
            }
            out.Text(line.font, kTextLeft, y, line.text.c_str(),
                     line.font == ui::FontId::Large ? kHeadingColor : kTextColor);
            y += line.height;
        }
        if (maxScroll_ > 0) { // the scroll bar: the thumb moves with the first visible line
            const int track = kViewBottom - kViewTop, x = kTextLeft + kTextWidth + 24;
            const int thumb = std::max(24, track * 3 / 10);
            out.Fill(x, kViewTop, 4, track, kBarTrack);
            out.Fill(x, kViewTop + (track - thumb) * scroll_ / maxScroll_, 4, thumb, kBarThumb);
        }
    }

  private:
    void Add(ui::Context &ctx, ui::FontId font, int before, const char *text) {
        ui::WrappedText wrapped;
        ui::Wrap(ctx.fonts, font, text, kTextWidth, wrapped);
        for (int i = 0; i < wrapped.count; ++i) {
            lines_.push_back({font, i == 0 ? before : 0, ctx.fonts.Height(font), wrapped.line[i]});
        }
    }

    void Build(ui::Context &ctx) {
        lines_.clear();
        for (const Block &block : kBlocks) {
            const bool heading = block.kind == Kind::Heading;
            Add(ctx, heading ? ui::FontId::Large : ui::FontId::Small, heading ? kHeadingGap : kParagraphGap,
                ctx.Text(block.key));
        }
        // the last line to scroll to: the first one for which everything after it still fits the view
        maxScroll_ = 0;
        if (!lines_.empty()) {
            int used = lines_.back().height;
            int first = static_cast<int>(lines_.size()) - 1;
            while (first > 0) {
                const int next = used + lines_[static_cast<std::size_t>(first)].before +
                                 lines_[static_cast<std::size_t>(first) - 1].height;
                if (next > kViewBottom - kViewTop) {
                    break;
                }
                used = next;
                --first;
            }
            maxScroll_ = first;
        }
        scroll_ = std::min(scroll_, maxScroll_);
    }

    std::vector<Line> lines_;
    int scroll_ = 0, maxScroll_ = 0, dragY_ = 0;
};

std::unique_ptr<ui::Screen> Make(app::Services &services) {
    return std::make_unique<CreditsScreen>(services);
}
const app::ScreenRegistrar kRegister("credits", &Make);

} // namespace
