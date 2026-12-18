#version 450
// GUCHEN - fullscreen triangle for the procedural dream sky.
layout(location = 0) out vec2 vUv;

void main() {
    // Vertices: (-1,-1), (3,-1), (-1,3) in Vulkan NDC (Y down).
    vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    vUv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
