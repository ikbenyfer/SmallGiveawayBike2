#version 330 core
#include "common.glsl"
// Voegt de SSR toe aan het HDR-beeld: vervangt (een deel van) de lucht-reflectie door wat de straal raakte.
// Wordt additief geblend: de uitvoer is (ssr - omgeving) x fresnel x betrouwbaarheid (mag negatief zijn).
in vec2 vUv;
uniform sampler2D uSsr;
uniform sampler2D uAlbedo;
uniform sampler2D uNormal;
uniform sampler2D uMat;
uniform sampler2D uDepth;
uniform mat4 uInvViewProj;
uniform vec3 uCamPos;
uniform float uFogDensity;
out vec4 oColor;

vec3 env_brdf(vec3 f0, float rough, float NoV) {
    const vec4 c0 = vec4(-1, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4(1, 0.0425, 1.04, -0.04);
    vec4 r = rough * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * NoV)) * r.x + r.y;
    vec2 ab = vec2(-1.04, 1.04) * a004 + r.zw;
    return f0 * ab.x + ab.y;
}

void main() {
    oColor = vec4(0.0);
    float depth = texture(uDepth, vUv).r;
    if (depth >= 1.0) return;
    vec4 s = texture(uSsr, vUv);
    if (s.a <= 0.001) return;
    vec3 P = world_from_depth(vUv, depth, uInvViewProj);
    vec3 V = normalize(uCamPos - P);
    vec3 N = oct_decode(texture(uNormal, vUv).rg);
    vec4 M = texture(uMat, vUv);
    vec3 A = texture(uAlbedo, vUv).rgb;
    float rough = clamp(M.r, 0.04, 1.0), metal = M.g;
    float NoV = max(dot(N, V), 1e-3);
    vec3 f0 = mix(vec3(0.04), A, metal);
    vec3 R = reflect(-V, N);
    // dezelfde omgeving als in light_sun.frag (die halen we er weer af)
    vec3 ground_refl = uGround * (0.35 + 0.4 * max(uSunDir.y, 0.0));
    vec3 env = mix(ground_refl, sky_color(R, false), smoothstep(-0.15, 0.15, R.y));
    vec3 irr = mix(uGround, mix(uSkyHorizon, uSkyZenith, 0.5), N.y * 0.5 + 0.5);
    env = mix(env, irr, rough);
    vec3 add = (s.rgb - env) * env_brdf(f0, rough, NoV) * s.a;
    add *= exp(-uFogDensity * length(uCamPos - P));
    oColor = vec4(add, 0.0);
}
