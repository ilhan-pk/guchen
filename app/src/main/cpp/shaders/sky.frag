#version 450
// GUCHEN - procedural alien sky: twin horizons, a ringed jade moon, pixel stars,
// a setting paper lantern sun and slow pastel clouds. No textures, no cubemap.

layout(set = 0, binding = 0, std140) uniform SceneUbo {
    mat4 uViewProj;
    vec4 uCameraPos;      // w = time
    vec4 uCameraRight;    // w = aspect
    vec4 uCameraUp;       // w = framebuffer height
    vec4 uCameraForward;
    vec4 uSunDir;         // xyz = toward sun, w = sun height
    vec4 uSunColor;
    vec4 uFogColor;
    vec4 uAmbient;
    vec4 uLightPos[6];
    vec4 uLightColor[6];
};

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 345.45));
    p += dot(p, p + 34.345);
    return fract(p.x * p.y);
}

float bayer4(vec2 p) {
    ivec2 c = ivec2(mod(p, 4.0));
    const float m[16] = float[16](
         0.0,  8.0,  2.0, 10.0,
        12.0,  4.0, 14.0,  6.0,
         3.0, 11.0,  1.0,  9.0,
        15.0,  7.0, 13.0,  5.0
    );
    return (m[c.y * 4 + c.x] + 0.5) / 16.0;
}

void main() {
    float t = uCameraPos.w;
    float aspect = uCameraRight.w;
    float sunY = uSunDir.w;

    // Pixel-art NDC: +Y points up.
    vec2 ndc = vec2(vUv.x * 2.0 - 1.0, 1.0 - vUv.y * 2.0);
    vec3 dir = normalize(uCameraForward.xyz + uCameraRight.xyz * ndc.x * aspect + uCameraUp.xyz * ndc.y);

    // --- Palette -------------------------------------------------------------
    float day = smoothstep(-0.16, 0.24, sunY);
    float dusk = exp(-pow((sunY - 0.015) / 0.17, 2.0));
    vec3 zenith = mix(vec3(0.022, 0.030, 0.115), vec3(0.115, 0.365, 0.500), day);
    zenith = mix(zenith, vec3(0.205, 0.155, 0.420), dusk * 0.72);
    vec3 horizon = mix(vec3(0.085, 0.115, 0.200), vec3(0.930, 0.745, 0.600), smoothstep(-0.15, 0.20, sunY));
    horizon = mix(horizon, vec3(0.960, 0.415, 0.430), dusk * 0.82);

    float hy = clamp(dir.y, 0.0, 1.0);
    vec3 col = mix(horizon, zenith, pow(hy, 0.52));
    if (dir.y < 0.0) {
        col = mix(horizon, uFogColor.rgb * 0.72, clamp(-dir.y * 5.0, 0.0, 1.0));
    }

    // --- Slow dream clouds ----------------------------------------------------
    if (dir.y > -0.02) {
        vec2 cuv = dir.xz / (max(dir.y, 0.0) + 0.28);
        float ct = t * 0.014;
        float n = sin(cuv.x * 1.22 + ct) * sin(cuv.y * 1.58 - ct * 0.6);
        n += 0.52 * sin(cuv.x * 2.9 + cuv.y * 2.1 + ct * 2.3);
        n += 0.25 * sin(cuv.x * 6.3 - cuv.y * 4.7 - ct * 1.4);
        float band = smoothstep(0.38, 0.95, n);
        band *= smoothstep(0.015, 0.24, dir.y);
        vec3 cloudCol = mix(vec3(0.20, 0.22, 0.36), vec3(0.985, 0.86, 0.88), smoothstep(-0.2, 0.2, sunY));
        cloudCol = mix(cloudCol, vec3(1.0, 0.56, 0.52), dusk * 0.6);
        col = mix(col, cloudCol, band * 0.33);
    }

    // --- Pixel stars ----------------------------------------------------------
    float night = 1.0 - smoothstep(-0.12, 0.12, sunY);
    if (dir.y > 0.015 && night > 0.01) {
        vec2 sph = vec2(atan(dir.z, dir.x) * 1.9, asin(clamp(dir.y, -1.0, 1.0)) * 2.6);
        vec2 suv = sph * 46.0;
        vec2 cell = floor(suv);
        vec2 f = fract(suv) - 0.5;
        float h = hash21(cell);
        float h2 = hash21(cell + 19.7);
        float star = step(0.972, h) * smoothstep(0.33, 0.06, length(f + (vec2(h2, h) - 0.5) * 0.35));
        float twinkle = 0.62 + 0.38 * sin(t * 2.8 + h2 * 42.0);
        vec3 starCol = mix(vec3(1.0, 0.88, 0.72), vec3(0.72, 0.88, 1.0), step(0.5, h2));
        col += starCol * star * twinkle * night * (0.55 + 0.45 * hy) * smoothstep(0.015, 0.12, dir.y);
    }

    // --- Ringed jade moon (fixed in the sky, huge and calm) -------------------
    const vec3 moonDir = normalize(vec3(-0.42, 0.40, -0.80));
    vec3 moonR = normalize(cross(vec3(0.0, 1.0, 0.0), moonDir));
    vec3 moonU = cross(moonDir, moonR);
    float facing = dot(dir, moonDir);
    if (facing > 0.35) {
        vec2 p = vec2(dot(dir, moonR), dot(dir, moonU)) / 0.185;
        float r = length(p);
        // Tilted ring ellipse. Aspect chosen so the ring hugs the disc.
        vec2 rp = vec2(p.x * 0.92 + p.y * 0.18, p.y * 2.55 - p.x * 0.16);
        float rr = length(rp);
        vec3 ringCol = mix(vec3(0.92, 0.60, 0.72), vec3(0.46, 0.80, 0.84), 0.5 + 0.5 * sin(rr * 34.0));
        float ringMask = smoothstep(1.22, 1.30, rr) * (1.0 - smoothstep(2.24, 2.32, rr));
        float ringGap = smoothstep(0.30, 0.45, abs(fract(rr * 3.2) - 0.5));
        ringMask *= 0.55 + 0.45 * ringGap;
        float ringVis = mix(0.22, 0.72, max(night, dusk * 0.7));
        col = mix(col, ringCol, ringMask * ringVis);

        if (r < 1.0) {
            float z = sqrt(max(1.0 - r * r, 0.0));
            vec3 mn = normalize(moonR * p.x + moonU * p.y + moonDir * z);
            // Light the moon from the true sun, with a generous dark-side fill so it reads.
            vec3 moonSun = normalize(uSunDir.xyz + vec3(0.0, 0.0001, 0.0));
            float lit = 0.42 + 0.58 * clamp(dot(mn, moonSun), -0.2, 1.0);
            // Stylized pixel craters: cellular blobs thresholded on the tangent plane.
            vec2 cp = p * 3.3;
            vec2 cc = floor(cp);
            vec2 cf = fract(cp) - 0.5;
            float cr = hash21(cc);
            float crater = step(0.64, cr) * smoothstep(0.29, 0.16, length(cf + (vec2(hash21(cc + 3.1), cr) - 0.5) * 0.35));
            vec3 moonCol = vec3(0.980, 0.895, 0.790) * lit;
            moonCol = mix(moonCol, moonCol * vec3(0.80, 0.73, 0.76), crater * 0.55);
            // Soft teal terminator wrap on one edge.
            float edge = smoothstep(1.0, 0.82, r);
            moonCol = mix(moonCol, moonCol * vec3(0.72, 0.86, 0.90), (1.0 - edge) * 0.5);
            col = mix(col, moonCol, 0.96);
        }
    }

    // --- Paper lantern sun ------------------------------------------------------
    vec3 sunDir = normalize(uSunDir.xyz + vec3(0.0, 0.0001, 0.0));
    float sd = dot(dir, sunDir);
    float sunDisc = smoothstep(0.99915, 0.99955, sd) * smoothstep(-0.02, 0.03, sunY);
    float sunHalo = pow(max(sd, 0.0), 96.0) * smoothstep(-0.08, 0.05, sunY);
    vec3 sunCol = mix(vec3(1.0, 0.42, 0.30), vec3(1.0, 0.92, 0.76), smoothstep(0.02, 0.35, sunY));
    col += sunCol * sunHalo * 0.36;
    col = mix(col, vec3(1.0, 0.96, 0.84), sunDisc * 0.95);

    // Hot pink horizon glow around the setting sun.
    vec2 horA = normalize(vec2(sunDir.x, sunDir.z) + vec2(0.0001));
    vec2 horB = normalize(dir.xz + vec2(0.0001));
    float az = pow(max(dot(horA, horB), 0.0), 4.0);
    col += vec3(0.95, 0.28, 0.32) * az * dusk * exp(-hy * 5.5) * 0.42;

    // Subtle vertical "heavenly pillar" of the planet's aurora at night.
    float auroraBand = exp(-pow((dir.x * 0.85 + dir.z * 0.35 - 0.28 + 0.10 * sin(t * 0.05 + dir.y * 5.0)) / 0.16, 2.0));
    float auroraMask = auroraBand * smoothstep(0.02, 0.25, dir.y) * night * 0.10;
    col += vec3(0.35, 0.85, 0.72) * auroraMask * (0.6 + 0.4 * sin(dir.y * 22.0 + t * 0.6));

    // Quantize like the world pass so sky and geometry share the same grain.
    float b = bayer4(gl_FragCoord.xy);
    col = clamp(col, 0.0, 1.0);
    vec3 q = floor(clamp(col * 31.0 + (b - 0.5), 0.0, 31.0)) / 31.0;
    outColor = vec4(q, 1.0);
}
