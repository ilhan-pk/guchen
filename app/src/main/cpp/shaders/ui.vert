#version 450
// GUCHEN - immediate-mode HUD vertex shader. Positions arrive already in NDC.
layout(location = 0) in vec2 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec4 inColor;

layout(location = 0) out vec2 vUv;
layout(location = 1) out vec4 vColor;

void main() {
    vUv = inUv;
    vColor = inColor;
    gl_Position = vec4(inPos, 0.0, 1.0);
}
