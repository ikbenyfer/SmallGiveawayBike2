#version 330 core
// log-luminantie van het HDR-beeld (wordt daarna met mipmaps gemiddeld)
in vec2 vUv;
uniform sampler2D uHdr;
uniform vec2 uTexel;
out float oLum;
void main() {
    float s = 0.0;
    for (int i = 0; i < 4; i++) {
        vec2 o = (vec2(i & 1, i >> 1) - 0.5) * uTexel;
        vec3 c = textureLod(uHdr, vUv + o, 0.0).rgb;
        s += log(max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-4));
    }
    oLum = s * 0.25;
}
