// GUCHEN - software mesh builder. Geometry is baked into world-space chunks at start-up,
// so runtime rendering is just a handful of frustum-culled vertex buffers.
#pragma once

#include "math3d.h"
#include "ui.h"
#include "world.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace guchen {

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 1u) {}
    float next() {
        s = s * 1664525u + 1013904223u;
        return static_cast<float>((s >> 8) & 0xFFFFFFu) / 16777216.0f;
    }
    float range(float a, float b) { return a + (b - a) * next(); }
};

inline uint8_t packByte(float v) {
    return static_cast<uint8_t>(std::lround(clampf(v, 0.0f, 1.0f) * 255.0f));
}

inline Color shadeColor(Color c, float mul) {
    return {clampf(c.r * mul, 0.0f, 1.0f), clampf(c.g * mul, 0.0f, 1.0f), clampf(c.b * mul, 0.0f, 1.0f), 1.0f};
}

inline Color mixC(Color a, Color b, float t) {
    return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t), 1.0f};
}

class Builder {
public:
    std::array<std::vector<Vertex>, kChunkCount> chunks;

    int chunkFor(const Vec3& p) const {
        int cx = static_cast<int>((p.x + kWorldHalf) / kChunkSize);
        int cz = static_cast<int>((p.z + kWorldHalf) / kChunkSize);
        cx = std::max(0, std::min(kChunksPerSide - 1, cx));
        cz = std::max(0, std::min(kChunksPerSide - 1, cz));
        return cz * kChunksPerSide + cx;
    }

    static Vertex makeVertex(const Vec3& p, const Vec3& n, Color c, uint8_t mat) {
        Vertex v{};
        v.pos[0] = p.x; v.pos[1] = p.y; v.pos[2] = p.z;
        const Vec3 nn = normalize(n);
        v.normal[0] = static_cast<int8_t>(std::lround(nn.x * 127.0f));
        v.normal[1] = static_cast<int8_t>(std::lround(nn.y * 127.0f));
        v.normal[2] = static_cast<int8_t>(std::lround(nn.z * 127.0f));
        v.normal[3] = 0;
        v.color[0] = packByte(c.r); v.color[1] = packByte(c.g); v.color[2] = packByte(c.b); v.color[3] = 255;
        v.mat = mat;
        return v;
    }

    void addTriToChunk(int chunk, const Vec3& a, const Vec3& b, const Vec3& c,
                       const Vec3& na, const Vec3& nb, const Vec3& nc, Color col, uint8_t mat) {
        auto& dst = chunks[chunk];
        dst.push_back(makeVertex(a, na, col, mat));
        dst.push_back(makeVertex(b, nb, col, mat));
        dst.push_back(makeVertex(c, nc, col, mat));
    }

    // Flat-shaded triangle. The hint fixes the winding-agnostic normal direction.
    void tri(const Vec3& a, const Vec3& b, const Vec3& c, Color col, uint8_t mat, const Vec3& hint) {
        Vec3 raw = cross(b - a, c - a);
        float len = length(raw);
        if (len < 1e-8f) return;
        Vec3 n = raw / len;
        if (dot(n, hint) < 0.0f) n = -n;
        const int chunk = chunkFor((a + b + c) / 3.0f);
        addTriToChunk(chunk, a, b, c, n, n, n, col, mat);
    }

    // Flat-shaded quad (a,b,c,d in any winding; hint sets the normal hemisphere).
    void quad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, Color col, uint8_t mat, const Vec3& hint) {
        Vec3 raw = cross(b - a, c - a);
        if (length(raw) < 1e-8f) raw = cross(c - a, d - a);
        if (length(raw) < 1e-8f) return;
        Vec3 n = normalize(raw);
        if (dot(n, hint) < 0.0f) n = -n;
        const int chunk = chunkFor((a + b + c + d) * 0.25f);
        addTriToChunk(chunk, a, b, c, n, n, n, col, mat);
        addTriToChunk(chunk, a, c, d, n, n, n, col, mat);
    }

    // Raw vertex loader for callers that pre-transform triangles (used by terrain grid).
    void trisDirect(const std::vector<Vertex>& src) {
        for (const Vertex& v : src) {
            const int chunk = chunkFor(Vec3{v.pos[0], v.pos[1], v.pos[2]});
            chunks[chunk].push_back(v);
        }
    }

    void box(const Vec3& center, const Vec3& half, float yaw, Color color, uint8_t mat) {
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        const Vec3 ex{cy, 0.0f, sy};
        const Vec3 ez{-sy, 0.0f, cy};
        const Vec3 ey{0.0f, 1.0f, 0.0f};
        auto P = [&](float sx, float sy2, float sz) {
            return center + ex * (sx * half.x) + ey * (sy2 * half.y) + ez * (sz * half.z);
        };
        const Color top = shadeColor(color, 1.06f);
        const Color bottom = shadeColor(color, 0.80f);
        quad(P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), P(1, -1, 1), color, mat, ex);
        quad(P(-1, -1, -1), P(-1, 1, -1), P(-1, 1, 1), P(-1, -1, 1), shadeColor(color, 0.94f), mat, -ex);
        quad(P(-1, 1, -1), P(1, 1, -1), P(1, 1, 1), P(-1, 1, 1), top, mat, ey);
        quad(P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), bottom, mat, -ey);
        quad(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), color, mat, ez);
        quad(P(-1, -1, -1), P(1, -1, -1), P(1, 1, -1), P(-1, 1, -1), shadeColor(color, 0.92f), mat, -ez);
    }

    void cylinderBetween(const Vec3& a, const Vec3& b, float rA, float rB, int sides,
                         Color color, uint8_t mat, bool capA = false, bool capB = true) {
        Vec3 axis = b - a;
        float len = length(axis);
        if (len < 1e-6f) return;
        axis = axis / len;
        Vec3 ref = (std::fabs(axis.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        Vec3 u = normalize(cross(axis, ref));
        Vec3 v = cross(axis, u);
        Vec3 ringA[16], ringB[16];
        for (int i = 0; i < sides; ++i) {
            const float ang = kTau * static_cast<float>(i) / static_cast<float>(sides);
            Vec3 dir = u * std::cos(ang) + v * std::sin(ang);
            ringA[i] = a + dir * rA;
            ringB[i] = b + dir * rB;
        }
        for (int i = 0; i < sides; ++i) {
            const int j = (i + 1) % sides;
            const float angMid = kTau * (static_cast<float>(i) + 0.5f) / static_cast<float>(sides);
            Vec3 radial = normalize(u * std::cos(angMid) + v * std::sin(angMid));
            // Slightly brighter on the sun-facing half is handled by real lighting; keep flat color.
            quad(ringA[i], ringA[j], ringB[j], ringB[i], color, mat, radial);
        }
        if (capB && rB > 1e-4f) {
            for (int i = 0; i < sides; ++i) {
                tri(b, ringB[i], ringB[(i + 1) % sides], shadeColor(color, 1.08f), mat, axis);
            }
        }
        if (capA && rA > 1e-4f) {
            for (int i = 0; i < sides; ++i) {
                tri(a, ringA[i], ringA[(i + 1) % sides], shadeColor(color, 0.88f), mat, -axis);
            }
        }
    }

    void cylinder(const Vec3& base, float rBottom, float rTop, float height, int sides,
                  Color color, uint8_t mat, bool capTop = true, bool capBottom = false) {
        cylinderBetween(base, base + Vec3{0.0f, height, 0.0f}, rBottom, rTop, sides, color, mat, capBottom, capTop);
    }

    void sphere(const Vec3& center, const Vec3& radii, Color color, uint8_t mat, int sectors = 6, int rings = 4) {
        for (int r = 0; r < rings; ++r) {
            const float lat0 = -kPi * 0.5f + kPi * static_cast<float>(r) / static_cast<float>(rings);
            const float lat1 = -kPi * 0.5f + kPi * static_cast<float>(r + 1) / static_cast<float>(rings);
            for (int s = 0; s < sectors; ++s) {
                const float lon0 = kTau * static_cast<float>(s) / static_cast<float>(sectors);
                const float lon1 = kTau * static_cast<float>(s + 1) / static_cast<float>(sectors);
                auto P = [&](float lat, float lon) {
                    return center + Vec3{std::cos(lat) * std::cos(lon) * radii.x,
                                         std::sin(lat) * radii.y,
                                         std::cos(lat) * std::sin(lon) * radii.z};
                };
                const Vec3 a = P(lat0, lon0), b = P(lat0, lon1), c = P(lat1, lon1), d = P(lat1, lon0);
                const Vec3 hint = ((a + b + c + d) * 0.25f) - center;
                if (r > 0) tri(a, b, c, color, mat, hint);
                if (r < rings - 1) tri(a, c, d, shadeColor(color, 0.94f + 0.06f * (r % 2)), mat, hint);
            }
        }
    }

    void octahedron(const Vec3& center, float rx, float ry, float rz, Color color, uint8_t mat) {
        const Vec3 top{center.x, center.y + ry, center.z};
        const Vec3 bot{center.x, center.y - ry, center.z};
        const Vec3 e{center.x + rx, center.y, center.z};
        const Vec3 w{center.x - rx, center.y, center.z};
        const Vec3 s{center.x, center.y, center.z + rz};
        const Vec3 n{center.x, center.y, center.z - rz};
        const Vec3 hint = Vec3{0.0f, 0.25f, 0.0f};
        (void)hint;
        tri(top, e, s, shadeColor(color, 1.04f), mat, (top + e + s) / 3.0f - center);
        tri(top, s, w, color, mat, (top + s + w) / 3.0f - center);
        tri(top, w, n, shadeColor(color, 0.96f), mat, (top + w + n) / 3.0f - center);
        tri(top, n, e, color, mat, (top + n + e) / 3.0f - center);
        tri(bot, s, e, shadeColor(color, 0.85f), mat, (bot + s + e) / 3.0f - center);
        tri(bot, w, s, shadeColor(color, 0.82f), mat, (bot + w + s) / 3.0f - center);
        tri(bot, n, w, shadeColor(color, 0.86f), mat, (bot + n + w) / 3.0f - center);
        tri(bot, e, n, shadeColor(color, 0.80f), mat, (bot + e + n) / 3.0f - center);
    }

    // Rectangular gate roof with a horizontal ridge along X.
    void gateRoof(const Vec3& centerBase, float halfW, float ridgeHalf, float depthHalf,
                  float height, Color roof, Color trim) {
        const Vec3 c = centerBase;
        const Vec3 e1{c.x - halfW, c.y, c.z - depthHalf};
        const Vec3 e2{c.x + halfW, c.y, c.z - depthHalf};
        const Vec3 e3{c.x + halfW, c.y, c.z + depthHalf};
        const Vec3 e4{c.x - halfW, c.y, c.z + depthHalf};
        const Vec3 r1{c.x - ridgeHalf, c.y + height, c.z};
        const Vec3 r2{c.x + ridgeHalf, c.y + height, c.z};
        quad(e1, e2, r2, r1, shadeColor(roof, 0.92f), MAT_DIFFUSE, Vec3{0.0f, 1.0f, -1.0f});
        quad(e3, e4, r1, r2, roof, MAT_DIFFUSE, Vec3{0.0f, 1.0f, 1.0f});
        tri(e1, e4, r1, shadeColor(roof, 0.86f), MAT_DIFFUSE, Vec3{-1.0f, 1.0f, 0.0f});
        tri(e2, e3, r2, shadeColor(roof, 0.96f), MAT_DIFFUSE, Vec3{1.0f, 1.0f, 0.0f});
        // Ridge and eave trims in gold.
        box((r1 + r2) * 0.5f + Vec3{0.0f, 0.05f, 0.0f},
            Vec3{ridgeHalf + 0.16f, 0.075f, 0.085f}, 0.0f, trim, MAT_DIFFUSE);
        box(Vec3{c.x, c.y + 0.02f, c.z - depthHalf}, Vec3{halfW + 0.05f, 0.055f, 0.065f}, 0.0f, trim, MAT_DIFFUSE);
        box(Vec3{c.x, c.y + 0.02f, c.z + depthHalf}, Vec3{halfW + 0.05f, 0.055f, 0.065f}, 0.0f, trim, MAT_DIFFUSE);
    }

    // Square pyramidal pagoda/pavilion roof sliced to a frustum; topHalf may be near zero.
    void pagodaRoof(float cx, float cz, float eaveY, float halfW, float height, float topHalf,
                    Color roof, Color trim, float edgeJitter = 0.0f) {
        const float y1 = eaveY + height;
        const Vec3 e[4] = {{cx - halfW, eaveY, cz - halfW}, {cx + halfW, eaveY, cz - halfW},
                           {cx + halfW, eaveY, cz + halfW}, {cx - halfW, eaveY, cz + halfW}};
        const float t = topHalf;
        const Vec3 p[4] = {{cx - t, y1, cz - t}, {cx + t, y1, cz - t},
                           {cx + t, y1, cz + t}, {cx - t, y1, cz + t}};
        for (int i = 0; i < 4; ++i) {
            const int j = (i + 1) % 4;
            const Vec3 mid = (e[i] + e[j]) * 0.5f - Vec3{cx, eaveY, cz};
            const Vec3 hint = normalize(Vec3{mid.x, 0.6f * halfW + edgeJitter, mid.z});
            const Color rc = shadeColor(roof, (i % 2 == 0) ? 0.96f : 1.04f);
            quad(e[i], e[j], p[j], p[i], rc, MAT_DIFFUSE, hint);
        }
        if (t > 0.02f) {
            quad(p[0], p[1], p[2], p[3], shadeColor(roof, 1.06f), MAT_DIFFUSE, Vec3{0.0f, 1.0f, 0.0f});
        }
        // Gold eave edges.
        box(Vec3{cx, eaveY + 0.01f, cz - halfW}, Vec3{halfW + 0.06f, 0.06f, 0.075f}, 0.0f, trim, MAT_DIFFUSE);
        box(Vec3{cx, eaveY + 0.01f, cz + halfW}, Vec3{halfW + 0.06f, 0.06f, 0.075f}, 0.0f, trim, MAT_DIFFUSE);
        box(Vec3{cx - halfW, eaveY + 0.01f, cz}, Vec3{0.075f, 0.06f, halfW + 0.06f}, 0.0f, trim, MAT_DIFFUSE);
        box(Vec3{cx + halfW, eaveY + 0.01f, cz}, Vec3{0.075f, 0.06f, halfW + 0.06f}, 0.0f, trim, MAT_DIFFUSE);
    }

    // Curved wall coping running along X (moon-gate wall).
    void wallCap(float x0, float x1, float cz, float y, float halfDepth, float height, Color roof, Color ridge) {
        const float cx = (x0 + x1) * 0.5f;
        const float hl = (x1 - x0) * 0.5f;
        const Vec3 a{x0, y, cz - halfDepth}, b{x1, y, cz - halfDepth};
        const Vec3 c{x1, y, cz + halfDepth}, d{x0, y, cz + halfDepth};
        const Vec3 q0{x0, y + height, cz}, q1{x1, y + height, cz};
        quad(a, b, q1, q0, shadeColor(roof, 0.92f), MAT_DIFFUSE, Vec3{0.0f, 1.0f, -1.0f});
        quad(d, c, q1, q0, roof, MAT_DIFFUSE, Vec3{0.0f, 1.0f, 1.0f});
        tri(a, d, q0, shadeColor(roof, 0.86f), MAT_DIFFUSE, Vec3{-1.0f, 1.0f, 0.0f});
        tri(b, c, q1, shadeColor(roof, 0.96f), MAT_DIFFUSE, Vec3{1.0f, 1.0f, 0.0f});
        box(Vec3{cx, y + height, cz}, Vec3{hl + 0.10f, 0.06f, 0.10f}, 0.0f, ridge, MAT_DIFFUSE);
    }
};

}  // namespace guchen
