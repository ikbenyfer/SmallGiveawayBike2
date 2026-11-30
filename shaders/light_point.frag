#version 330 core
#include "common.glsl"
flat in vec4 vPosRadius;
flat in vec4 vColor;
uniform sampler2D uAlbedo;
uniform sampler2D uNormal;
uniform sampler2D uMat;
uniform sampler2D uDepth;
uniform mat4 uInvViewProj;
uniform vec3 uCamPos;
uniform vec2 uInvSize;
uniform float uFogDensity;
out vec4 oColor;

float D_ggx(float NoH, float a) { float a2 = a * a; float d = NoH * NoH * (a2 - 1.0) + 1.0; return a2 / (PI * d * d); }

void main() {
    vec2 uv = gl_FragCoord.xy * uInvSize;
    float depth = texture(uDepth, uv).r;
    if (depth >= 1.0) discard;
    vec3 P = world_from_depth(uv, depth, uInvViewProj);
    vec3 Lv = vPosRadius.xyz - P;
    float d2 = dot(Lv, Lv);
    float r = vPosRadius.w;
    if (d2 > r * r) discard;
    vec3 N = oct_decode(texture(uNormal, uv).rg);
    vec3 L = Lv * inversesqrt(d2);
    float NoL = dot(N, L);
    if (NoL <= 0.0) discard;
    vec4 A = texture(uAlbedo, uv);
    vec4 M = texture(uMat, uv);
    float rough = clamp(M.r, 0.04, 1.0), metal = M.g, a = rough * rough;
    vec3 V = normalize(uCamPos - P);
    vec3 H = normalize(L + V);
    float NoV = max(dot(N, V), 1e-3), NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
    vec3 f0 = mix(vec3(0.04), A.rgb, metal);
    vec3 F = f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0);
    float k = a * 0.5;
    float vis = 0.25 / ((NoV * (1.0 - k) + k) * (NoL * (1.0 - k) + k));
    vec3 spec = D_ggx(NoH, a) * vis * F;
    vec3 kd = (1.0 - F) * A.rgb * (1.0 - metal) / PI;
    // natuurlijke afname (1/d^2) met een zachte grens op de straal (UE4-venster)
    float win = clamp(1.0 - pow(d2 / (r * r), 2.0), 0.0, 1.0);
    float att = win * win / (d2 + 1.0);
    vec3 col = (kd + spec) * vColor.rgb * vColor.a * NoL * att;
    // zelfde mist als de zon-pass (afstand)
    col *= exp(-uFogDensity * length(uCamPos - P));
    oColor = vec4(col, 1.0);
}
