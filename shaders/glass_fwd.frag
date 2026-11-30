#version 330 core
#include "common.glsl"
// Autoglas (doorzichtig, na de belichting over het HDR-beeld geblend):
// fresnel-reflectie van de lucht + zonneglans, lichte tint, barsten bij schade, weg als de ruit kapot is.
in vec3 vWorld;
in vec3 vNormal;
in vec4 vTangent;
in vec2 vUv;
in vec2 vUv1;
flat in vec4 vAlbedoRough;
flat in vec4 vMat;      // x = schade 0..1
flat in vec4 vEmis;
flat in float vLayer;
uniform vec3 uCamPos;
uniform float uFogDensity;
out vec4 oColor;

void main() {
    float dmg = vMat.x;
    // ruiten breken per stuk: elke ruit (grof stuk van de UV) heeft een eigen drempel
    float pane = hash12(floor(vUv * 0.9) + vEmis.a);
    if (dmg > 0.55 + 0.4 * pane) discard;
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorld);
    if (dot(N, V) < 0.0) N = -N;
    float NoV = max(dot(N, V), 0.0);
    float F = 0.04 + 0.96 * pow(1.0 - NoV, 5.0);
    vec3 R = reflect(-V, N);
    vec3 env = mix(uGround * 0.5, sky_color(R, false), smoothstep(-0.1, 0.2, R.y));
    vec3 H = normalize(V + uSunDir);
    float spec = pow(max(dot(N, H), 0.0), 600.0) * 40.0 * step(0.0, dot(N, uSunDir));
    vec3 col = env * F + uSunColor * spec * F;
    float a = mix(0.28, 1.0, F);
    // barsten: spinnenweb rond een inslagpunt in de ruit
    if (dmg > 0.15) {
        vec2 c = fract(vUv * 0.9) - 0.5 + (vec2(hash12(floor(vUv * 0.9) + 1.7), hash12(floor(vUv * 0.9) + 3.1)) - 0.5) * 0.5;
        float r = length(c), ang = atan(c.y, c.x);
        float radial = smoothstep(0.03, 0.0, abs(fract(ang * 2.2 + hash12(floor(ang * 2.2 + 9.0) * vec2(1.3))) - 0.5) * r * 4.0);
        float ring = smoothstep(0.012, 0.0, abs(fract(r * 9.0) - 0.5) * 0.12);
        float crack = max(radial, ring * step(r, 0.4)) * smoothstep(0.15, 0.5, dmg) * step(r, 0.25 + dmg);
        col = mix(col, vec3(0.9), crack * 0.7);
        a = max(a, crack * 0.8);
    }
    col *= exp(-uFogDensity * length(uCamPos - vWorld));
    oColor = vec4(col + vec3(0.004, 0.005, 0.006) * (1.0 - F), a);
}
