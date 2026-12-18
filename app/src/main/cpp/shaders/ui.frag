#version 450
// GUCHEN - HUD atlas: white glyphs tinted by vertex colour.
layout(set = 0, binding = 2) uniform sampler2D uAtlas;

layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;
layout(location = 0) out vec4 outColor;

void main() {
    float mask = texture(uAtlas, vUv).a;
    if (mask < 0.25) discard;
    outColor = vec4(vColor.rgb, vColor.a);
}
