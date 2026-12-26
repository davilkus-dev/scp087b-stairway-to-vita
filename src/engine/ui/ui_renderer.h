#pragma once

// The render-thread side of the menu toolkit (M6 step 6.1, D-150): draws a DrawList (draw_list.h) with the baked menu
// font, through the painter (engine/render/painter.h; vitaGL stays in the renderer, layering rule 8). Called inside the
// overlay hook of SceneRenderer::DrawFrame, after post_final, so the display gamma does not touch the menus (D-137 item
// 4).
//
// D-170: a menu picture (DrawCommand::Image) is drawn through the post_final program with the gamma its command carries;
// D-197: DrawCommand::Picture draws one as it is, with its own alpha.
//
// The menu font is gfx/menu.ttf.f30 (Large) and gfx/menu.ttf.f24 (Small) of menu.pak (tools/assets/fonts.py
// MENU_SIZES). The toolkit's layout on the simulation thread measures text with the same fonts' CPU tables (FontSet).

#include "engine/render/resource_set.h"
#include "engine/ui/draw_list.h"
#include "engine/ui/font_set.h"
#include "platform/log.h"

namespace ui {

class Renderer {
  public:
    // Main thread, after the resources are loaded. False (a line says which font) if one of the two is missing.
    bool Init(const render::ResourceSet &resources, platform::Log &log);
    bool Ready() const { return large_ != nullptr && small_ != nullptr; }
    // The measuring side for the toolkit. Valid after Init; immutable afterwards, so the simulation thread may read it.
    const FontSet &Fonts() const { return fonts_; }

    // Render thread: draws the list. Starts the 2D state itself.
    void Draw(const DrawList &list) const;

  private:
    const render::Font *large_ = nullptr;
    const render::Font *small_ = nullptr;
    const render::Texture *images_[static_cast<int>(ImageId::Count)] = {}; // D-170: the menu pictures, owned by the menu set
    FontSet fonts_;
};

} // namespace ui
