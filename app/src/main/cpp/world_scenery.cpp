// GUCHEN - living scenery: bamboo grove, dream-colored trees, taihu rocks, stone lanterns
// and little floating lake lanterns. All deterministic so every run shares one planet.
#include "world_parts.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace guchen {
namespace {

const Color kStoneDark = rgb(0x333c47);
const Color kStone = rgb(0x878278);
const Color kGold = rgb(0xd2a851);
const Color kGoldBright = rgb(0xf0c66a);

void addStoneLantern(Builder& b, std::vector<CircleCollider>& colliders, float x, float z, float scale, bool withCollider = true) {
    const float y = terrainHeight(x, z) + 0.035f;
    const float s = scale;
    b.cylinder({x, y, z}, 0.30f * s, 0.26f * s, 0.16f * s, 6, kStoneDark, MAT_DIFFUSE, true);
    b.cylinder({x, y + 0.16f * s, z}, 0.15f * s, 0.12f * s, 0.14f * s, 6, kStone, MAT_DIFFUSE, true);
    b.cylinder({x, y + 0.30f * s, z}, 0.11f * s, 0.10f * s, 0.62f * s, 6, kStone, MAT_DIFFUSE, true);
    b.box({x, y + 0.96f * s, z}, {0.27f * s, 0.045f * s, 0.27f * s}, 0.0f, kStoneDark, MAT_DIFFUSE);
    b.box({x, y + 1.24f * s, z}, {0.22f * s, 0.25f * s, 0.22f * s}, 0.0f, rgb(0xffc66a), MAT_LANTERN);
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            b.box({x + sx * 0.215f * s, y + 1.24f * s, z + sz * 0.215f * s},
                  {0.035f * s, 0.27f * s, 0.035f * s}, 0.0f, kStone, MAT_DIFFUSE);
        }
    }
    b.box({x, y + 1.51f * s, z}, {0.30f * s, 0.045f * s, 0.30f * s}, 0.0f, kStoneDark, MAT_DIFFUSE);
    b.cylinder({x, y + 1.55f * s, z}, 0.32f * s, 0.05f * s, 0.28f * s, 6, kStoneDark, MAT_DIFFUSE, true);
    b.octahedron({x, y + 1.92f * s, z}, 0.07f * s, 0.11f * s, 0.07f * s, kGoldBright, MAT_EMISSIVE);
    if (withCollider) colliders.push_back({x, z, 0.30f * s});
}

void addTree(Builder& b, Rng& rng, float x, float z, float scale, int kind) {
    const float y = terrainHeight(x, z);
    const float h = (3.0f + rng.range(-0.3f, 0.5f)) * scale;
    const Color bark = rgb(0x3b2b2c);
    const Color barkLight = rgb(0x573b33);
    b.cylinder({x, y - 0.25f, z}, 0.34f * scale, 0.18f * scale, h + 0.25f, 6, bark, MAT_DIFFUSE, false);
    b.cylinderBetween({x, y + h * 0.55f, z}, {x + 0.8f * scale, y + h + 0.45f * scale, z + 0.25f * scale},
                      0.13f * scale, 0.06f * scale, 5, barkLight, MAT_DIFFUSE, false, false);
    b.cylinderBetween({x, y + h * 0.62f, z}, {x - 0.65f * scale, y + h + 0.65f * scale, z - 0.3f * scale},
                      0.11f * scale, 0.05f * scale, 5, barkLight, MAT_DIFFUSE, false, false);

    Color cA, cB, cC;
    if (kind == 1) {
        cA = rgb(0xc86f95); cB = rgb(0xe6a2b8); cC = rgb(0xf3c6d0);
    } else if (kind == 2) {
        cA = rgb(0xb07f3c); cB = rgb(0xd9a852); cC = rgb(0xf0c873);
    } else {
        cA = rgb(0x1c4438); cB = rgb(0x2d6350); cC = rgb(0x4a8a6a);
    }
    const float top = y + h + 0.55f * scale;
    b.sphere({x, top, z}, Vec3{1.85f * scale, 1.45f * scale, 1.75f * scale}, cA, MAT_DIFFUSE, 6, 4);
    b.sphere({x + 1.25f * scale, top - 0.50f * scale, z + 0.35f * scale}, Vec3{1.25f * scale, 1.05f * scale, 1.2f * scale}, cB, MAT_DIFFUSE, 6, 3);
    b.sphere({x - 1.15f * scale, top - 0.42f * scale, z - 0.30f * scale}, Vec3{1.30f * scale, 1.0f * scale, 1.25f * scale}, cB, MAT_DIFFUSE, 6, 3);
    b.sphere({x + 0.15f * scale, top + 0.82f * scale, z - 0.35f * scale}, Vec3{1.10f * scale, 0.88f * scale, 1.05f * scale}, cC, MAT_DIFFUSE, 6, 3);
}

void addRock(Builder& b, Rng& rng, float x, float z, float scale) {
    const float y = terrainHeight(x, z);
    const Color c1 = rgb(0x4b505c);
    const Color c2 = rgb(0x626574);
    const Color c3 = rgb(0x3a424d);
    // Two or three overlapping, slightly leaning pseudo-prisms make a Taihu silhouette.
    const float h1 = 2.6f * scale;
    b.cylinderBetween({x, y - 0.2f, z},
                      {x + rng.range(-0.6f, 0.6f) * scale, y + h1, z + rng.range(-0.6f, 0.6f) * scale},
                      0.75f * scale, 0.22f * scale, 5, c1, MAT_DIFFUSE, false, true);
    b.cylinderBetween({x + 0.55f * scale, y - 0.1f, z + 0.2f * scale},
                      {x + 0.9f * scale + rng.range(-0.3f, 0.3f), y + h1 * 0.62f, z + 0.55f * scale},
                      0.55f * scale, 0.16f * scale, 5, c2, MAT_DIFFUSE, false, true);
    b.cylinder({x - 0.6f * scale, y - 0.1f, z - 0.25f * scale}, 0.62f * scale, 0.30f * scale, 0.62f * scale, 5, c3, MAT_DIFFUSE, true);
    b.octahedron({x + 0.15f * scale, y + h1 * 0.45f, z - 0.55f * scale}, 0.55f * scale, 0.38f * scale, 0.5f * scale, c2, MAT_DIFFUSE);
}

void addBambooGrove(Builder& b, Rng& rng) {
    const float cx = -38.0f, cz = -18.0f;
    const Color stalkA = rgb(0x3d7b52);
    const Color stalkB = rgb(0x69a36a);
    const Color stalkC = rgb(0x2b5c45);
    const Color leafA = rgb(0x4f9a67);
    const Color leafB = rgb(0x7dc287);
    const Color leafC = rgb(0x347755);
    int placed = 0;
    for (int attempt = 0; attempt < 260 && placed < 86; ++attempt) {
        const float radius = 3.8f + std::sqrt(rng.next()) * 10.2f;
        const float angle = rng.next() * kTau;
        const float x = cx + std::cos(angle) * radius;
        const float z = cz + std::sin(angle) * radius;
        const float beaconD = std::hypot(x - kBeacons[2].x, z - kBeacons[2].z);
        if (beaconD < 3.7f) continue;
        if (distanceToPaths(x, z) < 1.3f) continue;
        const float y = terrainHeight(x, z);
        const float h = rng.range(4.6f, 8.0f);
        const float r = rng.range(0.085f, 0.13f);
        const float leanX = rng.range(-0.55f, 0.55f), leanZ = rng.range(-0.55f, 0.55f);
        const int segs = 4;
        Vec3 p{x, y - 0.15f, z};
        for (int s = 0; s < segs; ++s) {
            const float t = static_cast<float>(s + 1) / static_cast<float>(segs);
            const Vec3 q{x + leanX * t * t + std::sin(t * 4.0f + h) * 0.08f,
                         y - 0.15f + h * t,
                         z + leanZ * t * t};
            const Color sc = (s % 2 == 0) ? stalkA : stalkB;
            const float ra = r * (1.0f - 0.10f * static_cast<float>(s));
            const float rb = r * (1.0f - 0.10f * static_cast<float>(s + 1));
            b.cylinderBetween(p, q, ra, rb, 5, sc, MAT_DIFFUSE, false, false);
            // Pale node ring at every joint.
            b.cylinderBetween(q - Vec3{0.0f, 0.035f, 0.0f}, q + Vec3{0.0f, 0.035f, 0.0f},
                              rb * 1.15f, rb * 1.15f, 5, stalkC, MAT_DIFFUSE, false, true);
            p = q;
        }
        // Leaf clusters along the upper half.
        for (int k = 0; k < 3; ++k) {
            const float t = 0.62f + 0.19f * static_cast<float>(k);
            const Vec3 base{x + leanX * t * t, y + h * t, z + leanZ * t * t};
            const float a = rng.next() * kTau;
            for (int l = 0; l < 3; ++l) {
                const float ang = a + l * 2.094f + rng.range(-0.3f, 0.3f);
                const Vec3 dir{std::cos(ang), rng.range(0.12f, 0.42f), std::sin(ang)};
                const Vec3 side{-dir.z, 0.0f, dir.x};
                const float len = rng.range(0.85f, 1.35f);
                const float wid = rng.range(0.16f, 0.25f);
                const Vec3 p0 = base + normalize(dir) * (len * 0.25f);
                const Vec3 p1 = base + normalize(dir) * (len * 0.55f) + side * wid;
                const Vec3 p2 = base + normalize(dir) * len;
                const Vec3 p3 = base + normalize(dir) * (len * 0.55f) - side * wid;
                const Color lc = (l == 0) ? leafA : (l == 1) ? leafB : leafC;
                b.quad(p0, p1, p2, p3, lc, MAT_FOLIAGE, Vec3{0.0f, 1.0f, 0.0f});
            }
        }
        ++placed;
    }
}

void addLakeLanterns(Builder& b) {
    // Floating paper blossoms on Mirror Lake.
    const Vec3 lakeCenter{-50.0f, kWaterY, 44.0f};
    for (int i = 0; i < 9; ++i) {
        const float ang = static_cast<float>(i) * 2.39996f + 0.4f;
        const float r = 1.7f + 0.55f * static_cast<float>(i % 4);
        const float x = lakeCenter.x + std::cos(ang) * r;
        const float z = lakeCenter.z + std::sin(ang) * r * 0.86f;
        if (!isWaterAt(x, z)) continue;
        const float y = kWaterY + 0.07f;
        b.cylinder({x, y, z}, 0.34f, 0.25f, 0.08f, 6, rgb(0x28505a), MAT_DIFFUSE, true);
        b.cylinder({x, y + 0.08f, z}, 0.10f, 0.15f, 0.26f, 6, rgb(0xffb35c), MAT_LANTERN, true);
        b.cylinder({x, y + 0.34f, z}, 0.19f, 0.05f, 0.10f, 6, rgb(0xf07b8f), MAT_LANTERN, true);
    }
}

}  // namespace

void buildScenery(Builder& b, std::vector<CircleCollider>& colliders) {
    Rng rng(0x5EED1337u);

    // --- Courtyard and path stone lanterns ------------------------------------------------
    addStoneLantern(b, colliders, 5.2f, 10.4f, 1.0f);
    addStoneLantern(b, colliders, -5.2f, 10.4f, 1.0f);
    addStoneLantern(b, colliders, 6.8f, 2.0f, 1.0f);
    addStoneLantern(b, colliders, -6.8f, 2.0f, 1.0f);
    addStoneLantern(b, colliders, 5.2f, -6.2f, 1.0f);
    addStoneLantern(b, colliders, -5.2f, -6.2f, 1.0f);
    addStoneLantern(b, colliders, 2.9f, 39.0f, 0.9f);
    addStoneLantern(b, colliders, -2.9f, 39.0f, 0.9f);
    addStoneLantern(b, colliders, 2.9f, 28.8f, 0.9f);
    addStoneLantern(b, colliders, -2.9f, 28.8f, 0.9f);
    addStoneLantern(b, colliders, 11.4f, -3.0f, 0.9f);
    addStoneLantern(b, colliders, 47.8f, 13.8f, 0.9f);
    addStoneLantern(b, colliders, 56.2f, 13.8f, 0.9f);
    addStoneLantern(b, colliders, 47.8f, 22.2f, 0.9f);
    addStoneLantern(b, colliders, 56.2f, 22.2f, 0.9f);
    addStoneLantern(b, colliders, -33.2f, 37.7f, 0.9f);
    addStoneLantern(b, colliders, -33.2f, 42.3f, 0.9f);

    // Bamboo grove.
    addBambooGrove(b, rng);

    // --- Hand-placed signature trees ---------------------------------------------------------
    struct ManualTree { float x, z, scale; int kind; };
    const ManualTree signatureTrees[] = {
        {9.4f, 12.3f, 1.25f, 1}, {-10.4f, 14.2f, 1.10f, 0}, {-11.6f, 33.0f, 1.10f, 1},
        {11.6f, 40.0f, 1.05f, 2}, {24.0f, -28.0f, 1.15f, 0}, {34.0f, -14.0f, 1.05f, 1},
        {60.0f, 28.5f, 1.05f, 2}, {-26.0f, 26.0f, 1.10f, 1}, {26.0f, 32.0f, 1.10f, 0},
    };
    for (const ManualTree& t : signatureTrees) {
        addTree(b, rng, t.x, t.z, t.scale, t.kind);
        colliders.push_back({t.x, t.z, 0.52f * t.scale});
    }

    auto siteClear = [&](float x, float z) {
        if (std::hypot(x, z - 2.0f) < 15.0f) return false;       // courtyard
        if (std::hypot(x, z - 57.0f) < 12.5f) return false;      // spawn + wreck
        if (std::hypot(x - 40.0f, z + 46.0f) < 14.5f) return false;  // pagoda
        if (std::hypot(x + 38.0f, z + 18.0f) < 13.5f) return false;  // bamboo
        if (std::hypot(x + 50.0f, z - 44.0f) < 17.0f) return false;  // lake
        if (std::hypot(x - 52.0f, z - 18.0f) < 11.5f) return false;  // dream court
        if (std::hypot(x, z + 13.0f) < 11.0f) return false;          // moon gate
        if (std::hypot(x, z - 24.0f) < 6.5f) return false;           // paifang
        return true;
    };
    auto farFromColliders = [&](float x, float z, float pad) {
        for (const CircleCollider& c : colliders) {
            if (std::hypot(x - c.x, z - c.z) < c.r + pad) return false;
        }
        return true;
    };

    // --- Random trees ----------------------------------------------------------------------
    int treeCount = 0;
    for (int attempt = 0; attempt < 500 && treeCount < 30; ++attempt) {
        const float x = rng.range(-88.0f, 88.0f), z = rng.range(-88.0f, 88.0f);
        const float scale = rng.range(0.85f, 1.30f);
        const float kindRoll = rng.next();
        const int kind = (kindRoll < 0.42f) ? 0 : (kindRoll < 0.80f ? 1 : 2);
        if (!siteClear(x, z)) continue;
        if (distanceToPaths(x, z) < 3.3f) continue;
        if (terrainHeight(x, z) > 8.8f) continue;
        if (!farFromColliders(x, z, 3.2f)) continue;
        addTree(b, rng, x, z, scale, kind);
        colliders.push_back({x, z, 0.55f * scale});
        ++treeCount;
    }

    // --- Taihu rocks -----------------------------------------------------------------------
    int rockCount = 0;
    for (int attempt = 0; attempt < 320 && rockCount < 16; ++attempt) {
        const float x = rng.range(-86.0f, 86.0f), z = rng.range(-86.0f, 86.0f);
        const float scale = rng.range(0.75f, 1.45f);
        if (!siteClear(x, z)) continue;
        if (distanceToPaths(x, z) < 2.8f) continue;
        if (terrainHeight(x, z) < kWaterY + 0.6f) continue;
        if (!farFromColliders(x, z, 2.6f)) continue;
        // Avoid sealing the bamboo grove ring: rocks are not placed inside it.
        if (std::hypot(x + 38.0f, z + 18.0f) < 14.5f) continue;
        addRock(b, rng, x, z, scale);
        colliders.push_back({x, z, 0.88f * scale});
        ++rockCount;
    }

    // Lake ornaments.
    addLakeLanterns(b);

    // A pair of weathered guardian stones flanking the approach to the moon gate.
    for (int s = -1; s <= 1; s += 2) {
        const float x = s * 3.6f, z = -9.2f;
        const float y = terrainHeight(x, z);
        b.box({x, y + 0.55f, z}, {0.42f, 0.55f, 0.52f}, 0.05f * s, rgb(0x5a5d69), MAT_DIFFUSE);
        b.box({x, y + 1.30f, z}, {0.34f, 0.38f, 0.42f}, 0.16f * s, rgb(0x6c6d79), MAT_DIFFUSE);
        b.box({x, y + 1.75f, z + 0.05f}, {0.24f, 0.20f, 0.30f}, 0.12f * s, rgb(0x7b7a84), MAT_DIFFUSE);
        colliders.push_back({x, z, 0.55f});
    }
}

}  // namespace guchen
