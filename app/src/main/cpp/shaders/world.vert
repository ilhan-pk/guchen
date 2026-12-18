#version 450
// GUCHEN - world vertex shader. Materials come from the fourth vertex attribute:
// 0 diffuse, 1 emissive, 2 water, 3 lantern flame, 4 shade, 5 foliage.

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec4 inNormal;  // R8G8B8A8_SNORM
layout(location = 2) in vec4 inColor;   // R8G8B8A8_UNORM
layout(location = 3) in float inMat;    // R8_UNORM

layout(set = 0, binding = 0, std140) uniform SceneUbo {
    mat4 uViewProj;
    vec4 uCameraPos;      // xyz = world position, w = game time
    vec4 uCameraRight;    // xyz = right, w = aspect
    vec4 uCameraUp;       // xyz = up, w = framebuffer height
    vec4 uCameraForward;  // xyz = forward, w = quality
    vec4 uSunDir;         // xyz = direction toward sun, w = sun height (-1..1)
    vec4 uSunColor;       // rgb, w = intensity
    vec4 uFogColor;       // rgb, w = fog density
    vec4 uAmbient;        // rgb, w = night factor
    vec4 uLightPos[6];    // xyz, w = radius
    vec4 uLightColor[6];  // rgb, w = intensity
};

layout(location = 0) out vec3 vWorldPos;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec3 vColor;
layout(location = 3) flat out int vMat;

void main() {
    vec3 pos = inPos;
    int mat = int(floor(inMat * 255.0 + 0.5));
    float t = uCameraPos.w;

    // Dreamcore water: low-poly swells.
    if (mat == 2) {
        pos.y += 0.055 * sin(pos.x * 0.75 + t * 1.25) + 0.045 * cos(pos.z * 0.62 + t * 0.95);
    }

    // Bamboo / foliage sways in a planet-wide wind. Sway amplitude grows with height,
    // using the vertex's own base-relative Y only loosely (colors encode no height), so
    // we keep it subtle and position-driven instead.
    if (mat == 5) {
        pos.x += sin(t * 1.35 + pos.z * 0.23 + pos.x * 0.11) * 0.16;
        pos.z += cos(t * 1.10 + pos.x * 0.21) * 0.12;
    }

    // Floating pickups, shade motes and marker diamonds use emissive material 1;
    // their bobbing is integrated on the CPU so they animate coherently as objects.

    vWorldPos = pos;
    vNormal = normalize(inNormal.xyz);
    vColor = inColor.rgb;
    vMat = mat;
    gl_Position = uViewProj * vec4(pos, 1.0);
}
