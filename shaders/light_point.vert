#version 330 core
// Lichtvolume: een bol rond het licht, alleen de pixels erbinnen worden belicht.
layout(location = 0) in vec3 aPos;
layout(location = 3) in vec4 iPosRadius;
layout(location = 4) in vec4 iColor;
uniform mat4 uViewProj;
flat out vec4 vPosRadius;
flat out vec4 vColor;
void main() {
    vPosRadius = iPosRadius;
    vColor = iColor;
    // iets groter dan de straal, omdat de bol uit vlakjes bestaat
    gl_Position = uViewProj * vec4(iPosRadius.xyz + aPos * iPosRadius.w * 1.08, 1.0);
}
