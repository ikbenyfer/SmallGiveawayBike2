#version 330 core
#include "common.glsl"
// SSAO op halve resolutie. Uitvoer: r = AO, g = lineaire diepte (voor blur en upsample).
in vec2 vUv;
uniform sampler2D uDepth;
uniform sampler2D uNormal;
uniform mat4 uInvProj;
uniform mat4 uProj;
uniform mat4 uView;
uniform int uSamples;
uniform float uRadius;
uniform vec2 uHalfSize;
out vec2 oAo;

vec3 view_pos(vec2 uv) {
    float d = textureLod(uDepth, uv, 0.0).r;
    vec4 p = uInvProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

void main() {
    float d = textureLod(uDepth, vUv, 0.0).r;
    if (d >= 1.0) { oAo = vec2(1.0, 1e5); return; }
    vec3 P = view_pos(vUv);
    vec3 N = normalize(mat3(uView) * oct_decode(textureLod(uNormal, vUv, 0.0).rg));
    // basis rond de normaal, gedraaid per pixel (de blur haalt het patroon weg)
    float ang = ign(gl_FragCoord.xy) * 6.2831853;
    vec3 t0 = normalize(abs(N.y) < 0.99 ? cross(N, vec3(0, 1, 0)) : cross(N, vec3(1, 0, 0)));
    vec3 b0 = cross(N, t0);
    vec3 T = t0 * cos(ang) + b0 * sin(ang);
    vec3 B = cross(N, T);
    float occ = 0.0;
    float radius = uRadius;
    for (int i = 0; i < 16; i++) {
        if (i >= uSamples) break;
        float fi = (float(i) + 0.5) / float(uSamples);
        // gelijkmatig over de halve bol (gulden hoek), dichter bij het middelpunt
        float phi = float(i) * 2.399963;
        float ct = sqrt(1.0 - fi);
        float st = sqrt(fi);
        vec3 dir = T * (cos(phi) * st) + B * (sin(phi) * st) + N * ct;
        float scale = mix(0.15, 1.0, fi * fi);
        vec3 S = P + dir * radius * scale;
        vec4 c = uProj * vec4(S, 1.0);
        vec2 suv = c.xy / c.w * 0.5 + 0.5;
        if (any(lessThan(suv, vec2(0.0))) || any(greaterThan(suv, vec2(1.0)))) continue;
        float sz = view_pos(suv).z;
        // bereikcontrole: verre voorgronden geven geen schaduw (voorkomt halo's)
        float range = smoothstep(0.0, 1.0, radius / max(abs(P.z - sz), 1e-4));
        occ += (sz >= S.z + 0.03 ? 1.0 : 0.0) * range;
    }
    float ao = 1.0 - occ / float(uSamples);
    oAo = vec2(clamp(ao, 0.0, 1.0), -P.z);
}
