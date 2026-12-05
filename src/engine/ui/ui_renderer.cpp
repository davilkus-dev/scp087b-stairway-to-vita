#include "engine/ui/ui_renderer.h"

#include "engine/render/painter.h"

namespace ui {
namespace {

constexpr const char *kLargeName = "gfx/menu.ttf.f30";
constexpr const char *kSmallName = "gfx/menu.ttf.f24";

painter::Color ToPainter(const Color &c) {
    constexpr float k = 1.0f / 255.0f;
    return {static_cast<float>(c.r) * k, static_cast<float>(c.g) * k, static_cast<float>(c.b) * k,
            static_cast<float>(c.a) * k};
}

} // namespace

bool Renderer::Init(const render::ResourceSet &resources, platform::Log &log) {
    large_ = resources.FindFont(kLargeName);
    small_ = resources.FindFont(kSmallName);
    if (large_ == nullptr || small_ == nullptr) {
        log.Write("UI: FAIL menu font %s is not in the loaded set\n", large_ == nullptr ? kLargeName : kSmallName);
        log.Flush();
        large_ = small_ = nullptr;
        return false;
    }
    fonts_.Set(&large_->view, &small_->view);
    log.Write("UI: menu fonts ready (%s cell %d, %s cell %d)\n", kLargeName, large_->Height(), kSmallName,
              small_->Height());
    log.Flush();
    return true;
}

void Renderer::Draw(const DrawList &list) const {
    if (!Ready() || list.Count() == 0) {
        return;
    }
    painter::Begin2d();
    for (int i = 0; i < list.Count(); ++i) {
        const DrawCommand &c = list.At(i);
        if (c.kind == DrawCommand::Fill) {
            painter::FillRect(static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.w),
                              static_cast<float>(c.h), ToPainter(c.color));
        } else {
            painter::DrawText(c.font == FontId::Large ? *large_ : *small_, list.TextOf(c), c.x, c.y,
                              ToPainter(c.color));
        }
    }
}

} // namespace ui
