#pragma once

// The sizes and widths of the two menu fonts, for the toolkit's layout on the simulation thread (M6 step 6.1, D-150).
// The glyph tables of a baked font stay in RAM and never change after loading (engine/assets/font_entry.h), so the
// simulation thread may measure text with them while the render thread draws with the same font's GPU atlas.
//
// Plain C++17: no GL. Tests use a monospaced stand-in by giving the set no views and a width per character.

#include "engine/assets/font_entry.h"
#include "engine/ui/draw_list.h"

#include <cstddef>
#include <cstring>

namespace ui {

class FontSet {
  public:
    // `large` and `small` are the baked fonts gfx/menu.ttf.f30 and gfx/menu.ttf.f24 (their views). SetStandIn gives a
    // fixed-pitch stand-in (a width per character and a height per line, for each size) for tests that have no fonts.
    void Set(const assets::FontView *large, const assets::FontView *small) {
        view_[0] = large;
        view_[1] = small;
    }
    void SetStandIn(int largeWidth, int largeHeight, int smallWidth, int smallHeight) {
        view_[0] = view_[1] = nullptr;
        standIn_[0][0] = largeWidth;
        standIn_[0][1] = largeHeight;
        standIn_[1][0] = smallWidth;
        standIn_[1][1] = smallHeight;
    }
    bool Ready() const { return (view_[0] != nullptr && view_[1] != nullptr) || standIn_[0][0] > 0; }

    // Blitz StringWidth (engine/assets/font_entry.h): the sum of the advances of the UTF-8 text.
    int Width(FontId font, const char *text) const {
        const int i = static_cast<int>(font);
        if (view_[i] != nullptr) {
            return view_[i]->StringWidth(text, std::strlen(text));
        }
        int characters = 0;
        for (const char *p = text; *p != '\0'; ++p) {
            if ((static_cast<unsigned char>(*p) & 0xC0) != 0x80) {
                ++characters;
            }
        }
        return characters * standIn_[i][0];
    }
    // Blitz FontHeight: the line height (ascent + descent).
    int Height(FontId font) const {
        const int i = static_cast<int>(font);
        return view_[i] != nullptr ? view_[i]->cellHeight : standIn_[i][1];
    }
    const assets::FontView *View(FontId font) const { return view_[static_cast<int>(font)]; }

  private:
    const assets::FontView *view_[2] = {nullptr, nullptr};
    int standIn_[2][2] = {{0, 0}, {0, 0}};
};

// A paragraph broken into lines at its spaces so that no line is wider than `maxWidth` (a word wider than that stays on
// one line of its own). Fixed room, no allocation: at most kMaxLines lines of kMaxLineBytes - 1 bytes; a text that
// needs more is cut and `truncated` says so.
struct WrappedText {
    static constexpr int kMaxLines = 6;
    static constexpr int kMaxLineBytes = 192;
    char line[kMaxLines][kMaxLineBytes] = {};
    int count = 0;
    bool truncated = false;
};

inline void Wrap(const FontSet &fonts, FontId font, const char *text, int maxWidth, WrappedText &out) {
    out = WrappedText{};
    char current[WrappedText::kMaxLineBytes] = {};
    std::size_t length = 0;
    const auto flush = [&]() {
        if (length == 0) {
            return;
        }
        if (out.count >= WrappedText::kMaxLines) {
            out.truncated = true;
        } else {
            std::memcpy(out.line[out.count], current, length + 1);
            ++out.count;
        }
        length = 0;
        current[0] = '\0';
    };
    const char *p = text;
    while (*p != '\0') {
        while (*p == ' ') {
            ++p;
        }
        const char *end = p;
        while (*end != '\0' && *end != ' ') {
            ++end;
        }
        if (end == p) {
            break;
        }
        const std::size_t word = static_cast<std::size_t>(end - p);
        char candidate[WrappedText::kMaxLineBytes];
        const std::size_t candidateLength = length + (length != 0 ? 1 : 0) + word;
        if (candidateLength >= sizeof candidate) { // a line that would not fit the buffer: break before the word
            flush();
        }
        std::size_t n = 0;
        if (length != 0) {
            std::memcpy(candidate, current, length);
            n = length;
            candidate[n++] = ' ';
        }
        const std::size_t room = sizeof candidate - 1 - n;
        const std::size_t take = word < room ? word : room;
        std::memcpy(candidate + n, p, take);
        n += take;
        candidate[n] = '\0';
        if (length != 0 && fonts.Width(font, candidate) > maxWidth) {
            flush();
            std::memcpy(current, p, take);
            length = take;
            current[length] = '\0';
        } else {
            std::memcpy(current, candidate, n + 1);
            length = n;
        }
        p = end;
    }
    flush();
}

} // namespace ui
