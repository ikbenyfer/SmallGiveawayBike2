/* Vrije camera (WASD + muis) en een vaste camerarit voor --bench en --shot. */
#ifndef SGB_CAMERA_H
#define SGB_CAMERA_H

#include "../core/sgb_math.h"
#include "../render/renderer.h"

typedef struct {
    V3 pos;
    float yaw, pitch;    /* radialen; yaw 0 = kijkt naar -z */
    float fovy;
} FreeCam;

void cam_update(FreeCam *c, const unsigned char *keys, float mdx, float mdy, float dt);
void cam_to_render(const FreeCam *c, int w, int h, RCamera *out);
void cam_look_at(FreeCam *c, V3 pos, V3 target);

#endif
