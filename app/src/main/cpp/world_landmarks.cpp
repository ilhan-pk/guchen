// GUCHEN - hand-built landmarks: crash site, paifang, courtyard, moon gate, pagoda,
// mirror pavilion and the liminal dream court. Everything is real geometry.
#include "world_parts.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace guchen {
namespace {

const Color kStoneDark = rgb(0x333c47);
const Color kStone = rgb(0x878278);
const Color kStoneLight = rgb(0xaea28e);
const Color kIvory = rgb(0xcfc3ac);
const Color kRed = rgb(0xa6322c);
const Color kRedDark = rgb(0x742624);
const Color kWood = rgb(0x4b3229);
const Color kWoodDark = rgb(0x2d2427);
const Color kGold = rgb(0xd2a851);
const Color kGoldBright = rgb(0xf0c66a);
const Color kRoofTeal = rgb(0x21464e);
const Color kRoofDark = rgb(0x17343c);
const Color kJade = rgb(0x4fb194);
const Color kJadePale = rgb(0x9fd8c4);
const Color kLanternRed = rgb(0xf05c42);
const Color kLanternWarm = rgb(0xffbe62);

void flatQuad(Builder& b, float x0, float z0, float x1, float z1, float y, Color c, uint8_t mat = MAT_DIFFUSE) {
    b.quad({x0, y, z0}, {x1, y, z0}, {x1, y, z1}, {x0, y, z1}, c, mat, Vec3{0.0f, 1.0f, 0.0f});
}

void addHangingLantern(Builder& b, float x, float topY, float z, float radius, float height, float stringLen) {
    // Thin cord from the beam down to the lantern.
    b.box({x, topY - stringLen * 0.5f, z}, {0.018f, stringLen * 0.5f, 0.018f}, 0.0f, kWoodDark, MAT_DIFFUSE);
    const float cy = topY - stringLen;
    b.cylinder({x, cy - height * 0.5f, z}, radius * 0.72f, radius, height * 0.5f, 6, kLanternRed, MAT_LANTERN, true);
    b.cylinder({x, cy, z}, radius, radius * 0.72f, height * 0.5f, 6, kLanternRed, MAT_LANTERN, true);
    b.box({x, cy + height * 0.5f + 0.035f, z}, {radius * 0.55f, 0.04f, radius * 0.55f}, 0.0f, kGold, MAT_DIFFUSE);
    b.box({x, cy - height * 0.5f - 0.035f, z}, {radius * 0.55f, 0.04f, radius * 0.55f}, 0.0f, kGold, MAT_DIFFUSE);
    b.box({x, cy - height * 0.5f - 0.22f, z}, {0.025f, 0.16f, 0.025f}, 0.0f, kGold, MAT_DIFFUSE);
}

void addBeaconBase(Builder& b, int idx, std::vector<CircleCollider>& colliders) {
    const BeaconDef& d = kBeacons[idx];
    const float x = d.x, z = d.z;
    const float y = walkHeight(x, z);
    b.cylinder({x, y, z}, 1.30f, 1.20f, 0.16f, 8, kStoneDark, MAT_DIFFUSE, true);
    b.cylinder({x, y + 0.16f, z}, 1.00f, 0.94f, 0.18f, 8, kStone, MAT_DIFFUSE, true);
    b.cylinder({x, y + 0.34f, z}, 0.56f, 0.46f, 0.92f, 8, kStoneLight, MAT_DIFFUSE, true);
    b.cylinder({x, y + 1.26f, z}, 0.60f, 0.60f, 0.10f, 8, kGold, MAT_DIFFUSE, true);
    // Chamber posts.
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            b.box({x + sx * 0.40f, y + 1.86f, z + sz * 0.40f}, {0.045f, 0.52f, 0.045f}, 0.0f, kRed, MAT_DIFFUSE);
            b.box({x + sx * 0.55f, y + 1.24f, z + sz * 0.55f}, {0.10f, 0.10f, 0.10f}, 0.6f, kJade, MAT_DIFFUSE);
        }
    }
    b.box({x, y + 1.34f, z}, {0.56f, 0.05f, 0.56f}, 0.0f, kGold, MAT_DIFFUSE);
    b.box({x, y + 2.38f, z}, {0.58f, 0.06f, 0.58f}, 0.0f, kWoodDark, MAT_DIFFUSE);
    b.pagodaRoof(x, z, y + 2.44f, 0.88f, 0.42f, 0.05f, kRoofTeal, kGold);
    b.cylinder({x, y + 2.86f, z}, 0.065f, 0.04f, 0.32f, 6, kGold, MAT_DIFFUSE, true);
    b.octahedron({x, y + 3.28f, z}, 0.09f, 0.15f, 0.09f, kGoldBright, MAT_EMISSIVE);
    colliders.push_back({x, z, 0.86f});
}

void buildCourtyard(Builder& b) {
    const float cy = terrainHeight(0.0f, 2.0f);
    // Muted stone checkerboard, the dreamcore stage of the courtyard.
    for (int ix = -6; ix < 6; ++ix) {
        for (int iz = -6; iz < 6; ++iz) {
            const float x0 = ix * 2.0f, x1 = x0 + 2.0f;
            const float z0 = 2.0f + iz * 2.0f, z1 = z0 + 2.0f;
            const float corner = std::max(std::max(std::hypot(x0, z0 - 2.0f), std::hypot(x1, z0 - 2.0f)),
                                          std::max(std::hypot(x0, z1 - 2.0f), std::hypot(x1, z1 - 2.0f)));
            if (corner > 10.75f) continue;
            const bool warm = ((ix + iz) & 1) == 0;
            const float variation = 0.94f + 0.06f * std::sin(ix * 2.3f + iz * 3.1f);
            Color c = warm ? shadeColor(rgb(0xc6b294), variation) : shadeColor(rgb(0x3e4b59), variation);
            if (std::hypot((x0 + x1) * 0.5f, (z0 + z1) * 0.5f - 2.0f) < 3.3f) {
                c = warm ? shadeColor(rgb(0xb5a487), variation) : shadeColor(rgb(0x4a4a58), variation);
            }
            flatQuad(b, x0 + 0.02f, z0 + 0.02f, x1 - 0.02f, z1 - 0.02f, cy + 0.045f, c);
        }
    }
    // Gold inlay cross.
    const Color inlay = rgb(0xb79552);
    for (int s = 0; s < 4; ++s) {
        const float sign = (s & 1) ? 1.0f : -1.0f;
        if (s < 2) {
            flatQuad(b, -0.10f, 2.0f + (sign > 0 ? 2.2f : -10.0f), 0.10f, 2.0f + (sign > 0 ? 10.0f : -2.2f), cy + 0.058f, inlay);
        } else {
            flatQuad(b, (sign > 0 ? 2.2f : -10.0f), 1.90f, (sign > 0 ? 10.0f : -2.2f), 2.10f, cy + 0.058f, inlay);
        }
    }
}

void buildPaifang(Builder& b, std::vector<CircleCollider>& colliders) {
    const float z = 24.0f;
    const float gl = terrainHeight(-3.0f, z), gr = terrainHeight(3.0f, z);
    const float topY = std::max(gl, gr) + 5.35f;

    for (int side = -1; side <= 1; side += 2) {
        const float x = side * 3.0f;
        const float g = (side < 0) ? gl : gr;
        const float cx = x;
        // Stone plinth with two stepped halves.
        b.box({cx, g + 0.28f, z}, {0.62f, 0.34f, 0.62f}, 0.0f, kStoneDark, MAT_DIFFUSE);
        b.box({cx, g + 0.62f, z}, {0.46f, 0.10f, 0.46f}, 0.0f, kStone, MAT_DIFFUSE);
        // Lacquered pillar.
        const float p0 = g + 0.70f;
        b.box({cx, (p0 + topY) * 0.5f, z}, {0.27f, (topY - p0) * 0.5f, 0.27f}, 0.0f, kRed, MAT_DIFFUSE);
        // Gold bands.
        for (int k = 0; k < 3; ++k) {
            const float by = p0 + 0.75f + k * 1.35f;
            b.box({cx, by, z}, {0.30f, 0.07f, 0.30f}, 0.0f, kGold, MAT_DIFFUSE);
        }
        // Bracket arms under the lower beam.
        b.box({cx - side * 0.55f, topY - 1.34f, z}, {0.58f, 0.10f, 0.20f}, 0.0f, kRedDark, MAT_DIFFUSE);
        b.box({cx - side * 0.35f, topY - 1.55f, z}, {0.34f, 0.09f, 0.18f}, 0.0f, kRedDark, MAT_DIFFUSE);
        colliders.push_back({x, z, 0.62f});
    }
    // Lower tie beam and upper roof beam.
    b.box({0.0f, topY - 1.06f, z}, {3.10f, 0.20f, 0.22f}, 0.0f, kRed, MAT_DIFFUSE);
    b.box({0.0f, topY - 0.28f, z}, {3.55f, 0.23f, 0.32f}, 0.0f, kRedDark, MAT_DIFFUSE);
    for (int sx = -1; sx <= 1; sx += 2) {
        b.box({sx * 3.50f, topY - 0.28f, z}, {0.09f, 0.29f, 0.36f}, 0.0f, kGold, MAT_DIFFUSE);
    }
    // Gold-framed name plaque facing the spawn path (+Z).
    b.box({0.0f, topY - 0.68f, z + 0.30f}, {0.86f, 0.42f, 0.06f}, 0.0f, kGold, MAT_DIFFUSE);
    b.box({0.0f, topY - 0.68f, z + 0.37f}, {0.70f, 0.29f, 0.025f}, 0.0f, rgb(0x1c3940), MAT_DIFFUSE);
    for (int k = -1; k <= 1; ++k) {
        b.box({k * 0.38f, topY - 0.68f, z + 0.40f}, {0.075f, 0.14f, 0.012f}, 0.0f, kGoldBright, MAT_EMISSIVE);
    }
    // Gateway roof.
    b.gateRoof({0.0f, topY - 0.02f, z}, 4.05f, 2.45f, 1.0f, 0.88f, kRoofTeal, kGold);
    // Hanging paper lanterns under the lower beam.
    addHangingLantern(b, -1.85f, topY - 1.26f, z, 0.23f, 0.44f, 0.30f);
    addHangingLantern(b, 1.85f, topY - 1.26f, z, 0.23f, 0.44f, 0.30f);
}

void buildMoonGate(Builder& b, std::vector<CircleCollider>& colliders) {
    const float z = -13.0f;
    const float baseY = terrainHeight(0.0f, z);
    const float cy = baseY + 2.36f;
    const float innerR = 2.22f, outerR = 3.58f, halfT = 0.40f;
    const Color ringFace = rgb(0xd4c7b0);
    const Color ringInner = rgb(0x9b312b);
    const int segments = 18;

    // Side walls.
    for (int side = -1; side <= 1; side += 2) {
        const float cx = side * 6.20f;
        b.box({cx, baseY + 2.50f, z}, {2.85f, 2.50f, 0.38f}, 0.0f, kIvory, MAT_DIFFUSE);
        b.box({cx, baseY + 0.36f, z}, {2.90f, 0.36f, 0.46f}, 0.0f, kStoneDark, MAT_DIFFUSE);
        // Red columns embedded in the wall.
        b.box({side * 3.85f, baseY + 2.45f, z}, {0.20f, 2.45f, 0.44f}, 0.0f, kRed, MAT_DIFFUSE);
        b.box({side * 6.20f, baseY + 2.45f, z}, {0.20f, 2.45f, 0.44f}, 0.0f, kRed, MAT_DIFFUSE);
        b.box({side * 8.55f, baseY + 2.45f, z}, {0.20f, 2.45f, 0.44f}, 0.0f, kRed, MAT_DIFFUSE);
        // Wall cap roof.
        const float x0 = (side < 0) ? -9.35f : 3.45f;
        const float x1 = (side < 0) ? -3.45f : 9.35f;
        b.wallCap(x0, x1, z, baseY + 5.00f, 0.72f, 0.52f, kRoofTeal, kGold);
        // A lamp niche on the plaster.
        b.box({side * 5.15f, baseY + 3.15f, z + 0.40f}, {0.38f, 0.48f, 0.045f}, 0.0f, kGold, MAT_DIFFUSE);
        b.box({side * 5.15f, baseY + 3.15f, z + 0.425f}, {0.26f, 0.36f, 0.05f}, 0.0f, kLanternWarm, MAT_LANTERN);
        addHangingLantern(b, side * 7.35f, baseY + 3.38f, z + 0.48f, 0.18f, 0.36f, 0.22f);
        for (float px : {4.4f, 6.2f, 8.0f}) colliders.push_back({side * px, z, 0.92f});
    }

    // Moon-gate ring: front, back, inner and outer faces of each wedge.
    for (int i = 0; i < segments; ++i) {
        const float a0 = kTau * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(segments);
        const float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
        auto pt = [&](float r, float c, float s, float dz) { return Vec3{r * c, cy + r * s, z + dz}; };
        const Vec3 in0f = pt(innerR, c0, s0, halfT), in1f = pt(innerR, c1, s1, halfT);
        const Vec3 out0f = pt(outerR, c0, s0, halfT), out1f = pt(outerR, c1, s1, halfT);
        const Vec3 in0b = pt(innerR, c0, s0, -halfT), in1b = pt(innerR, c1, s1, -halfT);
        const Vec3 out0b = pt(outerR, c0, s0, -halfT), out1b = pt(outerR, c1, s1, -halfT);
        const float shade = 0.94f + 0.06f * ((i % 2) ? 1.0f : 0.0f);
        b.quad(in0f, in1f, out1f, out0f, shadeColor(ringFace, shade), MAT_DIFFUSE, Vec3{0.0f, 0.0f, 1.0f});
        b.quad(in0b, in1b, out1b, out0b, shadeColor(ringFace, shade * 0.9f), MAT_DIFFUSE, Vec3{0.0f, 0.0f, -1.0f});
        const float am = (a0 + a1) * 0.5f;
        const Vec3 radial{std::cos(am), std::sin(am), 0.0f};
        b.quad(in0f, in1f, in1b, in0b, ringInner, MAT_DIFFUSE, -radial);
        b.quad(out0f, out1f, out1b, out0b, shadeColor(ringFace, 0.82f), MAT_DIFFUSE, radial);
    }
    // Small gold keystones around the ring.
    for (int i = 0; i < 8; ++i) {
        const float a = kTau * (static_cast<float>(i) + 0.5f) / 8.0f;
        const float r = (innerR + outerR) * 0.5f;
        b.box({r * std::cos(a), cy + r * std::sin(a), z + halfT + 0.02f}, {0.16f, 0.16f, 0.035f}, a, kGold, MAT_DIFFUSE);
    }
    // Roof cap above the ring.
    b.pagodaRoof(0.0f, z, cy + outerR - 0.02f, 2.55f, 0.72f, 1.1f, kRoofTeal, kGold);
    b.box({0.0f, cy + outerR + 0.72f, z}, {1.2f, 0.07f, 0.11f}, 0.0f, kGold, MAT_DIFFUSE);
}

void buildPagoda(Builder& b, std::vector<CircleCollider>& colliders) {
    const float cx = 40.0f, cz = -46.0f;
    const float baseY = terrainHeight(cx, cz);
    // Two-step octagonal stone terrace.
    b.cylinder({cx, baseY - 0.55f, cz}, 6.55f, 6.10f, 1.10f, 8, kStoneDark, MAT_DIFFUSE, true);
    b.cylinder({cx, baseY + 0.55f, cz}, 5.55f, 5.35f, 0.22f, 8, kStone, MAT_DIFFUSE, true);
    const float platformTop = baseY + 0.77f;
    // Broad steps towards the beacon and path (south side).
    for (int s = 0; s < 3; ++s) {
        const float w = 1.7f - s * 0.28f;
        b.box({cx, baseY + 0.10f + s * 0.22f, cz + 6.85f - s * 0.42f}, {w, 0.14f, 0.42f}, 0.0f, kStoneLight, MAT_DIFFUSE);
    }

    float curY = platformTop;
    const int tiers = 5;
    for (int i = 0; i < tiers; ++i) {
        const float bodyHalf = 2.25f - 0.40f * static_cast<float>(i);
        const float bodyH = 2.40f - 0.20f * static_cast<float>(i);
        const float eaveY0 = curY;
        // Balcony floor slab.
        b.box({cx, curY + 0.10f, cz}, {bodyHalf + 0.40f, 0.10f, bodyHalf + 0.40f}, 0.0f, kWoodDark, MAT_DIFFUSE);
        b.box({cx, curY + 0.215f, cz}, {bodyHalf + 0.46f, 0.035f, bodyHalf + 0.46f}, 0.0f, kGold, MAT_DIFFUSE);
        const float by0 = curY + 0.22f;
        const float by1 = by0 + bodyH;
        // Ivory plaster core.
        b.box({cx, (by0 + by1) * 0.5f, cz}, {bodyHalf, bodyH * 0.5f, bodyHalf}, 0.0f, kIvory, MAT_DIFFUSE);
        // Red corner columns.
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                b.box({cx + sx * bodyHalf, (by0 + by1) * 0.5f, cz + sz * bodyHalf},
                      {0.15f, bodyH * 0.5f, 0.15f}, 0.0f, kRed, MAT_DIFFUSE);
                b.box({cx + sx * bodyHalf, by1 - 0.12f, cz + sz * bodyHalf},
                      {0.175f, 0.07f, 0.175f}, 0.0f, kGold, MAT_DIFFUSE);
            }
        }
        // Warm windows on all four faces.
        const float wy = by0 + bodyH * 0.56f;
        const float ww = 0.40f - 0.035f * static_cast<float>(i);
        const float wh = 0.52f - 0.04f * static_cast<float>(i);
        const float off = bodyHalf + 0.025f;
        for (int s = 0; s < 4; ++s) {
            const float sx = (s == 0) ? 1.0f : (s == 1) ? -1.0f : 0.0f;
            const float sz = (s == 2) ? 1.0f : (s == 3) ? -1.0f : 0.0f;
            const float px = cx + sx * off, pz = cz + sz * off;
            // Dark wood frame slightly larger behind the glowing pane.
            if (sx != 0.0f) {
                b.box({px, wy, pz}, {0.028f, wh + 0.11f, ww + 0.11f}, 0.0f, kWood, MAT_DIFFUSE);
                b.box({px + sx * 0.025f, wy, pz}, {0.03f, wh, ww}, 0.0f, kLanternWarm, MAT_LANTERN);
                b.box({px + sx * 0.04f, wy, pz}, {0.025f, wh, 0.045f}, 0.0f, kRedDark, MAT_DIFFUSE);
            } else {
                b.box({px, wy, pz}, {ww + 0.11f, wh + 0.11f, 0.028f}, 0.0f, kWood, MAT_DIFFUSE);
                b.box({px, wy, pz + sz * 0.025f}, {ww, wh, 0.03f}, 0.0f, kLanternWarm, MAT_LANTERN);
                b.box({px, wy, pz + sz * 0.04f}, {0.045f, wh, 0.025f}, 0.0f, kRedDark, MAT_DIFFUSE);
            }
        }
        // Roof. The top tier ends in a pointed canopy; lower tiers step inward.
        const float eaveHalf = bodyHalf + 1.06f;
        const float roofH = (i == tiers - 1) ? 1.85f : 0.72f;
        const float topHalf = (i == tiers - 1) ? 0.03f : std::max(bodyHalf - 0.42f, 0.25f);
        const float eaveY = by1 + 0.02f;
        b.pagodaRoof(cx, cz, eaveY, eaveHalf, roofH, topHalf, (i % 2 == 0) ? kRoofTeal : kRoofDark, kGold);

        if (i == tiers - 1) {
            // Gold finial: stacked rings and a glowing jewel.
            const float ty = eaveY + roofH;
            b.cylinder({cx, ty - 0.05f, cz}, 0.15f, 0.10f, 1.25f, 6, kGold, MAT_DIFFUSE, true);
            for (int r = 0; r < 4; ++r) {
                const float ry = ty + 0.10f + r * 0.24f;
                b.cylinder({cx, ry, cz}, 0.27f - r * 0.045f, 0.27f - r * 0.045f, 0.085f, 8, kGoldBright, MAT_DIFFUSE, true);
            }
            b.octahedron({cx, ty + 1.35f, cz}, 0.13f, 0.20f, 0.13f, kGoldBright, MAT_EMISSIVE);
        } else {
            curY = eaveY + roofH * 0.56f;
        }
        (void)eaveY0;
    }
    colliders.push_back({cx, cz, 5.72f});
}

void buildMirrorPavilion(Builder& b, std::vector<CircleCollider>& colliders) {
    const float yTop = kDeckTopY;
    const Color woodDeck = rgb(0x5a3b34);
    const Color woodDeckLight = rgb(0x745046);

    // Walkway from the shore across the water.
    b.box({-40.78f, yTop - 0.11f, 40.0f}, {3.58f, 0.11f, 1.25f}, 0.0f, woodDeck, MAT_DIFFUSE);
    for (int i = 0; i < 6; ++i) {
        const float px = -43.9f + i * 1.15f;
        b.box({px, yTop + 0.012f, 40.0f}, {0.025f, 0.012f, 1.25f}, 0.0f, kWoodDark, MAT_DIFFUSE);
    }
    // Low rails along both sides of the walkway.
    for (int side = -1; side <= 1; side += 2) {
        const float rz = 40.0f + side * 1.21f;
        b.box({-40.8f, yTop + 0.50f, rz}, {3.2f, 0.055f, 0.055f}, 0.0f, kRed, MAT_DIFFUSE);
        b.box({-40.8f, yTop + 0.26f, rz}, {3.2f, 0.04f, 0.04f}, 0.0f, kRedDark, MAT_DIFFUSE);
        for (int i = 0; i < 6; ++i) {
            const float px = -43.9f + i * 1.24f;
            b.box({px, yTop + 0.27f, rz}, {0.06f, 0.30f, 0.06f}, 0.0f, kRed, MAT_DIFFUSE);
            b.box({px, yTop + 0.58f, rz}, {0.085f, 0.055f, 0.085f}, 0.0f, kGold, MAT_DIFFUSE);
        }
    }

    // Pavilion floor.
    const float px = -47.0f, pz = 40.0f;
    b.box({px, yTop - 0.12f, pz}, {2.90f, 0.12f, 2.66f}, 0.0f, woodDeck, MAT_DIFFUSE);
    b.box({px, yTop + 0.012f, pz}, {2.74f, 0.012f, 2.50f}, 0.0f, woodDeckLight, MAT_DIFFUSE);
    b.box({px, yTop - 0.03f, pz}, {2.95f, 0.07f, 2.71f}, 0.0f, kWoodDark, MAT_DIFFUSE);
    // Support piles descending into the lake.
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            b.cylinder({px + sx * 2.45f, kWaterY - 0.6f, pz + sz * 2.2f}, 0.19f, 0.16f, 2.1f, 6, kWoodDark, MAT_DIFFUSE, false);
        }
    }
    // Four lacquered columns and roof beams.
    const float colH = 3.35f;
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            const float cx = px + sx * 2.42f, cz = pz + sz * 2.15f;
            b.cylinder({cx, yTop, cz}, 0.19f, 0.16f, colH, 6, kRed, MAT_DIFFUSE, false);
            b.cylinder({cx, yTop, cz}, 0.30f, 0.26f, 0.22f, 6, kStone, MAT_DIFFUSE, true);
            b.cylinder({cx, yTop + colH - 0.16f, cz}, 0.20f, 0.22f, 0.18f, 6, kGold, MAT_DIFFUSE, true);
            colliders.push_back({cx, cz, 0.32f});
        }
    }
    const float beamY = yTop + colH - 0.15f;
    b.box({px, beamY, pz - 2.15f}, {2.62f, 0.14f, 0.12f}, 0.0f, kRedDark, MAT_DIFFUSE);
    b.box({px, beamY, pz + 2.15f}, {2.62f, 0.14f, 0.12f}, 0.0f, kRedDark, MAT_DIFFUSE);
    b.box({px - 2.42f, beamY, pz}, {0.12f, 0.14f, 2.35f}, 0.0f, kRedDark, MAT_DIFFUSE);
    b.box({px + 2.42f, beamY, pz}, {0.12f, 0.14f, 2.35f}, 0.0f, kRedDark, MAT_DIFFUSE);
    // Double-eave roof.
    b.pagodaRoof(px, pz, yTop + colH + 0.04f, 3.95f, 0.62f, 2.35f, kRoofTeal, kGold);
    b.pagodaRoof(px, pz, yTop + colH + 0.68f, 2.55f, 0.95f, 0.03f, kRoofDark, kGold);
    b.cylinder({px, yTop + colH + 1.60f, pz}, 0.085f, 0.04f, 0.55f, 6, kGold, MAT_DIFFUSE, true);
    b.octahedron({px, yTop + colH + 2.25f, pz}, 0.10f, 0.15f, 0.10f, kGoldBright, MAT_EMISSIVE);
    // Lanterns hanging from the lower eave corners.
    const float eaveY = yTop + colH + 0.02f;
    addHangingLantern(b, px - 3.15f, eaveY - 0.08f, pz - 2.75f, 0.19f, 0.38f, 0.28f);
    addHangingLantern(b, px + 3.15f, eaveY - 0.08f, pz - 2.75f, 0.19f, 0.38f, 0.28f);
    addHangingLantern(b, px - 3.15f, eaveY - 0.08f, pz + 2.75f, 0.19f, 0.38f, 0.28f);
    addHangingLantern(b, px + 3.15f, eaveY - 0.08f, pz + 2.75f, 0.19f, 0.38f, 0.28f);
    // Pavilion rails on three sides (east side stays open as the entrance).
    for (int side = -1; side <= 1; side += 2) {
        const float rz = pz + side * 2.50f;
        b.box({px, yTop + 0.50f, rz}, {2.40f, 0.055f, 0.055f}, 0.0f, kRed, MAT_DIFFUSE);
        for (int i = 0; i <= 4; ++i) {
            const float qx = px - 2.30f + i * 1.15f;
            b.box({qx, yTop + 0.26f, rz}, {0.055f, 0.28f, 0.055f}, 0.0f, kRed, MAT_DIFFUSE);
            b.box({qx, yTop + 0.57f, rz}, {0.08f, 0.05f, 0.08f}, 0.0f, kGold, MAT_DIFFUSE);
        }
    }
    b.box({px - 2.50f, yTop + 0.50f, pz}, {0.055f, 0.055f, 2.40f}, 0.0f, kRed, MAT_DIFFUSE);
}

void buildSkiff(Builder& b, std::vector<CircleCollider>& colliders) {
    const float x = 4.6f, z = 58.0f;
    const float y = terrainHeight(x, z);
    const Color hull = rgb(0xd6d0c2);
    const Color hullShade = rgb(0xa8a399);
    const Color stripe = rgb(0xb23a32);
    const Color metal = rgb(0x7e8792);
    const Color solar = rgb(0x274a70);
    const Vec3 a{3.1f, y + 0.82f, 57.3f};
    const Vec3 c{6.0f, y + 1.16f, 58.4f};
    // Main capsule hull + nose + engine ring.
    b.cylinderBetween(a, c, 1.15f, 1.02f, 8, hull, MAT_DIFFUSE, true, false);
    b.cylinderBetween(c, {7.0f, y + 0.98f, 58.76f}, 1.00f, 0.24f, 8, hullShade, MAT_DIFFUSE, false, true);
    b.cylinderBetween(a - Vec3{1.15f, 0.16f, 0.40f}, a, 0.86f, 1.15f, 8, hullShade, MAT_DIFFUSE, true, false);
    b.cylinderBetween({4.15f, y + 0.76f, 57.75f}, {4.92f, y + 0.94f, 58.05f}, 1.17f, 1.12f, 8, stripe, MAT_DIFFUSE, false, false);
    b.cylinderBetween(a - Vec3{1.12f, 0.15f, 0.39f}, a - Vec3{0.98f, 0.13f, 0.34f}, 0.72f, 0.82f, 8, rgb(0x3a3f4b), MAT_DIFFUSE, true, false);
    // Cockpit window: glowing pale teal pane on the south-facing hull side.
    b.box({5.3f, y + 1.55f, 59.02f}, {0.50f, 0.27f, 0.05f}, 0.32f, kWoodDark, MAT_DIFFUSE);
    b.box({5.3f, y + 1.55f, 59.07f}, {0.42f, 0.20f, 0.035f}, 0.32f, rgb(0x8fd8cf), MAT_EMISSIVE);
    // Hatch.
    b.box({4.25f, y + 1.10f, 59.15f}, {0.44f, 0.50f, 0.05f}, 0.28f, rgb(0x63382f), MAT_DIFFUSE);
    b.box({4.25f, y + 1.10f, 59.20f}, {0.30f, 0.36f, 0.03f}, 0.28f, rgb(0x182831), MAT_EMISSIVE);
    // Broken solar wing.
    const Vec3 w1{5.35f, y + 1.95f, 59.2f}, w2{6.65f, y + 2.05f, 59.55f};
    const Vec3 w3{7.25f, y + 2.95f, 60.25f}, w4{5.75f, y + 2.85f, 59.95f};
    b.quad(w1, w2, w3, w4, solar, MAT_DIFFUSE, Vec3{0.0f, 0.6f, 1.0f});
    b.box({6.2f, y + 2.52f, 59.78f}, {0.05f, 0.72f, 0.05f}, 0.55f, metal, MAT_DIFFUSE);
    // Lander legs.
    b.cylinderBetween({4.0f, y + 0.55f, 58.8f}, {3.5f, y + 0.05f, 59.5f}, 0.085f, 0.07f, 6, metal, MAT_DIFFUSE, false, false);
    b.box({3.5f, y + 0.06f, 59.5f}, {0.24f, 0.06f, 0.24f}, 0.2f, kStoneDark, MAT_DIFFUSE);
    b.cylinderBetween({5.5f, y + 0.55f, 57.1f}, {5.9f, y + 0.05f, 56.4f}, 0.085f, 0.07f, 6, metal, MAT_DIFFUSE, false, false);
    b.box({5.9f, y + 0.06f, 56.4f}, {0.24f, 0.06f, 0.24f}, 0.2f, kStoneDark, MAT_DIFFUSE);
    // Antenna mast + beacon jewel.
    b.cylinderBetween({5.95f, y + 1.7f, 58.05f}, {6.55f, y + 4.35f, 57.5f}, 0.038f, 0.024f, 5, metal, MAT_DIFFUSE, false, true);
    b.octahedron({6.55f, y + 4.42f, 57.5f}, 0.10f, 0.14f, 0.10f, rgb(0xff6b5a), MAT_EMISSIVE);
    b.octahedron({5.75f, y + 2.45f, 58.4f}, 0.34f, 0.10f, 0.34f, hullShade, MAT_DIFFUSE);
    // Cargo crates.
    b.box({2.6f, y + 0.30f, 59.1f}, {0.42f, 0.30f, 0.34f}, 0.35f, rgb(0x7a5c3e), MAT_DIFFUSE);
    b.box({2.6f, y + 0.60f, 59.1f}, {0.45f, 0.035f, 0.37f}, 0.35f, kGold, MAT_DIFFUSE);
    b.box({2.1f, y + 0.22f, 58.35f}, {0.30f, 0.22f, 0.26f}, -0.2f, rgb(0x5d6a55), MAT_DIFFUSE);
    colliders.push_back({4.95f, 58.0f, 2.35f});
}

void buildDreamCourt(Builder& b, std::vector<CircleCollider>& colliders) {
    const float cx = 52.0f, cz = 18.0f;
    const float y = terrainHeight(cx, cz);
    const Color tileA = rgb(0xd9cbb2);
    const Color tileB = rgb(0x35465a);
    const float tile = 1.55f;
    for (int ix = -4; ix < 4; ++ix) {
        for (int iz = -4; iz < 4; ++iz) {
            const float x0 = cx + ix * tile, x1 = x0 + tile;
            const float z0 = cz + iz * tile, z1 = z0 + tile;
            const bool alt = ((ix + iz) & 1) == 0;
            flatQuad(b, x0 + 0.015f, z0 + 0.015f, x1 - 0.015f, z1 - 0.015f, y + 0.05f, alt ? tileA : tileB);
        }
    }
    // Four ivory columns, intentionally broken at different heights: a liminal, half-remembered hall.
    const float colH[4] = {3.9f, 2.1f, 3.4f, 1.2f};
    const float off = 4.6f;
    int ci = 0;
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            const float px = cx + sx * off, pz = cz + sz * off;
            b.cylinder({px, y - 0.2f, pz}, 0.44f, 0.39f, 0.35f, 8, kStone, MAT_DIFFUSE, true);
            b.cylinder({px, y + 0.15f, pz}, 0.31f, 0.28f, colH[ci], 8, rgb(0xd8cfbd), MAT_DIFFUSE, true);
            b.cylinder({px, y + colH[ci] + 0.15f, pz}, 0.34f, 0.34f, 0.13f, 8, kGold, MAT_DIFFUSE, true);
            if (ci == 0) b.pagodaRoof(px, pz, y + colH[ci] + 0.30f, 0.62f, 0.26f, 0.05f, kRoofTeal, kGold);
            colliders.push_back({px, pz, 0.55f});
            ++ci;
        }
    }
    // A freestanding red doorframe with a pale luminous veil where a door should be.
    const float dz = cz - 0.6f;
    for (int s = -1; s <= 1; s += 2) {
        const float px = cx + s * 0.95f;
        b.box({px, y + 1.45f, dz}, {0.14f, 1.45f, 0.14f}, 0.0f, kRed, MAT_DIFFUSE);
        b.box({px, y + 0.15f, dz}, {0.25f, 0.15f, 0.25f}, 0.0f, kStone, MAT_DIFFUSE);
        colliders.push_back({px, dz, 0.30f});
    }
    b.box({cx, y + 3.02f, dz}, {1.42f, 0.17f, 0.20f}, 0.0f, kRedDark, MAT_DIFFUSE);
    b.box({cx, y + 3.26f, dz}, {1.62f, 0.10f, 0.26f}, 0.0f, kGold, MAT_DIFFUSE);
    b.gateRoof({cx, y + 3.36f, dz}, 1.85f, 1.05f, 0.62f, 0.52f, kRoofTeal, kGold);
    const Vec3 q0{cx - 0.76f, y + 0.24f, dz}, q1{cx + 0.76f, y + 0.24f, dz};
    const Vec3 q2{cx + 0.76f, y + 2.84f, dz}, q3{cx - 0.76f, y + 2.84f, dz};
    b.quad(q0, q1, q2, q3, rgb(0x83d5cb), MAT_EMISSIVE, Vec3{0.0f, 0.0f, 1.0f});
    // Inner white border on the veil.
    b.box({cx - 0.76f, y + 1.54f, dz + 0.01f}, {0.035f, 1.30f, 0.025f}, 0.0f, rgb(0xcff5ea), MAT_EMISSIVE);
    b.box({cx + 0.76f, y + 1.54f, dz + 0.01f}, {0.035f, 1.30f, 0.025f}, 0.0f, rgb(0xcff5ea), MAT_EMISSIVE);
}

void buildLanternString(Builder& b, float z, std::vector<CircleCollider>& colliders) {
    const float xl = -4.9f, xr = 4.9f;
    const float yl = terrainHeight(xl, z), yr = terrainHeight(xr, z);
    const float top = (yl + yr) * 0.5f + 4.25f;
    for (int s = -1; s <= 1; s += 2) {
        const float x = s * 4.9f, g = terrainHeight(x, z);
        b.box({x, (g + top) * 0.5f, z}, {0.13f, (top - g) * 0.5f, 0.13f}, 0.0f, kRedDark, MAT_DIFFUSE);
        b.box({x, g + 0.18f, z}, {0.26f, 0.18f, 0.26f}, 0.0f, kStone, MAT_DIFFUSE);
        b.box({x, top + 0.05f, z}, {0.21f, 0.08f, 0.21f}, 0.0f, kGold, MAT_DIFFUSE);
        b.octahedron({x, top + 0.28f, z}, 0.11f, 0.16f, 0.11f, kGoldBright, MAT_EMISSIVE);
        colliders.push_back({x, z, 0.30f});
    }
    // Sagging rope approximated by three straight segments.
    auto wireY = [&](float x) {
        const float t = x / 4.9f;
        return top - 0.08f - 0.34f * (1.0f - t * t);
    };
    for (int seg = 0; seg < 6; ++seg) {
        const float x0 = -4.9f + seg * (9.8f / 6.0f);
        const float x1 = x0 + 9.8f / 6.0f;
        const float y0 = wireY(x0), y1 = wireY(x1);
        const Vec3 a{x0, y0, z}, c{x1, y1, z};
        const Vec3 mid = (a + c) * 0.5f;
        const float len = length(c - a) * 0.5f;
        const float pitch = std::atan2(y1 - y0, x1 - x0);
        (void)pitch;
        b.cylinderBetween(a, c, 0.022f, 0.022f, 4, kWoodDark, MAT_DIFFUSE, false, false);
        (void)mid; (void)len;
    }
    for (float lx : {-2.2f, 0.0f, 2.2f}) {
        addHangingLantern(b, lx, wireY(lx), z, 0.23f, 0.44f, 0.26f);
    }
}

}  // namespace

void buildLandmarks(Builder& b, std::vector<CircleCollider>& colliders) {
    buildCourtyard(b);
    buildPaifang(b, colliders);
    buildMoonGate(b, colliders);
    buildPagoda(b, colliders);
    buildMirrorPavilion(b, colliders);
    buildSkiff(b, colliders);
    buildDreamCourt(b, colliders);
    for (int i = 0; i < kBeaconCount; ++i) addBeaconBase(b, i, colliders);
    buildLanternString(b, 44.0f, colliders);
    buildLanternString(b, 32.0f, colliders);
    buildLanternString(b, 11.0f, colliders);
}

}  // namespace guchen
