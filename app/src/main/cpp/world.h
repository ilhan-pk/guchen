// GUCHEN - procedural planet: terrain field, landmarks, collision and baked chunk mesh.
#pragma once

#include "math3d.h"

#include <array>
#include <cstdint>
#include <vector>

namespace guchen {

constexpr float kWorldHalf = 104.0f;        // world spans [-104, 104] on X/Z
constexpr float kChunkSize = 52.0f;         // 4 x 4 chunks
constexpr int kChunksPerSide = 4;
constexpr int kChunkCount = kChunksPerSide * kChunksPerSide;
constexpr float kWaterY = -0.85f;           // Mirror Lake surface
constexpr float kDeckTopY = 0.35f;          // walkway + pavilion floor height
constexpr float kSpawnX = 0.0f;
constexpr float kSpawnZ = 55.0f;
constexpr float kPlayHalf = 94.0f;

enum Material : uint8_t {
    MAT_DIFFUSE = 0,
    MAT_EMISSIVE = 1,
    MAT_WATER = 2,
    MAT_LANTERN = 3,
    MAT_GHOST = 4,
    MAT_FOLIAGE = 5,
};

struct Vertex {
    float pos[3];
    int8_t normal[4];
    uint8_t color[4];
    uint8_t mat;
    uint8_t pad[3];
};
static_assert(sizeof(Vertex) == 24, "World vertex must stay tightly packed");

struct ChunkMesh {
    std::vector<Vertex> vertices;
    Vec3 center;
    float radius = 0.0f;
};

struct CircleCollider {
    float x = 0.0f;
    float z = 0.0f;
    float r = 0.0f;
};

struct BeaconDef {
    const char* name;
    const char* blurb;
    float x;
    float z;
    bool needsFour;
};

extern const BeaconDef kBeacons[5];
constexpr int kBeaconCount = 5;

// Analytic terrain functions shared by mesh generation, gameplay and collision.
float terrainHeight(float x, float z);
float walkHeight(float x, float z);
bool isWaterAt(float x, float z);
Vec3 terrainNormal(float x, float z);
float distanceToPaths(float x, float z);
Vec3 beaconCorePosition(int index);
Vec3 beaconMarkerPosition(int index);

struct World {
    std::array<ChunkMesh, kChunkCount> chunks;
    std::vector<CircleCollider> colliders;

    void build();
    bool collides(float x, float z, float radius) const;
    // Tries to slide a player capsule (XZ only). Returns true if blocked.
    bool resolveMove(float& x, float& z, float dx, float dz, float radius) const;
};

}  // namespace guchen
