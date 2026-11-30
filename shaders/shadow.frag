#version 330 core
in vec2 vUv;
flat in int vLeaf;
uniform sampler2DArray uMatA;
uniform int uLeafLayer;
uniform float uTile[64];
void main() {
    if (vLeaf == 1 && texture(uMatA, vec3(vUv / uTile[uLeafLayer], float(uLeafLayer))).a < 0.5) discard;
}
