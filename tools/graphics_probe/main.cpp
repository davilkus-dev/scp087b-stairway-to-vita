#include "probe.h"

#include <psp2/ctrl.h>

#include <cmath>
#include <vector>

namespace {

using namespace graphics_probe;

constexpr char kLogPath[] = "ux0:data/DAVG00087-shaders/probe.log";

struct Target {
    GLuint texture = 0;
    GLuint framebuffer = 0;
};

[[noreturn]] void Fail(const char *message) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    WriteLog(kLogPath, message, "a");
    ShowStatus(false);
}

GLuint LoadProgram() {
    std::FILE *file = std::fopen(kBinaryPath, "rb");
    if (file == nullptr) {
        Fail("FAIL S-5: probe.bin missing. Run Shader Baker first.");
    }

    BinaryHeader header{};
    if (std::fread(&header, sizeof(header), 1, file) != 1 || header.format != kFormat ||
        header.size == 0 || header.size > kMaxBinarySize) {
        std::fclose(file);
        Fail("FAIL S-5: invalid probe.bin header. Re-run Shader Baker.");
    }
    std::vector<unsigned char> bytes(header.size);
    const bool complete = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size() &&
                          std::fgetc(file) == EOF && !std::ferror(file);
    std::fclose(file);
    if (!complete || Checksum(bytes.data(), bytes.size()) != header.checksum) {
        Fail("FAIL S-5: invalid probe.bin payload. Re-run Shader Baker.");
    }

    const GLuint program = glCreateProgram();
    glProgramBinary(program, 0, bytes.data(), static_cast<GLsizei>(bytes.size()));
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        Fail("FAIL S-5: glProgramBinary did not link the triangle program.");
    }
    return program;
}

Target MakeTarget(bool multisampled) {
    Target target;
    glGenTextures(1, &target.texture);
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kWidth, kHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

    glGenFramebuffers(1, &target.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
    if (multisampled) {
        glFramebufferTexture2DMultisample(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0, 4);
    } else {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
    }
    if (target.texture == 0 || target.framebuffer == 0 ||
        glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        Fail(multisampled ? "FAIL S-1: 4x MSAA scene framebuffer incomplete."
                          : "FAIL S-1: history framebuffer incomplete.");
    }
    return target;
}

void DrawTriangle(GLint offsetLocation, float offset) {
    glClear(GL_COLOR_BUFFER_BIT);
    glUniform1f(offsetLocation, offset);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Blit(GLuint from, GLuint to, int left, int right) {
    glBlitNamedFramebuffer(from, to, 0, 0, kWidth, kHeight, left, 0, right, kHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

} // namespace

int main() {
    InitGraphics();
    sceIoMkdir(kDirectory, 0777);
    WriteLog(kLogPath, "Graphics Probe started.");
    const GLuint program = LoadProgram();
    const GLint offsetLocation = glGetUniformLocation(program, "offsetX");
    if (offsetLocation == -1) {
        Fail("FAIL S-5: offsetX missing in the loaded program.");
    }
    glUseProgram(program);

    constexpr float vertices[] = {-0.34f, -0.48f, 0.34f, -0.48f, 0.0f, 0.48f};
    GLuint vertexBuffer = 0;
    glGenBuffers(1, &vertexBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);
    glClearColor(0.03f, 0.04f, 0.08f, 1.0f);
    glDisable(GL_DEPTH_TEST);
    WriteLog(kLogPath, "S-5: binary linked. Verify a cyan triangle on screen.", "a");

    Target scene;
    Target history;
    bool showHistory = false;
    bool freezeHistory = false;
    unsigned previousButtons = 0;
    unsigned frame = 0;
    for (;;) {
        SceCtrlData input{};
        if (sceCtrlPeekBufferPositive(0, &input, 1) > 0) {
            const unsigned pressed = input.buttons & ~previousButtons;
            previousButtons = input.buttons;
            if ((pressed & SCE_CTRL_CROSS) != 0) {
                showHistory = !showHistory;
                if (showHistory && scene.framebuffer == 0) {
                    scene = MakeTarget(true);
                    history = MakeTarget(false);
                    glClear(GL_COLOR_BUFFER_BIT);
                    WriteLog(kLogPath, "S-1: framebuffers complete. Verify scene and history on screen.", "a");
                }
            }
            if (showHistory && (pressed & SCE_CTRL_SQUARE) != 0) {
                freezeHistory = !freezeHistory;
            }
        }

        const float offset = 0.5f * std::sin(static_cast<float>(frame % 180) * 0.034906585f);
        if (showHistory) {
            glBindFramebuffer(GL_FRAMEBUFFER, scene.framebuffer);
            DrawTriangle(offsetLocation, offset);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            Blit(scene.framebuffer, 0, 0, kWidth / 2);
            Blit(history.framebuffer, 0, kWidth / 2, kWidth);
            if (!freezeHistory) {
                Blit(scene.framebuffer, history.framebuffer, 0, kWidth);
            }
        } else {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            DrawTriangle(offsetLocation, offset);
        }
        vglSwapBuffers(GL_FALSE);
        ++frame;
    }
}
