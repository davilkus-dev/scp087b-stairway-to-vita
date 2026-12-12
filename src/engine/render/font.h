#pragma once

// A baked bitmap font on the GPU (pack entry type 5; D-124, D-131). The A8 atlas is a GL_ALPHA
// texture that ui_text.frag samples (coverage in .a); the glyph table and the metrics stay in RAM
// (the first `atlasOffset` bytes of the entry, 48 + 16 x glyphs, about 4 KiB for the HUD font). vitaGL
// calls live in font.cpp only (layering rule 8).
//
// Sampler: magnification NEAREST (text is drawn 1:1; the 1-bit Pretext font must stay hard), minification
// LINEAR_MIPMAP_LINEAR when the entry stores a chain. vitaGL builds the chain of an A8 texture itself
// and ignores stored levels, so only level 0 is uploaded and the stored chain is the reference for what vitaGL should
// produce (D-134 item 4); the chain it builds stops at the atlas's last bleed-free level (D-162).

#include "engine/assets/font_entry.h"

#include <cstdint>
#include <vector>
#include <vitaGL.h>

namespace render {

struct Font {
    Font() = default;
    // Not copyable: `view` points into `table`; a move keeps the vector's buffer, so it stays valid.
    Font(const Font &) = delete;
    Font &operator=(const Font &) = delete;
    Font(Font &&) = default;
    Font &operator=(Font &&) = default;

    GLuint texture = 0;
    assets::FontView view;           // points into `table`
    std::vector<std::uint8_t> table; // header + glyph records, owned
    std::uint32_t diskBytes = 0;
    std::uint32_t gpuBytes = 0; // estimated atlas payload (gpu_sizes.h)
    std::uint32_t cpuBytes = 0; // table.size()

    bool Valid() const { return texture != 0; }
    // Blitz StringWidth / FontHeight.
    int StringWidth(const char *text, std::size_t length) const { return view.StringWidth(text, length); }
    int Height() const { return view.cellHeight; }
};

bool CreateFont(const assets::Entry &entry, const std::uint8_t *data, std::size_t size, Font &out, const char *&error);
void DestroyFont(Font &font);

// Binds the atlas to texture unit 0.
void BindFont(const Font &font);

} // namespace render
