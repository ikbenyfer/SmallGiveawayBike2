#include "r_mesh.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void md_free(MeshData *m) {
    free(m->v);
    free(m->idx);
    m->v = NULL; m->idx = NULL;
    m->nv = m->ni = m->cap_v = m->cap_i = 0;
}

void md_copy(MeshData *d, const MeshData *s) {
    d->nv = d->cap_v = s->nv;
    d->ni = d->cap_i = s->ni;
    d->v = (Vtx *)malloc(sizeof(Vtx) * (size_t)(s->nv > 0 ? s->nv : 1));
    d->idx = (unsigned *)malloc(sizeof(unsigned) * (size_t)(s->ni > 0 ? s->ni : 1));
    memcpy(d->v, s->v, sizeof(Vtx) * (size_t)s->nv);
    memcpy(d->idx, s->idx, sizeof(unsigned) * (size_t)s->ni);
}

int md_vertex(MeshData *m, float px, float py, float pz, float nx, float ny, float nz, float u, float v) {
    if (m->nv == m->cap_v) {
        m->cap_v = m->cap_v ? m->cap_v * 2 : 256;
        m->v = (Vtx *)realloc(m->v, sizeof(Vtx) * (size_t)m->cap_v);
    }
    Vtx *o = &m->v[m->nv];
    o->p[0] = px; o->p[1] = py; o->p[2] = pz;
    o->n[0] = nx; o->n[1] = ny; o->n[2] = nz;
    o->uv[0] = u; o->uv[1] = v;
    o->t[0] = 1; o->t[1] = 0; o->t[2] = 0; o->t[3] = 1;
    o->mat = -1.0f;
    o->uv1[0] = o->uv1[1] = -1.0f;
    o->j[0] = o->j[1] = o->j[2] = o->j[3] = 0.0f;
    o->w[0] = 1.0f; o->w[1] = o->w[2] = o->w[3] = 0.0f;
    return m->nv++;
}

void md_tri(MeshData *m, unsigned a, unsigned b, unsigned c) {
    if (m->ni + 3 > m->cap_i) {
        m->cap_i = m->cap_i ? m->cap_i * 2 : 768;
        m->idx = (unsigned *)realloc(m->idx, sizeof(unsigned) * (size_t)m->cap_i);
    }
    m->idx[m->ni++] = a; m->idx[m->ni++] = b; m->idx[m->ni++] = c;
}

/* vlak met middelpunt c, normaal n, assen u en v (halve maten), tegen de klok in gezien vanaf n */
static void quad(MeshData *m, const float c[3], const float n[3], const float u[3], const float v[3]) {
    unsigned b = (unsigned)m->nv;
    for (int i = 0; i < 4; i++) {
        float su = (i == 1 || i == 2) ? 1.0f : -1.0f;
        float sv = (i >= 2) ? 1.0f : -1.0f;
        md_vertex(m, c[0] + u[0] * su + v[0] * sv, c[1] + u[1] * su + v[1] * sv, c[2] + u[2] * su + v[2] * sv,
                  n[0], n[1], n[2], su * 0.5f + 0.5f, sv * 0.5f + 0.5f);
    }
    md_tri(m, b, b + 1, b + 2);
    md_tri(m, b, b + 2, b + 3);
}

static void box_at(MeshData *m, float y0) {
    const float h = 0.5f;
    /* +x, -x, +y, -y, +z, -z ; u x v moet gelijk zijn aan n */
    float faces[6][4][3] = {
        {{h, y0, 0}, {1, 0, 0}, {0, 0, -h}, {0, h, 0}},
        {{-h, y0, 0}, {-1, 0, 0}, {0, 0, h}, {0, h, 0}},
        {{0, y0 + h, 0}, {0, 1, 0}, {h, 0, 0}, {0, 0, -h}},
        {{0, y0 - h, 0}, {0, -1, 0}, {h, 0, 0}, {0, 0, h}},
        {{0, y0, h}, {0, 0, 1}, {h, 0, 0}, {0, h, 0}},
        {{0, y0, -h}, {0, 0, -1}, {-h, 0, 0}, {0, h, 0}},
    };
    for (int f = 0; f < 6; f++) quad(m, faces[f][0], faces[f][1], faces[f][2], faces[f][3]);
}

void md_box(MeshData *m) { box_at(m, 0.0f); }
void md_box_ground(MeshData *m) { box_at(m, 0.5f); }

void md_sphere(MeshData *m, int seg, int rings) {
    unsigned b = (unsigned)m->nv;
    for (int r = 0; r <= rings; r++) {
        float th = (float)M_PI * r / rings;
        for (int s = 0; s <= seg; s++) {
            float ph = 2.0f * (float)M_PI * s / seg;
            float x = sinf(th) * cosf(ph), y = cosf(th), z = sinf(th) * sinf(ph);
            md_vertex(m, x, y, z, x, y, z, (float)s / seg, (float)r / rings);
        }
    }
    for (int r = 0; r < rings; r++)
        for (int s = 0; s < seg; s++) {
            unsigned a = b + (unsigned)(r * (seg + 1) + s), c = a + (unsigned)(seg + 1);
            md_tri(m, a, a + 1, c);
            md_tri(m, a + 1, c + 1, c);
        }
}

void md_cylinder(MeshData *m, int seg) {
    unsigned b = (unsigned)m->nv;
    for (int s = 0; s <= seg; s++) {
        float ph = 2.0f * (float)M_PI * s / seg, x = cosf(ph), z = sinf(ph);
        md_vertex(m, x, 0, z, x, 0, z, (float)s / seg, 0);
        md_vertex(m, x, 1, z, x, 0, z, (float)s / seg, 1);
    }
    for (int s = 0; s < seg; s++) {
        unsigned a = b + (unsigned)(s * 2);
        md_tri(m, a, a + 1, a + 2);
        md_tri(m, a + 1, a + 3, a + 2);
    }
    unsigned top = (unsigned)md_vertex(m, 0, 1, 0, 0, 1, 0, 0.5f, 0.5f);
    unsigned rim = (unsigned)m->nv;
    for (int s = 0; s <= seg; s++) {
        float ph = 2.0f * (float)M_PI * s / seg;
        md_vertex(m, cosf(ph), 1, sinf(ph), 0, 1, 0, 0, 0);
    }
    for (int s = 0; s < seg; s++) md_tri(m, top, rim + (unsigned)s + 1, rim + (unsigned)s);
}

void md_plane(MeshData *m, int div) {
    unsigned b = (unsigned)m->nv;
    for (int z = 0; z <= div; z++)
        for (int x = 0; x <= div; x++)
            md_vertex(m, (float)x / div - 0.5f, 0, (float)z / div - 0.5f, 0, 1, 0, (float)x / div, (float)z / div);
    for (int z = 0; z < div; z++)
        for (int x = 0; x < div; x++) {
            unsigned a = b + (unsigned)(z * (div + 1) + x), c = a + (unsigned)(div + 1);
            md_tri(m, a, c, a + 1);
            md_tri(m, a + 1, c, c + 1);
        }
}
