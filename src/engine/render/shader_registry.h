#pragma once

// The game's precompiled shader programs (D-101, D-133). `Load` reads every program of
// shader_programs.h from app0:assets/shaders/<name>.bin (staged by tools/check_shaders.py from the
// Shader Baker's export), creates it with glProgramBinary, checks GL_LINK_STATUS, and looks up the
// attributes and uniforms the table names. Nothing is compiled: no glCompileShader anywhere in the game.
//
// vitaGL calls live in shader_registry.cpp only (rule 8). Needs vitaGL initialised (boot_renderer::Init).

#include "engine/render/shader_programs.h"
#include "platform/log.h"

#include <vitaGL.h>

namespace shader_registry {

struct Program {
    GLuint handle = 0; // 0 if the program failed to load
    // Location of kPrograms[id].uniforms[i]; -1 if the linked program lacks it (a load failure).
    GLint uniform[shader_programs::kMaxUniforms] = {};
};

// Loads and checks every program. Writes one "SHADER: <name> ok|FAIL <detail>" line per program to `log`, then
// "SHADERS: OK" or "SHADERS: FAIL <first failing program>: <reason>". A failing program does not stop the
// others, so one boot shows everything that is wrong. Returns true if every program loaded.
bool Load(platform::Log &log);

// Valid after Load. A program that failed to load has handle 0.
const Program &Get(shader_programs::Id id);

} // namespace shader_registry
