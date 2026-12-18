// GUCHEN - per-frame animated geometry: beacon suns, floating markers, pickups,
// hollow shades, fireflies, kindling sparks and the keeper's held paper lantern.
#include "game.h"

#include "world_builder.h"

#include <cmath>
#include <vector>

namespace guchen {
namespace {


void dTri(std::vector<Vertex>& out, const Vec3& a, const Vec3& b, const Vec3& c, Color col, uint8_t mat, const Vec3& hint) {
    Vec3 raw = cross(b - a, c - a);
    if (length(raw) < 1e-9f) return;
    Vec3 n = normalize(raw);
    if (dot(n, hint) < 0.0f) n = -n;
    const Vertex va = Builder::makeVertex(a, n, col, mat);
    const Vertex vb = Builder::makeVertex(b, n, col, mat);
    const Vertex vc = Builder::makeVertex(c, n, col, mat);
    out.push_back(va); out.push_back(vb); out.push_back(vc);
}

void dQuad(std::vector<Vertex>& out, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, Color col, uint8_t mat, const Vec3& hint) {
    Vec3 raw = cross(b - a, c - a);
    if (length(raw) < 1e-9f) raw = cross(c - a, d - a);
    if (length(raw) < 1e-9f) return;
    Vec3 n = normalize(raw);
    if (dot(n, hint) < 0.0f) n = -n;
    const Vertex va = Builder::makeVertex(a, n, col, mat);
    const Vertex vb = Builder::makeVertex(b, n, col, mat);
    const Vertex vc = Builder::makeVertex(c, n, col, mat);
    const Vertex vd = Builder::makeVertex(d, n, col, mat);
    out.push_back(va); out.push_back(vb); out.push_back(vc);
    out.push_back(va); out.push_back(vc); out.push_back(vd);
}

void dCylinder(std::vector<Vertex>& out, const Vec3& a, const Vec3& b, float rA, float rB, int sides,
               Color col, uint8_t mat, bool capA, bool capB) {
    Vec3 axis = b - a;
    const float len = length(axis);
    if (len < 1e-6f) return;
    axis = axis / len;
    const Vec3 ref = (std::fabs(axis.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = normalize(cross(axis, ref));
    const Vec3 v = cross(axis, u);
    Vec3 ringA[16], ringB[16];
    for (int i = 0; i < sides; ++i) {
        const float ang = kTau * static_cast<float>(i) / static_cast<float>(sides);
        const Vec3 dir = u * std::cos(ang) + v * std::sin(ang);
        ringA[i] = a + dir * rA;
        ringB[i] = b + dir * rB;
    }
    for (int i = 0; i < sides; ++i) {
        const int j = (i + 1) % sides;
        const float am = kTau * (static_cast<float>(i) + 0.5f) / static_cast<float>(sides);
        const Vec3 radial = normalize(u * std::cos(am) + v * std::sin(am));
        dQuad(out, ringA[i], ringA[j], ringB[j], ringB[i], col, mat, radial);
    }
    if (capB && rB > 1e-4f) {
        for (int i = 0; i < sides; ++i) {
            dTri(out, b, ringB[i], ringB[(i + 1) % sides], shadeColor(col, 1.08f), mat, axis);
        }
    }
    if (capA && rA > 1e-4f) {
        for (int i = 0; i < sides; ++i) {
            dTri(out, a, ringA[i], ringA[(i + 1) % sides], shadeColor(col, 0.88f), mat, -axis);
        }
    }
}

void dDiamond(std::vector<Vertex>& out, const Vec3& c, float rx, float ry, float yaw, Color col, uint8_t mat) {
    const Vec3 top{c.x, c.y + ry, c.z};
    const Vec3 bot{c.x, c.y - ry, c.z};
    Vec3 ring[4];
    for (int k = 0; k < 4; ++k) {
        const float ang = yaw + static_cast<float>(k) * (kPi * 0.5f);
        ring[k] = {c.x + std::cos(ang) * rx, c.y, c.z + std::sin(ang) * rx};
    }
    for (int k = 0; k < 4; ++k) {
        const int j = (k + 1) % 4;
        const Vec3 hm = (top + ring[k] + ring[j]) / 3.0f - c;
        dTri(out, top, ring[k], ring[j], shadeColor(col, 1.04f), mat, hm);
        const Vec3 bm = (bot + ring[k] + ring[j]) / 3.0f - c;
        dTri(out, bot, ring[j], ring[k], shadeColor(col, 0.80f), mat, bm);
    }
}

void dBlob(std::vector<Vertex>& out, const Vec3& center, const Vec3& radii, Color col, uint8_t mat, int sectors, int rings) {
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
            const Vec3 hint = (a + b + c + d) * 0.25f - center;
            if (r > 0) dTri(out, a, b, c, col, mat, hint);
            if (r < rings - 1) dTri(out, a, c, d, col, mat, hint);
        }
    }
}

inline Color scaled(Color c, float k) { return {c.r * k, c.g * k, c.b * k, 1.0f}; }

}  // namespace

void Game::buildDynamicMesh(float time, float nightFactor) const {
    std::vector<Vertex>& v = dynamicVerts_;
    v.clear();
    const float t = time;

    // ---- Star-lantern cores, floating markers and kindling sparks -------------------------
    for (int i = 0; i < kBeaconCount; ++i) {
        const Vec3 c = beaconCorePosition(i);
        const bool lit = beaconsLit_[i];
        const float tm = t + static_cast<float>(i) * 1.31f;
        if (lit) {
            const float pulse = 1.0f + 0.10f * std::sin(tm * 4.7f);
            dDiamond(v, c, 0.25f * pulse, 0.38f * pulse, tm * 0.8f, rgb(0xffc266), MAT_EMISSIVE);
            dDiamond(v, c, 0.14f * pulse, 0.23f * pulse, -tm * 1.3f, rgb(0xfff0b6), MAT_EMISSIVE);

            const float age = sceneTime_ - beaconLitTime_[i];
            if (beaconLitTime_[i] > 0.0f && age >= 0.0f && age < 2.1f) {
                const float fade = clampf(1.0f - age / 2.1f, 0.0f, 1.0f);
                const float baseY = c.y - 1.84f;
                for (int j = 0; j < 12; ++j) {
                    const float ang = static_cast<float>(j) * (kTau / 12.0f) + static_cast<float>(i);
                    const float rr = 0.45f + age * (0.85f + 0.2f * static_cast<float>(j % 3));
                    const float yy = 0.35f + age * (1.75f + 0.25f * static_cast<float>(j % 4))
                                     + 0.10f * std::sin(static_cast<float>(j) * 2.7f + age * 9.0f);
                    const Vec3 sp{c.x + std::cos(ang) * rr, baseY + yy, c.z + std::sin(ang) * rr};
                    dDiamond(v, sp, 0.06f, 0.11f, ang + age * 2.0f, scaled(rgb(0xffd27a), 0.45f + 0.55f * fade), MAT_EMISSIVE);
                }
            }
        } else {
            const float pulse = 0.86f + 0.14f * std::sin(tm * 2.2f);
            dDiamond(v, c, 0.17f * pulse, 0.27f * pulse, tm * 0.5f, rgb(0x5c93a3), MAT_EMISSIVE);
            dDiamond(v, c, 0.085f * pulse, 0.16f * pulse, -tm * 0.9f, rgb(0x8fc4d2), MAT_EMISSIVE);
        }

        if (!lit) {
            const Vec3 m = beaconMarkerPosition(i) + Vec3{0.0f, 0.12f * std::sin(t * 1.6f + static_cast<float>(i)), 0.0f};
            const bool locked = kBeacons[i].needsFour && nonHearthLit() < 4;
            Color mc = rgb(0x9fe0cc);
            float mr = 0.16f, mh = 0.26f;
            if (locked) {
                mc = rgb(0x6f6a86);
                mr = 0.12f; mh = 0.20f;
            } else if (kBeacons[i].needsFour) {
                const float p = 0.5f + 0.5f * std::sin(t * 4.0f);
                mc = mixC(rgb(0xffc266), rgb(0xfff1b8), p);
                mr = 0.20f + 0.04f * p;
                mh = 0.30f + 0.07f * p;
            }
            const float yaw = t * 1.4f + static_cast<float>(i);
            dDiamond(v, m, mr, mh, yaw, mc, MAT_EMISSIVE);
            dDiamond(v, m, mr * 0.55f, mh * 1.25f, -yaw * 0.8f, mc, MAT_EMISSIVE);
        }
    }

    // ---- Pickups: grain, dew, spirit motes --------------------------------------------------
    for (const Pickup& p : pickups_) {
        if (!p.active) continue;
        const float dx = p.pos.x - camPos_.x, dz = p.pos.z - camPos_.z;
        if (dx * dx + dz * dz > 62.0f * 62.0f) continue;
        const float bob = 0.11f * std::sin(t * 2.1f + p.phase);
        const Vec3 c = p.pos + Vec3{0.0f, bob, 0.0f};
        const float yaw = t * 1.7f + p.phase;
        const float pulse = 0.94f + 0.06f * std::sin(t * 3.0f + p.phase);
        if (p.type == 0) {
            dDiamond(v, c, 0.15f * pulse, 0.25f * pulse, yaw, rgb(0xffc861), MAT_EMISSIVE);
            dDiamond(v, c, 0.065f, 0.29f * pulse, yaw + 0.6f, rgb(0xffe6a8), MAT_EMISSIVE);
        } else if (p.type == 1) {
            dDiamond(v, c, 0.18f * pulse, 0.22f * pulse, yaw, rgb(0x6fd4ff), MAT_EMISSIVE);
            dDiamond(v, c, 0.085f, 0.30f * pulse, yaw, rgb(0xc8f0ff), MAT_EMISSIVE);
        } else {
            dDiamond(v, c, 0.13f * pulse, 0.28f * pulse, yaw, rgb(0xe98cff), MAT_EMISSIVE);
            dDiamond(v, c, 0.20f * pulse, 0.10f * pulse, yaw + 0.4f, rgb(0xffd3ff), MAT_EMISSIVE);
        }
    }

    // ---- Hollow shades ----------------------------------------------------------------------
    if (shadesActive_) {
        const Color body{0.20f, 0.075f, 0.26f, 1.0f};
        const Color horn{0.12f, 0.045f, 0.17f, 1.0f};
        for (int i = 0; i < 8; ++i) {
            const Shade& s = shades_[i];
            const float dx = s.pos.x - camPos_.x, dz = s.pos.z - camPos_.z;
            if (dx * dx + dz * dz > 70.0f * 70.0f) continue;
            Vec3 toPlayer{player_.pos.x - s.pos.x, 0.0f, player_.pos.z - s.pos.z};
            toPlayer = normalize(toPlayer);
            const Vec3 right = normalize(cross(toPlayer, Vec3{0.0f, 1.0f, 0.0f}));
            const float sway = 0.07f * std::sin(t * 1.7f + s.phase);
            const Vec3 center = s.pos + right * sway;
            // Trailing tattered cloak.
            dCylinder(v, center - Vec3{0.0f, 1.30f, 0.0f} + right * 0.16f, center + Vec3{0.0f, 0.18f, 0.0f},
                      0.05f, 0.46f, 6, body, MAT_GHOST, false, false);
            // Hooded head / torso.
            dBlob(v, center + Vec3{0.0f, 0.42f, 0.0f}, Vec3{0.42f, 0.54f, 0.42f}, body, MAT_GHOST, 6, 4);
            // Horns.
            for (int side = -1; side <= 1; side += 2) {
                const Vec3 base = center + Vec3{0.0f, 0.78f, 0.0f} + right * (static_cast<float>(side) * 0.22f);
                const Vec3 tip = base + Vec3{0.0f, 0.36f, 0.0f} + right * (static_cast<float>(side) * 0.12f) - toPlayer * 0.05f;
                dCylinder(v, base, tip, 0.078f, 0.008f, 5, horn, MAT_GHOST, false, false);
                // Wispy arms reaching for the keeper.
                const Vec3 sh = center + Vec3{0.0f, 0.26f, 0.0f} + right * (static_cast<float>(side) * 0.36f);
                const Vec3 hand = sh + right * (static_cast<float>(side) * 0.36f) - Vec3{0.0f, 0.44f, 0.0f} + toPlayer * 0.16f;
                dCylinder(v, sh, hand, 0.12f, 0.028f, 5, horn, MAT_GHOST, false, false);
                // Burning eyes under the hood.
                const Vec3 eye = center + Vec3{0.0f, 0.50f, 0.0f} + right * (static_cast<float>(side) * 0.145f) + toPlayer * 0.37f;
                dDiamond(v, eye, 0.060f, 0.080f, t * 0.4f, rgb(0xe8509a), MAT_EMISSIVE);
            }
        }
    }

    // ---- Drifting fireflies (dusk and night) --------------------------------------------------
    if (nightFactor > 0.18f) {
        static const float kFlyHomes[6][2] = {
            {0.0f, 4.0f}, {-38.0f, 40.0f}, {-38.0f, -18.0f},
            {40.0f, -42.0f}, {52.0f, 18.0f}, {0.0f, 52.0f},
        };
        for (int i = 0; i < 24; ++i) {
            const float* home = kFlyHomes[i % 6];
            const float ph = static_cast<float>(i) * 1.91f + 0.3f;
            const float a = t * (0.21f + 0.03f * static_cast<float>(i % 4)) + ph;
            const float fx = home[0] + std::cos(a) * (3.0f + 1.6f * static_cast<float>(i % 5)) + std::sin(ph * 2.3f) * 2.5f;
            const float fz = home[1] + std::sin(a * 1.31f) * (2.8f + 1.4f * static_cast<float>(i % 3)) + std::cos(ph * 1.7f) * 2.5f;
            const float dx = fx - camPos_.x, dz = fz - camPos_.z;
            if (dx * dx + dz * dz > 50.0f * 50.0f) continue;
            const float fy = std::max(walkHeight(fx, fz), kWaterY) + 1.0f + 0.65f * std::sin(t * 0.9f + ph * 3.1f) + 1.1f;
            const float glow = (0.55f + 0.45f * std::sin(t * 2.4f + ph)) * nightFactor;
            if (glow < 0.12f) continue;
            const Color fc = (i % 3 == 0) ? scaled(rgb(0xffd27a), glow) : scaled(rgb(0x8fe6c6), glow);
            dDiamond(v, Vec3{fx, fy, fz}, 0.05f, 0.075f, t + ph, fc, MAT_EMISSIVE);
        }
    }

    // ---- Held paper lantern (first-person) ------------------------------------------------------
    if (mode_ != ScreenMode::Title && mode_ != ScreenMode::Dead && mode_ != ScreenMode::Ending && player_.lanternOn) {
        const Vec3 axis = normalize(camUp_ * 0.55f + Vec3{0.0f, 1.0f, 0.0f} * 0.45f);
        const float bob = 0.012f * std::sin(player_.bobPhase * 2.0f + 0.7f) * player_.moveBlend;
        const Vec3 center = camPos_ + camFwd_ * 0.74f + camRight_ * 0.40f - camUp_ * 0.38f + axis * bob;
        const float hh = 0.125f, rr = 0.088f;
        const Vec3 b0 = center - axis * hh, b1 = center, b2 = center + axis * hh;
        dCylinder(v, b0, b1, rr * 0.72f, rr * 1.05f, 6, rgb(0xf56a4a), MAT_LANTERN, false, false);
        dCylinder(v, b1, b2, rr * 1.05f, rr * 0.72f, 6, rgb(0xf56a4a), MAT_LANTERN, false, false);
        const Color capCol = rgb(0xd2a851);
        dCylinder(v, b2, b2 + axis * 0.040f, rr * 0.62f, rr * 0.42f, 6, capCol, MAT_DIFFUSE, true, true);
        dCylinder(v, b0 - axis * 0.040f, b0, rr * 0.42f, rr * 0.62f, 6, capCol, MAT_DIFFUSE, true, true);
        dCylinder(v, b0 - axis * 0.175f, b0 - axis * 0.040f, 0.010f, 0.030f, 4, capCol, MAT_DIFFUSE, false, false);
        const Vec3 grip = camPos_ + camFwd_ * 0.82f + camRight_ * 0.57f - camUp_ * 0.53f;
        dCylinder(v, b2 + axis * 0.040f, grip, 0.011f, 0.014f, 5, rgb(0x3a2a24), MAT_DIFFUSE, false, false);
    }
}

}  // namespace guchen
