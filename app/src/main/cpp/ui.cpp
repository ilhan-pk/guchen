#include "ui.h"

#include "font_data.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace guchen {

namespace {

// 8x8 icon bitmaps. They live in ASCII control cells 1..14 of the atlas (never printed as text).
const char* const kIconPatterns[15][8] = {
    // 0: solid white
    {"########", "########", "########", "########", "########", "########", "########", "########"},
    // 1: four-point star
    {"...#....", "...#....", "..###...", "#######.", "..###...", "...#....", "..#.#...", ".#...#.."},
    // 2: paper lantern
    {"...##...", "..####..", ".######.", "##.##.##", "##.##.##", "#..##..#", ".######.", "..####.."},
    // 3: heart
    {".##.##..", "#######.", "#######.", "#######.", ".#####..", "..###...", "...#....", "........"},
    // 4: qi swirl
    {"..####..", ".##..##.", ".#....#.", ".#..#.#.", ".#..#.#.", ".##.#.#.", "..####..", "..##...."},
    // 5: grain sheaf
    {"...##...", ".#.##.#.", "..####..", ".##..##.", "..####..", ".#.##.#.", "...##...", "........"},
    // 6: dew drop
    {"...#....", "..###...", "..###...", ".#####..", ".##.##..", "##...##.", "##...##.", ".#####.."},
    // 7: lock
    {"..####..", ".##..##.", ".##..##.", "########", "###..###", "###..###", "########", "........"},
    // 8: pause
    {".##..##.", ".##..##.", ".##..##.", ".##..##.", ".##..##.", ".##..##.", ".##..##.", "........"},
    // 9: arrow up
    {"...#....", "..###...", ".#####..", "#######.", "...#....", "...#....", "...#....", "...#...."},
    // 10: lamp
    {"...##...", "..#..#..", ".#.##.#.", ".#.##.#.", ".#.##.#.", "..#..#..", "...##...", "........"},
    // 11: skull
    {".####...", "######..", "#.##.#..", "#.##.#..", "######..", ".####...", "..#..#..", ".#....#."},
    // 12: filled circle
    {"..####..", ".######.", "########", "########", "########", "########", ".######.", "..####.."},
    // 13: bamboo leaf
    {"......##", "....####", "..######", ".######.", ".#####..", ".####...", ".##.....", "........"},
    // 14: ring
    {"..####..", ".##..##.", ".#....#.", "#......#", "#......#", ".#....#.", ".##..##.", "..####.."},
};

inline int decodeUtf8(const char* s, uint32_t& cp) {
    const unsigned char* p = reinterpret_cast<const unsigned char*>(s);
    if (p[0] < 0x80) { cp = p[0]; return 1; }
    if ((p[0] & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); return 2; }
    if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
        cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
        return 3;
    }
    if ((p[0] & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
        cp = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
        return 4;
    }
    cp = '?';
    return 1;
}

}  // namespace

void UiCanvas::begin(float framebufferWidth, float framebufferHeight) {
    width = std::max(framebufferWidth, 1.0f);
    height = std::max(framebufferHeight, 1.0f);
    unit = height / 360.0f;
    scale = std::max(1, static_cast<int>(std::lround(unit)));
    verts.clear();
    buttons.clear();
}

void UiCanvas::cellUv(int cellX, int cellY, int cellW, int cellH, float& u0, float& v0, float& u1, float& v1) const {
    // Inset by a tiny amount so nearest sampling never leaks into an adjacent cell.
    const float inset = 0.05f;
    u0 = (cellX * 8 + inset) / static_cast<float>(kAtlasWidth);
    v0 = (cellY * 8 + inset) / static_cast<float>(kAtlasHeight);
    u1 = (cellX * 8 + cellW * 8 - inset) / static_cast<float>(kAtlasWidth);
    v1 = (cellY * 8 + cellH * 8 - inset) / static_cast<float>(kAtlasHeight);
}

void UiCanvas::quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, Color c) {
    if (w <= 0.0f || h <= 0.0f) return;
    const float x0 = -1.0f + 2.0f * x / width;
    const float y0 = -1.0f + 2.0f * y / height;
    const float x1 = -1.0f + 2.0f * (x + w) / width;
    const float y1 = -1.0f + 2.0f * (y + h) / height;
    const UiVertex a{x0, y0, u0, v0, c.r, c.g, c.b, c.a};
    const UiVertex b{x1, y0, u1, v0, c.r, c.g, c.b, c.a};
    const UiVertex d{x1, y1, u1, v1, c.r, c.g, c.b, c.a};
    const UiVertex e{x0, y1, u0, v1, c.r, c.g, c.b, c.a};
    verts.push_back(a); verts.push_back(b); verts.push_back(d);
    verts.push_back(a); verts.push_back(d); verts.push_back(e);
}

void UiCanvas::rect(float x, float y, float w, float h, Color c) {
    // Cell 0 is the solid white cell, row 0.
    const float inset = 0.05f / static_cast<float>(kAtlasWidth);
    const float u0 = inset;
    const float v0 = inset;
    const float u1 = 8.0f / static_cast<float>(kAtlasWidth) - inset;
    const float v1 = 8.0f / static_cast<float>(kAtlasHeight) - inset;
    quad(x, y, w, h, u0, v0, u1, v1, c);
}

void UiCanvas::rectOutline(float x, float y, float w, float h, float thickness, Color c) {
    rect(x, y, w, thickness, c);
    rect(x, y + h - thickness, w, thickness, c);
    rect(x, y + thickness, thickness, h - 2.0f * thickness, c);
    rect(x + w - thickness, y + thickness, thickness, h - 2.0f * thickness, c);
}

void UiCanvas::panel(const UiRect& r, Color fill, Color border, float thickness) {
    rect(r.x, r.y, r.w, r.h, fill);
    rectOutline(r.x, r.y, r.w, r.h, thickness, border);
}

void UiCanvas::icon(int iconId, float x, float y, float size, Color c) {
    if (iconId < 0 || iconId >= 15) return;
    const int cellX = iconId % 16;
    const int cellY = iconId / 16;
    float u0, v0, u1, v1;
    cellUv(cellX, cellY, 1, 1, u0, v0, u1, v1);
    quad(x, y, size, size, u0, v0, u1, v1, c);
}

void UiCanvas::text(float x, float y, const char* str, Color c, int pixelScale) {
    if (!str) return;
    const float px = 8.0f * pixelScale;
    float cx = x;
    for (const char* p = str; *p; ++p) {
        unsigned char ch = static_cast<unsigned char>(*p);
        if (ch >= 32 && ch < 127) {
            if (ch != ' ') {
                const int cellX = ch % 16;
                const int cellY = ch / 16;
                float u0, v0, u1, v1;
                cellUv(cellX, cellY, 1, 1, u0, v0, u1, v1);
                quad(cx, y, px, px, u0, v0, u1, v1, c);
            }
        }
        cx += px;
    }
}

float UiCanvas::textWidth(const char* str, int pixelScale) const {
    if (!str) return 0.0f;
    return static_cast<float>(std::strlen(str)) * 8.0f * pixelScale;
}

void UiCanvas::textCentered(float centerX, float y, const char* str, Color c, int pixelScale) {
    text(centerX - textWidth(str, pixelScale) * 0.5f, y, str, c, pixelScale);
}

int UiCanvas::findCjk(uint32_t codepoint) const {
    for (int i = 0; i < kCjkGlyphCount; ++i) {
        if (kCjkGlyphs[i].codepoint == codepoint) return i;
    }
    return -1;
}

void UiCanvas::cjk(float x, float y, uint32_t codepoint, Color c, float pixelScale) {
    const int idx = findCjk(codepoint);
    if (idx < 0) return;
    const int col = idx % 8;
    const int row = idx / 8;
    const float size = 16.0f * pixelScale;
    const float inset = 0.05f;
    const float u0 = (128.0f + col * 16.0f + inset) / static_cast<float>(kAtlasWidth);
    const float v0 = (row * 16.0f + inset) / static_cast<float>(kAtlasHeight);
    const float u1 = (128.0f + col * 16.0f + 16.0f - inset) / static_cast<float>(kAtlasWidth);
    const float v1 = (row * 16.0f + 16.0f - inset) / static_cast<float>(kAtlasHeight);
    quad(x, y, size, size, u0, v0, u1, v1, c);
}

float UiCanvas::cjkTextWidth(const char* utf8, float pixelScale) const {
    if (!utf8) return 0.0f;
    float w = 0.0f;
    const char* p = utf8;
    while (*p) {
        uint32_t cp = 0;
        int n = decodeUtf8(p, cp);
        if (cp == ' ') w += 8.0f * pixelScale;
        else if (findCjk(cp) >= 0) w += 16.0f * pixelScale;
        p += n;
    }
    return w;
}

void UiCanvas::cjkText(float x, float y, const char* utf8, Color c, float pixelScale) {
    if (!utf8) return;
    const char* p = utf8;
    float cx = x;
    while (*p) {
        uint32_t cp = 0;
        int n = decodeUtf8(p, cp);
        if (cp == ' ') {
            cx += 8.0f * pixelScale;
        } else if (findCjk(cp) >= 0) {
            cjk(cx, y, cp, c, pixelScale);
            cx += 16.0f * pixelScale;
        }
        p += n;
    }
}

void UiCanvas::cjkCentered(float centerX, float y, const char* utf8, Color c, float pixelScale) {
    cjkText(centerX - cjkTextWidth(utf8, pixelScale) * 0.5f, y, utf8, c, pixelScale);
}

void UiCanvas::buildAtlas(std::vector<uint8_t>& rgba) {
    rgba.assign(kAtlasWidth * kAtlasHeight * 4, 0);
    auto plot = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= kAtlasWidth || y >= kAtlasHeight) return;
        uint8_t* p = &rgba[(y * kAtlasWidth + x) * 4];
        p[0] = 255; p[1] = 255; p[2] = 255; p[3] = 255;
    };

    // ASCII font8x8 in cells 0..127 (16 columns x 8 rows of 8x8 cells -> top-left 128x64).
    for (int ch = 0; ch < 128; ++ch) {
        const int ox = (ch % 16) * 8;
        const int oy = (ch / 16) * 8;
        for (int row = 0; row < 8; ++row) {
            const uint8_t bits = kFont8x8[ch][row];
            for (int col = 0; col < 8; ++col) {
                if (bits & (1u << col)) plot(ox + col, oy + row);
            }
        }
    }

    // Icons overwrite control cells 2..14 (cell 1..14), cell 0 stays solid white.
    for (int id = 0; id < 15; ++id) {
        const int ox = (id % 16) * 8;
        const int oy = (id / 16) * 8;
        for (int row = 0; row < 8; ++row) {
            for (int col = 0; col < 8; ++col) {
                if (kIconPatterns[id][row][col] == '#') plot(ox + col, oy + row);
                else {
                    uint8_t* p = &rgba[((oy + row) * kAtlasWidth + (ox + col)) * 4];
                    p[0] = p[1] = p[2] = p[3] = 0;
                }
            }
        }
    }
    // Cell 1..15 outside icon ids 1..14 are blank; id 0 overwrote cell 0 as solid.

    // CJK glyphs: right half, 8 columns x 8 rows of 16x16 cells (128x128 region).
    for (int i = 0; i < kCjkGlyphCount; ++i) {
        const int ox = 128 + (i % 8) * 16;
        const int oy = (i / 8) * 16;
        for (int row = 0; row < 16; ++row) {
            const uint16_t bits = kCjkGlyphs[i].rows[row];
            for (int col = 0; col < 16; ++col) {
                if (bits & (1u << (15 - col))) plot(ox + col, oy + row);
            }
        }
    }
}

}  // namespace guchen
