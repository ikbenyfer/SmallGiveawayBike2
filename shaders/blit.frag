#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
uniform vec4 uRect;        // x0, y0, x1, y1 in uv (beeld binnen het scherm)
uniform vec3 uBg;
uniform float uProgress;   // -1 = geen balk
out vec4 oColor;
void main() {
    vec3 c = uBg;
    if (all(greaterThanEqual(vUv, uRect.xy)) && all(lessThanEqual(vUv, uRect.zw))) {
        vec2 t = (vUv - uRect.xy) / (uRect.zw - uRect.xy);
        c = texture(uTex, vec2(t.x, 1.0 - t.y)).rgb;
    }
    if (uProgress >= 0.0 && vUv.y < 0.012 && vUv.y > 0.004) {
        c = mix(c * 0.4, vec3(0.85, 0.12, 0.1), step(vUv.x, uProgress));
    }
    oColor = vec4(c, 1.0);
}
