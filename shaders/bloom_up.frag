#version 330 core
// Vergroten met een 3x3 tent-filter; wordt opgeteld bij het grotere niveau.
in vec2 vUv;
uniform sampler2D uSrc;
uniform vec2 uTexel;
uniform float uRadius;
out vec4 oColor;
void main() {
    vec2 t = uTexel * uRadius;
    vec3 c = texture(uSrc, vUv).rgb * 4.0;
    c += (texture(uSrc, vUv + vec2(-t.x, 0)).rgb + texture(uSrc, vUv + vec2(t.x, 0)).rgb +
          texture(uSrc, vUv + vec2(0, -t.y)).rgb + texture(uSrc, vUv + vec2(0, t.y)).rgb) * 2.0;
    c += texture(uSrc, vUv + vec2(-t.x, -t.y)).rgb + texture(uSrc, vUv + vec2(t.x, -t.y)).rgb +
         texture(uSrc, vUv + vec2(-t.x, t.y)).rgb + texture(uSrc, vUv + vec2(t.x, t.y)).rgb;
    oColor = vec4(c / 16.0, 1.0);
}
