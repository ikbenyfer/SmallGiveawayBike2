#version 330 core
// Deeltje als billboard (4 hoeken uit gl_VertexID), naar de camera gedraaid.
layout(location = 0) in vec4 iPosSize;
layout(location = 1) in vec4 iLifeAgeKind;   // life, age, kind, -
uniform mat4 uViewProj;
uniform mat4 uView;
out vec2 vC;
out float vT;
flat out float vKind;
out float vViewZ;
void main() {
    vec2 c = vec2(gl_VertexID & 1, (gl_VertexID >> 1) & 1) * 2.0 - 1.0;
    vec3 right = vec3(uView[0][0], uView[1][0], uView[2][0]);
    vec3 up = vec3(uView[0][1], uView[1][1], uView[2][1]);
    float t = iLifeAgeKind.y / max(iLifeAgeKind.x, 1e-3);
    float s = iPosSize.w;
    vec3 p = iPosSize.xyz + (right * c.x + up * c.y) * s;
    if (iLifeAgeKind.z > 1.5) {   // regenstreep: smal en lang, rechtop
        p = iPosSize.xyz + right * c.x * 0.006 + vec3(0.0, 1.0, 0.0) * c.y * s;
    }
    if (iLifeAgeKind.z > 1.5) {   // regenstreep: smal en lang, rechtop
        p = iPosSize.xyz + right * c.x * 0.006 + vec3(0.0, 1.0, 0.0) * c.y * s;
    }
    vC = c;
    vT = t;
    vKind = iLifeAgeKind.z;
    vViewZ = -(uView * vec4(p, 1.0)).z;
    gl_Position = uViewProj * vec4(p, 1.0);
}
