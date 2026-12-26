#pragma once

// The original's texts are one byte per character (Windows-1252, as its .bb files); ours are UTF-8. Both directions,
// for player names and chat lines. No allocation, any input is safe.
//
// Both functions drop control characters, CR and LF among them: a line end inside a name would shift every field behind
// it for the original (bbstream.cpp:78). `changed` (may be null) is set to true when the text could not go over as it
// was (something dropped, replaced or cut) and is never set to false.

#include <cstddef>

namespace net {

// `in` is zero-terminated UTF-8 (a byte that is not valid UTF-8 counts as a character of its own, as core/utf8.h). A
// character Windows-1252 has not: Cyrillic is written with Latin letters ("Щука": "Shchuka"), typographic spaces become
// a space, invisible marks go away, anything else is '?'. Writes at most capacity - 1 bytes and a zero; returns the
// length.
std::size_t Utf8To1252(const char *in, char *out, std::size_t capacity, bool *changed = nullptr);

// `in` has `length` bytes and may hold zeros. Never cuts a UTF-8 character in half. The five bytes Windows-1252 leaves
// undefined are dropped. Writes at most capacity - 1 bytes and a zero; returns the length.
std::size_t Cp1252ToUtf8(const char *in, std::size_t length, char *out, std::size_t capacity, bool *changed = nullptr);

} // namespace net
