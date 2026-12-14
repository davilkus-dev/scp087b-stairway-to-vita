#include "debug/debug_overlay.h"

#include "debug/debug_combo.h"
#include "engine/render/painter.h"

#include <cstdio>
#include <cstring>

namespace debug {

namespace {

constexpr double kMiB = 1024.0 * 1024.0;

struct ButtonName {
    std::uint32_t bit;
    const char *name;
};
constexpr ButtonName kButtonNames[] = {
    {kComboL, "L"},          {kComboR, "R"},          {kButtonUp, "Up"},         {kButtonDown, "Down"},
    {kButtonLeft, "Left"},   {kButtonRight, "Right"}, {kButtonCross, "Cross"},   {kButtonCircle, "Circle"},
    {kButtonSquare, "Square"}, {kButtonTriangle, "Triangle"}, {kButtonSelect, "Select"}, {kButtonStart, "Start"},
};

} // namespace

void HeldText(std::uint32_t held, char *out, std::size_t size) {
    if (size == 0) {
        return;
    }
    out[0] = '\0';
    std::size_t used = 0;
    for (const ButtonName &b : kButtonNames) {
        if ((held & b.bit) == 0) {
            continue;
        }
        const int n = std::snprintf(out + used, size - used, "%s%s", used != 0 ? " " : "", b.name);
        if (n < 0 || static_cast<std::size_t>(n) >= size - used) {
            break;
        }
        used += static_cast<std::size_t>(n);
    }
    if (used == 0) {
        std::snprintf(out, size, "-");
    }
}

void DrawDebugOverlay(const render::Font &font, const DebugHud &hud, const DebugRenderNumbers &numbers, int bottomLines) {
    if (!hud.enabled) {
        return;
    }
    painter::Begin2d();
    const int step = font.Height() + 2;
    const painter::Color white{1.0f, 1.0f, 1.0f, 1.0f};
    const painter::Color yellow{1.0f, 0.9f, 0.3f, 1.0f};
    const painter::Color green{0.5f, 1.0f, 0.5f, 1.0f};
    const painter::Color blue{0.63f, 0.78f, 1.0f, 1.0f};
    const painter::Color orange{1.0f, 0.6f, 0.2f, 1.0f};

    // The marker: always on while debug mode is.
    char line[220];
    std::snprintf(line, sizeof line, "DEBUG%s  off: %s", hud.noclip ? " NOCLIP" : "", kDisableComboText);
    const int markerWidth = font.StringWidth(line, std::strlen(line));
    painter::DrawText(font, line, painter::kScreenWidth - markerWidth - 6, painter::kScreenHeight - step - 2, orange);

    // A short note (the anisotropy toggle's new state, D-172) centred above the marker for the couple of seconds that the host keeps it.
    if (hud.note[0] != '\0') {
        const int noteWidth = font.StringWidth(hud.note, std::strlen(hud.note));
        painter::DrawText(font, hud.note, (painter::kScreenWidth - noteWidth) / 2, painter::kScreenHeight - 3 * step - 2, yellow);
    }

    // The blocks, bottom up. Each is a few lines, drawn in reading order.
    struct Line {
        char text[220];
        painter::Color color;
    };
    Line lines[10];
    int count = 0;
    auto add = [&](const painter::Color &color) {
        if (count < 10) {
            std::memcpy(lines[count].text, line, sizeof line);
            lines[count].color = color;
            ++count;
        }
    };
    const DebugOverlays &o = hud.overlays;
    if (o.stats) {
        if (numbers.valid) {
            std::snprintf(line, sizeof line, "fps %.1f  frame %.2f ms avg %.2f ms max | tick %.2f ms avg %.2f ms max (%u/s)",
                          numbers.fps, numbers.frameMsAvg, numbers.frameMsMax,
                          static_cast<double>(hud.tickUsAvg) / 1000.0, static_cast<double>(hud.tickUsMax) / 1000.0,
                          hud.ticksPerSecond);
            add(green);
            std::snprintf(line, sizeof line, "draws %.0f  triangles %.0f | floors active %.1f drawn %.1f", numbers.draws,
                          numbers.triangles, numbers.floorsActive, numbers.floorsDrawn);
            add(green);
        } else {
            std::snprintf(line, sizeof line, "stats: measuring ...");
            add(green);
        }
    }
    if (o.counters) {
        std::snprintf(line, sizeof line,
                      "picks/s %u  EntityVisible/s %u  (%.2f ms/s) | UpdateWorld/s %u  hits/s %u",
                      hud.picksPerSecond, hud.visibilityPerSecond, static_cast<double>(hud.pickUsPerSecond) / 1000.0,
                      hud.updatesPerSecond, hud.hitsPerSecond);
        add(yellow);
        if (hud.counters.audioActive) {
            std::snprintf(line, sizeof line,
                          "audio voices %u/%u  live channels %u | plays %u  refused %u  no slot %u | ring high-water %u",
                          hud.counters.activeVoices, hud.counters.voices, hud.counters.liveChannels, hud.counters.plays,
                          hud.counters.refused, hud.counters.noSlot, hud.counters.queueHighWater);
        } else {
            std::snprintf(line, sizeof line, "audio: not running");
        }
        add(yellow);
    }
    if (o.input) {
        char held[100];
        HeldText(hud.held, held, sizeof held);
        std::snprintf(line, sizeof line, "PAD L raw %u,%u dz %.2f,%.2f  R raw %u,%u dz %.2f,%.2f", hud.rawLX, hud.rawLY,
                      static_cast<double>(hud.leftX), static_cast<double>(hud.leftY), hud.rawRX, hud.rawRY,
                      static_cast<double>(hud.rightX), static_cast<double>(hud.rightY));
        add(blue);
        std::snprintf(line, sizeof line, "buttons held: %s", held);
        add(blue);
    }
    if (o.perf) {
        if (numbers.memoryValid) {
            std::snprintf(line, sizeof line,
                          "CDRAM free %.1f MiB (vitaGL pool %.1f MiB) | RAM free %.1f MiB (vitaGL RAM pool %.1f MiB)",
                          static_cast<double>(numbers.kernel.cdram) / kMiB, static_cast<double>(numbers.vglVram) / kMiB,
                          static_cast<double>(numbers.kernel.user) / kMiB, static_cast<double>(numbers.vglRam) / kMiB);
        } else {
            std::snprintf(line, sizeof line, "memory: measuring ...");
        }
        add(white);
        std::snprintf(line, sizeof line, "GPU time: not available (no timer in vitaGL) | profile %s  msaa %dx  vsync %d  "
                      "UpdateWorld every %d tick",
                      platform::ClockProfileName(numbers.profile), numbers.msaa, numbers.vsyncInterval,
                      hud.updateWorldEveryNth);
        add(white);
    }
    int y = painter::kScreenHeight - (bottomLines + 1) * step - 4 - (count - 1) * step;
    for (int i = 0; i < count; ++i) {
        painter::DrawText(font, lines[i].text, 8, y, lines[i].color);
        y += step;
    }
}

} // namespace debug
