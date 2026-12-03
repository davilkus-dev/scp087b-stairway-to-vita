#include "font_entry.h"

#include "core/utf8.h"
#include "engine/assets/bytes.h"
#include "engine/assets/texture_entry.h"

namespace assets {
namespace {

constexpr std::uint8_t kFontVersion = 1;

bool IsPowerOfTwoUpTo(unsigned value, unsigned limit) {
    return value >= 1 && value <= limit && IsPowerOfTwo(value);
}

} // namespace

FontGlyph FontView::Glyph(unsigned index) const {
    const std::uint8_t *p = data + glyphOffset + index * kFontGlyphBytes;
    FontGlyph g{};
    g.code = ReadU16(p);
    g.x = ReadU16(p + 2);
    g.y = ReadU16(p + 4);
    g.w = ReadU16(p + 6);
    g.h = ReadU16(p + 8);
    g.xoff = ReadI16(p + 10);
    g.yoff = ReadI16(p + 12);
    g.advance = ReadU16(p + 14);
    return g;
}

FontGlyph FontView::Find(unsigned code) const {
    if (code > 0xFFFF) { // glyph codes are 16 bit: a code point above U+FFFF is a character the font does not have
        return Find(defaultChar);
    }
    unsigned low = 0;
    unsigned high = glyphCount;
    while (low < high) {
        const unsigned mid = (low + high) / 2;
        const std::uint16_t midCode = ReadU16(data + glyphOffset + mid * kFontGlyphBytes);
        if (midCode == code) {
            return Glyph(mid);
        }
        if (midCode < code) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return code == defaultChar ? Glyph(0) : Find(defaultChar); // defaultChar is in the table (checked)
}

int FontView::StringWidth(const char *text, std::size_t length) const {
    int width = 0;
    for (std::size_t i = 0; i < length;) {
        width += Find(core::DecodeUtf8(text, length, i)).advance;
    }
    return width;
}

// Rules and their order are mirrored by tests/loader_port.py: keep the two in step.
ParseStatus ParseFont(const Entry &entry, const std::uint8_t *data, std::size_t size, FontView &out) {
    out = FontView{};
    if (size < kFontHeaderBytes) {
        return ParseStatus::TooShort;
    }
    if (data[0] != kFontVersion) {
        return ParseStatus::BadVersion;
    }
    const std::uint8_t flags = data[1];
    const std::uint8_t mips = data[2];
    const std::uint8_t bleed = data[3];
    const std::uint16_t atlasWidth = ReadU16(data + 4);
    const std::uint16_t atlasHeight = ReadU16(data + 6);
    const std::uint16_t count = ReadU16(data + 8);
    const std::uint16_t ppem = ReadU16(data + 10);
    const std::int16_t cell = ReadI16(data + 12);
    const std::int16_t ascent = ReadI16(data + 14);
    const std::int16_t descent = ReadI16(data + 16);
    const std::int16_t internal = ReadI16(data + 18);
    const std::int16_t external = ReadI16(data + 20);
    const std::uint16_t defaultChar = ReadU16(data + 22);
    const std::uint16_t first = ReadU16(data + 24);
    const std::uint16_t last = ReadU16(data + 26);
    const std::uint16_t recordSize = ReadU16(data + 28);
    const std::uint16_t reserved0 = ReadU16(data + 30);
    const std::uint32_t glyphOffset = ReadU32(data + 32);
    const std::uint32_t atlasOffset = ReadU32(data + 36);
    const std::uint32_t atlasSize = ReadU32(data + 40);
    const std::uint32_t reserved1 = ReadU32(data + 44);

    if ((flags & ~kFontAntialiased) != 0) {
        return ParseStatus::BadFlags;
    }
    if (recordSize != kFontGlyphBytes || reserved0 != 0 || reserved1 != 0) {
        return ParseStatus::BadReserved;
    }
    const std::uint64_t glyphTableEnd =
        static_cast<std::uint64_t>(glyphOffset) + static_cast<std::uint64_t>(count) * kFontGlyphBytes;
    if (glyphOffset != kFontHeaderBytes || atlasOffset % 16 != 0 || atlasOffset < glyphTableEnd ||
        atlasOffset - glyphTableEnd >= 16) {
        return ParseStatus::BadTable;
    }
    if (!IsPowerOfTwoUpTo(atlasWidth, kMaxFontAtlasSize) || !IsPowerOfTwoUpTo(atlasHeight, kMaxFontAtlasSize)) {
        return ParseStatus::BadDimensions;
    }
    if (entry.meta0 != atlasWidth || entry.meta1 != atlasHeight) {
        return ParseStatus::BadDimensions;
    }
    const unsigned fullChain = MipChainLength(atlasWidth, atlasHeight);
    if (mips != 1 && mips != fullChain) {
        return ParseStatus::BadMipCount;
    }
    std::uint64_t expected = 0;
    unsigned levelWidth = atlasWidth;
    unsigned levelHeight = atlasHeight;
    for (unsigned level = 0; level < mips; ++level) {
        expected += static_cast<std::uint64_t>(levelWidth) * levelHeight;
        levelWidth = levelWidth > 1 ? levelWidth / 2 : 1;
        levelHeight = levelHeight > 1 ? levelHeight / 2 : 1;
    }
    if (atlasSize != expected || static_cast<std::uint64_t>(atlasOffset) + atlasSize != size) {
        return ParseStatus::BadSize;
    }
    if (ascent <= 0 || descent < 0 || cell != ascent + descent || internal != cell - static_cast<std::int16_t>(ppem)) {
        return ParseStatus::BadHeader;
    }
    if (bleed != 0 && !(mips > 1 && bleed < mips)) {
        return ParseStatus::BadHeader;
    }
    if (count == 0) {
        return ParseStatus::BadTable;
    }

    // The glyph table, in code order.
    FontView view;
    view.data = data;
    view.size = size;
    view.glyphOffset = glyphOffset;
    view.glyphCount = count;
    bool haveDefault = false;
    int previous = -1;
    for (unsigned i = 0; i < count; ++i) {
        const FontGlyph g = view.Glyph(i);
        if (static_cast<int>(g.code) <= previous) {
            return ParseStatus::BadTable;
        }
        previous = g.code;
        if ((g.w == 0) != (g.h == 0) || (g.w == 0 && (g.x != 0 || g.y != 0))) {
            return ParseStatus::BadTable;
        }
        if (static_cast<unsigned>(g.x) + g.w > atlasWidth || static_cast<unsigned>(g.y) + g.h > atlasHeight) {
            return ParseStatus::BadBlock;
        }
        if (g.h != 0 && (g.yoff < 0 || g.yoff + g.h > cell)) {
            return ParseStatus::BadTable;
        }
        if (g.advance == 0 || g.advance > 255) {
            return ParseStatus::BadTable;
        }
        haveDefault = haveDefault || g.code == defaultChar;
    }
    if (first != view.Glyph(0).code || last != view.Glyph(count - 1u).code || !haveDefault) {
        return ParseStatus::BadTable;
    }

    view.antialiased = (flags & kFontAntialiased) != 0;
    view.mipCount = mips;
    view.bleedFreeMips = bleed;
    view.atlasWidth = atlasWidth;
    view.atlasHeight = atlasHeight;
    view.pixelsPerEm = ppem;
    view.cellHeight = cell;
    view.ascent = ascent;
    view.descent = descent;
    view.internalLeading = internal;
    view.externalLeading = external;
    view.defaultChar = defaultChar;
    view.firstChar = first;
    view.lastChar = last;
    view.atlasOffset = atlasOffset;
    view.atlasSize = atlasSize;
    out = view;
    return ParseStatus::Ok;
}

} // namespace assets
