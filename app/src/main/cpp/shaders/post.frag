#version 450
// GUCHEN - nearest-neighbour upscale of the tiny pixel frame + CRT-soft scanlines,
// vignette and a breath of teal/pink dream grading. UI is drawn afterwards, crisp.

layout(set = 0, binding = 1) uniform sampler2D uScene;

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

void main() {
    vec3 c = texture(uScene, vUv).rgb;
    vec2 uv = vUv * 2.0 - 1.0;

    // Vignette keeps the eye in the dream.
    float r = length(uv * vec2(0.92, 1.0));
    float vig = smoothstep(1.55, 0.42, r);
    c *= 0.74 + 0.26 * vig;

    // Fine alternating scanlines at device resolution (very gentle).
    float scan = 0.975 + 0.025 * sin(gl_FragCoord.y * 3.14159265);
    c *= scan;

    // Faint dream grade: lift shadows toward deep teal, warm highlights toward peach.
    float luma = dot(c, vec3(0.299, 0.587, 0.114));
    c += vec3(-0.010, 0.012, 0.024) * (1.0 - luma);
    c += vec3(0.018, 0.006, -0.008) * smoothstep(0.55, 1.0, luma);

    outColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
