#include "nlworld.h"
#include "json.h"
#include "nldata.h"
#include "nlnet.h"
#include "../assets/assets.h"
#include "../core/log.h"
#include "../core/util.h"
#include "../render/r_mesh.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#define NSLOT 25
#define LOAD_R 1
#define KEEP_R 2
#define MAXP 4096

/* ------------------------------------------------------------------ ingebouwd pakket (zie deel 1: tools/build_region_pack.py) */
static struct {
    unsigned char *data; long len;
    double ox, oy; int ntx, nty; float tile;
    long idx_off, pc_off, start_off;
    int npc, nstart, ok;
} P;

static unsigned rd32(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24); }
static double rdf64(const unsigned char *p) { double d; memcpy(&d, p, 8); return d; }
static float rdf32(const unsigned char *p) { float f; memcpy(&f, p, 4); return f; }

static void pack_load(void) {
    char p[1024];
    size_t n = 0;
    P.data = (unsigned char *)util_read_file(util_path("data/nl_hb.pak", p, sizeof p), &n);
    P.len = (long)n;
    if (!P.data || P.len < 40 || memcmp(P.data, "SGBP", 4) != 0) { log_msg("REAL NL: geen ingebouwd kaartpakket"); return; }
    P.ox = rdf64(P.data + 8); P.oy = rdf64(P.data + 16);
    P.ntx = (int)rd32(P.data + 24); P.nty = (int)rd32(P.data + 28); P.tile = rdf32(P.data + 32);
    P.idx_off = 36;
    long off = P.idx_off + (long)P.ntx * P.nty * 12;
    P.npc = (int)rd32(P.data + off); P.pc_off = off + 4;
    off = P.pc_off + (long)P.npc * 14;
    P.nstart = (int)rd32(P.data + off); P.start_off = off + 4;
    P.ok = 1;
    log_msg("REAL NL: pakket %d x %d tegels, %d postcodes, %d startpunten (%.1f MB)", P.ntx, P.nty, P.npc, P.nstart, P.len / 1048576.0);
}

static int pack_postcode(const char *pc, double *rx, double *ry) {
    for (int i = 0; P.ok && i < P.npc; i++) {
        const unsigned char *e = P.data + P.pc_off + (long)i * 14;
        if (memcmp(e, pc, 6) == 0) { *rx = (int)rd32(e + 6); *ry = (int)rd32(e + 10); return 1; }
    }
    return 0;
}

/* -1 buiten het pakket, 0 binnen maar leeg, 1 gevonden */
static int pack_tile(int tx, int ty, const unsigned char **blob, long *clen, long *rawlen) {
    if (!P.ok) return -1;
    int ix = tx - (int)floor(P.ox / P.tile + 0.5), iy = ty - (int)floor(P.oy / P.tile + 0.5);
    if (ix < 0 || iy < 0 || ix >= P.ntx || iy >= P.nty) return -1;
    const unsigned char *e = P.data + P.idx_off + ((long)iy * P.ntx + ix) * 12;
    if (rd32(e) == 0) return 0;
    *blob = P.data + rd32(e); *clen = (long)rd32(e + 4); *rawlen = (long)rd32(e + 8);
    return 1;
}

int nl_pack_starts(void) { return P.ok ? P.nstart : 0; }
const char *nl_pack_start_name(int i) { return (P.ok && i >= 0 && i < P.nstart) ? (const char *)(P.data + P.start_off + (long)i * 56) : NULL; }

/* ------------------------------------------------------------------ gebouwde tegel */
typedef struct { float *xz; int n; float x0, z0, x1, z1; } Poly;
typedef struct { float x0, z0, x1, z1, w; int type, name; } Seg;
typedef struct {
    MeshData md;
    Poly *poly; int npoly, cpoly;
    Seg *seg; int nseg, cseg;
    char *names; int nameslen, cnames;
    RPointLight *lamp; int nlamp, clamp;
    int nb;
} Built;

static void built_free(Built *b) {
    if (!b) return;
    md_free(&b->md);
    for (int i = 0; i < b->npoly; i++) free(b->poly[i].xz);
    free(b->poly); free(b->seg); free(b->names); free(b->lamp);
    free(b);
}

/* materiaal-lagen (op de hoofdthread opgezocht) */
static struct { int asphalt, sidewalk, brick_r, brick_b, brick_y, concrete, plaster, roof_t, roof_g, grass, dirt, water, white, metal, wood; } L;

static void vert(MeshData *m, float x, float y, float z, float nx, float ny, float nz, float u, float v, float tx, float tz, float layer) {
    int i = md_vertex(m, x, y, z, nx, ny, nz, u, v);
    Vtx *o = &m->v[i];
    o->t[0] = tx; o->t[1] = 0; o->t[2] = tz; o->t[3] = 1;
    o->mat = layer;
}
/* vierhoek a-b-c-d (tegen de klok in van buiten gezien) */
static void quad(MeshData *m, const float *a, const float *b, const float *c, const float *d, const float *n,
                 const float *uva, const float *uvb, const float *uvc, const float *uvd, float tx, float tz, float layer) {
    unsigned s = (unsigned)m->nv;
    vert(m, a[0], a[1], a[2], n[0], n[1], n[2], uva[0], uva[1], tx, tz, layer);
    vert(m, b[0], b[1], b[2], n[0], n[1], n[2], uvb[0], uvb[1], tx, tz, layer);
    vert(m, c[0], c[1], c[2], n[0], n[1], n[2], uvc[0], uvc[1], tx, tz, layer);
    vert(m, d[0], d[1], d[2], n[0], n[1], n[2], uvd[0], uvd[1], tx, tz, layer);
    /* voorkant volgt de normaal: de GPU bepaalt 'voorkant' uit de volgorde van de hoeken */
    float e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, e2[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    float g[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
    if (g[0] * n[0] + g[1] * n[1] + g[2] * n[2] >= 0) { md_tri(m, s, s + 1, s + 2); md_tri(m, s, s + 2, s + 3); }
    else { md_tri(m, s, s + 2, s + 1); md_tri(m, s, s + 3, s + 2); }
}

static int tri_idx[MAXP * 3];
static int triangulate(const float *x, const float *z, int n) {
    static int V[MAXP];
    int nv = n, cnt = 0, guard = 0;
    for (int i = 0; i < n; i++) V[i] = i;
    while (nv > 2 && guard < nv * nv + 50) {
        int found = 0;
        for (int i = 0; i < nv; i++) {
            int a = V[(i + nv - 1) % nv], bb = V[i], c = V[(i + 1) % nv], inside = 0;
            float cr = (x[bb] - x[a]) * (z[c] - z[a]) - (z[bb] - z[a]) * (x[c] - x[a]);
            guard++;
            if (cr <= 1e-6f) continue;
            for (int k = 0; k < nv && !inside; k++) {
                int p = V[k];
                if (p == a || p == bb || p == c) continue;
                float d1 = (x[bb] - x[a]) * (z[p] - z[a]) - (z[bb] - z[a]) * (x[p] - x[a]);
                float d2 = (x[c] - x[bb]) * (z[p] - z[bb]) - (z[c] - z[bb]) * (x[p] - x[bb]);
                float d3 = (x[a] - x[c]) * (z[p] - z[c]) - (z[a] - z[c]) * (x[p] - x[c]);
                if (d1 >= 0 && d2 >= 0 && d3 >= 0) inside = 1;
            }
            if (inside) continue;
            tri_idx[cnt * 3] = a; tri_idx[cnt * 3 + 1] = bb; tri_idx[cnt * 3 + 2] = c;
            cnt++;
            memmove(&V[i], &V[i + 1], sizeof(int) * (size_t)(nv - i - 1));
            nv--;
            found = 1;
            break;
        }
        if (!found) break;
    }
    for (int i = 1; nv > 2 && i + 1 < nv; i++) { tri_idx[cnt * 3] = V[0]; tri_idx[cnt * 3 + 1] = V[i]; tri_idx[cnt * 3 + 2] = V[i + 1]; cnt++; }
    return cnt;
}

/* tegelcoordinaten -> wereld. In deze engine kijk je naar -z als je naar het noorden kijkt, met het oosten rechts. */
typedef struct { float wx0, wzS; Built *b; } Ctx;
static float wx_[MAXP], wz_[MAXP], wy_[MAXP];
static int to_world(const Ctx *c, const TFeat *f, int closed) {
    int n = f->n > MAXP ? MAXP : f->n;
    for (int i = 0; i < n; i++) { wx_[i] = c->wx0 + f->x[i]; wz_[i] = c->wzS - f->y[i]; }
    if (!closed) return n;
    float area = 0;   /* tegen de klok in van bovenaf (in x,z) */
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; area += wx_[i] * wz_[j] - wx_[j] * wz_[i]; }
    if (area < 0)
        for (int i = 0; i < n / 2; i++) {
            float t = wx_[i]; wx_[i] = wx_[n - 1 - i]; wx_[n - 1 - i] = t;
            t = wz_[i]; wz_[i] = wz_[n - 1 - i]; wz_[n - 1 - i] = t;
        }
    return n;
}

/* vlak polygoon op hoogte y (wereld-uv in meters) */
static void flat_poly(MeshData *m, float *x, float *z, int n, float y, float layer) {
    if (n > 300) {
        int step = (n + 299) / 300, k = 0;
        for (int i = 0; i < n; i += step) { x[k] = x[i]; z[k] = z[i]; k++; }
        n = k;
    }
    int nt = triangulate(x, z, n);
    for (int t = 0; t < nt; t++) {
        unsigned s = (unsigned)m->nv;
        for (int k = 0; k < 3; k++) {
            int i = tri_idx[t * 3 + k];
            vert(m, x[i], y, z[i], 0, 1, 0, x[i], z[i], 1, 0, layer);
        }
        /* naar boven gericht: volgorde kiezen zodat de geometrische normaal omhoog wijst */
        const float *p0 = m->v[s].p, *p1 = m->v[s + 1].p, *p2 = m->v[s + 2].p;
        float gy = (p1[2] - p0[2]) * (p2[0] - p0[0]) - (p1[0] - p0[0]) * (p2[2] - p0[2]);
        if (gy >= 0) md_tri(m, s, s + 1, s + 2); else md_tri(m, s, s + 2, s + 1);
    }
}

static unsigned hash_u(unsigned h) { h *= 2654435761u; return h ^ (h >> 15); }

static float facade_layer(int year, float h, unsigned hs) {
    if (year > 0 && year < 1930) return (float)((hs & 3) == 0 ? L.brick_r : L.brick_b);
    if (year >= 1930 && year < 1965) return (float)((hs & 3) == 0 ? L.brick_b : L.brick_r);
    if (year >= 1965 && year < 1990) return (float)((hs & 1) ? L.brick_y : L.concrete);
    if (h > 25.0f) return (float)L.concrete;
    switch (hs % 4u) { case 0: return (float)L.plaster; case 1: return (float)L.brick_r; case 2: return (float)L.concrete; default: return (float)L.brick_y; }
}

/* gevel met ramen (laag 999: ramen met een nep-kamer erachter, 's nachts soms verlicht) */
static void wall(MeshData *m, float x0, float z0, float x1, float z1, float ya, float yb, float ta, float tb, float layer, int windows, float u0) {
    float ex = x1 - x0, ez = z1 - z0, Lw = sqrtf(ex * ex + ez * ez);
    if (Lw < 0.05f || (ta - ya < 0.05f && tb - yb < 0.05f)) return;
    float nx = ez / Lw, nz = -ex / Lw;   /* buitenkant (polygoon met positieve oppervlakte in x,z) */
    float dx = ex / Lw, dz = ez / Lw;
    float n[3] = {nx, 0, nz};
    float a[3] = {x0, ya, z0}, b[3] = {x1, yb, z1}, c[3] = {x1, tb, z1}, d[3] = {x0, ta, z0};
    float ua[2] = {u0, -ya}, ub[2] = {u0 + Lw, -yb}, uc[2] = {u0 + Lw, -tb}, ud[2] = {u0, -ta};
    quad(m, a, b, c, d, n, ua, ub, uc, ud, dx, dz, layer);
    if (!windows || Lw < 2.6f) return;
    float top = fminf(ta, tb);
    int floors = (int)((top - 0.4f) / 2.9f);
    if (floors > 10) floors = 10;
    int wn = (int)(Lw / 2.8f);
    if (wn > 8) wn = 8;
    if (wn < 1) wn = 1;
    for (int fl = 0; fl < floors; fl++) {
        float y = fl * 2.9f + (fl == 0 ? 0.8f : 0.9f), wh = fl == 0 ? 1.6f : 1.4f;
        if (y + wh > top - 0.35f) break;
        for (int q = 0; q < wn; q++) {
            float tc = Lw * (q + 0.5f) / wn, hw = fminf(0.62f, Lw / wn * 0.32f);
            float off = 0.03f;
            float wa[3] = {x0 + dx * (tc - hw) + nx * off, y, z0 + dz * (tc - hw) + nz * off};
            float wb[3] = {x0 + dx * (tc + hw) + nx * off, y, z0 + dz * (tc + hw) + nz * off};
            float wc[3] = {wb[0], y + wh, wb[2]}, wd[3] = {wa[0], y + wh, wa[2]};
            float cu = (float)q + 31.0f * fl + u0 * 0.37f, cv = (float)fl;
            float t0[2] = {cu, cv}, t1[2] = {cu + 1, cv}, t2[2] = {cu + 1, cv + 1}, t3[2] = {cu, cv + 1};
            quad(m, wa, wb, wc, wd, n, t0, t1, t2, t3, dx, dz, 999.0f);
        }
    }
}

static void add_poly(Built *b, const float *x, const float *z, int n) {
    if (b->npoly >= b->cpoly) { b->cpoly = b->cpoly ? b->cpoly * 2 : 256; b->poly = (Poly *)realloc(b->poly, sizeof(Poly) * (size_t)b->cpoly); }
    Poly *p = &b->poly[b->npoly++];
    p->n = n;
    p->xz = (float *)malloc(sizeof(float) * 2 * (size_t)n);
    p->x0 = p->z0 = 1e30f; p->x1 = p->z1 = -1e30f;
    for (int i = 0; i < n; i++) {
        p->xz[i * 2] = x[i]; p->xz[i * 2 + 1] = z[i];
        p->x0 = fminf(p->x0, x[i]); p->x1 = fmaxf(p->x1, x[i]);
        p->z0 = fminf(p->z0, z[i]); p->z1 = fmaxf(p->z1, z[i]);
    }
}

static void add_lamp(Built *b, float x, float z) {
    if (b->nlamp >= b->clamp) { b->clamp = b->clamp ? b->clamp * 2 : 64; b->lamp = (RPointLight *)realloc(b->lamp, sizeof(RPointLight) * (size_t)b->clamp); }
    RPointLight *l = &b->lamp[b->nlamp++];
    memset(l, 0, sizeof *l);
    l->pos[0] = x; l->pos[1] = 5.4f; l->pos[2] = z;
    l->radius = 16.0f;
    l->color[0] = 1.0f; l->color[1] = 0.74f; l->color[2] = 0.45f;
    l->intensity = 80.0f;
}

static void building(Ctx *c, const TFeat *f) {
    int n = to_world(c, f, 1);
    if (n < 3) return;
    MeshData *m = &c->b->md;
    unsigned hs = hash_u((unsigned)f->grp + 7u);
    int hip = f->code == BK_HIP;
    float eave = hip ? f->h0 : f->h;
    float fl = facade_layer(f->year, f->h, hs);
    float u = 0;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        wall(m, wx_[i], wz_[i], wx_[j], wz_[j], 0, 0, eave, eave, fl, 1, u);
        u += sqrtf((wx_[j] - wx_[i]) * (wx_[j] - wx_[i]) + (wz_[j] - wz_[i]) * (wz_[j] - wz_[i]));
    }
    add_poly(c->b, wx_, wz_, n);
    if (!hip) {
        flat_poly(m, wx_, wz_, n, eave, (float)L.roof_g);
    } else {
        /* schilddak: rand op goothoogte, kleinere kopie van de plattegrond op de nok */
        static float ix[MAXP], iz[MAXP];
        float cx = 0, cz = 0, k = 0.28f, rise = f->h - eave;
        for (int i = 0; i < n; i++) { cx += wx_[i]; cz += wz_[i]; }
        cx /= n; cz /= n;
        for (int i = 0; i < n; i++) { ix[i] = cx + (wx_[i] - cx) * k; iz[i] = cz + (wz_[i] - cz) * k; }
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            float ex = wx_[j] - wx_[i], ez = wz_[j] - wz_[i], Le = sqrtf(ex * ex + ez * ez);
            if (Le < 0.02f) continue;
            float nx = ez / Le, nz = -ex / Le;
            float run = fabsf((wx_[i] - ix[i]) * nx + (wz_[i] - iz[i]) * nz) + 0.01f;
            V3 rn = v3norm(v3(nx * rise / run, 1.0f, nz * rise / run));
            float nn[3] = {rn.x, rn.y, rn.z};
            float a[3] = {wx_[i] + nx * 0.25f, eave - 0.1f, wz_[i] + nz * 0.25f}, b[3] = {wx_[j] + nx * 0.25f, eave - 0.1f, wz_[j] + nz * 0.25f};
            float cc[3] = {ix[j], f->h, iz[j]}, d[3] = {ix[i], f->h, iz[i]};
            float slope = sqrtf(run * run + rise * rise);
            float ua[2] = {0, 0}, ub[2] = {Le, 0}, uc[2] = {Le * k, -slope}, ud[2] = {0, -slope};
            quad(m, a, b, cc, d, nn, ua, ub, uc, ud, ex / Le, ez / Le, (float)L.roof_t);
        }
        flat_poly(m, ix, iz, n, f->h, (float)L.roof_t);
    }
    c->b->nb++;
}

static int add_name(Built *b, const char *s) {
    if (!s || !*s) return -1;
    int l = (int)strlen(s) + 1;
    if (b->nameslen + l > b->cnames) {
        int nc = b->cnames ? b->cnames * 2 : 1024;
        while (nc < b->nameslen + l) nc *= 2;
        b->names = (char *)realloc(b->names, (size_t)nc);
        b->cnames = nc;
    }
    int at = b->nameslen;
    memcpy(b->names + at, s, (size_t)l);
    b->nameslen += l;
    return at;
}

static void road(Ctx *c, const TFeat *f, int name_at) {
    float w = f->w > 0.5f ? f->w : 4.5f;
    float layer = (float)(f->code == ROAD_BIKE ? L.brick_r : (f->code == ROAD_FOOT ? L.sidewalk : L.asphalt));
    float y = f->code == ROAD_FOOT ? 0.045f : (f->code == ROAD_BIKE ? 0.05f : 0.055f);
    int n = to_world(c, f, 0);
    MeshData *m = &c->b->md;
    float up[3] = {0, 1, 0};
    for (int i = 0; i + 1 < n; i++) {
        float x0 = wx_[i], z0 = wz_[i], x1 = wx_[i + 1], z1 = wz_[i + 1];
        float ex = x1 - x0, ez = z1 - z0, Ls = sqrtf(ex * ex + ez * ez), hw = w * 0.5f;
        if (Ls < 0.05f) continue;
        float nx = -ez / Ls * hw, nz = ex / Ls * hw;
        /* iets langer, zodat bochten dicht zijn */
        float ox = ex / Ls * hw * 0.5f, oz = ez / Ls * hw * 0.5f;
        float a[3] = {x0 - ox + nx, y, z0 - oz + nz}, b[3] = {x0 - ox - nx, y, z0 - oz - nz};
        float cc[3] = {x1 + ox - nx, y, z1 + oz - nz}, d[3] = {x1 + ox + nx, y, z1 + oz + nz};
        float ua[2] = {a[0], a[2]}, ub[2] = {b[0], b[2]}, uc[2] = {cc[0], cc[2]}, ud[2] = {d[0], d[2]};
        quad(m, a, d, cc, b, up, ua, ud, uc, ub, 1, 0, layer);
        if ((f->code == ROAD_CAR || f->code == ROAD_MAIN) && w >= 5.0f && Ls > 6.0f) {   /* middenstreep */
            for (float t = 2.0f; t + 2.0f < Ls; t += 6.0f) {
                float ax = x0 + ex / Ls * t, az = z0 + ez / Ls * t, bx = x0 + ex / Ls * (t + 2.5f), bz = z0 + ez / Ls * (t + 2.5f);
                float sx = -ez / Ls * 0.08f, sz = ex / Ls * 0.08f;
                float p0[3] = {ax + sx, y + 0.008f, az + sz}, p1[3] = {bx + sx, y + 0.008f, bz + sz}, p2[3] = {bx - sx, y + 0.008f, bz - sz}, p3[3] = {ax - sx, y + 0.008f, az - sz};
                float q0[2] = {0, 0}, q1[2] = {1, 0}, q2[2] = {1, 1}, q3[2] = {0, 1};
                quad(m, p0, p3, p2, p1, up, q0, q3, q2, q1, 1, 0, (float)L.white);
            }
        }
        /* lantaarns langs autowegen, om de 32 m, afwisselend links en rechts */
        if (f->code == ROAD_CAR || f->code == ROAD_MAIN)
            for (float t = 10.0f; t < Ls; t += 32.0f) {
                int side = ((int)(t / 32.0f) + i) & 1 ? 1 : -1;
                float px = x0 + ex / Ls * t + (-ez / Ls) * (hw + 1.2f) * side, pz = z0 + ez / Ls * t + (ex / Ls) * (hw + 1.2f) * side;
                float pw = 0.07f;
                float p0[3] = {px - pw, 0, pz}, p1[3] = {px + pw, 0, pz}, p2[3] = {px + pw, 5.6f, pz}, p3[3] = {px - pw, 5.6f, pz};
                float q0[2] = {0, 0}, q1[2] = {0.2f, 0}, q2[2] = {0.2f, -5.6f}, q3[2] = {0, -5.6f};
                float nz1[3] = {0, 0, 1}, nz2[3] = {0, 0, -1}, nx1[3] = {1, 0, 0}, nx2[3] = {-1, 0, 0};
                quad(m, p0, p1, p2, p3, nz1, q0, q1, q2, q3, 1, 0, (float)L.metal);
                float r0[3] = {px + pw, 0, pz - pw}, r1[3] = {px - pw, 0, pz - pw}, r2[3] = {px - pw, 5.6f, pz - pw}, r3[3] = {px + pw, 5.6f, pz - pw};
                quad(m, r0, r1, r2, r3, nz2, q0, q1, q2, q3, -1, 0, (float)L.metal);
                float s0[3] = {px + pw, 0, pz}, s1[3] = {px + pw, 0, pz - pw}, s2[3] = {px + pw, 5.6f, pz - pw}, s3[3] = {px + pw, 5.6f, pz};
                quad(m, s0, s1, s2, s3, nx1, q0, q1, q2, q3, 0, -1, (float)L.metal);
                float t0[3] = {px - pw, 0, pz - pw}, t1[3] = {px - pw, 0, pz}, t2[3] = {px - pw, 5.6f, pz}, t3[3] = {px - pw, 5.6f, pz - pw};
                quad(m, t0, t1, t2, t3, nx2, q0, q1, q2, q3, 0, 1, (float)L.metal);
                add_lamp(c->b, px, pz);
            }
        Built *bb = c->b;
        if (bb->nseg >= bb->cseg) { bb->cseg = bb->cseg ? bb->cseg * 2 : 512; bb->seg = (Seg *)realloc(bb->seg, sizeof(Seg) * (size_t)bb->cseg); }
        Seg *s = &bb->seg[bb->nseg++];
        s->x0 = x0; s->z0 = z0; s->x1 = x1; s->z1 = z1; s->w = w; s->type = f->code; s->name = name_at;
    }
}

/* echte dakvlakken (3D BAG LoD 2.2) worden hier als gewone gebouwen met een plat dak op de hoogste hoogte gebouwd */
static Built *build_tile(const TileData *td, float wx0, float wzS) {
    Built *b = (Built *)calloc(1, sizeof(Built));
    Ctx c = {wx0, wzS, b};
    for (int i = 0; i < td->nt; i++) {
        int n = to_world(&c, &td->t[i], 1);
        if (n < 3) continue;
        int code = td->t[i].code;
        float layer = (float)(code == 1 || code == 2 || code == 6 || code == 7 ? L.grass : (code == 3 || code == 5 ? L.dirt : L.sidewalk));
        flat_poly(&b->md, wx_, wz_, n, 0.012f, layer);
    }
    for (int i = 0; i < td->nw; i++) {
        int n = to_world(&c, &td->w[i], 1);
        if (n < 3) continue;
        flat_poly(&b->md, wx_, wz_, n, 0.03f, (float)L.water);
    }
    int *name_at = (int *)malloc(sizeof(int) * (size_t)(td->nnames > 0 ? td->nnames : 1));
    for (int i = 0; i < td->nnames; i++) name_at[i] = add_name(b, td->names[i]);
    for (int i = 0; i < td->nr; i++) road(&c, &td->r[i], td->r[i].name >= 0 && td->r[i].name < td->nnames ? name_at[td->r[i].name] : -1);
    free(name_at);
    for (int i = 0; i < td->nb; i++) building(&c, &td->b[i]);
    return b;
}

/* ------------------------------------------------------------------ toestand */
enum { S_FREE = 0, S_QUEUED, S_READY };
typedef struct { int state, tx, ty, mesh, batch, src; unsigned gen; Built *b; } Slot;
typedef struct { int kind, slot, tx, ty; unsigned gen; float wx0, wzS; char pc[8]; Built *out; int src, ok; double rx, ry; char err[96]; } Job;

static struct {
    int inited, on;
    char appdata[900];
    double ox, oy;
    char place[96];
    Slot s[NSLOT];
    unsigned gen;
    int ground_mesh, ground_batch;
    int spawn_state;        /* 0 bezig, 1 klaar, -1 fout */
    char err[96];
    int n_pack, n_cache, n_net;
    /* draad */
    SDL_Thread *th;
    SDL_mutex *mu;
    SDL_cond *cv;
    Job *qin[64]; int nin;
    Job *qout[64]; int nout;
    int quit;
} W;

static void tile_path(char *buf, size_t n, int tx, int ty) { snprintf(buf, n, "%snl/%d_%d.t", W.appdata, tx, ty); }

static int fetch_net(int tx, int ty, TileData *td) {
    char url[900];
    double x0 = tx * (double)TILE_M, y0 = ty * (double)TILE_M, x1 = x0 + TILE_M, y1 = y0 + TILE_M;
    char *buf[4] = {0}; long len[4] = {0};
    int bag_pdok = 0;
    nl_url_bag3d_bbox(url, sizeof url, x0, y0, x1, y1);
    if (!nl_http_get(url, &buf[0], &len[0])) {
        nl_url_bagpdok_bbox(url, sizeof url, x0, y0, x1, y1);
        if (nl_http_get(url, &buf[0], &len[0])) bag_pdok = 1;
    }
    static const char *col[3] = {"wegdeel_hartlijn", "waterdeel_vlak", "terrein_vlak"};
    for (int i = 0; i < 3; i++) {
        nl_url_top10_bbox(url, sizeof url, col[i], x0, y0, x1, y1);
        nl_http_get(url, &buf[i + 1], &len[i + 1]);
    }
    int ok = 0;
    if (buf[0] || buf[1])
        ok = td_from_json(x0, y0, buf[0], len[0], bag_pdok, buf[1], len[1], buf[2], len[2], buf[3], len[3], td);
    for (int i = 0; i < 4; i++) free(buf[i]);
    return ok;
}

static void run_job(Job *j) {
    if (j->kind == 1) {   /* postcode via PDOK */
        char url[600];
        nl_url_geocode(url, sizeof url, j->pc);
        char *b = NULL; long n = 0;
        NLGeo g;
        memset(&g, 0, sizeof g);
        j->ok = nl_http_get(url, &b, &n) && nl_parse_geocode(b, n, &g);
        free(b);
        if (j->ok) { j->rx = g.cx; j->ry = g.cy; snprintf(j->err, sizeof j->err, "%s", g.name); }
        else snprintf(j->err, sizeof j->err, "postcode niet gevonden (of geen internet)");
        return;
    }
    TileData td;
    memset(&td, 0, sizeof td);
    const unsigned char *blob; long clen, rawlen;
    int pr = pack_tile(j->tx, j->ty, &blob, &clen, &rawlen);
    j->ok = 0;
    if (pr == 1) {
        unsigned char *raw = (unsigned char *)malloc((size_t)rawlen + 1);
        uLongf rl = (uLongf)rawlen;
        j->ok = raw && uncompress(raw, &rl, blob, (uLong)clen) == Z_OK && td_decode(raw, (long)rl, &td);
        free(raw);
        j->src = 1;
    } else if (pr == 0) {
        j->ok = 1;   /* binnen het pakket, maar geen kaart (zee, buiten de regio) */
        j->src = 1;
    } else {
        char path[1100];
        tile_path(path, sizeof path, j->tx, j->ty);
        size_t n = 0;
        unsigned char *raw = (unsigned char *)util_read_file(path, &n);
        if (raw && td_decode(raw, (long)n, &td)) { j->ok = 1; j->src = 2; }
        free(raw);
        if (!j->ok && fetch_net(j->tx, j->ty, &td)) {
            j->ok = 1; j->src = 3;
            unsigned char *enc = NULL;
            long el = td_encode(&td, &enc);
            if (enc && el > 0) {
                char dir[1000];
                snprintf(dir, sizeof dir, "%snl", W.appdata);
                util_mkdir(dir);
                FILE *f = fopen(path, "wb");
                if (f) { fwrite(enc, 1, (size_t)el, f); fclose(f); }
            }
            free(enc);
        }
    }
    double t0 = util_time();
    if (j->ok) j->out = build_tile(&td, j->wx0, j->wzS);
    log_msg("REAL NL: tegel %d,%d (%s) %d gebouwen, %d wegen, %d vertices in %.0f ms", j->tx, j->ty,
            j->src == 1 ? "pakket" : (j->src == 2 ? "bewaard" : (j->src == 3 ? "internet" : "-")), td.nb, td.nr,
            j->out ? j->out->md.nv : 0, (util_time() - t0) * 1000.0);
    td_free(&td);
}

static int worker(void *arg) {
    (void)arg;
    for (;;) {
        SDL_LockMutex(W.mu);
        while (W.nin == 0 && !W.quit) SDL_CondWait(W.cv, W.mu);
        if (W.quit) { SDL_UnlockMutex(W.mu); return 0; }
        Job *j = W.qin[0];
        memmove(W.qin, W.qin + 1, sizeof(Job *) * (size_t)(W.nin - 1));
        W.nin--;
        SDL_UnlockMutex(W.mu);
        run_job(j);
        SDL_LockMutex(W.mu);
        if (W.nout < 64) W.qout[W.nout++] = j;
        else { built_free(j->out); free(j); }
        SDL_UnlockMutex(W.mu);
    }
}

static int submit(Job *j) {
    int ok = 0;
    SDL_LockMutex(W.mu);
    if (W.nin < 64) { W.qin[W.nin++] = j; ok = 1; SDL_CondSignal(W.cv); }
    SDL_UnlockMutex(W.mu);
    return ok;
}

void nl_init(const char *appdata) {
    if (W.inited) return;
    memset(&W, 0, sizeof W);
    snprintf(W.appdata, sizeof W.appdata, "%s", appdata);
    pack_load();
    L.asphalt = assets_material("asphalt"); L.sidewalk = assets_material("sidewalk");
    L.brick_r = assets_material("brick_red"); L.brick_b = assets_material("brick_brown"); L.brick_y = assets_material("brick_yellow");
    L.concrete = assets_material("concrete"); L.plaster = assets_material("plaster");
    L.roof_t = assets_material("roof_tiles"); L.roof_g = assets_material("roof_gravel");
    L.grass = assets_material("grass"); L.dirt = assets_material("dirt"); L.water = assets_material("water");
    L.white = assets_material("sign_white"); L.metal = assets_material("metal_black"); L.wood = assets_material("wood");
    MeshData empty;
    memset(&empty, 0, sizeof empty);
    for (int i = 0; i < NSLOT; i++) {
        W.s[i].mesh = r_mesh_add(&empty);
        W.s[i].batch = r_batch_dynamic(W.s[i].mesh, 1, R_PASS_ALL);
    }
    MeshData pl;
    memset(&pl, 0, sizeof pl);
    md_plane(&pl, 4);
    W.ground_mesh = r_mesh_add(&pl);
    md_free(&pl);
    W.ground_batch = r_batch_dynamic(W.ground_mesh, 1, R_PASS_GBUF);
    W.mu = SDL_CreateMutex();
    W.cv = SDL_CreateCond();
    W.th = SDL_CreateThread(worker, "nlkaart", NULL);
    W.inited = 1;
}

static void clear_slots(void) {
    for (int i = 0; i < NSLOT; i++) {
        Slot *s = &W.s[i];
        if (s->b) { built_free(s->b); s->b = NULL; }
        s->state = S_FREE;
        r_batch_update(s->batch, NULL, 0);
    }
    r_batch_update(W.ground_batch, NULL, 0);
}

static void begin_at(double rx, double ry, const char *place) {
    clear_slots();
    W.gen++;
    W.on = 1;
    W.ox = rx; W.oy = ry;
    snprintf(W.place, sizeof W.place, "%s", place ? place : "");
    W.spawn_state = 0;
    W.err[0] = 0;
    log_msg("REAL NL: start bij RD %.0f, %.0f (%s)", rx, ry, W.place);
}

void nl_begin_start(int i) {
    if (!P.ok || i < 0 || i >= P.nstart) return;
    const unsigned char *e = P.data + P.start_off + (long)i * 56;
    begin_at((int)rd32(e + 48), (int)rd32(e + 52), (const char *)e);
}

void nl_begin_postcode(const char *pc_in) {
    char pc[8];
    if (!nl_normalize_postcode(pc_in, pc)) { W.on = 1; W.spawn_state = -1; snprintf(W.err, sizeof W.err, "geen geldige postcode (1234AB)"); return; }
    double rx, ry;
    if (pack_postcode(pc, &rx, &ry)) { begin_at(rx, ry, pc); return; }
    clear_slots();
    W.gen++;
    W.on = 1;
    W.spawn_state = 0;
    W.ox = W.oy = 0;
    snprintf(W.place, sizeof W.place, "%s", pc);
    Job *j = (Job *)calloc(1, sizeof(Job));
    j->kind = 1;
    j->gen = W.gen;
    memcpy(j->pc, pc, 7);
    if (!submit(j)) free(j);
}

void nl_end(void) { if (W.on) { clear_slots(); W.on = 0; W.gen++; } }
int nl_active(void) { return W.on; }
const char *nl_place(void) { return W.place; }

static void world_of_tile(int tx, int ty, float *wx0, float *wzS) {
    *wx0 = NL_OFX + (float)(tx * (double)TILE_M - W.ox);
    *wzS = NL_OFZ - (float)(ty * (double)TILE_M - W.oy);
}

static void player_tile(V3 p, int *tx, int *ty) {
    double rx = W.ox + (p.x - NL_OFX), ry = W.oy - (p.z - NL_OFZ);
    *tx = (int)floor(rx / TILE_M);
    *ty = (int)floor(ry / TILE_M);
}

void nl_update(V3 pl) {
    if (!W.on) return;
    /* resultaten van de draad */
    int uploaded = 0;
    for (;;) {
        Job *j = NULL;
        SDL_LockMutex(W.mu);
        if (W.nout > 0 && (uploaded == 0 || W.qout[0]->kind == 1)) {
            j = W.qout[0];
            memmove(W.qout, W.qout + 1, sizeof(Job *) * (size_t)(W.nout - 1));
            W.nout--;
        }
        SDL_UnlockMutex(W.mu);
        if (!j) break;
        if (j->kind == 1) {
            if (j->gen == W.gen) {
                if (j->ok) begin_at(j->rx, j->ry, j->err[0] ? j->err : W.place);
                else { W.spawn_state = -1; snprintf(W.err, sizeof W.err, "%s", j->err); }
            }
            free(j);
            continue;
        }
        Slot *s = &W.s[j->slot];
        if (j->gen == W.gen && s->state == S_QUEUED && s->tx == j->tx && s->ty == j->ty && s->gen == j->gen) {
            if (j->ok && j->out) {
                r_mesh_replace(s->mesh, &j->out->md);
                RInstance in;
                memset(&in, 0, sizeof in);
                in.model = m4_identity();
                in.albedo[0] = in.albedo[1] = in.albedo[2] = 1.0f;
                in.rough = 0.85f;
                in.ao = 1.0f;
                r_batch_update(s->batch, &in, 1);
                s->b = j->out;
                j->out = NULL;
                s->src = j->src;
                if (j->src == 1) W.n_pack++; else if (j->src == 2) W.n_cache++; else W.n_net++;
                uploaded++;
            }
            s->state = S_READY;   /* ook bij mislukken: niet eindeloos opnieuw */
        }
        built_free(j->out);
        free(j);
    }
    if (W.spawn_state != 0 && W.spawn_state != 1 && W.ox == 0) return;
    if (W.ox == 0 && W.oy == 0) return;   /* wacht op de postcode */
    int ptx, pty;
    player_tile(pl, &ptx, &pty);
    /* tegels die te ver weg zijn vrijgeven */
    for (int i = 0; i < NSLOT; i++) {
        Slot *s = &W.s[i];
        if (s->state != S_FREE && (abs(s->tx - ptx) > KEEP_R || abs(s->ty - pty) > KEEP_R)) {
            if (s->b) { built_free(s->b); s->b = NULL; }
            r_batch_update(s->batch, NULL, 0);
            s->state = S_FREE;
        }
    }
    /* ontbrekende tegels aanvragen, dichtstbijzijnde eerst */
    for (int r = 0; r <= LOAD_R; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                if (abs(dx) != r && abs(dy) != r) continue;
                int tx = ptx + dx, ty = pty + dy, have = 0, freei = -1;
                for (int i = 0; i < NSLOT; i++) {
                    if (W.s[i].state != S_FREE && W.s[i].tx == tx && W.s[i].ty == ty) have = 1;
                    if (W.s[i].state == S_FREE && freei < 0) freei = i;
                }
                if (have || freei < 0) continue;
                Job *j = (Job *)calloc(1, sizeof(Job));
                j->kind = 2; j->slot = freei; j->tx = tx; j->ty = ty; j->gen = W.gen;
                world_of_tile(tx, ty, &j->wx0, &j->wzS);
                if (!submit(j)) { free(j); continue; }
                Slot *s = &W.s[freei];
                s->state = S_QUEUED; s->tx = tx; s->ty = ty; s->gen = W.gen; s->b = NULL;
            }
}

int nl_loading(void) {
    int n = 0;
    for (int i = 0; i < NSLOT; i++) if (W.s[i].state == S_QUEUED) n++;
    return n;
}

void nl_prepare(const RCamera *cam) {
    if (!W.on) return;
    RInstance g;
    memset(&g, 0, sizeof g);
    float x = floorf(cam->pos.x / 50.0f) * 50.0f, z = floorf(cam->pos.z / 50.0f) * 50.0f;
    g.model = m4_mul(m4_translate(v3(x, -0.02f, z)), m4_scale(v3(4000, 1, 4000)));
    g.albedo[0] = g.albedo[1] = g.albedo[2] = 0.5f;
    g.rough = 0.95f;
    g.ao = 1.0f;
    g.pattern = L.sidewalk >= 0 ? 100.0f + L.sidewalk : 4.0f;
    r_batch_update(W.ground_batch, &g, 1);
}

/* ------------------------------------------------------------------ vragen over de wereld */
static float seg_dist2(float px, float pz, float x0, float z0, float x1, float z1) {
    float ex = x1 - x0, ez = z1 - z0, l2 = ex * ex + ez * ez;
    float t = l2 > 1e-6f ? clampf(((px - x0) * ex + (pz - z0) * ez) / l2, 0, 1) : 0;
    float dx = px - (x0 + ex * t), dz = pz - (z0 + ez * t);
    return dx * dx + dz * dz;
}

int nl_blocked(float x, float z, float r) {
    if (!W.on) return 0;
    for (int i = 0; i < NSLOT; i++) {
        const Built *b = W.s[i].b;
        if (!b) continue;
        for (int k = 0; k < b->npoly; k++) {
            const Poly *p = &b->poly[k];
            if (x < p->x0 - r || x > p->x1 + r || z < p->z0 - r || z > p->z1 + r) continue;
            int in = 0;
            for (int a = 0, c = p->n - 1; a < p->n; c = a++) {
                float xa = p->xz[a * 2], za = p->xz[a * 2 + 1], xc = p->xz[c * 2], zc = p->xz[c * 2 + 1];
                if ((za > z) != (zc > z) && x < (xc - xa) * (z - za) / (zc - za) + xa) in = !in;
                if (r > 0 && seg_dist2(x, z, xa, za, xc, zc) < r * r) return 1;
            }
            if (in) return 1;
        }
    }
    return 0;
}

const char *nl_street(float x, float z) {
    const char *best = NULL;
    float bd = 16.0f * 16.0f;
    for (int i = 0; i < NSLOT; i++) {
        const Built *b = W.s[i].b;
        if (!b) continue;
        for (int k = 0; k < b->nseg; k++) {
            const Seg *s = &b->seg[k];
            if (s->name < 0) continue;
            float d = seg_dist2(x, z, s->x0, s->z0, s->x1, s->z1);
            if (d < bd) { bd = d; best = b->names + s->name; }
        }
    }
    return best;
}

int nl_spawn(V3 *pos, float *yaw, const char **err) {
    if (!W.on) return -1;
    if (W.spawn_state < 0) { if (err) *err = W.err; return -1; }
    if (W.ox == 0 && W.oy == 0) return 0;
    V3 c = v3(NL_OFX, 0, NL_OFZ);
    int ctx, cty, ready = 0;
    player_tile(c, &ctx, &cty);
    for (int i = 0; i < NSLOT; i++) if (W.s[i].state == S_READY && W.s[i].tx == ctx && W.s[i].ty == cty) ready = 1;
    if (!ready) return 0;
    /* dichtstbijzijnde autoweg bij het startpunt */
    float bd = 1e18f;
    V3 best = c;
    float by = 0;
    for (int i = 0; i < NSLOT; i++) {
        const Built *b = W.s[i].b;
        if (!b) continue;
        for (int k = 0; k < b->nseg; k++) {
            const Seg *s = &b->seg[k];
            if (s->type == ROAD_FOOT || s->type == ROAD_BIKE) continue;
            float mx = (s->x0 + s->x1) * 0.5f, mz = (s->z0 + s->z1) * 0.5f;
            float d = (mx - c.x) * (mx - c.x) + (mz - c.z) * (mz - c.z);
            if (d < bd && !nl_blocked(mx, mz, 1.5f)) { bd = d; best = v3(mx, 0, mz); by = atan2f(s->x1 - s->x0, s->z1 - s->z0); }
        }
    }
    *pos = best;
    *yaw = by;
    W.spawn_state = 1;
    return 1;
}

void nl_lights(RPointLight *out, int *n, int max, float night, V3 cam) {
    if (!W.on || night < 0.05f) return;
    for (int i = 0; i < NSLOT; i++) {
        const Built *b = W.s[i].b;
        if (!b) continue;
        for (int k = 0; k < b->nlamp && *n < max; k++) {
            const RPointLight *l = &b->lamp[k];
            float dx = l->pos[0] - cam.x, dz = l->pos[2] - cam.z;
            if (dx * dx + dz * dz > 160.0f * 160.0f) continue;
            out[*n] = *l;
            out[*n].intensity *= fminf(1.0f, night * 1.2f);
            (*n)++;
        }
    }
}

int nl_roads_near(float x, float z, float radius, float *out, int max) {
    int n = 0;
    for (int i = 0; i < NSLOT && n < max; i++) {
        const Built *b = W.s[i].b;
        if (!b) continue;
        for (int k = 0; k < b->nseg && n < max; k++) {
            const Seg *s = &b->seg[k];
            if (seg_dist2(x, z, s->x0, s->z0, s->x1, s->z1) > radius * radius) continue;
            float *o = out + n * 6;
            o[0] = s->x0; o[1] = s->z0; o[2] = s->x1; o[3] = s->z1; o[4] = s->w; o[5] = (float)s->type;
            n++;
        }
    }
    return n;
}

int nl_buildings_near(float x, float z, float radius, float *out, int max) {
    int n = 0;
    for (int i = 0; i < NSLOT && n < max; i++) {
        const Built *b = W.s[i].b;
        if (!b) continue;
        for (int k = 0; k < b->npoly && n < max; k++) {
            const Poly *p = &b->poly[k];
            if (p->x1 < x - radius || p->x0 > x + radius || p->z1 < z - radius || p->z0 > z + radius) continue;
            for (int a = 0; a < p->n && n < max; a++) {
                int c = (a + 1) % p->n;
                float *o = out + n * 4;
                o[0] = p->xz[a * 2]; o[1] = p->xz[a * 2 + 1]; o[2] = p->xz[c * 2]; o[3] = p->xz[c * 2 + 1];
                n++;
            }
        }
    }
    return n;
}

void nl_stats(int *tiles, int *buildings, int *from_pack, int *from_cache, int *from_net) {
    int t = 0, b = 0;
    for (int i = 0; i < NSLOT; i++) if (W.s[i].b) { t++; b += W.s[i].b->nb; }
    *tiles = t; *buildings = b; *from_pack = W.n_pack; *from_cache = W.n_cache; *from_net = W.n_net;
}
