#include "world.h"

#include "ui.h"
#include "world_builder.h"
#include "world_parts.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace guchen {

const BeaconDef kBeacons[kBeaconCount] = {
    {"COURTYARD LANTERN", "The first flame wakes beneath the moon gate.", 0.0f, 2.0f, false},
    {"PAGODA LANTERN", "A quiet fire above the mist of the five roofs.", 40.0f, -38.6f, false},
    {"BAMBOO SHRINE", "Green whispers remember the keeper's name.", -38.0f, -18.0f, false},
    {"MIRROR PAVILION", "A lantern held over water, doubled and undying.", -47.2f, 40.0f, false},
    {"HEARTH LANTERN", "Your skiff's last ember. It answers only when four burn.", -3.4f, 56.8f, true},
};

namespace {

struct Site {
    float x, z, inner, outer;
};

// Sites are flattened to the raw height at their centre, giving readable plazas
// while the surrounding planet keeps its rolling, dreamlike relief.
const Site kSites[] = {
    {0.0f, 56.0f, 7.0f, 12.0f},     // wreck + spawn
    {0.0f, 2.0f, 10.6f, 15.5f},     // courtyard
    {0.0f, -13.0f, 4.0f, 9.0f},     // moon gate
    {40.0f, -46.0f, 6.6f, 11.5f},   // pagoda summit
    {-38.0f, -18.0f, 8.0f, 13.0f},  // bamboo shrine
    {52.0f, 18.0f, 7.0f, 11.0f},    // dream court
    {-35.5f, 40.0f, 3.2f, 6.5f},    // lake shore
};

float rawHeight(float x, float z) {
    // +2 keeps the lowlands above the lake level outside the lake basin.
    float h = 2.0f;
    h += 1.7f * std::sin(x * 0.045f + 0.5f) * std::cos(z * 0.038f - 0.4f);
    h += 0.9f * std::sin((x + z) * 0.063f + 1.1f);
    h += 0.35f * std::sin(x * 0.21f) * std::sin(z * 0.19f + 0.6f);

    // Pagoda hill (north-east of the courtyard).
    const float dx = (x - 40.0f) / 17.0f;
    const float dz = (z + 46.0f) / 17.0f;
    h += 7.2f * std::exp(-(dx * dx + dz * dz));

    // Mirror Lake basin (south-west).
    const float lx = (x + 50.0f) / 10.5f;
    const float lz = (z - 44.0f) / 9.0f;
    h -= 4.4f * std::exp(-(lx * lx + lz * lz));

    // The planet's rim lifts into soft mountains, hiding the world edge.
    const float d = std::max(std::fabs(x), std::fabs(z));
    const float rim = clampf((d - 74.0f) / 30.0f, 0.0f, 1.0f);
    h += rim * rim * 16.0f;
    return h;
}

struct Seg {
    float ax, az, bx, bz;
};

const Seg kPaths[] = {
    {0.0f, 62.0f, 0.0f, 24.0f}, {0.0f, 24.0f, 0.0f, 2.0f},
    {0.0f, 2.0f, 10.0f, -4.0f}, {10.0f, -4.0f, 24.0f, -14.0f},
    {24.0f, -14.0f, 36.0f, -26.0f}, {36.0f, -26.0f, 40.0f, -36.0f},
    {0.0f, 2.0f, -14.0f, 0.0f}, {-14.0f, 0.0f, -28.0f, -8.0f}, {-28.0f, -8.0f, -38.0f, -18.0f},
    {-38.0f, -18.0f, -34.0f, 4.0f}, {-34.0f, 4.0f, -32.0f, 22.0f}, {-32.0f, 22.0f, -36.0f, 40.0f},
    {5.0f, 2.0f, 22.0f, 6.0f}, {22.0f, 6.0f, 38.0f, 12.0f}, {38.0f, 12.0f, 50.0f, 18.0f},
};

float pointSegmentDistance(float px, float pz, const Seg& s) {
    const float vx = s.bx - s.ax, vz = s.bz - s.az;
    const float wx = px - s.ax, wz = pz - s.az;
    const float len2 = vx * vx + vz * vz;
    const float t = (len2 > 1e-6f) ? clampf((wx * vx + wz * vz) / len2, 0.0f, 1.0f) : 0.0f;
    const float dx = px - (s.ax + vx * t), dz = pz - (s.az + vz * t);
    return std::sqrt(dx * dx + dz * dz);
}

bool onDeck(float x, float z) {
    const bool walkway = x >= -44.35f && x <= -37.2f && z >= 38.75f && z <= 41.25f;
    const bool pavilion = x >= -50.05f && x <= -44.30f && z >= 37.30f && z <= 42.70f;
    return walkway || pavilion;
}

Color terrainColor(float x, float z, float h, const Vec3& normal) {
    const float n1 = 0.5f + 0.5f * std::sin(x * 0.11f + 0.7f) * std::cos(z * 0.09f - 1.0f);
    const float n2 = 0.5f + 0.5f * std::sin((x + z) * 0.21f + 2.0f * std::sin(z * 0.05f));
    const float n3 = 0.5f + 0.5f * std::sin(x * 0.43f + z * 0.37f + 1.4f);

    Color base = mixC(rgb(0x1b3737), rgb(0x2c5348), clampf(n1 * 1.1f, 0.0f, 1.0f));
    // Dreamcore heather stains drifting across the moss.
    base = mixC(base, rgb(0x5c3d5f), smoothstepf(0.56f, 0.92f, n2) * 0.62f);
    base = mixC(base, rgb(0x7d536a), smoothstepf(0.78f, 0.98f, n3) * 0.22f);

    // Higher ground turns to wind-worn slate.
    const float high = smoothstepf(4.5f, 9.5f, h);
    base = mixC(base, mixC(rgb(0x3d4a58), rgb(0x68717c), n1), high * 0.88f);
    // Steep faces show bare rock.
    const float steep = smoothstepf(0.82f, 0.60f, normal.y);
    base = mixC(base, rgb(0x4a4b58), steep * 0.65f);

    // Bamboo grove floor: darker, wetter jade.
    const float bx = x + 38.0f, bz = z + 18.0f;
    const float bam = 1.0f - smoothstepf(7.5f, 14.0f, std::sqrt(bx * bx + bz * bz));
    base = mixC(base, mixC(rgb(0x163a31), rgb(0x245244), n1), bam * 0.75f);

    // Lake shore mud and wet stone.
    const float shore = 1.0f - smoothstepf(kWaterY + 0.15f, kWaterY + 0.85f, h);
    base = mixC(base, rgb(0x2a4448), shore * 0.85f);

    // Pale worn paths.
    const float pd = distanceToPaths(x, z);
    const float path = 1.0f - smoothstepf(1.1f, 3.2f, pd + (n1 - 0.5f) * 1.2f);
    const Color pathCol = mixC(rgb(0x9a856c), rgb(0xc3ad8a), n3);
    base = mixC(base, pathCol, path * 0.90f);

    return base;
}

}  // namespace

float terrainHeight(float x, float z) {
    float h = rawHeight(x, z);
    for (const Site& s : kSites) {
        const float dx = x - s.x, dz = z - s.z;
        const float d = std::sqrt(dx * dx + dz * dz);
        if (d < s.outer) {
            const float w = 1.0f - smoothstepf(s.inner, s.outer, d);
            h = lerpf(h, rawHeight(s.x, s.z), w);
        }
    }
    return h;
}

float walkHeight(float x, float z) {
    float h = terrainHeight(x, z);
    if (onDeck(x, z)) h = std::max(h, kDeckTopY);
    return h;
}

bool isWaterAt(float x, float z) {
    return walkHeight(x, z) < kWaterY + 0.10f;
}

Vec3 terrainNormal(float x, float z) {
    const float e = 0.35f;
    const float hl = terrainHeight(x - e, z), hr = terrainHeight(x + e, z);
    const float hd = terrainHeight(x, z - e), hu = terrainHeight(x, z + e);
    return normalize(Vec3{-(hr - hl) / (2.0f * e), 1.0f, -(hu - hd) / (2.0f * e)});
}

float distanceToPaths(float x, float z) {
    float best = 1e9f;
    for (const Seg& s : kPaths) best = std::min(best, pointSegmentDistance(x, z, s));
    return best;
}

Vec3 beaconCorePosition(int index) {
    const BeaconDef& d = kBeacons[index];
    return {d.x, walkHeight(d.x, d.z) + 1.84f, d.z};
}

Vec3 beaconMarkerPosition(int index) {
    const BeaconDef& d = kBeacons[index];
    return {d.x, walkHeight(d.x, d.z) + 3.95f, d.z};
}

void World::build() {
    Builder b;
    colliders.clear();

    // ---- Terrain grid: 104 x 104 cells of 2 metres across [-104, 104] ----------------
    constexpr int cells = 104;
    constexpr float cs = 2.0f;
    std::vector<std::vector<Vertex>> direct(kChunkCount);

    auto cellHeight = [](int ix, int iz) {
        const float x = -kWorldHalf + ix * cs;
        const float z = -kWorldHalf + iz * cs;
        return terrainHeight(x, z);
    };

    for (int iz = 0; iz < cells; ++iz) {
        for (int ix = 0; ix < cells; ++ix) {
            const int cxi = ix / 26, czi = iz / 26;
            const int chunk = czi * kChunksPerSide + cxi;
            const float x0 = -kWorldHalf + ix * cs, x1 = x0 + cs;
            const float z0 = -kWorldHalf + iz * cs, z1 = z0 + cs;
            const float h00 = cellHeight(ix, iz), h10 = cellHeight(ix + 1, iz);
            const float h01 = cellHeight(ix, iz + 1), h11 = cellHeight(ix + 1, iz + 1);
            const Vec3 p00{x0, h00, z0}, p10{x1, h10, z0}, p11{x1, h11, z1}, p01{x0, h01, z1};
            const Vec3 n00 = terrainNormal(x0, z0), n10 = terrainNormal(x1, z0);
            const Vec3 n11 = terrainNormal(x1, z1), n01 = terrainNormal(x0, z1);
            const Color c00 = terrainColor(x0, z0, h00, n00), c10 = terrainColor(x1, z0, h10, n10);
            const Color c11 = terrainColor(x1, z1, h11, n11), c01 = terrainColor(x0, z1, h01, n01);

            auto emit = [&](const Vec3& p, const Vec3& n, Color c) {
                direct[chunk].push_back(Builder::makeVertex(p, n, c, MAT_DIFFUSE));
            };
            // First triangle (p00, p10, p11), second (p00, p11, p01). No culling, normals up.
            emit(p00, n00, c00); emit(p10, n10, c10); emit(p11, n11, c11);
            emit(p00, n00, c00); emit(p11, n11, c11); emit(p01, n01, c01);

            // Water quads fill cells fully inside the lake basin.
            const float waterCut = kWaterY - 0.02f;
            if (h00 < waterCut && h10 < waterCut && h01 < waterCut && h11 < waterCut) {
                const Vec3 w00{x0, kWaterY, z0}, w10{x1, kWaterY, z0}, w11{x1, kWaterY, z1}, w01{x0, kWaterY, z1};
                const Vec3 wn{0.0f, 1.0f, 0.0f};
                // Slight colour drift gives the lake a mosaic shimmer.
                const float wv = 0.5f + 0.5f * std::sin(x0 * 0.31f + z0 * 0.27f);
                const Color wc = mixC(rgb(0x1d5663), rgb(0x2b7880), wv);
                const uint8_t mat = MAT_WATER;
                emit(w00, wn, wc); emit(w10, wn, wc); emit(w11, wn, wc);
                emit(w00, wn, wc); emit(w11, wn, wc); emit(w01, wn, wc);
                (void)mat;
            }
        }
    }
    for (int c = 0; c < kChunkCount; ++c) {
        for (const Vertex& v : direct[c]) b.chunks[c].push_back(v);
        direct[c].clear();
        direct[c].shrink_to_fit();
    }

    buildLandmarks(b, colliders);
    buildScenery(b, colliders);

    // ---- Bake chunk bounds --------------------------------------------------------------
    for (int c = 0; c < kChunkCount; ++c) {
        ChunkMesh& cm = chunks[c];
        cm.vertices = std::move(b.chunks[c]);
        b.chunks[c].clear();
        if (cm.vertices.empty()) {
            cm.center = {0.0f, 0.0f, 0.0f};
            cm.radius = 0.0f;
            continue;
        }
        Vec3 mn{1e9f, 1e9f, 1e9f}, mx{-1e9f, -1e9f, -1e9f};
        for (const Vertex& v : cm.vertices) {
            mn.x = std::min(mn.x, v.pos[0]); mn.y = std::min(mn.y, v.pos[1]); mn.z = std::min(mn.z, v.pos[2]);
            mx.x = std::max(mx.x, v.pos[0]); mx.y = std::max(mx.y, v.pos[1]); mx.z = std::max(mx.z, v.pos[2]);
        }
        cm.center = (mn + mx) * 0.5f;
        float r2 = 0.0f;
        for (const Vertex& v : cm.vertices) {
            const Vec3 d{v.pos[0] - cm.center.x, v.pos[1] - cm.center.y, v.pos[2] - cm.center.z};
            r2 = std::max(r2, dot(d, d));
        }
        cm.radius = std::sqrt(r2);
    }
}

bool World::collides(float x, float z, float radius) const {
    if (std::fabs(x) > kPlayHalf || std::fabs(z) > kPlayHalf) return true;
    for (const CircleCollider& c : colliders) {
        const float dx = x - c.x, dz = z - c.z;
        const float rr = radius + c.r;
        if (dx * dx + dz * dz < rr * rr) return true;
    }
    return false;
}

bool World::resolveMove(float& x, float& z, float dx, float dz, float radius) const {
    bool blocked = false;
    if (!collides(x + dx, z, radius)) x += dx; else blocked = true;
    if (!collides(x, z + dz, radius)) z += dz; else blocked = true;
    return blocked;
}

}  // namespace guchen
