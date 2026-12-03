#include "engine/render/draw2d.h"

namespace draw2d {
namespace {

std::uint32_t g_color = PackColor(255, 255, 255);
std::uint32_t g_clsColor = PackColor(0, 0, 0);
const render::Font *g_font = nullptr;

painter::Color ToPainter(std::uint32_t packed, float alpha) {
    const Rgb8 c = UnpackColor(packed);
    return {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, alpha};
}

} // namespace

void Reset() {
    g_color = PackColor(255, 255, 255);
    g_clsColor = PackColor(0, 0, 0);
    g_font = nullptr;
}

void Begin2d() {
    painter::Begin2d();
}

void SetFont(const render::Font *font) {
    g_font = font;
}

void Color(int r, int g, int b) {
    g_color = PackColor(r, g, b);
}

void ClsColor(int r, int g, int b) {
    g_clsColor = PackColor(r, g, b);
}

std::uint32_t CurrentColor() {
    return g_color;
}

void Cls() {
    painter::Clear(ToPainter(g_clsColor, 1.0f));
}

int StringWidth(const char *text) {
    if (g_font == nullptr) {
        return 0;
    }
    std::size_t length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return g_font->StringWidth(text, length);
}

int StringHeight(const char *) {
    return FontHeight();
}

int FontHeight() {
    return g_font != nullptr ? g_font->Height() : 0;
}

void Text(int x, int y, const char *text, bool centreX, bool centreY) {
    if (g_font == nullptr) {
        return;
    }
    const Point origin = TextOrigin(StringWidth(text), FontHeight(), x, y, centreX, centreY);
    painter::DrawText(*g_font, text, origin.x, origin.y, ToPainter(g_color, 1.0f));
}

void DrawImage(const render::Texture &image, int x, int y, bool midHandle) {
    const Point handle = midHandle ? MidHandle(image.width, image.height) : Point{0, 0};
    const Point origin = ImageOrigin(x, y, handle.x, handle.y);
    painter::DrawImage(image, static_cast<float>(origin.x), static_cast<float>(origin.y));
}

int ImageWidth(const render::Texture &image) {
    return image.width;
}

int ImageHeight(const render::Texture &image) {
    return image.height;
}

void Rect(int x, int y, int width, int height, bool solid) {
    if (width <= 0 || height <= 0) {
        return;
    }
    const painter::Color color = ToPainter(g_color, 1.0f);
    const auto fill = [&](int rx, int ry, int rw, int rh) {
        painter::FillRect(static_cast<float>(rx), static_cast<float>(ry), static_cast<float>(rw),
                          static_cast<float>(rh), color);
    };
    if (solid) {
        fill(x, y, width, height);
        return;
    }
    // gxcanvas.cpp:377-388: top, left, right, bottom, each one pixel wide.
    fill(x, y, width, 1);
    fill(x, y, 1, height);
    fill(x + width - 1, y, 1, height);
    fill(x, y + height - 1, width, 1);
}

void Fade(int r, int g, int b, float alpha) {
    const Rgb8 c = UnpackColor(PackColor(r, g, b));
    painter::FillRect(0.0f, 0.0f, static_cast<float>(kGraphicsWidth), static_cast<float>(kGraphicsHeight),
                      {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, alpha});
}

} // namespace draw2d
