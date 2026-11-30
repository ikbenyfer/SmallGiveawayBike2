#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 iM0;
layout(location = 4) in vec4 iM1;
layout(location = 5) in vec4 iM2;
layout(location = 6) in vec4 iM3;
layout(location = 11) in float aMat;
uniform mat4 uViewProj;
uniform int uLeafLayer;
uniform float uTime;
out vec2 vUv;
flat out int vLeaf;
void main() {
    vec4 w = mat4(iM0, iM1, iM2, iM3) * vec4(aPos, 1.0);
    vLeaf = (uLeafLayer >= 0 && int(aMat + 0.5) == uLeafLayer) ? 1 : 0;
    if (vLeaf == 1) {
        float h = clamp(aPos.y * 0.15, 0.0, 1.0);
        w.xyz += vec3(sin(uTime * 1.7 + w.x * 0.35 + w.z * 0.2), 0.3 * sin(uTime * 2.3 + w.y), cos(uTime * 1.3 + w.z * 0.3)) * 0.045 * h;
    }
    vUv = aUv;
    gl_Position = uViewProj * w;
}
