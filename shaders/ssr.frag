#version 330 core
#include "common.glsl"
// Screen-space reflections (halve resolutie): volg de gespiegelde kijkstraal door de dieptebuffer.
// Uitvoer: rgb = gereflecteerde kleur (uit het belichte HDR-beeld), a = betrouwbaarheid (0..1).
in vec2 vUv;
uniform sampler2D uDepth;
uniform sampler2D uNormal;
uniform sampler2D uMat;
uniform sampler2D uHdr;
uniform mat4 uProj;
uniform mat4 uInvProj;
uniform mat4 uView;
uniform int uSteps;
uniform float uMaxRough;
out vec4 oRefl;

vec3 view_pos(vec2 uv, float d) {
    vec4 p = uInvProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

vec2 project(vec3 v) {
    vec4 c = uProj * vec4(v, 1.0);
    return c.xy / c.w * 0.5 + 0.5;
}

void main() {
    oRefl = vec4(0.0);
    float d = textureLod(uDepth, vUv, 0.0).r;
    if (d >= 1.0) return;
    float rough = textureLod(uMat, vUv, 0.0).r;
    if (rough > uMaxRough) return;
    vec3 P = view_pos(vUv, d);
    vec3 N = normalize(mat3(uView) * oct_decode(textureLod(uNormal, vUv, 0.0).rg));
    vec3 Vd = normalize(P);
    vec3 R = reflect(Vd, N);
    if (R.z > 0.2) return;            // naar de camera toe: valt buiten beeld

    // stapgrootte groeit met de afstand; start met een kleine sprong (geen zelfraak)
    float dist_scale = clamp(-P.z * 0.04, 0.12, 2.5);
    float step_len = dist_scale;
    float jitter = ign(gl_FragCoord.xy);
    vec3 pos = P + N * 0.05 + R * step_len * (0.5 + jitter);
    vec2 hit_uv = vec2(-1.0);
    float thickness = 0.4 + dist_scale * 0.8;
    vec3 last = pos;
    for (int i = 0; i < 64; i++) {
        if (i >= uSteps) break;
        vec2 uv = project(pos);
        if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
        float sd = textureLod(uDepth, uv, 0.0).r;
        float sz = view_pos(uv, sd).z;
        float diff = sz - pos.z;   // > 0: het oppervlak ligt vóór de straal (de straal zit erachter)
        if (diff > 0.0 && diff < thickness && sd < 1.0) {
            // binair verfijnen tussen 'last' en 'pos'
            vec3 a = last, b = pos;
            for (int k = 0; k < 6; k++) {
                vec3 m = (a + b) * 0.5;
                vec2 muv = project(m);
                float mz = view_pos(muv, textureLod(uDepth, muv, 0.0).r).z;
                if (mz - m.z > 0.0) b = m; else a = m;
            }
            hit_uv = project(b);
            break;
        }
        last = pos;
        pos += R * step_len;
        step_len *= 1.08;
    }
    if (hit_uv.x < 0.0) return;
    // vervagen aan de schermranden en bij ruwe oppervlakken
    vec2 e = smoothstep(vec2(0.0), vec2(0.08), hit_uv) * smoothstep(vec2(0.0), vec2(0.08), 1.0 - hit_uv);
    float conf = e.x * e.y * (1.0 - smoothstep(uMaxRough * 0.5, uMaxRough, rough));
    conf *= smoothstep(0.2, -0.1, R.z);
    vec3 col = textureLod(uHdr, hit_uv, 0.0).rgb;
    col = min(col, vec3(40.0));        // geen vuurvliegjes van felle lampen
    oRefl = vec4(col, conf);
}
