#version 330 core
// Bilaterale blur: middelt AO alleen met buren op ongeveer dezelfde diepte.
in vec2 vUv;
uniform sampler2D uAo;
uniform vec2 uDir;      // (1/w, 0) of (0, 1/h)
out vec2 oAo;
void main() {
    vec2 c = textureLod(uAo, vUv, 0.0).rg;
    float z = c.g;
    float sum = c.r, wsum = 1.0;
    for (int i = -4; i <= 4; i++) {
        if (i == 0) continue;
        vec2 s = textureLod(uAo, vUv + uDir * float(i), 0.0).rg;
        float w = exp(-float(i * i) / 12.0) * exp(-abs(s.g - z) / (0.02 * z + 0.05) * 4.0);
        sum += s.r * w;
        wsum += w;
    }
    oAo = vec2(sum / wsum, z);
}
