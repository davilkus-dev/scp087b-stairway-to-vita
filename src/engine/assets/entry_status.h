#pragma once

// Result of decoding a texture, mesh or font entry (texture_entry, mesh_entry, font_entry). One
// list for the three decoders, so a loader reports every failure in the same words. The Python
// twin (tests/loader_port.py) lists the same names and texts in the same order; the test
// tests/test_loader_port.py compares them with this file.

#include <cstdint>

namespace assets {

enum class ParseStatus : std::uint8_t {
    Ok = 0,
    TooShort,      // fewer bytes than the fixed header
    BadMagic,      // wrong four-character tag
    BadVersion,    // entry version the loader does not know
    BadFormat,     // texture format byte above 2
    BadReserved,   // reserved or padding bytes that are not zero
    BadFlags,      // a flag bit the format does not define, or flags that contradict each other
    BadDimensions, // zero, too large, or a mip chain on a size that is not a power of two
    BadMipCount,   // zero, longer than the chain down to 1x1, or a 2D image with more than one level
    BadSize,       // the entry is not exactly the size its own fields add up to
    BadHeader,     // a header field outside what the layout allows
    BadTable,      // node, surface or glyph table outside the entry or inconsistent
    BadBlock,      // vertex, index or atlas data outside the entry
    BadReference,  // a string or texture link outside the string table
};

inline const char *ParseStatusText(ParseStatus status) {
    switch (status) {
    case ParseStatus::Ok:
        return "ok";
    case ParseStatus::TooShort:
        return "entry too short";
    case ParseStatus::BadMagic:
        return "bad magic";
    case ParseStatus::BadVersion:
        return "bad version";
    case ParseStatus::BadFormat:
        return "bad texture format";
    case ParseStatus::BadReserved:
        return "reserved bytes not zero";
    case ParseStatus::BadFlags:
        return "bad flags";
    case ParseStatus::BadDimensions:
        return "bad dimensions";
    case ParseStatus::BadMipCount:
        return "bad mip count";
    case ParseStatus::BadSize:
        return "bad entry size";
    case ParseStatus::BadHeader:
        return "bad header field";
    case ParseStatus::BadTable:
        return "bad table";
    case ParseStatus::BadBlock:
        return "bad data block";
    case ParseStatus::BadReference:
        return "bad string reference";
    }
    return "unknown status";
}

} // namespace assets
