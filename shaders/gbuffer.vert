#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 iM0;
layout(location = 4) in vec4 iM1;
layout(location = 5) in vec4 iM2;
layout(location = 6) in vec4 iM3;
layout(location = 7) in vec4 iAlbedoRough;
layout(location = 8) in vec4 iMetalEmisPatAo;
layout(location = 9) in vec4 iEmisSeed;
layout(location = 10) in vec4 aTangent;
layout(location = 11) in float aMat;
layout(location = 12) in vec2 aUv1;

uniform mat4 uViewProj;

out vec3 vWorld;
out vec3 vNormal;
out vec4 vTangent;
out vec2 vUv;
out vec2 vUv1;
flat out vec4 vAlbedoRough;
flat out vec4 vMat;
flat out vec4 vEmis;
flat out float vLayer;

void main() {
    mat4 M = mat4(iM0, iM1, iM2, iM3);
    vec4 w = M * vec4(aPos, 1.0);
    vec3 sc = vec3(dot(iM0.xyz, iM0.xyz), dot(iM1.xyz, iM1.xyz), dot(iM2.xyz, iM2.xyz));
    vNormal = normalize(mat3(M) * (aNormal / sc));
    vTangent = vec4(normalize(mat3(M) * aTangent.xyz), aTangent.w);
    vWorld = w.xyz;
    vUv = aUv;
    vUv1 = aUv1;
    vAlbedoRough = iAlbedoRough;
    vMat = iMetalEmisPatAo;
    vEmis = iEmisSeed;
    vLayer = aMat;
    gl_Position = uViewProj * w;
}
