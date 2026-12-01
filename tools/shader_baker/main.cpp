#include "probe.h"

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

} // namespace

int main() {
    InitGraphics();
    sceIoMkdir(kDirectory, 0777);
    WriteLog(kLogPath, "Baking the graphics probe programs.");
    std::vector<unsigned char> triangle, texture;
    const bool success = Bake("app0:triangle.vert", "app0:triangle.frag", triangle) &&
                         Bake("app0:texture.vert", "app0:texture.frag", texture) &&
                         WriteBinary(kBinaryPath, triangle) && WriteBinary(kTextureBinaryPath, texture);
    WriteLog(kLogPath, success ? "PASS: wrote probe.bin and texture.bin" : "FAIL: bake failed", "a");
    ShowStatus(success);
}
