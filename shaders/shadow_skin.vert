#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 3) in vec4 iM0;
layout(location = 4) in vec4 iM1;
layout(location = 5) in vec4 iM2;
layout(location = 6) in vec4 iM3;
layout(location = 9) in vec4 iEmisSeed;
layout(location = 13) in vec4 aJoints;
layout(location = 14) in vec4 aWeights;
uniform mat4 uViewProj;
uniform sampler2D uBones;
out vec2 vUv;
flat out int vLeaf;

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
    vUv = vec2(0.0);
    vLeaf = 0;
    gl_Position = uViewProj * (mat4(iM0, iM1, iM2, iM3) * S * vec4(aPos, 1.0));
}
