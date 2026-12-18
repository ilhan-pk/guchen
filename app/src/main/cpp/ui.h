// GUCHEN - immediate-mode pixel HUD canvas and font atlas (ASCII 8x8 + 16 decorative CJK glyphs).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace guchen {

struct Color {
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
};

inline Color rgb(uint32_t hex, float a = 1.0f) {
    return {((hex >> 16) & 255) / 255.0f, ((hex >> 8) & 255) / 255.0f, (hex & 255) / 255.0f, a};
}
inline Color withAlpha(Color c, float a) { c.a *= a; return c; }
inline Color mixColor(Color a, Color b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

enum UiIcon : int {
    ICON_WHITE = 0,
    ICON_STAR = 1,
    ICON_LANTERN = 2,
    ICON_HEART = 3,
    ICON_QI = 4,
    ICON_FOOD = 5,
    ICON_WATER = 6,
    ICON_LOCK = 7,
    ICON_PAUSE = 8,
    ICON_ARROW = 9,
    ICON_LAMP = 10,
    ICON_SKULL = 11,
    ICON_CIRCLE = 12,
    ICON_LEAF = 13,
    ICON_RING = 14,
};

constexpr int kAtlasWidth = 256;
constexpr int kAtlasHeight = 128;

struct UiRect {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    bool contains(float px, float py) const {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }
};

struct UiVertex {
    float x, y, u, v;
    float r, g, b, a;
};

struct UiButton {
    int id = 0;
    UiRect rect;
};

class UiCanvas {
public:
    std::vector<UiVertex> verts;
    std::vector<UiButton> buttons;
    float width = 1.0f;
    float height = 1.0f;
    int scale = 1;       // integer pixel-font scale derived from framebuffer height
    float unit = 1.0f;   // height / 360, convenient layout unit

    void begin(float framebufferWidth, float framebufferHeight);

    void quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, Color c);
    void rect(float x, float y, float w, float h, Color c);
    void rectOutline(float x, float y, float w, float h, float thickness, Color c);
    void panel(const UiRect& r, Color fill, Color border, float thickness = 1.0f);
    void icon(int iconId, float x, float y, float size, Color c);
    void text(float x, float y, const char* str, Color c, int pixelScale = 1);
    void textCentered(float centerX, float y, const char* str, Color c, int pixelScale = 1);
    float textWidth(const char* str, int pixelScale = 1) const;
    void cjk(float x, float y, uint32_t codepoint, Color c, float pixelScale);
    void cjkText(float x, float y, const char* utf8, Color c, float pixelScale);
    float cjkTextWidth(const char* utf8, float pixelScale) const;
    void cjkCentered(float centerX, float y, const char* utf8, Color c, float pixelScale);

    static void buildAtlas(std::vector<uint8_t>& rgbaOut);

private:
    void cellUv(int cellX, int cellY, int cellW, int cellH, float& u0, float& v0, float& u1, float& v1) const;
    int findCjk(uint32_t codepoint) const;
};

}  // namespace guchen
