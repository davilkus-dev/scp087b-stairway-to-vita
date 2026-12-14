#pragma once

// Post-port bug A2 (texture corruption; docs/TODO.md "SCP sign artifacts", D-175): the texture audit, a DIAGNOSTIC for the owner's Vita run.
//
// The owner sees damaged mip level 0 of some textures (the SCP sign, the brick wall, the ceiling: black rectangles with a staircase edge, patches
// of another texture's pattern), different from run to run, since the loader thread of M7 step 7.4 (D-156). The audit answers one question: is
// the data the GPU samples the data the pack holds?
//
// Record (render thread, right after a texture entry was uploaded): from the entry's own bytes it computes, for every mip level, what the level
// must look like in GPU memory (vitaGL's swizzled layout, the Morton order of third_party/vitaGL/source/utils/texture_swizzler.cpp): a CRC-32 per
// 256-byte chunk, a CRC-32 of the whole level and an order-free hash of the level's blocks. It remembers where vitaGL put the data
// (vglGetTexDataPointer) and reads NO GPU memory, so it does not disturb the upload it observes.
//
// Check (render thread): reads the levels back from GPU memory and compares. It writes one `TEXAUDIT:` block to boot.log: for every damaged level
// the texture, the level, the first and last damaged byte (256-byte resolution), how many chunks, how many are all zero (black), which other
// texture's bytes the damaged chunks hold, and the textures next to it in memory; then the GPU ranges of the render targets (once) and an overlap
// test over every range. It runs after the game set has loaded, after 60 s of play and when the run returns to the main menu.
//
// Only DXT textures whose sides are powers of two are audited (every 3D texture is; the 960 x 540 picture sprites use vitaGL's CPU swizzle and are
// listed as not audited). A check reads about 13 MiB of CDRAM with the CPU: expect a hitch of about a second at each check. Read-only: nothing of
// vitaGL's state changes except the texture bound on unit 0. vitaGL calls live here, in the renderer (layering rule 8).

#include "engine/assets/pack.h"
#include "platform/log.h"

#include <cstddef>
#include <cstdint>
#include <vitaGL.h>

namespace render::texture_audit {

// Render thread, once after vitaGL is up.
void Init(platform::Log &log);

// Forgets every texture record (the set was unloaded); the render target ranges stay.
void Reset();

// Render thread, right after `id` was made from the entry `entry` whose stored bytes are `data` (size `size`). A record
// of the same name is replaced (the language switch). Cheap enough for every entry: about 25 ms per MiB of level data
// (estimated).
void Record(const char *name, GLuint id, const assets::Entry &entry, const std::uint8_t *data, std::size_t size);

// Render thread: remembers the GPU memory of a render target, a glyph atlas or a decoder buffer, `bytes` long (an estimate for multisampled
// targets), for the range log and the overlap test. NoteTarget finds the address with vglGetTexDataPointer; NoteRange is given it (memory the
// decoder owns). A name seen again replaces the earlier range.
void NoteTarget(const char *name, GLuint texture, std::size_t bytes);
void NoteRange(const char *name, const void *address, std::size_t bytes);

// Any thread: asks for a check at the start of the render thread's next Service. `when` must be a string literal.
void Request(const char *when);

// Render thread, once per frame: the requested check, and the check after 60 s of play (`playing` is true while the run
// is shown).
void Service(bool playing);

// Render thread: compares now and writes the block. `when` names the moment in the log.
void Check(const char *when);

} // namespace render::texture_audit
