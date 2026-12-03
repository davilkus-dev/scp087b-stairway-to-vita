#pragma once

// Decoder of the `font` pack entries (type 5; format: docs/ASSETS.md, "Fonts", D-124). Plain C++17:
// it checks an entry once, then looks glyphs up and measures strings the way Blitz does
// (gxFont::charWidth / getWidth, gxfont.cpp:22-67); the atlas upload is render/font.cpp's job
// (layering rule 8). Python twin of the rules: tests/loader_port.py (and the independent reader
// tests/font_reader.py).
//
// A FontView points into the caller's buffer and is valid as long as that buffer is.

#include "engine/assets/entry_status.h"
#include "engine/assets/pack.h"

#include <cstddef>
#include <cstdint>

namespace assets {

constexpr unsigned kFontHeaderBytes = 48;
constexpr unsigned kFontGlyphBytes = 16;
constexpr unsigned kMaxFontAtlasSize = 1024;
constexpr std::uint16_t kFontAntialiased = 1; // header flag

struct FontGlyph {
    std::uint16_t code; // character code (Windows-1252 byte or Unicode value, as the converter wrote it)
    std::uint16_t x;    // ink rectangle in the atlas, top row first
    std::uint16_t y;
    std::uint16_t w;
    std::uint16_t h;
    std::int16_t xoff; // pen to the left edge of the ink
    std::int16_t yoff; // line top to the top edge of the ink
    std::uint16_t advance;
};

struct FontView {
    const std::uint8_t *data = nullptr;
    std::size_t size = 0;
    bool antialiased = false;
    std::uint8_t mipCount = 0;      // levels stored after the atlas top level (1 = none)
    std::uint8_t bleedFreeMips = 0; // levels without neighbour bleed (information only)
    std::uint16_t atlasWidth = 0;   // power of two, level 0
    std::uint16_t atlasHeight = 0;
    std::uint16_t glyphCount = 0;
    std::uint16_t pixelsPerEm = 0;
    std::int16_t cellHeight = 0; // FontHeight: ascent + descent
    std::int16_t ascent = 0;
    std::int16_t descent = 0;
    std::int16_t internalLeading = 0;
    std::int16_t externalLeading = 0;
    std::uint16_t defaultChar = 0;
    std::uint16_t firstChar = 0;
    std::uint16_t lastChar = 0;
    std::uint32_t glyphOffset = 0;
    std::uint32_t atlasOffset = 0; // level 0 of the A8 atlas, from the start of the entry
    std::uint32_t atlasSize = 0;   // all stored levels

    // Valid for an index below glyphCount.
    FontGlyph Glyph(unsigned index) const;
    // Binary search; a code the font does not have gives the default character (gxfont.cpp:22-25).
    FontGlyph Find(unsigned code) const;
    // Blitz StringWidth: the sum of the advances, one per character of the UTF-8 text (core/utf8.h; bytes that are
    // not valid UTF-8 count one each, so ASCII and the old one-byte texts are unchanged).
    int StringWidth(const char *text, std::size_t length) const;
};

// `entry` supplies meta0 / meta1 (atlas width and height).
ParseStatus ParseFont(const Entry &entry, const std::uint8_t *data, std::size_t size, FontView &out);

} // namespace assets
