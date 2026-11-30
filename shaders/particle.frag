#version 330 core
#include "common.glsl"
in vec2 vC;
in float vT;
flat in float vKind;
in float vViewZ;
uniform sampler2D uDepth;
uniform vec2 uInvSize;
uniform mat4 uInvProj;
uniform vec3 uAmbient;
out vec4 oColor;
void main() {
    float r = vKind > 1.5 ? 0.0 : length(vC);
    if (r > 1.0) discard;
    float puff = (1.0 - r) * (0.75 + 0.25 * vnoise(vC * 3.0 + vT * 4.0));
    // zachte rand tegen de scène (geen harde snijlijn met de grond)
    float d = texture(uDepth, gl_FragCoord.xy * uInvSize).r;
    vec4 sp = uInvProj * vec4(gl_FragCoord.xy * uInvSize * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    float sceneZ = -(sp.z / sp.w);
    float soft = clamp((sceneZ - vViewZ) * 2.0, 0.0, 1.0);
    if (vKind > 1.5) {   // regen: dunne lichtgrijze streep, vangt het licht
        float a = (1.0 - abs(vC.y)) * 0.22 * soft;
        oColor = vec4(uAmbient * 2.2 * a + vec3(0.02) * a, a);
        return;
    }
    if (vKind > 0.5) {
        vec3 fire = mix(vec3(6.0, 2.4, 0.5), vec3(1.5, 0.3, 0.05), vT);
        float a = puff * (1.0 - vT) * soft;
        oColor = vec4(fire * a, 0.0);   // optellend
    } else {
        float a = puff * 0.55 * (1.0 - vT) * soft;
        vec3 smoke = uAmbient * mix(0.35, 0.8, vT);
        oColor = vec4(smoke * a, a);
    }
}
