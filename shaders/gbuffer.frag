#version 330 core
#include "common.glsl"
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUv;
flat in vec4 vAlbedoRough;
flat in vec4 vMat;      // metal, emissive, pattern, ao
flat in vec4 vEmis;     // emissie-kleur, seed
in vec3 vObj;

uniform float uNight;

layout(location = 0) out vec4 oAlbedo;   // rgb albedo, a = materiaal-AO
layout(location = 1) out vec2 oNormal;   // octahedral
layout(location = 2) out vec4 oMat;      // rough, metal, spec, flags
layout(location = 3) out vec3 oEmis;

void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    vec3 albedo = vAlbedoRough.rgb;
    float rough = vAlbedoRough.a;
    float metal = vMat.x;
    float ao = vMat.w;
    // negatieve emissie = nachtlicht (lantaarns, neon): sterkte -waarde x 20, alleen als het donker is
    vec3 emis = vEmis.rgb * (vMat.y < 0.0 ? -vMat.y * 20.0 * uNight : vMat.y);
    int pat = int(vMat.z + 0.5);
    vec3 p = vWorld;

    if (pat == 1) {            // asfalt: korrel, vlekken, lichte reparatieplekken
        float g = fbm(p.xz * 3.0), big = fbm(p.xz * 0.15 + 7.0);
        albedo *= 0.75 + 0.35 * g;
        albedo *= mix(0.8, 1.15, smoothstep(0.35, 0.7, big));
        rough = clamp(rough - 0.25 * smoothstep(0.55, 0.75, big), 0.05, 1.0);
    } else if (pat == 3) {     // stoeptegels 0,6 m met voegen
        vec2 t = p.xz / 0.6;
        vec2 f = abs(fract(t) - 0.5);
        float joint = smoothstep(0.47, 0.49, max(f.x, f.y));
        float var = hash12(floor(t) + vEmis.a);
        albedo *= mix(0.85 + 0.25 * var, 0.45, joint) * (0.9 + 0.2 * vnoise(p.xz * 4.0));
        rough = mix(rough, 1.0, joint);
        ao *= mix(1.0, 0.6, joint);
    } else if (pat == 4) {     // beton
        albedo *= 0.8 + 0.3 * fbm(p.xz * 1.3 + p.y * 0.7);
    } else if (pat == 2) {     // gevel: verdiepingen van 3,2 m, ramen om de 2,6 m
        vec3 an = abs(n);
        if (an.y < 0.5) {
            float along = an.x > an.z ? p.z : p.x;
            vec2 c = vec2(along / 2.6, p.y / 3.2);
            vec2 cell = floor(c), f = fract(c);
            bool win = f.x > 0.2 && f.x < 0.8 && f.y > 0.25 && f.y < 0.85 && p.y > 3.0;
            float h = hash12(cell + vEmis.a * 13.7);
            albedo *= 0.82 + 0.3 * fbm(vec2(along, p.y) * 1.7);
            // lichte rand rond het raam (kozijn)
            float frame = (f.x > 0.17 && f.x < 0.83 && f.y > 0.22 && f.y < 0.88 && p.y > 3.0) && !win ? 1.0 : 0.0;
            albedo = mix(albedo, vec3(0.55), frame * 0.6);
            if (p.y < 3.0) albedo *= 0.55;   // plint / winkelpui (echte puien komen in mijlpaal 2)
            if (win) {
                albedo = vec3(0.03, 0.035, 0.04);
                rough = 0.06;
                metal = 0.0;
                ao = 1.0;
                float lit = step(0.58, h) * uNight;
                vec3 warm = mix(vec3(1.0, 0.68, 0.38), vec3(0.70, 0.80, 1.0), step(0.9, h));
                // gordijnen / kamerdiepte: ongelijk licht binnen het raam
                vec2 wf = (f - vec2(0.2, 0.25)) / vec2(0.6, 0.6);
                float room = 0.55 + 0.45 * smoothstep(0.0, 0.6, wf.y) * (0.6 + 0.4 * vnoise(wf * 3.0 + cell));
                emis += warm * lit * room * (0.12 + 0.45 * hash12(cell * 1.7 + 3.1));
                rough = mix(rough, 0.3, lit);
            }
        } else {
            albedo *= 0.7;     // dak
        }
    }

    oAlbedo = vec4(albedo, ao);
    oNormal = oct_encode(n);
    oMat = vec4(rough, metal, 0.5, 0.0);
    oEmis = emis;
}
