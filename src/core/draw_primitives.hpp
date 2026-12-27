#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <cstdint>
#include <string>

#include "core/theme.hpp"
#include "tracker/animal_catalog.hpp"

/**
 * Shared GDI+ drawing and state hashing primitives for the Animal Tracker overlay.
 */
namespace DrawPrimitives {

inline Gdiplus::Color toGdiColor(const ThemeColor& c) {
    return Gdiplus::Color(c.a, c.r, c.g, c.b);
}

inline Gdiplus::Color toGdiColor(const BlipRgb& c, uint8_t a = 255) {
    auto clamp255 = [](float v) -> uint8_t {
        int iv = static_cast<int>(v * 255.0f + 0.5f);
        if (iv < 0) return 0;
        if (iv > 255) return 255;
        return static_cast<uint8_t>(iv);
    };
    return Gdiplus::Color(a, clamp255(c.r), clamp255(c.g), clamp255(c.b));
}

inline void hashMix(uint64_t& h, uint64_t v) {
    h ^= v + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2);
}

void drawPanelFrame(
    Gdiplus::Graphics& g,
    float panelW,
    float panelH,
    float headerH,
    float pad,
    float scale,
    const ThemePalette& pal,
    const std::wstring& title,
    const std::wstring& hotkeysText);

void drawColorDot(
    Gdiplus::Graphics& g,
    float cx,
    float cy,
    float radius,
    const Gdiplus::Color& fillCol);

}
