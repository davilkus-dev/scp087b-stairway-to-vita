#pragma once

// The path rule of docs/ASSETS.md and D-122 for the strings a ported game passes to LoadSound / Load3DSound: lowercase,
// '/' for '\', ' ' to '_', a leading "./" removed (tools/assets/paths.py `normalise`, which the tests keep in step).
// Plain C++, no allocation.

#include <cstddef>

namespace audio {

// Writes the normalised `path` and `suffix` (".2d" or ".3d") to `out`. False if it does not fit or the path is empty.
inline bool NormaliseSoundPath(const char *path, const char *suffix, char *out, std::size_t capacity) {
    if (path == nullptr || capacity == 0) {
        return false;
    }
    while (path[0] == '.' && path[1] == '/') {
        path += 2;
    }
    std::size_t n = 0;
    for (; *path != '\0'; ++path) {
        if (n + 1 >= capacity) {
            return false;
        }
        char c = *path;
        if (c == '\\') {
            c = '/';
        } else if (c == ' ') {
            c = '_';
        } else if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
        out[n++] = c;
    }
    if (n == 0) {
        return false;
    }
    for (; *suffix != '\0'; ++suffix) {
        if (n + 1 >= capacity) {
            return false;
        }
        out[n++] = *suffix;
    }
    out[n] = '\0';
    return true;
}

} // namespace audio
