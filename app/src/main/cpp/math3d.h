// GUCHEN - tiny dependency-free math library (column-major, Vulkan clip space).
#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>

namespace guchen {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTau = 6.28318530717958647692f;

struct Vec2 {
    float x = 0.0f, y = 0.0f;
};

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;

    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};

inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(const Vec3& v) {
    float l = length(v);
    return (l > 1e-7f) ? v / l : Vec3{0.0f, 1.0f, 0.0f};
}
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstepf(float edge0, float edge1, float x) {
    float t = clampf((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float fractf(float v) { return v - std::floor(v); }

// Column-major 4x4 matrix: m[col * 4 + row].
struct Mat4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    static Mat4 identity() { return Mat4{}; }
};

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 out;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            out.m[col * 4 + row] =
                a.m[0 * 4 + row] * b.m[col * 4 + 0] +
                a.m[1 * 4 + row] * b.m[col * 4 + 1] +
                a.m[2 * 4 + row] * b.m[col * 4 + 2] +
                a.m[3 * 4 + row] * b.m[col * 4 + 3];
        }
    }
    return out;
}

inline Vec3 transformPoint(const Mat4& m, const Vec3& p) {
    float x = m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12];
    float y = m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13];
    float z = m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14];
    float w = m.m[3] * p.x + m.m[7] * p.y + m.m[11] * p.z + m.m[15];
    if (std::fabs(w) > 1e-7f) { x /= w; y /= w; z /= w; }
    return {x, y, z};
}

// Right-handed look-at view matrix.
inline Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
    Vec3 f = normalize(center - eye);
    Vec3 s = normalize(cross(f, up));
    Vec3 u = cross(s, f);
    Mat4 v;
    v.m[0] = s.x;  v.m[4] = s.y;  v.m[8]  = s.z;  v.m[12] = -dot(s, eye);
    v.m[1] = u.x;  v.m[5] = u.y;  v.m[9]  = u.z;  v.m[13] = -dot(u, eye);
    v.m[2] = -f.x; v.m[6] = -f.y; v.m[10] = -f.z; v.m[14] = dot(f, eye);
    v.m[3] = 0.0f; v.m[7] = 0.0f; v.m[11] = 0.0f; v.m[15] = 1.0f;
    return v;
}

// Right-handed perspective for Vulkan: depth 0..1 and Y flipped (Vulkan NDC has Y down).
inline Mat4 perspectiveVulkan(float fovYRadians, float aspect, float nearZ, float farZ) {
    float f = 1.0f / std::tan(fovYRadians * 0.5f);
    Mat4 p;
    p.m[0] = f / aspect;
    p.m[1] = 0.0f;
    p.m[2] = 0.0f;
    p.m[3] = 0.0f;

    p.m[4] = 0.0f;
    p.m[5] = -f;
    p.m[6] = 0.0f;
    p.m[7] = 0.0f;

    p.m[8] = 0.0f;
    p.m[9] = 0.0f;
    p.m[10] = farZ / (nearZ - farZ);
    p.m[11] = -1.0f;

    p.m[12] = 0.0f;
    p.m[13] = 0.0f;
    p.m[14] = farZ * nearZ / (nearZ - farZ);
    p.m[15] = 0.0f;
    return p;
}

}  // namespace guchen
