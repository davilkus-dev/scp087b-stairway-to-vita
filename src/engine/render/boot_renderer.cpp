#include "boot_renderer.h"
#include "shader_binary.h"

#include "platform/runtime.h"

#include <vitaGL.h>

namespace boot_renderer {
namespace {

constexpr int kWidth = 960;
constexpr int kHeight = 544;
constexpr char kProgramPath[] = "app0:assets/shaders/boot-triangle.bin";
GLint offsetLocation = -1;

void Present() {
    vglSwapBuffers(GL_FALSE);
}

// The same swap with the common-dialog update on: the system draws its dialog (platform/message_dialog.h) over this frame.
void PresentWithDialog() {
    vglSwapBuffers(GL_TRUE);
}

} // namespace

const char *Init(platform::Log *log) {
    const std::uint64_t startUs = platform::MonotonicMicros();
    // M6 step 6.6 (D-154): vglInitExtended gives vitaGL ALL free physically contiguous memory (its PHYCONT pool, the third
    // place after VRAM and RAM for anything vitaGL allocates). The boot's intro video is decoded by the system's player into
    // physically contiguous blocks of its own (platform/video_player.cpp), so the pool starts EMPTY here (a threshold larger than any
    // size: the same call as vglInitExtended otherwise, with a 16 MiB RAM threshold and no dialog pool) and ProvidePhycontMemory
    // gives vitaGL its pool when the video is closed (vitaGL's own provision for "SceAvPlayer used only for an intro video").
    vglInitWithCustomThreshold(0, kWidth, kHeight, 16 * 1024 * 1024, 0, 0x7FFFFFFF, 0x7FFFFFFF, SCE_GXM_MULTISAMPLE_NONE);
    glViewport(0, 0, kWidth, kHeight);
    if (log != nullptr) {
        log->Write("BOOT: vglInit took %lu ms; vitaGL pools (MiB): vram %lu, ram %lu, phycont %lu, dialog %lu\n",
                   static_cast<unsigned long>((platform::MonotonicMicros() - startUs) / 1000),
                   static_cast<unsigned long>(vglMemTotal(VGL_MEM_VRAM) >> 20), static_cast<unsigned long>(vglMemTotal(VGL_MEM_RAM) >> 20),
                   static_cast<unsigned long>(vglMemTotal(VGL_MEM_PHYCONT) >> 20),
                   static_cast<unsigned long>(vglMemTotal(VGL_MEM_BUDGET) >> 20));
        log->Flush();
    }

    std::vector<unsigned char> bytes;
    switch (shader_binary::Read(kProgramPath, bytes)) {
    case shader_binary::ReadResult::Missing:
        return "FAIL: packaged assets/shaders/boot-triangle.bin is missing.";
    case shader_binary::ReadResult::Invalid:
        return "FAIL: packaged boot shader header, size or checksum is invalid.";
    case shader_binary::ReadResult::Loaded:
        break;
    }

    const GLuint program = glCreateProgram();
    glProgramBinary(program, 0, bytes.data(), static_cast<GLsizei>(bytes.size()));
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        return "FAIL: vitaGL could not link the baked boot program.";
    }

    // Match the position attribute and offset uniform in the hardware-tested triangle program.
    const GLint offset = glGetUniformLocation(program, "offsetX");
    if (offset == -1) {
        return "FAIL: baked boot program is missing offsetX. Use probe.bin from Shader Baker.";
    }

    constexpr float vertices[] = {-0.34f, -0.48f, 0.34f, -0.48f, 0.0f, 0.48f};
    GLuint buffer = 0;
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);

    glUseProgram(program);
    offsetLocation = offset;
    glDisable(GL_DEPTH_TEST);
    glClearColor(0.03f, 0.04f, 0.08f, 1.0f);
    return nullptr;
}

void ProvidePhycontMemory(std::size_t bytes) {
    vglPhycontMemLazyInit(bytes);
}

void PresentTriangle(float offsetX) {
    glUniform1f(offsetLocation, offsetX);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    Present();
}

void PresentProgress(float fraction) {
    const float f = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);
    glClearColor(0.03f + 0.25f * f, 0.04f + 0.25f * f, 0.08f + 0.30f * f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    Present();
    glClearColor(0.03f, 0.04f, 0.08f, 1.0f);
}

void PresentDialogFrame() {
    glClearColor(0.03f, 0.04f, 0.08f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    PresentWithDialog();
}

void PresentFailure() {
    glClearColor(0.65f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    Present();
}

} // namespace boot_renderer
