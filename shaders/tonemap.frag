#version 330 core
#include "common.glsl"
in vec2 vUv;
uniform sampler2D uHdr;
uniform sampler2D uAdapted;
uniform sampler3D uLut;
uniform float uLutSize;
uniform float uSharpen;
uniform sampler2D uBloom;       // vervaagd beeld (halve resolutie, hele bloom-keten opgeteld)
uniform sampler2D uBlur1;       // licht vervaagd (voor scherptediepte)
uniform sampler2D uDepth;
uniform float uBloomAmt;
uniform float uBloomNorm;
uniform float uFlare;
uniform float uMblur;
uniform mat4 uInvViewProj;
uniform mat4 uPrevViewProj;
uniform sampler2D uMat;   // b = 1: bewegend object (geen camera-bewegingsonscherpte)
uniform float uDofFocus;        // 0 = uit; anders afstand in meter
uniform float uDofRange;
uniform mat4 uInvProj;
uniform float uGrain;
uniform float uCA;
uniform float uRain;            // druppels op de camera
uniform float uTimeT;
uniform vec2 uTexel;
out vec4 oColor;

// ACES (fit van Stephen Hill): RRT + ODT
const mat3 ACES_IN = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777);
const mat3 ACES_OUT = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);
vec3 rrt_odt(vec3 v) {
    vec3 a = v * (v + 0.0245786) - 0.000090537;
    vec3 b = v * (0.983729 * v + 0.4329510) + 0.238081;
    return a / b;
}
vec3 aces(vec3 c) { return clamp(ACES_OUT * rrt_odt(ACES_IN * c), 0.0, 1.0); }

float exposure_from(float log_avg) {
    float L = exp(log_avg);
    // automatische "key": donkere scènes mogen donker blijven (nacht blijft nacht)
    float key = clamp(1.03 - 2.0 / (2.0 + log(L + 1.0) / log(10.0)), 0.065, 0.24);
    return clamp(key / max(L, 1e-4), 0.05, 12.0);
}

void main() {
    vec2 uv = vUv;
    // druppels op de lens (regen): kleine lensjes die het beeld eronder vervormen
    float drop_dark = 0.0;
    if (uRain > 0.01) {
        vec2 g = vUv * vec2(28.0, 16.0);
        vec2 cell = floor(g);
        float h = hash12(cell + floor(uTimeT * 0.25 + hash12(cell * 1.7) * 4.0));
        vec2 f = fract(g) - 0.5 - (vec2(hash12(cell + 3.1), hash12(cell + 5.7)) - 0.5) * 0.6;
        float r = length(f * vec2(1.0, 0.8));
        float rad = 0.14 + 0.18 * hash12(cell + 9.1);
        if (h > 1.0 - 0.18 * uRain && r < rad) {
            vec2 nrm = f / rad;
            uv -= nrm * 0.012 * (1.0 - r / rad);
            drop_dark = 0.15 * smoothstep(rad * 0.7, rad, r);
        }
    }
    vec3 hdr = texture(uHdr, uv).rgb;
    // chromatische aberratie (heel licht, naar de randen)
    if (uCA > 0.0) {
        vec2 dc = (uv - 0.5) * uCA * 0.004;
        hdr.r = texture(uHdr, uv + dc).r;
        hdr.b = texture(uHdr, uv - dc).b;
    }
    // motion blur (camerabeweging, uit de diepte)
    if (uMblur > 0.0 && texture(uMat, uv).b < 0.75) {
        float d = texture(uDepth, uv).r;
        vec4 wp = uInvViewProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
        wp /= wp.w;
        vec4 pc = uPrevViewProj * wp;
        vec2 vel = (uv - (pc.xy / pc.w * 0.5 + 0.5)) * uMblur;
        float vl = length(vel);
        if (vl > 0.0015) {
            vel = vl > 0.04 ? vel * 0.04 / vl : vel;
            vec3 acc = hdr;
            float n = 1.0;
            for (int i = 1; i < 8; i++) {
                vec2 su = uv - vel * (float(i) / 7.0 - 0.5);
                if (texture(uMat, su).b > 0.75) continue;   // je eigen auto niet uitsmeren over de straat
                acc += texture(uHdr, su).rgb;
                n += 1.0;
            }
            hdr = acc / n;
        }
    }
    // scherptediepte (cutscenes)
    if (uDofFocus > 0.0) {
        float d = texture(uDepth, uv).r;
        vec4 vp = uInvProj * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
        float z = -vp.z / vp.w;
        float coc = clamp(abs(z - uDofFocus) / uDofRange, 0.0, 1.0);
        hdr = mix(hdr, texture(uBlur1, uv).rgb, coc);
    }
    // bloom: een klein deel van het licht verstrooid (lampen 's nachts gloeien vanzelf)
    vec3 bl = texture(uBloom, uv).rgb * uBloomNorm;
    hdr = mix(hdr, bl, uBloomAmt);
    // lens flare: zwakke 'geesten' van felle lichten, gespiegeld door het midden
    if (uFlare > 0.0) {
        vec2 gv = (vec2(0.5) - uv);
        vec3 fl = vec3(0.0);
        for (int i = 1; i <= 3; i++) {
            vec2 sp = uv + gv * (float(i) * 0.55);
            vec3 c = max(texture(uBloom, sp).rgb * uBloomNorm - 4.0, 0.0);
            fl += c * vec3(0.8, 0.9, 1.1) * (1.0 - length(sp - 0.5) * 1.4);
        }
        hdr += max(fl, 0.0) * uFlare * 0.05;
    }
    if (uSharpen > 0.0) {   // TAA maakt het beeld iets zachter: lichte verscherping (begrensd)
        vec3 nb = texture(uHdr, vUv + vec2(uTexel.x, 0)).rgb + texture(uHdr, vUv - vec2(uTexel.x, 0)).rgb +
                  texture(uHdr, vUv + vec2(0, uTexel.y)).rgb + texture(uHdr, vUv - vec2(0, uTexel.y)).rgb;
        hdr = max(hdr + (hdr - nb * 0.25) * uSharpen, vec3(0.0));
    }
    float expo = exposure_from(texelFetch(uAdapted, ivec2(0), 0).r);
    vec3 c = aces(hdr * expo * 1.6);
    c = pow(c, vec3(1.0 / 2.2));
    // kleurgrading via 3D-LUT
    float s = uLutSize;
    c = texture(uLut, c * ((s - 1.0) / s) + 0.5 / s).rgb;
    // licht vignet
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.28 * dot(q, q) * 1.6;
    c *= 1.0 - drop_dark;
    // filmkorrel
    if (uGrain > 0.0) c += (hash12(gl_FragCoord.xy + fract(uTimeT * 61.0) * 1000.0) - 0.5) * uGrain * 0.06;
    // dithering tegen banding
    c += (ign(gl_FragCoord.xy) - 0.5) / 255.0;
    oColor = vec4(c, 1.0);
}
