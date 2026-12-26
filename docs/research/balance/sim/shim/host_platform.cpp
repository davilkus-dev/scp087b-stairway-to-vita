// host side of what the game core needs: clock, log, resource set (real meshes, dummy textures and font)
#include "engine/render/resource_set.h"
#include "engine/render/texture.h"
#include "host.h"
#include "platform/log.h"
#include "platform/runtime.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
namespace platform {
std::uint64_t MonotonicMicros() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
Log::Log(const char *, Mode m) : mode_(m) {}
Log::~Log() {}
void Log::Write(const char *f, ...) {
    if (!host::verbose)
        return;
    va_list a;
    va_start(a, f);
    std::vfprintf(stderr, f, a);
    va_end(a);
}
void Log::Flush() {}
} // namespace platform
namespace host {
bool verbose = false;
static std::map<std::string, render::Mesh> meshes;
static std::map<std::string, render::Texture> textures;
static render::Font font;
bool LoadAssets(const std::string &dir) {
    std::ifstream in(dir + "/meshes.txt");
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        std::istringstream ss(line);
        std::string name, fn;
        unsigned a, b;
        ss >> name >> fn >> a >> b;
        std::ifstream f(dir + "/" + fn, std::ios::binary);
        std::vector<std::uint8_t> d((std::istreambuf_iterator<char>(f)), {});
        assets::Entry e;
        std::memset((void *)&e, 0, sizeof e);
        e.meta0 = a;
        e.meta1 = b;
        const char *err = nullptr;
        render::PreparedMesh prepared; // D-194: a mesh is made in two steps
        if (!render::PrepareMesh(e, d.data(), d.size(), prepared, err) ||
            !render::UploadMesh(prepared, meshes[name], err)) {
            if (d.size() && a)
                std::fprintf(stderr, "mesh %s: %s\n", name.c_str(), err ? err : "?");
        }
        ++n;
    }
    return n > 0;
}
} // namespace host
namespace render {
void ResourceSet::Unload() {}
const Texture *ResourceSet::FindTexture(const char *n) const {
    return &host::textures[n];
}
const Mesh *ResourceSet::FindMesh(const char *n) const {
    auto it = host::meshes.find(n);
    return it == host::meshes.end() ? nullptr : &it->second;
}
const Font *ResourceSet::FindFont(const char *) const {
    return &host::font;
}
} // namespace render
#include "engine/draw2d/canvas_text.h"
namespace draw2d {
int LayoutCanvasText(const assets::FontView &, const char *, int, int, bool, bool, int, int, CanvasText &out) {
    out.count = 0;
    return 0;
}
} // namespace draw2d
