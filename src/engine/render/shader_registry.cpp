#include "shader_registry.h"

#include "engine/render/shader_binary.h"

#include <cstdio>
#include <vector>

namespace shader_registry {
namespace {

using shader_programs::ProgramInfo;

Program g_programs[shader_programs::kProgramCount];

// Loads one program. On success `reason` holds the binary size, on failure what is wrong.
bool LoadOne(const ProgramInfo &info, Program &program, char (&reason)[160]) {
    char path[96];
    std::snprintf(path, sizeof(path), "app0:assets/shaders/%s.bin", info.name);
    std::vector<unsigned char> bytes;
    switch (shader_binary::Read(path, bytes)) {
    case shader_binary::ReadResult::Missing:
        std::snprintf(reason, sizeof(reason), "%s is missing from the package", path);
        return false;
    case shader_binary::ReadResult::Invalid:
        std::snprintf(reason, sizeof(reason), "%s has an invalid header, size or checksum", path);
        return false;
    case shader_binary::ReadResult::Loaded:
        break;
    }

    // The same call sequence as the hardware-tested boot triangle (boot_renderer.cpp). The binary carries the
    // attribute locations the baker bound before linking.
    const GLuint handle = glCreateProgram();
    if (handle == 0) {
        std::snprintf(reason, sizeof(reason), "glCreateProgram failed (out of program slots)");
        return false;
    }
    glProgramBinary(handle, 0, bytes.data(), static_cast<GLsizei>(bytes.size()));
    GLint linked = GL_FALSE;
    glGetProgramiv(handle, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        std::snprintf(reason, sizeof(reason), "glProgramBinary did not give a linked program (%u bytes)",
                      static_cast<unsigned>(bytes.size()));
        return false;
    }
    program.handle = handle;

    // Attributes: the renderer feeds glVertexAttribPointer with the table's indices. Uniforms: every name the
    // renderer sets. Everything missing is listed, not only the first.
    char problems[160] = "";
    std::size_t used = 0;
    const auto add = [&](const char *kind, const char *name) {
        const int written =
            std::snprintf(problems + used, sizeof(problems) - used, "%s%s %s", used == 0 ? "" : ", ", kind, name);
        if (written > 0) {
            used = used + static_cast<std::size_t>(written) < sizeof(problems)
                       ? used + static_cast<std::size_t>(written)
                       : sizeof(problems) - 1;
        }
    };
    for (unsigned i = 0; info.attributes[i] != nullptr; ++i) {
        const GLint location = glGetAttribLocation(handle, info.attributes[i]);
        if (location < 0) {
            add("missing attribute", info.attributes[i]);
        } else if (location != static_cast<GLint>(i)) {
            add("misplaced attribute", info.attributes[i]);
        }
    }
    for (unsigned i = 0; info.uniforms[i] != nullptr; ++i) {
        program.uniform[i] = glGetUniformLocation(handle, info.uniforms[i]);
        if (program.uniform[i] == -1) {
            add("missing uniform", info.uniforms[i]);
        }
    }
    if (used != 0) {
        std::snprintf(reason, sizeof(reason), "%s", problems);
        return false;
    }
    std::snprintf(reason, sizeof(reason), "%u bytes", static_cast<unsigned>(bytes.size()));
    return true;
}

} // namespace

bool Load(platform::Log &log) {
    bool ok = true;
    char firstFailure[200] = "";
    for (std::size_t i = 0; i < shader_programs::kProgramCount; ++i) {
        const ProgramInfo &info = shader_programs::kPrograms[i];
        Program &program = g_programs[i];
        program = Program{};
        for (GLint &location : program.uniform) {
            location = -1;
        }
        char reason[160] = "";
        const bool loaded = LoadOne(info, program, reason);
        log.Write("SHADER: %s %s %s\n", info.name, loaded ? "ok" : "FAIL", reason);
        log.Flush();
        if (!loaded && ok) {
            ok = false;
            std::snprintf(firstFailure, sizeof(firstFailure), "%s: %s", info.name, reason);
        }
    }
    if (ok) {
        log.Write("SHADERS: OK\n");
    } else {
        log.Write("SHADERS: FAIL %s\n", firstFailure);
    }
    log.Flush();
    return ok;
}

const Program &Get(shader_programs::Id id) {
    return g_programs[static_cast<std::size_t>(id)];
}

} // namespace shader_registry
