#version 450
// GUCHEN - world fragment shader: sun + hemispheric ambient + six local lantern lights,
// height-friendly fog, animated water, emissive lantern fire, and a 4x4 Bayer dither
// that quantizes the low-resolution frame into dreamy pixel-art banding.

layout(set = 0, binding = 0, std140) uniform SceneUbo {
    mat4 uViewProj;
    vec4 uCameraPos;
    vec4 uCameraRight;
    vec4 uCameraUp;
    vec4 uCameraForward;
    vec4 uSunDir;
    vec4 uSunColor;
    vec4 uFogColor;
    vec4 uAmbient;
    vec4 uLightPos[6];
    vec4 uLightColor[6];
};

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec3 vColor;
layout(location = 3) flat in int vMat;

layout(location = 0) out vec4 outColor;

float bayer4(vec2 p) {
    ivec2 c = ivec2(mod(p, 4.0));
    // 4x4 Bayer matrix, normalized to 0..15/16.
    const float m[16] = float[16](
         0.0,  8.0,  2.0, 10.0,
        12.0,  4.0, 14.0,  6.0,
         3.0, 11.0,  1.0,  9.0,
        15.0,  7.0, 13.0,  5.0
    );
    return (m[c.y * 4 + c.x] + 0.5) / 16.0;
}

void main() {
    vec3 wx = vWorldPos;
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCameraPos.xyz - wx);
    float t = uCameraPos.w;
    float sunHeight = uSunDir.w;
    float day = smoothstep(-0.10, 0.22, sunHeight);

    vec3 L = normalize(uSunDir.xyz + vec3(0.0, 0.0001, 0.0));
    vec3 albedo = vColor;
    vec3 sun = uSunColor.rgb * uSunColor.w;
    vec3 ambient = uAmbient.rgb * (0.62 + 0.38 * N.y);
    float ndl = max(dot(N, L), 0.0);

    vec3 col;

    if (vMat == 1) {
        // Pure emissive geometry (pickups, stars, glowing sigils).
        col = albedo * 1.85;
    } else if (vMat == 3) {
        // Paper lanterns: a warm breathing flame.
        float flicker = 0.82 + 0.18 * sin(t * 5.0 + wx.x * 1.7 + wx.z * 2.3)
                             + 0.08 * sin(t * 11.3 + wx.y * 3.1);
        col = albedo * (1.55 * flicker);
    } else if (vMat == 2) {
        // Still, glassy water. Cheap animated normals + sky reflection + sun glint.
        vec3 wn = normalize(vec3(
            0.10 * sin(wx.x * 0.85 + t * 1.2) + 0.055 * sin(wx.z * 1.4 + t * 0.6),
            1.0,
            0.10 * cos(wx.z * 0.95 + t * 1.05) + 0.055 * cos(wx.x * 1.2 - t * 0.7)
        ));
        float fres = pow(1.0 - max(dot(wn, V), 0.0), 3.0);
        vec3 refl = mix(uFogColor.rgb, uAmbient.rgb * 1.55 + uSunColor.rgb * 0.20, 0.52);
        vec3 deep = albedo * (0.30 + 0.55 * day);
        col = mix(deep, refl, clamp(0.22 + 0.72 * fres, 0.0, 1.0));
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(wn, H), 0.0), 110.0);
        col += uSunColor.rgb * spec * (0.9 * day + 0.25);
        // Faint glowing ripple lines make the lake read as a dream mirror.
        float ripple = smoothstep(0.86, 0.98, 0.5 + 0.5 * sin(wx.x * 0.9 + sin(wx.z * 0.6 + t * 0.5) * 2.0));
        col += vec3(0.30, 0.55, 0.55) * ripple * 0.10 * (0.4 + 0.6 * day);
    } else if (vMat == 4) {
        // Hollow shades: near-black bodies with a sickly magenta rim.
        float rim = pow(1.0 - clamp(abs(dot(N, V)), 0.0, 1.0), 2.0);
        float pulse = 0.72 + 0.28 * sin(t * 3.4 + wx.x * 0.8 + wx.z * 0.6);
        col = albedo * 0.30 * (ambient + sun * 0.35) + vec3(0.95, 0.22, 0.62) * rim * 0.95 * pulse;
    } else if (vMat == 5) {
        // Foliage: wrapped diffuse + a touch of backlit jade.
        float wrap = max((dot(N, L) + 0.45) / 1.45, 0.0);
        col = albedo * (ambient + sun * wrap * 0.9);
        col += vec3(0.10, 0.28, 0.18) * ambient * 0.5;
    } else {
        // Stone, timber, lacquer and moss.
        float wrap = clamp((dot(N, L) + 0.15) / 1.15, 0.0, 1.0);
        col = albedo * (ambient + sun * wrap);
        // Soft stylized rim from the sky keeps silhouettes readable at night.
        float skyRim = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 3.0);
        col += albedo * uAmbient.rgb * skyRim * 0.35;
    }

    // Six point lights: player lantern, lit starlanterns and a few landmark fires.
    if (vMat != 1 && vMat != 3) {
        for (int i = 0; i < 6; ++i) {
            float intensity = uLightColor[i].w;
            if (intensity <= 0.001) continue;
            vec3 toLight = uLightPos[i].xyz - wx;
            float dist = length(toLight);
            float radius = max(uLightPos[i].w, 0.001);
            if (dist >= radius) continue;
            vec3 ld = toLight / max(dist, 0.001);
            float att = 1.0 - dist / radius;
            att = att * att / (1.0 + 0.16 * dist * dist);
            float diff = max((dot(N, ld) + 0.2) / 1.2, 0.0);
            vec3 lc = uLightColor[i].rgb * intensity;
            col += albedo * lc * att * (0.28 + 0.72 * diff);
            if (vMat == 2) {
                vec3 Hl = normalize(ld + V);
                col += lc * pow(max(dot(N, Hl), 0.0), 48.0) * att * 0.35;
            }
        }
    }

    // Exponential-squared distance fog. Fades the far rim into the sky palette.
    float dist = length(uCameraPos.xyz - wx);
    float density = uFogColor.w;
    float fogAmt = 1.0 - exp(-dist * dist * density * density * 1.25);
    // A gentle low-lying dream mist, stronger at dawn and dusk.
    float mist = (1.0 - exp(-dist * 0.035)) * 0.16 * (0.35 + 0.65 * day);
    fogAmt = clamp(fogAmt + mist * (1.0 - fogAmt), 0.0, 0.94);
    col = mix(col, uFogColor.rgb, fogAmt);

    if (vMat == 4) {
        // Keep shades readable through fog.
        col = mix(col, vec3(0.10, 0.02, 0.11) + vec3(0.5, 0.12, 0.35) * 0.25, fogAmt * 0.35);
    }

    // Ordered dithering + 5-bit channel quantization. This is the pixel-dream finish.
    float b = bayer4(gl_FragCoord.xy);
    col = clamp(col, 0.0, 1.0);
    vec3 q = floor(clamp(col * 31.0 + (b - 0.5), 0.0, 31.0)) / 31.0;
    outColor = vec4(q, 1.0);
}
