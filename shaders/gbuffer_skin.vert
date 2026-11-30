#version 330 core
// Geskinde mensen: elk vertex volgt tot 4 botten. De bot-matrices (3x4) staan in uBones:
// rij = personage (instance seed), kolom = bot * 3 + k.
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
layout(location = 13) in vec4 aJoints;
layout(location = 14) in vec4 aWeights;

uniform mat4 uViewProj;
uniform sampler2D uBones;

out vec3 vWorld;
out vec3 vNormal;
out vec4 vTangent;
out vec2 vUv;
out vec2 vUv1;
flat out vec4 vAlbedoRough;
flat out vec4 vMat;
flat out vec4 vEmis;
flat out float vLayer;

mat4 bone(int row, int b) {
    vec4 r0 = texelFetch(uBones, ivec2(b * 3, row), 0);
    vec4 r1 = texelFetch(uBones, ivec2(b * 3 + 1, row), 0);
    vec4 r2 = texelFetch(uBones, ivec2(b * 3 + 2, row), 0);
    return mat4(vec4(r0.x, r1.x, r2.x, 0.0), vec4(r0.y, r1.y, r2.y, 0.0), vec4(r0.z, r1.z, r2.z, 0.0), vec4(r0.w, r1.w, r2.w, 1.0));
}

void main() {
    int row = int(iEmisSeed.a + 0.5);
    mat4 S = bone(row, int(aJoints.x + 0.5)) * aWeights.x + bone(row, int(aJoints.y + 0.5)) * aWeights.y +
             bone(row, int(aJoints.z + 0.5)) * aWeights.z + bone(row, int(aJoints.w + 0.5)) * aWeights.w;
    mat4 M = mat4(iM0, iM1, iM2, iM3) * S;
    vec4 w = M * vec4(aPos, 1.0);
    vNormal = normalize(mat3(M) * aNormal);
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
