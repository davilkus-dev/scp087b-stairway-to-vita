#include "probe.h"

#include <psp2/io/fcntl.h>

#include <array>
#include <cerrno>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace {

using namespace graphics_probe;

constexpr char kLogPath[] = "ux0:data/DAVG00087-shaders/baker.log";

bool Compile(GLuint shader, const char *path) {
    std::FILE *file = std::fopen(path, "rb");
    if (file == nullptr) {
        WriteLog(kLogPath, path, "a");
        WriteLog(kLogPath, "Could not open shader source.", "a");
        return false;
    }
    char source[4096];
    const std::size_t size = std::fread(source, 1, sizeof(source), file);
    const bool complete = size > 0 && size < sizeof(source) && std::feof(file) && !std::ferror(file);
    std::fclose(file);
    if (!complete) {
        WriteLog(kLogPath, path, "a");
        WriteLog(kLogPath, "Shader source was unreadable, empty, or too large.", "a");
        return false;
    }

    const char *text = source;
    const auto length = static_cast<GLint>(size);
    glShaderSource(shader, 1, &text, &length);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        char info[1024]{};
        glGetShaderInfoLog(shader, sizeof(info), nullptr, info);
        WriteLog(kLogPath, path, "a");
        WriteLog(kLogPath, "Shader compilation failed. Check that libshacccg.suprx is available.", "a");
        WriteLog(kLogPath, info, "a");
        return false;
    }
    return true;
}

bool Bake(const char *vertexPath, const char *fragmentPath, std::vector<unsigned char> &bytes) {
    const GLuint vertex = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
    const GLuint fragment = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!Compile(vertex, vertexPath) || !Compile(fragment, fragmentPath)) {
        return false;
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "position");
    glLinkProgram(program);

    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        WriteLog(kLogPath, "Program link failed.", "a");
        return false;
    }

    GLint capacity = 0;
    glGetProgramiv(program, GL_PROGRAM_BINARY_LENGTH, &capacity);
    if (capacity <= 0 || static_cast<std::size_t>(capacity) > kMaxBinarySize) {
        WriteLog(kLogPath, "Unexpected program binary size.", "a");
        return false;
    }

    bytes.resize(static_cast<std::size_t>(capacity));
    GLsizei length = 0;
    glGetProgramBinary(program, capacity, &length, nullptr, bytes.data());
    if (length != capacity) {
        WriteLog(kLogPath, "Program binary export did not write the expected length.", "a");
        return false;
    }

    return true;
}

bool WriteBinary(const char *binaryPath, const std::vector<unsigned char> &bytes) {
    WriteLog(kLogPath, binaryPath, "a");
    const BinaryHeader header{kFormat, static_cast<std::uint32_t>(bytes.size()), Checksum(bytes.data(), bytes.size())};
    std::FILE *file = std::fopen(binaryPath, "wb");
    if (file == nullptr) {
        WriteLog(kLogPath, "Could not open the program binary for writing.", "a");
        return false;
    }
    const bool written = std::fwrite(&header, sizeof(header), 1, file) == 1 &&
                         std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    const bool closed = std::fclose(file) == 0;
    if (!written || !closed) {
        std::remove(binaryPath);
        WriteLog(kLogPath, "Could not finish writing the program binary.", "a");
        return false;
    }
    return true;
}

constexpr char kWorkDirectory[] = "ux0:data/DAVG00087-shaders/bake-work";

struct Output {
    const char *path;
    const char *filename;
    const char *backup;
    const std::vector<unsigned char> &bytes;
};
using Outputs = std::array<Output, 2>;

enum class PathKind { Missing, File, Directory, Other, Error };

PathKind Inspect(const std::string &path) {
    struct stat status{};
    if (::stat(path.c_str(), &status) != 0) {
        return errno == ENOENT ? PathKind::Missing : PathKind::Error;
    }
    if (S_ISREG(status.st_mode)) {
        return PathKind::File;
    }
    return S_ISDIR(status.st_mode) ? PathKind::Directory : PathKind::Other;
}

std::string Under(const char *directory, const char *filename) {
    return std::string(directory) + '/' + filename;
}

bool Move(const std::string &from, const std::string &to) {
    // Every rename should have a vacant destination, including on filesystems
    // that support replacing an existing target.
    if (Inspect(to) == PathKind::Missing && sceIoRename(from.c_str(), to.c_str()) >= 0) {
        return true;
    }
    WriteLog(kLogPath, ("Could not rename " + from + " to " + to).c_str(), "a");
    return false;
}

bool ClearWorkDirectory(const Outputs &outputs) {
    const PathKind work = Inspect(kWorkDirectory);
    if (work == PathKind::Missing) {
        return true;
    }
    if (work != PathKind::Directory) {
        return false;
    }
    for (const auto &output : outputs) {
        for (const char *name : {output.filename, output.backup}) {
            const auto path = Under(kWorkDirectory, name);
            const PathKind kind = Inspect(path);
            if (kind != PathKind::Missing &&
                (kind != PathKind::File || sceIoRemove(path.c_str()) < 0)) {
                return false;
            }
        }
    }
    return sceIoRmdir(kWorkDirectory) >= 0;
}

bool RestorePreviousPair(const Outputs &outputs) {
    for (const auto &output : outputs) {
        const auto staged = Under(kPendingDirectory, output.filename);
        const auto backup = Under(kPendingDirectory, output.backup);
        const PathKind stagedKind = Inspect(staged);
        const PathKind backupKind = Inspect(backup);
        if ((stagedKind != PathKind::File && stagedKind != PathKind::Missing) ||
            (backupKind != PathKind::File && backupKind != PathKind::Missing)) {
            return false;
        }
        // A consumed staging file was published. Move it back before restoring
        // the backup so either step can be retried after interruption.
        if (stagedKind == PathKind::Missing && !Move(output.path, staged)) {
            return false;
        }
        if (backupKind == PathKind::File && !Move(backup, output.path)) {
            return false;
        }
    }
    return Move(kPendingDirectory, kWorkDirectory);
}

bool PublishPair(const Outputs &outputs) {
    if (!ClearWorkDirectory(outputs)) {
        WriteLog(kLogPath, "Could not clear the previous bake-work directory.", "a");
        return false;
    }
    const auto pending = Inspect(kPendingDirectory);
    if (pending != PathKind::Missing &&
        (pending != PathKind::Directory || !RestorePreviousPair(outputs) || !ClearWorkDirectory(outputs))) {
        WriteLog(kLogPath, "Could not recover the interrupted bake. Keep bake-pending and its files.", "a");
        return false;
    }

    if (sceIoMkdir(kWorkDirectory, 0777) < 0) {
        WriteLog(kLogPath, "Could not create the bake-work directory.", "a");
        return false;
    }
    for (const auto &output : outputs) {
        if (!WriteBinary(Under(kWorkDirectory, output.filename).c_str(), output.bytes)) {
            return false;
        }
    }
    if (!Move(kWorkDirectory, kPendingDirectory)) {
        return false;
    }

    const bool published = [&] {
        for (const auto &output : outputs) {
            const auto original = Inspect(output.path);
            if (original != PathKind::Missing &&
                (original != PathKind::File || !Move(output.path, Under(kPendingDirectory, output.backup)))) {
                return false;
            }
        }
        for (const auto &output : outputs) {
            if (!Move(Under(kPendingDirectory, output.filename), output.path)) {
                return false;
            }
        }
        // Once this rename succeeds, both public files belong to the new bake.
        return Move(kPendingDirectory, kWorkDirectory);
    }();

    if (!published && !RestorePreviousPair(outputs)) {
        WriteLog(kLogPath, "Rollback incomplete. Keep bake-pending and retry with the compiler available.", "a");
        return false;
    }
    if (!ClearWorkDirectory(outputs)) {
        WriteLog(kLogPath, "Could not remove bake-work after completing the transaction.", "a");
    }
    return published;
}

} // namespace

int main() {
    InitGraphics();
    sceIoMkdir(kDirectory, 0777);
    WriteLog(kLogPath, "Baking the graphics probe programs.");
    std::vector<unsigned char> triangle, texture;
    const Outputs outputs{{
        {kBinaryPath, "probe.bin", "probe.previous", triangle},
        {kTextureBinaryPath, "texture.bin", "texture.previous", texture},
    }};
    const bool success = Bake("app0:triangle.vert", "app0:triangle.frag", triangle) &&
                         Bake("app0:texture.vert", "app0:texture.frag", texture) &&
                         PublishPair(outputs);
    WriteLog(kLogPath, success ? "PASS: wrote probe.bin and texture.bin" : "FAIL: bake failed", "a");
    ShowStatus(success);
}
