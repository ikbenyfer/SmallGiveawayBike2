#version 330 core
#include "common.glsl"
in vec2 vUv;
uniform sampler2D uHdr;
uniform sampler2D uAdapted;
uniform sampler3D uLut;
uniform float uLutSize;
uniform float uSharpen;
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
    vec3 hdr = texture(uHdr, vUv).rgb;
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
    // dithering tegen banding
    c += (ign(gl_FragCoord.xy) - 0.5) / 255.0;
    oColor = vec4(c, 1.0);
}
