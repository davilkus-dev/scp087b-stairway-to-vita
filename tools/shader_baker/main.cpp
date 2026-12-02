// Shader Baker: the developer-only app (Title ID DAVG00088, never shipped) that compiles the game's shaders on
// the developer's console and exports them as precompiled programs (D-101, D-133). It needs
// ur0:data/libshacccg.suprx. See tools/shader_baker/README.md.
//
// One run bakes, in this order:
//   1. the two graphics-probe programs (probe.bin = boot triangle, texture.bin), as before;
//   2. every program of src/engine/render/shader_programs.h from the sources packaged in app0:shaders/.
// Each program is compiled, linked with the attribute locations of the table, checked against the table's
// uniforms and exported with glGetProgramBinary. If every program passes, all binaries and manifest.json are
// published together under ux0:data/DAVG00087-shaders/ (the transaction of the previous baker, now for the
// whole set). The screen lists PASS or FAIL per program; Cross or Circle exits.

#include "engine/render/shader_programs.h"
#include "manifest.h"
#include "probe.h"
#include "sha256.h"

#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>

#include <cerrno>
#include <cstdarg>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <vector>

#ifndef VITAGL_COMMIT
#error "VITAGL_COMMIT must be defined by CMake (the pinned third_party/vitaGL commit)."
#endif

namespace {

using namespace graphics_probe;

constexpr char kLogPath[] = "ux0:data/DAVG00087-shaders/baker.log";
constexpr char kManifestFile[] = "manifest.json";
constexpr std::size_t kMaxSourceBytes = 64 * 1024;

void Log(const char *format, ...) __attribute__((format(printf, 1, 2)));
void Log(const char *format, ...) {
    char line[768];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    WriteLog(kLogPath, line, "a");
}

std::string Format(const char *format, ...) __attribute__((format(printf, 1, 2)));
std::string Format(const char *format, ...) {
    char text[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    return text;
}

// --- Programs to bake -----------------------------------------------------------------------------

struct Job {
    std::string name;                     // log, screen and manifest name
    std::string outputFile;               // file name under ux0:data/DAVG00087-shaders/
    std::string vertexFile, fragmentFile; // source file names ("triangle.vert", "world_ffp.vert", ...)
    std::string vertexPath, fragmentPath; // where the VPK has them
    std::vector<std::string> attributes;  // attribute location = index
    std::vector<std::string> uniforms;    // must exist after linking
    bool game = false;                    // listed in manifest.json
};

struct Result {
    bool passed = false;
    std::string detail;                 // size on success, the reason on failure
    std::string vertexSha, fragmentSha; // SHA-256 of the source files as packaged
    std::vector<unsigned char> file;    // the exported file: 12-byte envelope + program binary
    std::string fileSha;                // SHA-256 of `file`
    GLuint program = 0;                 // the linked program (used to draw the result list)
};

std::vector<Job> MakeJobs() {
    std::vector<Job> jobs;
    // The graphics probe's programs. Their sources live in tools/graphics_probe/ and are packaged at the VPK root.
    jobs.push_back({"probe (boot triangle)",
                    "probe.bin",
                    "triangle.vert",
                    "triangle.frag",
                    "app0:triangle.vert",
                    "app0:triangle.frag",
                    {"position"},
                    {"offsetX"},
                    false});
    jobs.push_back({"texture (graphics probe)",
                    "texture.bin",
                    "texture.vert",
                    "texture.frag",
                    "app0:texture.vert",
                    "app0:texture.frag",
                    {"position"},
                    {"sourceTexture"},
                    false});
    for (const auto &info : shader_programs::kPrograms) {
        Job job;
        job.name = info.name;
        job.outputFile = std::string(info.name) + ".bin";
        job.vertexFile = info.vertex;
        job.fragmentFile = info.fragment;
        job.vertexPath = std::string("app0:shaders/") + info.vertex;
        job.fragmentPath = std::string("app0:shaders/") + info.fragment;
        for (const char *const *name = info.attributes; *name != nullptr; ++name) {
            job.attributes.emplace_back(*name);
        }
        for (const char *const *name = info.uniforms; *name != nullptr; ++name) {
            job.uniforms.emplace_back(*name);
        }
        job.game = true;
        jobs.push_back(std::move(job));
    }
    return jobs;
}

// --- Baking ---------------------------------------------------------------------------------------

bool ReadSource(const std::string &path, std::string &text, std::string &sha, std::string &failure) {
    std::FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        failure = "could not open " + path;
        return false;
    }
    text.clear();
    char chunk[1024];
    std::size_t got = 0;
    while ((got = std::fread(chunk, 1, sizeof(chunk), file)) > 0 && text.size() <= kMaxSourceBytes) {
        text.append(chunk, got);
    }
    const bool failed = std::ferror(file) != 0;
    std::fclose(file);
    if (failed || text.empty() || text.size() > kMaxSourceBytes) {
        failure = "unreadable, empty or too large: " + path;
        return false;
    }
    sha = sha256::Hex(text.data(), text.size());
    return true;
}

bool Compile(GLuint shader, const std::string &path, const std::string &text, std::string &failure) {
    const char *source = text.c_str();
    const auto length = static_cast<GLint>(text.size());
    glShaderSource(shader, 1, &source, &length);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled == GL_TRUE) {
        return true;
    }
    char info[1024]{};
    glGetShaderInfoLog(shader, sizeof(info), nullptr, info);
    Log("%s: shader compilation failed. Check that ur0:data/libshacccg.suprx is present.", path.c_str());
    Log("%s", info);
    failure = "compile " + path.substr(path.rfind('/') + 1);
    return false;
}

std::vector<unsigned char> Envelope(const std::vector<unsigned char> &binary) {
    const BinaryHeader header{kFormat, static_cast<std::uint32_t>(binary.size()),
                              Checksum(binary.data(), binary.size())};
    std::vector<unsigned char> file(sizeof(header) + binary.size());
    std::memcpy(file.data(), &header, sizeof(header));
    std::memcpy(file.data() + sizeof(header), binary.data(), binary.size());
    return file;
}

Result Bake(const Job &job) {
    Result result;
    std::string vertexText, fragmentText, failure;
    if (!ReadSource(job.vertexPath, vertexText, result.vertexSha, failure) ||
        !ReadSource(job.fragmentPath, fragmentText, result.fragmentSha, failure)) {
        result.detail = failure;
        return result;
    }

    const GLuint vertex = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
    const GLuint fragment = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!Compile(vertex, job.vertexPath, vertexText, failure) ||
        !Compile(fragment, job.fragmentPath, fragmentText, failure)) {
        result.detail = failure;
        return result;
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    for (std::size_t i = 0; i < job.attributes.size(); ++i) {
        glBindAttribLocation(program, static_cast<GLuint>(i), job.attributes[i].c_str());
    }
    glLinkProgram(program);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        Log("%s: program link failed.", job.name.c_str());
        result.detail = "link";
        return result;
    }

    // The interface the renderer relies on: every attribute at its index, every uniform present. Names the
    // compiler dropped (an unused uniform) are reported here, at bake time, not on the console of a player.
    std::string problems;
    for (std::size_t i = 0; i < job.attributes.size(); ++i) {
        const GLint location = glGetAttribLocation(program, job.attributes[i].c_str());
        if (location != static_cast<GLint>(i)) {
            problems += Format(" attribute %s is at %d, expected %u;", job.attributes[i].c_str(), location,
                               static_cast<unsigned>(i));
        }
    }
    for (const auto &uniform : job.uniforms) {
        if (glGetUniformLocation(program, uniform.c_str()) == -1) {
            problems += " missing uniform " + uniform + ";";
        }
    }
    GLint activeAttributes = 0, activeUniforms = 0;
    glGetProgramiv(program, GL_ACTIVE_ATTRIBUTES, &activeAttributes);
    glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &activeUniforms);
    if (activeAttributes != static_cast<GLint>(job.attributes.size()) ||
        activeUniforms != static_cast<GLint>(job.uniforms.size())) {
        // Not a failure: the compiler may add parameters of its own. The numbers help to read a later difference.
        Log("%s: note: %d active attributes (table: %u), %d active uniforms and samplers (table: %u).",
            job.name.c_str(), activeAttributes, static_cast<unsigned>(job.attributes.size()), activeUniforms,
            static_cast<unsigned>(job.uniforms.size()));
    }
    if (!problems.empty()) {
        Log("%s: interface mismatch:%s", job.name.c_str(), problems.c_str());
        result.detail = problems.substr(1);
        return result;
    }

    GLint capacity = 0;
    glGetProgramiv(program, GL_PROGRAM_BINARY_LENGTH, &capacity);
    if (capacity <= 0 || static_cast<std::size_t>(capacity) > kMaxBinarySize) {
        Log("%s: unexpected program binary size %d.", job.name.c_str(), capacity);
        result.detail = "binary size";
        return result;
    }
    std::vector<unsigned char> binary(static_cast<std::size_t>(capacity));
    GLsizei length = 0;
    glGetProgramBinary(program, capacity, &length, nullptr, binary.data());
    if (length != capacity) {
        Log("%s: program binary export wrote %d of %d bytes.", job.name.c_str(), length, capacity);
        result.detail = "binary export";
        return result;
    }

    result.file = Envelope(binary);
    result.fileSha = sha256::Hex(result.file.data(), result.file.size());
    result.program = program;
    result.passed = true;
    result.detail = Format("%u bytes", static_cast<unsigned>(result.file.size()));
    return result;
}

// --- Publishing: all files or none ------------------------------------------------------------------

constexpr char kWorkDirectory[] = "ux0:data/DAVG00087-shaders/bake-work";

struct Output {
    std::string path; // final path
    std::string filename;
    std::string backup; // file name of the previous version inside bake-pending
    const std::vector<unsigned char> *bytes;
};
using Outputs = std::vector<Output>;

enum class PathKind { Missing, File, Directory, Other, Error };

PathKind Inspect(const std::string &path) {
    struct stat status {};
    if (::stat(path.c_str(), &status) != 0) {
        return errno == ENOENT ? PathKind::Missing : PathKind::Error;
    }
    if (S_ISREG(status.st_mode)) {
        return PathKind::File;
    }
    return S_ISDIR(status.st_mode) ? PathKind::Directory : PathKind::Other;
}

std::string Under(const char *directory, const std::string &filename) {
    return std::string(directory) + '/' + filename;
}

bool WriteFile(const std::string &path, const std::vector<unsigned char> &bytes) {
    std::FILE *file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        Log("Could not open %s for writing.", path.c_str());
        return false;
    }
    const bool written = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    const bool closed = std::fclose(file) == 0;
    if (!written || !closed) {
        std::remove(path.c_str());
        Log("Could not finish writing %s.", path.c_str());
        return false;
    }
    return true;
}

bool Move(const std::string &from, const std::string &to) {
    // Every rename should have a vacant destination, including on filesystems
    // that support replacing an existing target.
    if (Inspect(to) == PathKind::Missing && sceIoRename(from.c_str(), to.c_str()) >= 0) {
        return true;
    }
    Log("Could not rename %s to %s", from.c_str(), to.c_str());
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
        for (const std::string *name : {&output.filename, &output.backup}) {
            const auto path = Under(kWorkDirectory, *name);
            const PathKind kind = Inspect(path);
            if (kind != PathKind::Missing && (kind != PathKind::File || sceIoRemove(path.c_str()) < 0)) {
                return false;
            }
        }
    }
    return sceIoRmdir(kWorkDirectory) >= 0;
}

bool RestorePreviousSet(const Outputs &outputs) {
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
        if (stagedKind == PathKind::Missing && Inspect(output.path) == PathKind::File && !Move(output.path, staged)) {
            return false;
        }
        if (backupKind == PathKind::File && !Move(backup, output.path)) {
            return false;
        }
    }
    return Move(kPendingDirectory, kWorkDirectory);
}

bool PublishSet(const Outputs &outputs) {
    if (!ClearWorkDirectory(outputs)) {
        Log("Could not clear the previous bake-work directory.");
        return false;
    }
    const auto pending = Inspect(kPendingDirectory);
    if (pending != PathKind::Missing &&
        (pending != PathKind::Directory || !RestorePreviousSet(outputs) || !ClearWorkDirectory(outputs))) {
        Log("Could not recover the interrupted bake. Keep bake-pending and its files.");
        return false;
    }

    if (sceIoMkdir(kWorkDirectory, 0777) < 0) {
        Log("Could not create the bake-work directory.");
        return false;
    }
    for (const auto &output : outputs) {
        Log("Writing %s", output.filename.c_str());
        if (!WriteFile(Under(kWorkDirectory, output.filename), *output.bytes)) {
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
        return true;
    }();
    if (!published && !RestorePreviousSet(outputs)) {
        Log("Rollback incomplete. Keep bake-pending and retry with the compiler available.");
        return false;
    }
    if (!ClearWorkDirectory(outputs)) {
        Log("Could not remove bake-work after completing the transaction.");
    }
    return published;
}

std::string MakeManifest(const std::vector<Job> &jobs, const std::vector<Result> &results) {
    std::vector<shader_manifest::Entry> entries;
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        if (jobs[i].game) {
            entries.push_back({jobs[i].name, jobs[i].outputFile, results[i].file.size(), results[i].fileSha,
                               jobs[i].vertexFile, results[i].vertexSha, jobs[i].fragmentFile, results[i].fragmentSha});
        }
    }
    return shader_manifest::Make(VITAGL_COMMIT, entries);
}

// --- Screen: a pass / fail list without a font library ----------------------------------------------
// 5x7 glyphs (the public 5x7 ASCII table for 0x20-0x5F, bit 0 = top row), drawn as scissored clears,
// so the baker needs no shader of its own and no text library.

constexpr unsigned char kGlyphs[64][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00},
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62},
    {0x36, 0x49, 0x56, 0x20, 0x50}, {0x00, 0x08, 0x07, 0x03, 0x00}, {0x00, 0x1C, 0x22, 0x41, 0x00},
    {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x2A, 0x1C, 0x7F, 0x1C, 0x2A}, {0x08, 0x08, 0x3E, 0x08, 0x08},
    {0x00, 0x80, 0x70, 0x30, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x00, 0x60, 0x60, 0x00},
    {0x20, 0x10, 0x08, 0x04, 0x02}, {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00},
    {0x72, 0x49, 0x49, 0x49, 0x46}, {0x21, 0x41, 0x49, 0x4D, 0x33}, {0x18, 0x14, 0x12, 0x7F, 0x10},
    {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x31}, {0x41, 0x21, 0x11, 0x09, 0x07},
    {0x36, 0x49, 0x49, 0x49, 0x36}, {0x46, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x00, 0x14, 0x00, 0x00},
    {0x00, 0x40, 0x34, 0x00, 0x00}, {0x00, 0x08, 0x14, 0x22, 0x41}, {0x14, 0x14, 0x14, 0x14, 0x14},
    {0x00, 0x41, 0x22, 0x14, 0x08}, {0x02, 0x01, 0x59, 0x09, 0x06}, {0x3E, 0x41, 0x5D, 0x59, 0x4E},
    {0x7C, 0x12, 0x11, 0x12, 0x7C}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
    {0x7F, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01},
    {0x3E, 0x41, 0x41, 0x51, 0x73}, {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00},
    {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
    {0x7F, 0x02, 0x1C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46},
    {0x26, 0x49, 0x49, 0x49, 0x32}, {0x03, 0x01, 0x7F, 0x01, 0x03}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
    {0x03, 0x04, 0x78, 0x04, 0x03}, {0x61, 0x59, 0x49, 0x4D, 0x43}, {0x00, 0x7F, 0x41, 0x41, 0x41},
    {0x02, 0x04, 0x08, 0x10, 0x20}, {0x00, 0x41, 0x41, 0x41, 0x7F}, {0x04, 0x02, 0x01, 0x02, 0x04},
    {0x40, 0x40, 0x40, 0x40, 0x40}};

constexpr int kScale = 3;
constexpr int kLineHeight = 9 * kScale;
constexpr int kMargin = 24;

// Rectangles collected per colour, uploaded once into vertex buffers and drawn each frame with the baker's
// own freshly compiled fx_fade program (a solid colour quad: the list also shows that this program works).
struct Batch {
    float rgb[3];
    std::vector<float> vertices; // two triangles per rectangle, x y in pixels from the top left
    GLuint buffer = 0;
    GLsizei count = 0;
};

class Canvas {
  public:
    void Rect(int x, int y, int w, int h, float r, float g, float b) {
        Batch &batch = BatchFor(r, g, b);
        const float x0 = static_cast<float>(x), y0 = static_cast<float>(y);
        const float x1 = static_cast<float>(x + w), y1 = static_cast<float>(y + h);
        const float quad[12] = {x0, y0, x1, y0, x0, y1, x1, y0, x1, y1, x0, y1};
        batch.vertices.insert(batch.vertices.end(), quad, quad + 12);
    }

    void Text(int x, int y, const std::string &text, float r, float g, float b) {
        for (char raw : text) {
            char c = raw >= 'a' && raw <= 'z' ? static_cast<char>(raw - 32) : raw;
            if (c < 32 || c > 95) {
                c = '?';
            }
            const unsigned char *columns = kGlyphs[c - 32];
            for (int column = 0; column < 5; ++column) {
                int row = 0;
                while (row < 7) {
                    if (((columns[column] >> row) & 1) == 0) {
                        ++row;
                        continue;
                    }
                    int run = 1;
                    while (row + run < 7 && ((columns[column] >> (row + run)) & 1) != 0) {
                        ++run;
                    }
                    Rect(x + column * kScale, y + row * kScale, kScale, run * kScale, r, g, b);
                    row += run;
                }
            }
            x += 6 * kScale;
        }
    }

    void Upload() {
        for (Batch &batch : batches_) {
            glGenBuffers(1, &batch.buffer);
            glBindBuffer(GL_ARRAY_BUFFER, batch.buffer);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(batch.vertices.size() * sizeof(float)),
                         batch.vertices.data(), GL_STATIC_DRAW);
            batch.count = static_cast<GLsizei>(batch.vertices.size() / 2);
        }
    }

    void Draw(GLuint program, GLint screenLocation, GLint colorLocation) const {
        glUseProgram(program);
        glUniform4f(screenLocation, 2.0f / kWidth, -2.0f / kHeight, -1.0f, 1.0f);
        glEnableVertexAttribArray(0);
        for (const Batch &batch : batches_) {
            glUniform4f(colorLocation, batch.rgb[0], batch.rgb[1], batch.rgb[2], 1.0f);
            glBindBuffer(GL_ARRAY_BUFFER, batch.buffer);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
            glDrawArrays(GL_TRIANGLES, 0, batch.count);
        }
    }

  private:
    Batch &BatchFor(float r, float g, float b) {
        for (Batch &batch : batches_) {
            if (batch.rgb[0] == r && batch.rgb[1] == g && batch.rgb[2] == b) {
                return batch;
            }
        }
        batches_.push_back(Batch{{r, g, b}, {}, 0, 0});
        return batches_.back();
    }

    std::vector<Batch> batches_;
};

struct Screen {
    std::vector<std::string> lines;
    std::vector<bool> passed;
    std::string footer;
    bool allPassed = false;
};

void Layout(const Screen &screen, Canvas &canvas) {
    int y = kMargin;
    canvas.Text(kMargin, y, "SHADER BAKER", 1.0f, 1.0f, 1.0f);
    y += kLineHeight * 2;
    for (std::size_t i = 0; i < screen.lines.size(); ++i) {
        const bool ok = screen.passed[i];
        canvas.Rect(kMargin, y, kScale * 4, kScale * 7, ok ? 0.0f : 0.85f, ok ? 0.75f : 0.0f, 0.0f);
        canvas.Text(kMargin + kScale * 8, y, screen.lines[i], 0.9f, 0.9f, 0.9f);
        y += kLineHeight;
    }
    y += kLineHeight;
    canvas.Text(kMargin, y, screen.footer, screen.allPassed ? 0.2f : 1.0f, screen.allPassed ? 1.0f : 0.3f, 0.2f);
    canvas.Text(kMargin, kHeight - kMargin - 7 * kScale, "CROSS OR CIRCLE: EXIT", 0.6f, 0.6f, 0.6f);
}

// Shows the list until Cross or Circle is pressed, then exits. `listProgram` is the baked fx_fade program (0 if
// it could not be built: the whole screen is then green for success or red for failure, as in the old baker).
[[noreturn]] void ShowResults(const Screen &screen, GLuint listProgram) {
    Canvas canvas;
    GLint screenLocation = -1, colorLocation = -1;
    if (listProgram != 0) {
        Layout(screen, canvas);
        canvas.Upload();
        screenLocation = glGetUniformLocation(listProgram, "screen");
        colorLocation = glGetUniformLocation(listProgram, "fadeColor");
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);
    bool armed = false; // ignore a button still held from launching the app
    for (;;) {
        if (listProgram != 0) {
            glClearColor(0.0f, 0.0f, 0.06f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            canvas.Draw(listProgram, screenLocation, colorLocation);
        } else {
            glClearColor(screen.allPassed ? 0.0f : 0.65f, screen.allPassed ? 0.55f : 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        vglSwapBuffers(GL_FALSE);
        SceCtrlData pad{};
        sceCtrlPeekBufferPositive(0, &pad, 1);
        const bool pressed = (pad.buttons & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE)) != 0;
        if (!pressed) {
            armed = true;
        } else if (armed) {
            Log("Exiting on request.");
            sceKernelExitProcess(0);
        }
    }
}

} // namespace

int main() {
    InitGraphics();
    sceIoMkdir(kDirectory, 0777);
    WriteLog(kLogPath, "Shader Baker (DAVG00088), vitaGL " VITAGL_COMMIT);

    const std::vector<Job> jobs = MakeJobs();
    std::vector<Result> results;
    Screen screen;
    bool allPassed = true;
    for (const Job &job : jobs) {
        Result result = Bake(job);
        Log("%s: %s %s%s", job.name.c_str(), result.passed ? "PASS" : "FAIL", result.detail.c_str(),
            result.passed ? (" sha256=" + result.fileSha).c_str() : "");
        screen.lines.push_back(job.name + (result.passed ? "  " : "  FAIL ") + result.detail);
        screen.passed.push_back(result.passed);
        allPassed = allPassed && result.passed;
        results.push_back(std::move(result));
    }

    bool published = false;
    if (allPassed) {
        const std::vector<unsigned char> manifestBytes = [&] {
            const std::string text = MakeManifest(jobs, results);
            return std::vector<unsigned char>(text.begin(), text.end());
        }();
        Outputs outputs;
        const auto add = [&](const std::string &filename, const std::vector<unsigned char> *bytes) {
            outputs.push_back({Under(kDirectory, filename), filename, filename + ".previous", bytes});
        };
        for (std::size_t i = 0; i < jobs.size(); ++i) {
            add(jobs[i].outputFile, &results[i].file);
        }
        add(kManifestFile, &manifestBytes);
        published = PublishSet(outputs);
    }

    screen.allPassed = allPassed && published;
    screen.footer = screen.allPassed ? "PASS: WROTE ALL PROGRAMS AND MANIFEST.JSON"
                                     : (allPassed ? "FAIL: COULD NOT PUBLISH, SEE BAKER.LOG" : "FAIL: NOTHING WRITTEN");
    Log("%s", screen.allPassed ? "PASS: wrote every program and manifest.json" : "FAIL: bake failed");
    GLuint listProgram = 0;
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        if (jobs[i].name == "fx_fade" && results[i].passed) {
            listProgram = results[i].program;
        }
    }
    ShowResults(screen, listProgram);
}
