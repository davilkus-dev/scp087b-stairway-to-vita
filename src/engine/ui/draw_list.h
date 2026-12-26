#pragma once

// The picture of a menu, as plain data (M6 step 6.1, D-150). The menu toolkit lives on the simulation thread (core 1):
// its pages, focus and touch run once per 60 Hz tick, and each tick it writes what a frame must show into one of these.
// The render thread (core 0) reads the newest finished list through a triple buffer (D-116) and draws it with the menu
// font (ui_renderer.h). So the toolkit has no GL, no fonts on the GPU and no locks, and its layout is the same on every
// frame that shows the same state.
//
// Coordinates are the 960 x 544 pixels of the screen, origin top left, y down (engine/draw2d/layout.h). Text is already
// placed: the toolkit measures it with the font's own metrics (font_set.h) and stores the pen position, so alignment is
// not the renderer's business. A list has fixed room; what does not fit is dropped and counted (`Overflowed`), never
// allocated.

#include <cstdint>
#include <cstring>

namespace ui {

constexpr int kScreenWidth = 960;
constexpr int kScreenHeight = 544;

struct Color {
    std::uint8_t r = 255, g = 255, b = 255, a = 255;
};

// The two sizes of the menu font (tools/assets/fonts.py MENU_SIZES: 30 and 24): Large for titles and items, Small for
// hints, values, paragraphs and the button-prompt row.
enum class FontId : std::uint8_t { Large, Small };

// The pictures a menu may ask for (D-170): each is an entry of the menu pack that the renderer resolves once.
enum class ImageId : std::uint8_t { CalibrationSmiler, SaveIcon, Count };

struct DrawCommand {
    enum Kind : std::uint8_t { Fill, Text, Image, Picture };
    Kind kind = Fill;
    FontId font = FontId::Large;
    Color color;
    std::int16_t x = 0, y = 0; // Fill, Image, Picture: top left; Text: the pen (the line's top left, Blitz Text)
    std::int16_t w = 0, h = 0; // Fill, Image, Picture: size
    std::uint16_t text = 0;    // Text: offset of the zero-terminated UTF-8 text in the character pool
    // Image (D-170): which picture, and the display gamma in hundredths (100 = 1.00) it is drawn with. The menus are drawn
    // after post_final, so the display gamma never reaches them (D-137 item 4); a picture that is there to show the
    // gamma is drawn THROUGH the post_final program (rgb ^ (1 / gamma)), whatever the scene's own gamma is.
    // Picture (D-197): the same pictures, as they are: blended with their own alpha times `color`, no gamma.
    ImageId image = ImageId::CalibrationSmiler;
    std::uint16_t gammaX100 = 100;
};

class DrawList {
  public:
    static constexpr int kMaxCommands = 200;
    static constexpr int kMaxChars = 6144;

    void Clear() {
        count_ = 0;
        chars_ = 0;
        overflowed_ = false;
    }
    void Fill(int x, int y, int w, int h, Color color) {
        if (count_ >= kMaxCommands) {
            overflowed_ = true;
            return;
        }
        DrawCommand &c = commands_[count_++];
        c.kind = DrawCommand::Fill;
        c.color = color;
        c.x = static_cast<std::int16_t>(x);
        c.y = static_cast<std::int16_t>(y);
        c.w = static_cast<std::int16_t>(w);
        c.h = static_cast<std::int16_t>(h);
    }
    // A menu picture at (x, y), `w` x `h` pixels, with the display gamma `gammaX100` / 100 applied to it (D-170).
    void Image(ImageId image, int x, int y, int w, int h, int gammaX100) {
        if (count_ >= kMaxCommands) {
            overflowed_ = true;
            return;
        }
        DrawCommand &c = commands_[count_++];
        c.kind = DrawCommand::Image;
        c.image = image;
        c.x = static_cast<std::int16_t>(x);
        c.y = static_cast<std::int16_t>(y);
        c.w = static_cast<std::int16_t>(w);
        c.h = static_cast<std::int16_t>(h);
        c.gammaX100 = static_cast<std::uint16_t>(gammaX100);
    }
    // A menu picture with its own (soft) alpha, multiplied by `tint` (D-197).
    void Picture(ImageId image, int x, int y, int w, int h, Color tint) {
        const int before = count_;
        Image(image, x, y, w, h, 100);
        if (count_ != before) {
            commands_[before].kind = DrawCommand::Picture;
            commands_[before].color = tint;
        }
    }
    // Copies `text` (UTF-8) into the pool. An empty text draws nothing and costs nothing.
    void Text(FontId font, int x, int y, const char *text, Color color) {
        if (text == nullptr || text[0] == '\0') {
            return;
        }
        const std::size_t length = std::strlen(text);
        if (count_ >= kMaxCommands || chars_ + length + 1 > static_cast<std::size_t>(kMaxChars)) {
            overflowed_ = true;
            return;
        }
        DrawCommand &c = commands_[count_++];
        c.kind = DrawCommand::Text;
        c.font = font;
        c.color = color;
        c.x = static_cast<std::int16_t>(x);
        c.y = static_cast<std::int16_t>(y);
        c.text = static_cast<std::uint16_t>(chars_);
        std::memcpy(pool_ + chars_, text, length + 1);
        chars_ += length + 1;
    }

    int Count() const { return count_; }
    const DrawCommand &At(int i) const { return commands_[i]; }
    const char *TextOf(const DrawCommand &c) const { return pool_ + c.text; }
    bool Overflowed() const { return overflowed_; }
    int CharsUsed() const { return static_cast<int>(chars_); }

  private:
    int count_ = 0;
    std::size_t chars_ = 0;
    bool overflowed_ = false;
    DrawCommand commands_[kMaxCommands];
    char pool_[kMaxChars];
};

} // namespace ui
