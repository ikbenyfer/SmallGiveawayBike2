#version 330 core
// Verkleinen met een 13-taps filter (zoals in moderne bloom-ketens): geen flikkering, geen blokjes.
in vec2 vUv;
uniform sampler2D uSrc;
uniform vec2 uTexel;     // texel van de bron
uniform int uFirst;      // eerste stap: felle pixels temperen (geen vuurvliegjes)
out vec4 oColor;
vec3 S(vec2 o) { return texture(uSrc, vUv + o * uTexel).rgb; }
vec3 karis(vec3 c) { return c / (1.0 + max(c.r, max(c.g, c.b)) * 0.25); }
void main() {
    vec3 a = S(vec2(-2, -2)), b = S(vec2(0, -2)), c = S(vec2(2, -2));
    vec3 d = S(vec2(-1, -1)), e = S(vec2(1, -1));
    vec3 f = S(vec2(-2, 0)), g = S(vec2(0, 0)), h = S(vec2(2, 0));
    vec3 i = S(vec2(-1, 1)), j = S(vec2(1, 1));
    vec3 k = S(vec2(-2, 2)), l = S(vec2(0, 2)), m = S(vec2(2, 2));
    vec3 r;
    if (uFirst == 1) {
        r = karis((d + e + i + j) * 0.25) * 0.5 + karis((a + b + f + g) * 0.25) * 0.125 + karis((b + c + g + h) * 0.25) * 0.125 +
            karis((f + g + k + l) * 0.25) * 0.125 + karis((g + h + l + m) * 0.25) * 0.125;
    } else {
        r = (d + e + i + j) * 0.125 + (a + b + f + g) * 0.03125 + (b + c + g + h) * 0.03125 + (f + g + k + l) * 0.03125 + (g + h + l + m) * 0.03125;
    }
    oColor = vec4(r, 1.0);
}
