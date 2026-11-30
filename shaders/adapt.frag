#version 330 core
// Eye adaptation: de belichting schuift langzaam naar het gemiddelde van nu.
uniform sampler2D uLum;
uniform sampler2D uPrev;
uniform float uMaxLevel;
uniform float uDt;
uniform float uInstant;
out float oLum;
void main() {
    float cur = textureLod(uLum, vec2(0.5), uMaxLevel).r;
    float prev = texelFetch(uPrev, ivec2(0), 0).r;
    if (uInstant > 0.5 || isnan(prev) || isinf(prev)) { oLum = cur; return; }
    float speed = cur > prev ? 2.2 : 1.1;      // naar fel gaat sneller dan naar donker
    oLum = prev + (cur - prev) * (1.0 - exp(-uDt * speed));
}
