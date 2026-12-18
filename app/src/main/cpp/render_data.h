// GUCHEN - frame description handed from the game simulation to the Vulkan renderer.
#pragma once

#include "math3d.h"
#include "world.h"

#include <vector>

namespace guchen {

constexpr int kQualityAuto = 0;
constexpr int kQualityLow = 1;
constexpr int kQualityBalanced = 2;
constexpr int kQualityDream = 3;

constexpr int kMaxLights = 6;

struct FrameData {
    Mat4 viewProj;
    Vec3 cameraPos;
    Vec3 forward;
    Vec3 right;
    Vec3 up;
    float time = 0.0f;
    float aspect = 1.777f;

    Vec3 sunDir{0.0f, 1.0f, 0.0f};
    float sunHeight = 1.0f;
    Vec3 sunColor{1.0f, 1.0f, 1.0f};
    float sunIntensity = 1.0f;
    Vec3 fogColor{0.5f, 0.5f, 0.5f};
    float fogDensity = 0.0115f;
    Vec3 ambient{0.4f, 0.4f, 0.4f};
    float nightFactor = 0.0f;

    Vec3 lightPos[kMaxLights];
    float lightRadius[kMaxLights] = {0.0f};
    Vec3 lightColor[kMaxLights];
    float lightIntensity[kMaxLights] = {0.0f};

    float viewDistance = 96.0f;

    // Baked dynamic geometry (pickups, shades, beacon cores, fireflies, held lantern) for this frame.
    const std::vector<Vertex>* dynamicVertices = nullptr;
};

}  // namespace guchen
