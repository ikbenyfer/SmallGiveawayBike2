#include "camera.h"
#include <SDL.h>

static V3 forward(const FreeCam *c) {
    return v3(-sinf(c->yaw) * cosf(c->pitch), sinf(c->pitch), -cosf(c->yaw) * cosf(c->pitch));
}

void cam_update(FreeCam *c, const unsigned char *k, float mdx, float mdy, float dt) {
    c->yaw -= mdx * 0.0025f;
    c->pitch -= mdy * 0.0025f;
    c->pitch = clampf(c->pitch, -1.5f, 1.5f);
    V3 f = forward(c);
    V3 r = v3norm(v3cross(f, v3(0, 1, 0)));
    float sp = k[SDL_SCANCODE_LSHIFT] ? 40.0f : (k[SDL_SCANCODE_LCTRL] ? 2.0f : 10.0f);
    V3 mv = v3(0, 0, 0);
    if (k[SDL_SCANCODE_W]) mv = v3add(mv, f);
    if (k[SDL_SCANCODE_S]) mv = v3sub(mv, f);
    if (k[SDL_SCANCODE_D]) mv = v3add(mv, r);
    if (k[SDL_SCANCODE_A]) mv = v3sub(mv, r);
    if (k[SDL_SCANCODE_E] || k[SDL_SCANCODE_SPACE]) mv.y += 1;
    if (k[SDL_SCANCODE_Q]) mv.y -= 1;
    if (v3len(mv) > 0) c->pos = v3add(c->pos, v3scale(v3norm(mv), sp * dt));
    if (c->pos.y < 0.3f) c->pos.y = 0.3f;
}

void cam_to_render(const FreeCam *c, int w, int h, RCamera *o) {
    V3 f = forward(c);
    o->pos = c->pos;
    o->fovy = c->fovy;
    o->znear = 0.1f;
    o->zfar = 3000.0f;
    o->view = m4_lookat(c->pos, v3add(c->pos, f), v3(0, 1, 0));
    o->proj = m4_perspective(c->fovy, (float)w / (float)(h > 0 ? h : 1), o->znear, o->zfar);
}

void cam_look_at(FreeCam *c, V3 pos, V3 t) {
    V3 d = v3norm(v3sub(t, pos));
    c->pos = pos;
    c->pitch = asinf(clampf(d.y, -1, 1));
    c->yaw = atan2f(-d.x, -d.z);
}
