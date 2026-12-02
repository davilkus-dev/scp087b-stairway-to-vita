#include "resource_screen.h"

#include "core/mat4.h"
#include "engine/render/painter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace debug {
namespace {

constexpr painter::Color kWhite = {1.0f, 1.0f, 1.0f, 1.0f};
constexpr painter::Color kYellow = {1.0f, 0.9f, 0.3f, 1.0f};
constexpr painter::Color kRed = {1.0f, 0.3f, 0.3f, 1.0f};

constexpr float kPi = 3.14159265f;
constexpr float kTurnsPerTick = 1.0f / (60.0f * 24.0f); // one turn in 24 s of simulation time

// Grid of page 0: 4 x 3 cells; the names are the pack entry names.
constexpr const char *kGridTextures[12] = {
    "gfx/brickwall.jpg.t9",              // DXT1, 1024, 11 levels
    "gfx/concretewall.jpg.t9",           // DXT1, 1024
    "gfx/marble.jpg.t9",                 // DXT1, 512, 10 levels
    "gfx/door_1.jpg.t9",                 // DXT1, 512
    "gfx/npc/glimpse1.png.t11",          // DXT5, 256, alpha
    "gfx/npc/glimpse4.png.t11",          // DXT5, 512, alpha
    "gfx/endingscene_lightmap0.jpg.t57", // DXT1, 1024, clamped lightmap
    "gfx/fog.jpg.t9",                    // DXT1, 1024
    "gfx/white.jpg.t9",                  // DXT1, 1024
    "gfx/npc/173.jpg.t9",                // DXT1, 512
    "gfx/sign.jpg.t9",                   // DXT1, 512 (the 3D texture; page 1 shows the 2D image)
    "gfx/map/spinnen_bein_tex_2.jpg.t9", // DXT1, 128 x 256
};

constexpr const char *kMeshNames[3] = {"gfx/map0.x.m", "gfx/endingscene.b3d.m", "gfx/map5.x.m"};

constexpr const char *kPageTitles[ResourceScreen::kPageCount] = {
    "a/0 textures (ui_2d)",          "a/1 sign.jpg image, native",         "a/2 scp.jpg image, native",
    "a/3 scplogo.png image, native", "a/4 Pretext atlas + text (ui_text)", "a/5 HUD font + loading summary",
    "a/6 mip strip (gfx/brickwall)"};

} // namespace

void ResourceScreen::Init(const render::ResourceSet &set, platform::Log &log) {
    set_ = &set;
    log_ = &log;
    hud_ = set.FindFont("gfx/courier.ttf.f18");
    pretext_ = set.FindFont("gfx/pretext.ttf.f128");
    white_ = set.FindTexture("gfx/white.jpg.t9");
    for (unsigned i = 0; i < kMeshChoices; ++i) {
        MeshChoice &choice = meshes_[i];
        choice.name = kMeshNames[i];
        choice.mesh = set.FindMesh(choice.name);
        if (choice.mesh == nullptr) {
            continue;
        }
        // Centre and radius of the bounding box, from the CPU copy of the positions (the collision data of M4).
        float low[3] = {1e30f, 1e30f, 1e30f};
        float high[3] = {-1e30f, -1e30f, -1e30f};
        for (const render::MeshSurface &surface : choice.mesh->surfaces) {
            for (std::size_t v = 0; v + 2 < surface.positions.size(); v += 3) {
                for (unsigned c = 0; c < 3; ++c) {
                    low[c] = std::min(low[c], surface.positions[v + c]);
                    high[c] = std::max(high[c], surface.positions[v + c]);
                }
            }
        }
        float extent2 = 0.0f;
        for (unsigned c = 0; c < 3; ++c) {
            choice.center[c] = 0.5f * (low[c] + high[c]);
            extent2 += (high[c] - low[c]) * (high[c] - low[c]);
        }
        choice.radius = std::max(0.5f * std::sqrt(extent2), 0.5f);
    }
    log.Write("SCREEN: Cross switches images / world, L and R change the page, Circle the mesh, Triangle culling, "
              "Square the rotation. hud=%s pretext=%s white=%s\n",
              hud_ != nullptr ? "ok" : "MISSING", pretext_ != nullptr ? "ok" : "MISSING",
              white_ != nullptr ? "ok" : "MISSING");
    log.Flush();
}

void ResourceScreen::LogFirstShown(const char *what) {
    // One log line the first time each page or mesh is shown, so boot.log tells the owner what was on screen.
    const std::uint32_t bit = 1u << (world_ ? 8 + mesh_ : page_);
    if ((shown_ & bit) == 0) {
        shown_ |= bit;
        log_->Write("SCREEN: showing %s\n", what);
        log_->Flush();
    }
}

void ResourceScreen::Label(const char *text, int x, int y) {
    if (hud_ != nullptr) {
        painter::DrawText(*hud_, text, x, y, kWhite);
    }
}

void ResourceScreen::Frame(const ScreenInput &input, std::uint64_t tickCount) {
    if (input.cross) {
        world_ = !world_;
    }
    if (!world_) {
        if (input.right) {
            page_ = (page_ + 1) % kPageCount;
        }
        if (input.left) {
            page_ = (page_ + kPageCount - 1) % kPageCount;
        }
    } else {
        if (input.circle) {
            mesh_ = (mesh_ + 1) % kMeshChoices;
        }
        if (input.triangle) {
            cull_ = !cull_;
        }
        if (input.square) {
            rotating_ = !rotating_;
        }
    }
    if (haveTick_ && rotating_ && tickCount > lastTick_) {
        angle_ = std::fmod(angle_ + 2.0f * kPi * kTurnsPerTick * static_cast<float>(tickCount - lastTick_), 2.0f * kPi);
    }
    lastTick_ = tickCount;
    haveTick_ = true;

    if (world_) {
        painter::BeginFrame(0.05f, 0.06f, 0.10f);
        DrawWorld(tickCount);
    } else {
        painter::BeginFrame(0.16f, 0.16f, 0.18f);
        DrawImagesPage();
    }
    painter::Present();
}

void ResourceScreen::DrawImagesPage() {
    painter::Begin2d();
    LogFirstShown(kPageTitles[page_]);
    switch (page_) {
    case 0:
        DrawGrid();
        break;
    case 1:
        DrawImageAtNativeSize("gfx/sign.jpg.img", kPageTitles[1]);
        break;
    case 2:
        DrawImageAtNativeSize("gfx/scp.jpg.img", kPageTitles[2]);
        break;
    case 3:
        DrawImageAtNativeSize("gfx/scplogo.png.img", kPageTitles[3]);
        break;
    case 4:
    case 5:
        DrawFontPages();
        break;
    default:
        DrawMipStrip();
        break;
    }
}

void ResourceScreen::DrawGrid() {
    constexpr int kCols = 4;
    constexpr int kCellW = 240;
    constexpr int kCellH = 170;
    constexpr int kTop = 26;
    Label(kPageTitles[0], 8, 4);
    for (unsigned i = 0; i < 12; ++i) {
        const int cx = static_cast<int>(i % kCols) * kCellW;
        const int cy = kTop + static_cast<int>(i / kCols) * kCellH;
        const render::Texture *texture = set_->FindTexture(kGridTextures[i]);
        if (white_ != nullptr) {
            // A magenta backdrop makes the transparent part of the DXT5 glimpse visible.
            painter::DrawImage(*white_, static_cast<float>(cx + 6), static_cast<float>(cy + 2), 228.0f, 130.0f,
                               {0.75f, 0.15f, 0.55f, 1.0f});
        }
        if (texture == nullptr) {
            if (hud_ != nullptr) {
                painter::DrawText(*hud_, "MISSING", cx + 10, cy + 60, kRed);
            }
            continue;
        }
        // Scaled to fit the cell, aspect kept; the textures are drawn by the 2D program with their own sampler.
        const float scale = std::min(224.0f / texture->width, 126.0f / texture->height);
        const float w = texture->width * scale;
        const float h = texture->height * scale;
        painter::DrawImage(*texture, cx + 8 + (224.0f - w) * 0.5f, cy + 4 + (126.0f - h) * 0.5f, w, h);
        char caption[48];
        const char *shortName = std::strrchr(kGridTextures[i], '/');
        std::snprintf(caption, sizeof(caption), "%.18s %ux%u m%u",
                      shortName != nullptr ? shortName + 1 : kGridTextures[i], static_cast<unsigned>(texture->width),
                      static_cast<unsigned>(texture->height), static_cast<unsigned>(texture->mipCount));
        Label(caption, cx + 6, cy + 134);
    }
}

void ResourceScreen::DrawImageAtNativeSize(const char *name, const char *caption) {
    const render::Texture *image = set_->FindTexture(name);
    if (image == nullptr) {
        Label("MISSING image", 8, 8);
        return;
    }
    // A native-size copy: one image pixel per screen pixel, at the top left (Blitz DrawImage, nearest).
    painter::DrawImage(*image, 0.0f, 0.0f);
    char text[96];
    std::snprintf(text, sizeof(text), "%s  %s %ux%u", caption, name, static_cast<unsigned>(image->width),
                  static_cast<unsigned>(image->height));
    if (white_ != nullptr) {
        painter::DrawImage(*white_, 0.0f, 524.0f, 960.0f, 20.0f, {0.0f, 0.0f, 0.0f, 0.7f});
    }
    Label(text, 4, 526);
}

void ResourceScreen::DrawFontPages() {
    if (page_ == 4) {
        if (pretext_ == nullptr) {
            Label("MISSING Pretext font", 8, 8);
            return;
        }
        if (white_ != nullptr) {
            painter::DrawImage(*white_, 8.0f, 8.0f, 512.0f, 512.0f, {0.0f, 0.0f, 0.0f, 1.0f});
        }
        // Half size: the atlas is 1024 x 1024 and the screen is 544 high.
        painter::DrawFontAtlas(*pretext_, 8.0f, 8.0f, 512.0f, 512.0f, kWhite);
        painter::DrawText(*pretext_, "SCP-087", 530, 8, kWhite);
        char info[80];
        std::snprintf(info, sizeof(info), "SCP-087 = %d x %d px", pretext_->StringWidth("SCP-087", 7),
                      pretext_->Height());
        Label(info, 530, 150);
        Label("atlas at half size, left", 530, 172);
        return;
    }
    if (hud_ == nullptr) {
        return;
    }
    int y = 6;
    const int step = hud_->Height() + 2;
    painter::DrawText(*hud_, kPageTitles[5], 8, y, kYellow);
    y += step * 2;
    painter::DrawText(*hud_, "ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz", 8, y, kWhite);
    y += step;
    painter::DrawText(*hud_, "0123456789 !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~", 8, y, kWhite);
    y += step;
    painter::DrawText(*hud_, "Lorem ipsum dolor sit amet, consectetur adipiscing elit.", 8, y,
                      {0.6f, 1.0f, 0.6f, 1.0f});
    y += step * 2;
    // The loading summary of the resource set, from the log lines (texts only; the log has the details).
    static const char *const kTypeNames[render::ResourceSet::kTypeCount] = {"textures", "meshes  ", "fonts   "};
    for (unsigned t = 0; t < render::ResourceSet::kTypeCount; ++t) {
        const render::TypeStats &s = set_->Stats(static_cast<render::ResourceSet::Type>(t));
        char line[128];
        std::snprintf(line, sizeof(line), "%s n=%2u disk %6lu KiB gpu~%6lu KiB cpu %4lu KiB  %4lu ms", kTypeNames[t],
                      static_cast<unsigned>(s.count), static_cast<unsigned long>(s.diskBytes / 1024),
                      static_cast<unsigned long>(s.gpuBytes / 1024), static_cast<unsigned long>(s.cpuBytes / 1024),
                      static_cast<unsigned long>((s.totalMicros + 500) / 1000));
        painter::DrawText(*hud_, line, 8, y, kWhite);
        y += step;
    }
    char total[96];
    std::snprintf(total, sizeof(total), "loaded in %lu ms",
                  static_cast<unsigned long>((set_->TotalMicros() + 500) / 1000));
    painter::DrawText(*hud_, total, 8, y, kYellow);
}

void ResourceScreen::DrawMipStrip() {
    const render::Texture *wall = set_->FindTexture("gfx/brickwall.jpg.t9");
    Label(kPageTitles[6], 8, 4);
    if (wall == nullptr) {
        Label("MISSING texture", 8, 30);
        return;
    }
    // The same texture at 512, 256 ... 2 pixels: the hardware picks smaller mip levels as the quad shrinks, so a
    // wrong or empty tail level shows as noise or a dark square in the row.
    float x = 8.0f;
    painter::DrawImage(*wall, x, 28.0f, 512.0f, 512.0f);
    x = 540.0f;
    float size = 256.0f;
    float y = 28.0f;
    for (int i = 0; i < 8; ++i) {
        painter::DrawImage(*wall, x, y, size, size);
        if (i == 0) {
            y += size + 8.0f;
            x = 540.0f;
        } else {
            x += size + 8.0f;
        }
        size *= 0.5f;
    }
}

void ResourceScreen::DrawWorld(std::uint64_t) {
    const MeshChoice &choice = meshes_[mesh_];
    char what[64];
    std::snprintf(what, sizeof(what), "world %s", choice.name);
    LogFirstShown(what);
    painter::MeshDrawStats stats;
    if (choice.mesh != nullptr) {
        const float r = choice.radius;
        const float eye[3] = {choice.center[0], choice.center[1] + r * 0.7f, choice.center[2] - r * 2.4f};
        const float up[3] = {0.0f, 1.0f, 0.0f};
        // The mesh turns about the vertical axis through its centre.
        const core::Mat4 world =
            core::Multiply(core::Translation(choice.center[0], choice.center[1], choice.center[2]),
                           core::Multiply(core::RotationY(angle_),
                                          core::Translation(-choice.center[0], -choice.center[1], -choice.center[2])));
        const core::Mat4 view = core::LookAtLH(eye, choice.center, up);
        const core::Mat4 projection =
            core::PerspectiveLH(60.0f * kPi / 180.0f,
                                static_cast<float>(painter::kScreenWidth) / painter::kScreenHeight, r * 0.1f, r * 8.0f);
        const core::Mat4 mvp = core::Multiply(projection, core::Multiply(view, world));
        painter::BeginWorld(cull_);
        stats = painter::DrawMesh(*choice.mesh, *set_, mvp);
    }
    painter::Begin2d();
    char line[160];
    std::snprintf(line, sizeof(line), "b %s  surfaces %u (skipped %u)  triangles %u  cull %s  %s", choice.name,
                  stats.surfacesDrawn, stats.surfacesSkipped, stats.triangles, cull_ ? "on" : "off",
                  rotating_ ? "turning" : "stopped");
    Label(line, 6, 4);
    if (choice.mesh == nullptr && hud_ != nullptr) {
        painter::DrawText(*hud_, "MISSING mesh", 6, 30, kRed);
    }
}

} // namespace debug
