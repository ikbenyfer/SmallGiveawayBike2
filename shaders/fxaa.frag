#version 330 core
// FXAA (lichte anti-aliasing, gebaseerd op het idee van FXAA 3.11 van Timothy Lottes, vereenvoudigd):
// zoekt randen in de helderheid en mengt langs de rand.
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uTexel;
out vec4 oColor;

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec3 rgbM = texture(uTex, vUv).rgb;
    vec3 rgbNW = texture(uTex, vUv + vec2(-1, -1) * uTexel).rgb;
    vec3 rgbNE = texture(uTex, vUv + vec2(1, -1) * uTexel).rgb;
    vec3 rgbSW = texture(uTex, vUv + vec2(-1, 1) * uTexel).rgb;
    vec3 rgbSE = texture(uTex, vUv + vec2(1, 1) * uTexel).rgb;
    float lM = luma(rgbM), lNW = luma(rgbNW), lNE = luma(rgbNE), lSW = luma(rgbSW), lSE = luma(rgbSE);
    float lmin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
    float lmax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    if (lmax - lmin < max(0.0312, lmax * 0.125)) { oColor = vec4(rgbM, 1.0); return; }
    vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));
    float red = max((lNW + lNE + lSW + lSE) * 0.25 * 0.125, 1.0 / 128.0);
    float rcp = 1.0 / (min(abs(dir.x), abs(dir.y)) + red);
    dir = clamp(dir * rcp, vec2(-8.0), vec2(8.0)) * uTexel;
    vec3 a = 0.5 * (texture(uTex, vUv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(uTex, vUv + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 b = a * 0.5 + 0.25 * (texture(uTex, vUv - dir * 0.5).rgb + texture(uTex, vUv + dir * 0.5).rgb);
    float lb = luma(b);
    oColor = vec4((lb < lmin || lb > lmax) ? a : b, 1.0);
}
