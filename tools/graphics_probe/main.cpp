#include "dxt_test.h"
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

enum class Mode { Triangle, History, Msaa, Dxt };

[[noreturn]] void Fail(const char *message) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    WriteLog(kLogPath, message, "a");
    ShowStatus(false);
}

GLuint LoadProgram(const char *path) {
    WriteLog(kLogPath, path, "a");
    std::FILE *file = std::fopen(path, "rb");
    if (file == nullptr) {
        Fail("FAIL: program binary missing. Run the updated Shader Baker first.");
    }

    BinaryHeader header{};
    if (std::fread(&header, sizeof(header), 1, file) != 1 || header.format != kFormat ||
        header.size == 0 || header.size > kMaxBinarySize) {
        std::fclose(file);
        Fail("FAIL: invalid program binary header. Re-run Shader Baker.");
    }
    std::vector<unsigned char> bytes(header.size);
    const bool complete = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size() &&
                          std::fgetc(file) == EOF && !std::ferror(file);
    std::fclose(file);
    if (!complete || Checksum(bytes.data(), bytes.size()) != header.checksum) {
        Fail("FAIL: invalid program binary payload. Re-run Shader Baker.");
    }

    const GLuint program = glCreateProgram();
    glProgramBinary(program, 0, bytes.data(), static_cast<GLsizei>(bytes.size()));
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        Fail("FAIL: glProgramBinary did not link the program.");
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
        Fail(multisampled ? "FAIL S-1: 4x MSAA framebuffer incomplete."
                          : "FAIL S-1: single-sample framebuffer incomplete.");
    }
    return target;
}

GLuint MakeVertexBuffer(const float *vertices, GLsizei size) {
    GLuint buffer = 0;
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, size, vertices, GL_STATIC_DRAW);
    return buffer;
}

void BindVertexBuffer(GLuint buffer) {
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);
}

void DrawTriangle(GLuint framebuffer, GLint offsetLocation, float offset) {
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glClear(GL_COLOR_BUFFER_BIT);
    glUniform1f(offsetLocation, offset);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Blit(GLuint from, GLuint to, int left, int right, int crop = 0) {
    glBlitNamedFramebuffer(from, to, crop, 0, kWidth - crop, kHeight, left, 0, right, kHeight,
                           GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

} // namespace

int main() {
    InitGraphics();
    sceIoMkdir(kDirectory, 0777);
    WriteLog(kLogPath, "Graphics Probe started.");
    SceIoStat pending{};
    if (sceIoGetstat(kPendingDirectory, &pending) >= 0) {
        Fail("FAIL: a shader bake was interrupted. Re-run Shader Baker with the compiler available.");
    }
    const GLuint program = LoadProgram(kBinaryPath);
    const GLint offsetLocation = glGetUniformLocation(program, "offsetX");
    if (offsetLocation == -1) {
        Fail("FAIL S-5: offsetX missing in the loaded program.");
    }
    constexpr float triangle[] = {-0.34f, -0.48f, 0.34f, -0.48f, 0.0f, 0.48f};
    constexpr float pauseIcon[] = {
        0.78f, 0.78f, 0.82f, 0.78f, 0.78f, 0.92f, 0.82f, 0.92f,
        0.86f, 0.78f, 0.90f, 0.78f, 0.86f, 0.92f, 0.90f, 0.92f,
    };
    constexpr float quad[] = {-1.f, -1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f};
    const GLuint triangleBuffer = MakeVertexBuffer(triangle, sizeof(triangle));
    const GLuint pauseBuffer = MakeVertexBuffer(pauseIcon, sizeof(pauseIcon));
    const GLuint quadBuffer = MakeVertexBuffer(quad, sizeof(quad));
    glClearColor(0.03f, 0.04f, 0.08f, 1.0f);
    glDisable(GL_DEPTH_TEST);
    WriteLog(kLogPath, "S-5: binary linked. Verify a cyan triangle on screen.", "a");

    Target scene;
    Target history;
    Target singleSample;
    GLuint textureProgram = 0;
    DxtTextures textures{};
    Mode mode = Mode::Triangle;
    bool freezeHistory = false;
    unsigned previousButtons = 0;
    unsigned frame = 0;
    for (;;) {
        SceCtrlData input{};
        if (sceCtrlPeekBufferPositive(0, &input, 1) > 0) {
            const unsigned pressed = input.buttons & ~previousButtons;
            previousButtons = input.buttons;
            if ((pressed & SCE_CTRL_CROSS) != 0) {
                switch (mode) {
                case Mode::Triangle:
                    mode = Mode::History;
                    freezeHistory = false;
                    if (scene.framebuffer == 0) {
                        scene = MakeTarget(true);
                        history = MakeTarget(false);
                    }
                    glBindFramebuffer(GL_FRAMEBUFFER, history.framebuffer);
                    glClear(GL_COLOR_BUFFER_BIT);
                    WriteLog(kLogPath, "S-1 history: running.", "a");
                    break;
                case Mode::History:
                    mode = Mode::Msaa;
                    if (singleSample.framebuffer == 0) {
                        singleSample = MakeTarget(false);
                    }
                    WriteLog(kLogPath, "S-1 MSAA: 1x on left, 4x on right, both at native pixel scale.", "a");
                    break;
                case Mode::Msaa:
                    mode = Mode::Dxt;
                    if (textureProgram == 0) {
                        textureProgram = LoadProgram(kTextureBinaryPath);
                        textures = UploadDxtTextures(kLogPath);
                    }
                    WriteLog(kLogPath, "S-2: POT left, NPOT right. DXT1 top, DXT5 bottom.", "a");
                    break;
                case Mode::Dxt:
                    mode = Mode::Triangle;
                    break;
                }
            }
            if (mode == Mode::History && (pressed & SCE_CTRL_SQUARE) != 0) {
                freezeHistory = !freezeHistory;
                WriteLog(kLogPath, freezeHistory ? "S-1 history: frozen." : "S-1 history: resumed.", "a");
            }
        }

        if (mode == Mode::Dxt) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glClear(GL_COLOR_BUFFER_BIT);
            glUseProgram(textureProgram);
            BindVertexBuffer(quadBuffer);
            DrawDxtTextures(textures);
            vglSwapBuffers(GL_FALSE);
            ++frame;
            continue;
        }

        glUseProgram(program);
        BindVertexBuffer(triangleBuffer);
        const float offset = 0.5f * std::sin(static_cast<float>(frame % 180) * 0.034906585f);
        if (mode == Mode::History) {
            DrawTriangle(scene.framebuffer, offsetLocation, offset);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            Blit(scene.framebuffer, 0, 0, kWidth / 2);
            Blit(history.framebuffer, 0, kWidth / 2, kWidth);
            if (freezeHistory) {
                BindVertexBuffer(pauseBuffer);
                glUniform1f(offsetLocation, 0.f);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                glDrawArrays(GL_TRIANGLE_STRIP, 4, 4);
            } else {
                Blit(scene.framebuffer, history.framebuffer, 0, kWidth);
            }
        } else if (mode == Mode::Msaa) {
            DrawTriangle(singleSample.framebuffer, offsetLocation, 0.f);
            DrawTriangle(scene.framebuffer, offsetLocation, 0.f);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            // Crop identical 480-pixel regions into 480-pixel panes. The blit does not rescale edges.
            Blit(singleSample.framebuffer, 0, 0, kWidth / 2, kWidth / 4);
            Blit(scene.framebuffer, 0, kWidth / 2, kWidth, kWidth / 4);
        } else {
            DrawTriangle(0, offsetLocation, offset);
        }
        vglSwapBuffers(GL_FALSE);
        ++frame;
    }
}
