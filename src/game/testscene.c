/* Testscène (mijlpaal 1-2): een stuk Freebie Heights met echte gebouwmodellen uit Blender, getextureerde
 * straten en stoepen, een kruising, een tunnel (eye adaptation), een plein met materiaalbollen en ~160 lampen.
 * De echte wijk (Old Giveaway) komt in mijlpaal 5. */
#include "testscene.h"
#include "shops.h"
#include "roads.h"
#include "../nl/nlworld.h"
#include "../assets/assets.h"
#include "../core/jobs.h"
#include "../core/log.h"
#include "../core/util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MESH_PLANE, MESH_BOX, MESH_SPHERE, MESH_CYL, MESH_COUNT };

#define MAX_INST 12288
#define MAX_LAMPS 1024
#define MAX_PLACE 4096
#define MAX_SOLID 64
#define MAX_KIND 96

typedef struct { char name[48], kind[16]; float w, d; } BKind;
typedef struct { int kind; M4 m; V3 c; float hx, hz; } Place;

static struct {
    MeshData md[MESH_COUNT];
    RInstance *inst[MESH_COUNT];
    int ninst[MESH_COUNT];
    RPointLight lamps[MAX_LAMPS];
    int lamp_kind[MAX_LAMPS];      /* 0 straat, 1 neon, 2 tunnel */
    int nlamps;
    RPointLight frame_lights[MAX_LAMPS];
    BKind kinds[MAX_KIND];
    int nkinds;
    Place place[MAX_PLACE];
    int nplace;
    int model_of_kind[MAX_KIND];
    int batch_view[MAX_KIND][3], batch_shadow[MAX_KIND][2];
    RInstance *tmp;
    JobGroup jobs;
    int uploaded;
    float solid[MAX_SOLID][4];   /* losse blokken (casino, kademuur): x, z, halve breedtes */
    int nsolid;
    V3 cam;
    int m_water;
    int m_asphalt, m_sidewalk, m_concrete, m_grass, m_metal;
} S;

static RInstance *add(int mesh, M4 model, float r, float g, float b, float rough, float metal, int pattern) {
    if (S.ninst[mesh] >= MAX_INST) return NULL;
    RInstance *o = &S.inst[mesh][S.ninst[mesh]++];
    memset(o, 0, sizeof *o);
    o->model = model;
    o->albedo[0] = r; o->albedo[1] = g; o->albedo[2] = b;
    o->rough = rough;
    o->metal = metal;
    o->pattern = (float)pattern;
    o->ao = 1.0f;
    o->seed = (float)(S.ninst[mesh] % 97);
    return o;
}

/* doos die op de grond staat: midden (x, z), maten (sx, sy, sz), onderkant op y0 */
static RInstance *box(float x, float y0, float z, float sx, float sy, float sz, float r, float g, float b, float rough, int pat) {
    M4 m = m4_mul(m4_translate(v3(x, y0, z)), m4_scale(v3(sx, sy, sz)));   /* mesh staat al op y = 0 */
    return add(MESH_BOX, m, r, g, b, rough, 0, pat);
}

/* getextureerde doos (materiaal-laag, wereldprojectie) */
static RInstance *tbox(float x, float y0, float z, float sx, float sy, float sz, int layer, int fallback_pat) {
    return box(x, y0, z, sx, sy, sz, 0.5f, 0.5f, 0.5f, 0.8f, layer >= 0 ? 100 + layer : fallback_pat);
}

static void lamp(float x, float y, float z, float radius, float r, float g, float b, float inten, int kind) {
    if (S.nlamps >= MAX_LAMPS) return;
    RPointLight *l = &S.lamps[S.nlamps];
    l->pos[0] = x; l->pos[1] = y; l->pos[2] = z;
    l->radius = radius;
    l->color[0] = r; l->color[1] = g; l->color[2] = b;
    l->intensity = inten;
    S.lamp_kind[S.nlamps++] = kind;
}

static void street_lamp(float x, float z, float side) {
    M4 pole = m4_mul(m4_translate(v3(x, 0.15f, z)), m4_scale(v3(0.09f, 6.0f, 0.09f)));
    add(MESH_CYL, pole, 0.12f, 0.12f, 0.13f, 0.45f, 0.9f, 0);
    RInstance *arm = box(x - side * 0.6f, 6.0f, z, 1.3f, 0.12f, 0.12f, 0.12f, 0.12f, 0.13f, 0.5f, 0);
    if (arm) arm->metal = 0.9f;
    RInstance *head = box(x - side * 1.1f, 5.85f, z, 0.5f, 0.15f, 0.3f, 0.9f, 0.85f, 0.7f, 0.3f, 0);
    if (head) { head->emis_color[0] = 1.0f; head->emis_color[1] = 0.75f; head->emis_color[2] = 0.45f; head->emissive = -1; }
    lamp(x - side * 1.1f, 5.6f, z, 16.0f, 1.0f, 0.72f, 0.42f, 90.0f, 0);
}

/* neon-bord aan de gevel; fx = gevelvlak, side = richting naar de straat (x) */
static void neon_sign(unsigned *rng, float fx, float z, float side, float halfw) {
    static const float neon[5][3] = {{1.0f, 0.15f, 0.55f}, {0.15f, 0.8f, 1.0f}, {0.3f, 1.0f, 0.35f}, {1.0f, 0.55f, 0.1f}, {0.7f, 0.3f, 1.0f}};
    const float *n = neon[rng_next(rng) % 5];
    float fy = rng_range(rng, 5.0f, 9.0f);
    float fz = z + rng_range(rng, -halfw * 0.6f, halfw * 0.6f);
    RInstance *s = box(fx + side * 0.2f, fy, fz, 0.2f, 1.1f, 2.6f, 0.1f, 0.1f, 0.1f, 0.4f, 0);
    if (s) { s->emis_color[0] = n[0]; s->emis_color[1] = n[1]; s->emis_color[2] = n[2]; s->emissive = -0.35f; }
    lamp(fx + side * 1.3f, fy + 0.55f, fz, 9.0f, n[0], n[1], n[2], 45.0f, 1);
}

static int pick_kind(unsigned *rng, float dist) {
    const char *want = dist < 45 ? (rng_f(rng) < 0.6f ? "tower" : "office")
                     : dist < 95 ? (rng_f(rng) < 0.5f ? "office" : "walkup")
                     : (rng_f(rng) < 0.55f ? "walkup" : "rowhouse");
    int cand[MAX_KIND], n = 0;
    for (int i = 0; i < S.nkinds; i++)
        if (strcmp(S.kinds[i].kind, want) == 0) cand[n++] = i;
    if (n == 0) return S.nkinds > 0 ? (int)(rng_next(rng) % (unsigned)S.nkinds) : -1;
    return cand[rng_next(rng) % (unsigned)n];
}

/* gebouwen langs een straat: van 'from' naar 'to' langs de as; 'side' = kant; 'face' = draaiing (radialen) */
static void row_of_buildings(unsigned *rng, int along_z, float from, float to, float front, float side, float face) {
    float dir = to > from ? 1.0f : -1.0f;
    float t = from;
    while (1) {
        float dist = fabsf(t);
        int k = pick_kind(rng, dist);
        if (k < 0 || S.nplace >= MAX_PLACE) return;
        BKind *bk = &S.kinds[k];
        float w = bk->w, d = bk->d;
        if ((dir > 0 && t + w > to) || (dir < 0 && t - w < to)) return;
        float mid = t + dir * w * 0.5f;
        float off = front + d * 0.5f;
        V3 c = along_z ? v3(side * off, 0, mid) : v3(mid, 0, side * off);
        Place *p = &S.place[S.nplace++];
        p->kind = k;
        p->m = m4_mul(m4_translate(c), m4_rot_y(face));
        p->c = c;
        p->hx = along_z ? d * 0.5f : w * 0.5f;
        p->hz = along_z ? w * 0.5f : d * 0.5f;
        if (rng_f(rng) < 0.6f && strcmp(bk->kind, "rowhouse") != 0) {
            if (along_z) neon_sign(rng, side * front, mid, -side, w * 0.5f);
        }
        t += dir * (w + rng_range(rng, 0.2f, 1.2f));
    }
}

/* rij gebouwen langs een straat op positie 'base' (x of z van de middellijn); flavor: 0 = naar afstand,
 * 1 = torens/kantoren (Freebie Heights), 2 = walk-ups/rijtjeshuizen (Raffle Row) */
static int pick_flavor(unsigned *rng, float dist, int flavor) {
    if (flavor == 1) return pick_kind(rng, rng_f(rng) < 0.7f ? 10.0f : 60.0f);
    if (flavor == 2) return pick_kind(rng, rng_f(rng) < 0.3f ? 60.0f : 150.0f);
    return pick_kind(rng, dist);
}

static void row_at(unsigned *rng, int along_z, float from, float to, float base, float front, float side, float face, int flavor) {
    float dir = to > from ? 1.0f : -1.0f;
    float t = from;
    while (1) {
        int k = pick_flavor(rng, fabsf(t) * 0.5f + fabsf(base) * 0.5f, flavor);
        if (k < 0 || S.nplace >= MAX_PLACE) return;
        BKind *bk = &S.kinds[k];
        float w = bk->w, d = bk->d;
        if ((dir > 0 && t + w > to) || (dir < 0 && t - w < to)) return;
        float mid = t + dir * w * 0.5f;
        float off = base + side * (front + d * 0.5f);
        V3 c = along_z ? v3(off, 0, mid) : v3(mid, 0, off);
        Place *p = &S.place[S.nplace++];
        p->kind = k;
        p->m = m4_mul(m4_translate(c), m4_rot_y(face));
        p->c = c;
        p->hx = along_z ? d * 0.5f : w * 0.5f;
        p->hz = along_z ? w * 0.5f : d * 0.5f;
        if (along_z && rng_f(rng) < 0.45f && strcmp(bk->kind, "rowhouse") != 0) neon_sign(rng, base + side * front, mid, -side, w * 0.5f);
        t += dir * (w + rng_range(rng, 0.2f, 1.2f));
    }
}

static void solid(float x, float z, float hx, float hz) {
    if (S.nsolid >= MAX_SOLID) return;
    S.solid[S.nsolid][0] = x; S.solid[S.nsolid][1] = z; S.solid[S.nsolid][2] = hx; S.solid[S.nsolid][3] = hz;
    S.nsolid++;
}

static void read_kinds(void) {
    char p[1024];
    char *txt = util_read_file(util_path("data/models/buildings.txt", p, sizeof p), NULL);
    if (!txt) return;
    char *s = txt;
    while (*s && S.nkinds < MAX_KIND) {
        BKind *k = &S.kinds[S.nkinds];
        int used = 0;
        if (sscanf(s, "%47s %15s %f %f%n", k->name, k->kind, &k->w, &k->d, &used) == 4) S.nkinds++;
        char *nl = strchr(s, '\n');
        if (!nl) break;
        s = nl + 1;
    }
    free(txt);
    txt = util_read_file(util_path("data/models/props.txt", p, sizeof p), NULL);
    if (!txt) return;
    s = txt;
    while (*s && S.nkinds < MAX_KIND) {
        BKind *k = &S.kinds[S.nkinds];
        int used = 0;
        if (sscanf(s, "%47s %15s%n", k->name, k->kind, &used) == 2) { k->w = k->d = 0.6f; S.nkinds++; }
        char *nl = strchr(s, '\n');
        if (!nl) break;
        s = nl + 1;
    }
    free(txt);
}

static int kind_of(const char *name) {
    for (int i = 0; i < S.nkinds; i++)
        if (strcmp(S.kinds[i].name, name) == 0) return i;
    return -1;
}

/* los object (boom/prop) neerzetten; r = botsstraal (0 = loopt erdoor) */
static int place(const char *name, float x, float y, float z, float yaw, float r) {
    int k = kind_of(name);
    if (k < 0 || S.nplace >= MAX_PLACE) return 0;
    Place *p = &S.place[S.nplace++];
    p->kind = k;
    p->c = v3(x, y, z);
    p->m = m4_mul(m4_translate(p->c), m4_rot_y(yaw));
    p->hx = p->hz = r;
    return 1;
}

/* lantaarnpaal (model) met het licht aan het eind van de arm; yaw = richting van de arm */
static void lamp_post(float x, float z, float yaw) {
    if (!place("prop_lamppost", x, 0.15f, z, yaw, 0.15f)) { street_lamp(x, z, sinf(yaw) < 0 ? 1.0f : -1.0f); return; }
    lamp(x + sinf(yaw) * 1.1f, 5.65f, z + cosf(yaw) * 1.1f, 16.0f, 1.0f, 0.72f, 0.42f, 90.0f, 0);
}

static void build_job(void *unused) {
    (void)unused;
    md_plane(&S.md[MESH_PLANE], 8);
    md_box_ground(&S.md[MESH_BOX]);
    md_sphere(&S.md[MESH_SPHERE], 48, 24);
    md_cylinder(&S.md[MESH_CYL], 16);
    for (int i = 0; i < MESH_COUNT; i++) S.inst[i] = (RInstance *)calloc(MAX_INST, sizeof(RInstance));
    read_kinds();

    unsigned rng = 12345u;
    /* grond */
    RInstance *g = add(MESH_PLANE, m4_scale(v3(1200, 1, 1200)), 0.5f, 0.5f, 0.5f, 0.95f, 0, S.m_concrete >= 0 ? 100 + S.m_concrete : 4);
    if (g) g->albedo[0] = g->albedo[1] = g->albedo[2] = 0.42f;
    /* hoofdstraat (z) en dwarsstraat (x) */
    tbox(0, 0, 90, 16, 0.03f, 520, S.m_asphalt, 1);
    tbox(0, 0, 0, 400, 0.032f, 16, S.m_asphalt, 1);
    /* stoepen */
    for (int s = -1; s <= 1; s += 2) {
        tbox(s * 10.5f, 0, -84, 5, 0.15f, 142, S.m_sidewalk, 3);
        tbox(s * 10.5f, 0, 84, 5, 0.15f, 142, S.m_sidewalk, 3);
        tbox(-84, 0, s * 10.5f, 142, 0.15f, 5, S.m_sidewalk, 3);
        tbox(84, 0, s * 10.5f, 142, 0.15f, 5, S.m_sidewalk, 3);
        tbox(171, 0, s * 10.5f, 32, 0.15f, 5, S.m_sidewalk, 3);
        tbox(-171, 0, s * 10.5f, 32, 0.15f, 5, S.m_sidewalk, 3);
    }
    /* wegmarkering */
    for (float z = -165; z < 345; z += 6) {
        if (z > -10 && z < 10) continue;
        box(0, 0, z, 0.15f, 0.04f, 3.0f, 0.75f, 0.73f, 0.68f, 0.6f, 0);
    }
    for (float x = -187; x < 187; x += 6) {
        if (x > -10 && x < 10) continue;
        box(x, 0, 0, 3.0f, 0.042f, 0.15f, 0.75f, 0.73f, 0.68f, 0.6f, 0);
    }

    /* plassen op de weg (spiegelen via SSR; echte regen komt in mijlpaal 7) */
    for (int i = 0; i < 26; i++) {
        float px = rng_range(&rng, -6.5f, 6.5f), pzz = rng_range(&rng, -140.0f, 140.0f);
        if (i < 6) { px = rng_range(&rng, -4.0f, 4.0f); pzz = rng_range(&rng, -34.0f, -14.0f); }
        /* onregelmatige vorm: een paar overlappende ellipsen */
        int parts = 2 + (int)(rng_next(&rng) % 3);
        for (int k = 0; k < parts; k++) {
            float ox = rng_range(&rng, -0.9f, 0.9f), oz = rng_range(&rng, -0.7f, 0.7f);
            M4 m = m4_mul(m4_translate(v3(px + ox, 0.031f + 0.0005f * k, pzz + oz)), m4_mul(m4_rot_y(rng_range(&rng, 0, 3.0f)),
                          m4_scale(v3(rng_range(&rng, 0.4f, 1.3f), 0.004f, rng_range(&rng, 0.3f, 0.9f)))));
            add(MESH_SPHERE, m, 0.015f, 0.016f, 0.018f, 0.03f, 0.0f, 0);
        }
    }

    /* gebouwen (echte modellen): voorkant naar de straat */
    const float H = SGB_PI * 0.5f;
    for (int s = -1; s <= 1; s += 2) {
        float face_z = s > 0 ? -H : H;                 /* +x-kant kijkt naar -x, -x-kant naar +x */
        row_of_buildings(&rng, 1, -14.0f, -150.0f, 13.0f, (float)s, face_z);
        row_of_buildings(&rng, 1, 14.0f, 145.0f, 13.0f, (float)s, face_z);
        float face_x = s > 0 ? SGB_PI : 0.0f;          /* +z-kant kijkt naar -z */
        row_of_buildings(&rng, 0, -44.0f, -150.0f, 13.0f, (float)s, face_x);
        row_of_buildings(&rng, 0, 44.0f, 150.0f, 13.0f, (float)s, face_x);
    }

    /* ---- de ring: Raffle Road, Freebie Heights Ave, Dock Road, Jackpot Avenue (zie roads.c) */
    for (int r = 2; r < NROADS; r++) {
        const Road *Rd = &ROADS[r];
        float mid = (Rd->a0 + Rd->a1) * 0.5f, len = Rd->a1 - Rd->a0 + 16.0f;
        if (Rd->axis == 0) tbox(Rd->c, 0, mid, 16, 0.031f, len, S.m_asphalt, 1);
        else tbox(mid, 0, Rd->c, len, 0.033f, 16, S.m_asphalt, 1);
        /* stukken tussen de kruisingen */
        float cuts[8];
        int nc = 0;
        cuts[nc++] = Rd->a0 - 8.0f;
        for (int q = 0; q < NROADS; q++) {
            const Road *Q = &ROADS[q];
            if (Q->axis == Rd->axis || Rd->c < Q->a0 - 1 || Rd->c > Q->a1 + 1 || Q->c < Rd->a0 - 1 || Q->c > Rd->a1 + 1) continue;
            if (nc < 7) cuts[nc++] = Q->c;
        }
        cuts[nc++] = Rd->a1 + 8.0f;
        for (int i = 0; i < nc; i++)   /* sorteren */
            for (int j = i + 1; j < nc; j++) if (cuts[j] < cuts[i]) { float tmp = cuts[i]; cuts[i] = cuts[j]; cuts[j] = tmp; }
        for (int i = 0; i + 1 < nc; i++) {
            float s0 = cuts[i] + (i == 0 ? 0.0f : 13.0f), s1 = cuts[i + 1] - (i + 2 == nc ? 0.0f : 13.0f);
            if (s1 - s0 < 4.0f) continue;
            float sm = (s0 + s1) * 0.5f, sl = s1 - s0;
            for (int s = -1; s <= 1; s += 2) {
                int docks = Rd->c < -230.0f && Rd->axis == 1 && s < 0;   /* zuidkant van Dock Road: de kade */
                if (Rd->axis == 0) tbox(Rd->c + s * 10.5f, 0, sm, 5, 0.15f, sl, S.m_sidewalk, 3);
                else tbox(sm, 0, Rd->c + s * 10.5f, sl, 0.15f, 5, S.m_sidewalk, 3);
                /* lantaarns om de 30 m */
                for (float a = s0 + 8.0f; a < s1 - 4.0f; a += 30.0f) {
                    if (Rd->axis == 0) lamp_post(Rd->c + s * 8.7f, a + (s > 0 ? 0 : 15), s > 0 ? -SGB_PI * 0.5f : SGB_PI * 0.5f);
                    else lamp_post(a + (s > 0 ? 0 : 15), Rd->c + s * 8.7f, s > 0 ? SGB_PI : 0.0f);
                }
                if (docks) continue;
                /* gebouwen; Raffle Road = rijtjeshuizen, Freebie Heights Ave = torens */
                int flavor = Rd->axis == 0 ? (Rd->c < 0 ? 2 : 1) : 0;
                float b0 = s0 + 1.0f, b1 = s1 - 1.0f;
                if (Rd->axis == 1 && Rd->c < -230.0f && b0 < 35.0f && b1 > -35.0f) {   /* plein openhouden */
                    if (b0 < -35.0f) row_at(&rng, 0, b0, -35.0f, Rd->c, 13.0f, (float)s, s > 0 ? SGB_PI : 0.0f, flavor);
                    if (b1 > 35.0f) row_at(&rng, 0, 35.0f, b1, Rd->c, 13.0f, (float)s, s > 0 ? SGB_PI : 0.0f, flavor);
                    continue;
                }
                if (Rd->axis == 0) row_at(&rng, 1, b0, b1, Rd->c, 13.0f, (float)s, s > 0 ? -H : H, flavor);
                else row_at(&rng, 0, b0, b1, Rd->c, 13.0f, (float)s, s > 0 ? SGB_PI : 0.0f, flavor);
            }
        }
        /* wegmarkering */
        for (float a = Rd->a0; a < Rd->a1; a += 6.0f) {
            int near_x = 0;
            for (int i = 1; i + 1 < nc; i++) if (fabsf(a - cuts[i]) < 10.0f) near_x = 1;
            if (near_x) continue;
            if (Rd->axis == 0) box(Rd->c, 0, a, 0.15f, 0.04f, 3.0f, 0.75f, 0.73f, 0.68f, 0.6f, 0);
            else box(a, 0, Rd->c, 3.0f, 0.042f, 0.15f, 0.75f, 0.73f, 0.68f, 0.6f, 0);
        }
    }
    /* verkeerslichten op alle kruisingen buiten het midden */
    for (int r = 0; r < NROADS; r++)
        for (int q = 0; q < NROADS; q++) {
            const Road *A = &ROADS[r], *B = &ROADS[q];
            if (A->axis != 0 || B->axis != 1) continue;
            if (A->c < B->a0 - 1 || A->c > B->a1 + 1 || B->c < A->a0 - 1 || B->c > A->a1 + 1) continue;
            if (A->c == 0.0f && B->c == 0.0f) continue;   /* midden: hieronder al */
            float x = A->c, z = B->c;
            place("prop_traffic_light", x + 8.8f, 0.15f, z - 8.8f, -SGB_PI * 0.5f, 0.2f);
            place("prop_traffic_light", x - 8.8f, 0.15f, z + 8.8f, SGB_PI * 0.5f, 0.2f);
            place("prop_traffic_light", x + 8.8f, 0.15f, z + 8.8f, SGB_PI, 0.2f);
            place("prop_traffic_light", x - 8.8f, 0.15f, z - 8.8f, 0.0f, 0.2f);
        }

    /* ---- FREEBIE HEIGHTS (zuidoost): torens in het blok */
    for (int s = -1; s <= 1; s += 2) {
        row_at(&rng, 0, 52.0f, 172.0f, -105.0f, 0.5f, (float)s, s > 0 ? SGB_PI : 0.0f, 1);
        row_at(&rng, 0, 52.0f, 172.0f, -165.0f, 0.5f, (float)s, s > 0 ? SGB_PI : 0.0f, 1);
    }
    /* ---- RAFFLE ROW (zuidwest): rijtjeshuizen en walk-ups */
    for (int s = -1; s <= 1; s += 2) {
        row_at(&rng, 0, -52.0f, -172.0f, -105.0f, 0.5f, (float)s, s > 0 ? SGB_PI : 0.0f, 2);
        row_at(&rng, 0, -52.0f, -172.0f, -165.0f, 0.5f, (float)s, s > 0 ? SGB_PI : 0.0f, 2);
    }

    /* ---- PRIZE DOCKS (zuid): kade, containers, kranen, water */
    {
        tbox(0, 0, -263.0f, 440.0f, 0.16f, 26.0f, S.m_concrete, 4);              /* kade */
        tbox(0, -0.6f, DOCKS_Z - 0.4f, 440.0f, 0.78f, 0.8f, S.m_concrete, 4);   /* kademuur */
        RInstance *w = box(0, -0.3f, DOCKS_Z - 300.0f, 1400.0f, 0.32f, 600.0f, 0.02f, 0.035f, 0.04f, 0.04f, 0);
        if (w && S.m_water >= 0) { w->pattern = 100.0f + S.m_water; }
        solid(0, DOCKS_Z - 300.0f, 700.0f, 299.0f);
        unsigned cr = 4711u;
        static const float cc[6][3] = {{0.55f, 0.12f, 0.08f}, {0.08f, 0.25f, 0.45f}, {0.15f, 0.4f, 0.2f}, {0.7f, 0.5f, 0.1f}, {0.4f, 0.4f, 0.42f}, {0.6f, 0.25f, 0.1f}};
        for (float x = -185.0f; x < 185.0f; x += 7.0f) {
            if (fabsf(x) < 30.0f || fabsf(fabsf(x) - 100.0f) < 10.0f) continue;   /* doorgangen */
            int stack = 1 + (int)(rng_next(&cr) % 3);
            for (int k = 0; k < stack; k++) {
                const float *c = cc[rng_next(&cr) % 6];
                RInstance *ct = box(x, 0.16f + k * 2.6f, -262.0f, 2.45f, 2.6f, 6.1f, c[0], c[1], c[2], 0.55f, 0);
                if (ct) ct->metal = 0.6f;
            }
            solid(x, -262.0f, 1.3f, 3.1f);
            if (S.nsolid >= MAX_SOLID - 8) break;
        }
        for (int k = 0; k < 3; k++) {   /* kranen */
            float x = -120.0f + k * 115.0f;
            for (int l = 0; l < 4; l++) {
                float lx = x + (l & 1 ? 5.0f : -5.0f), lz = -268.0f + (l & 2 ? 6.0f : -6.0f);
                RInstance *leg = box(lx, 0.16f, lz, 0.8f, 24.0f, 0.8f, 0.75f, 0.55f, 0.1f, 0.5f, 0);
                if (leg) leg->metal = 0.8f;
            }
            RInstance *beam = box(x, 24.0f, -275.0f, 2.0f, 2.0f, 48.0f, 0.75f, 0.55f, 0.1f, 0.5f, 0);
            if (beam) beam->metal = 0.8f;
            box(x, 26.0f, -262.0f, 6.0f, 3.5f, 6.0f, 0.2f, 0.2f, 0.22f, 0.6f, 0);
            lamp(x, 23.0f, -268.0f, 30.0f, 1.0f, 0.9f, 0.7f, 140.0f, 0);
            RInstance *rl = box(x, 26.0f, -299.0f, 0.4f, 0.4f, 0.4f, 1.0f, 0.1f, 0.1f, 0.3f, 0);
            if (rl) { rl->emis_color[0] = 1.0f; rl->emis_color[1] = 0.05f; rl->emis_color[2] = 0.05f; rl->emissive = 6.0f; }
        }
        for (float x = -190.0f; x < 190.0f; x += 12.0f) box(x, 0.16f, DOCKS_Z + 0.8f, 0.35f, 0.5f, 0.35f, 0.08f, 0.08f, 0.09f, 0.5f, 0);   /* bolders */
    }

    /* ---- BONUS PARK (noordoost) */
    {
        float cx = (PARK_X0 + PARK_X1) * 0.5f, cz = (PARK_Z0 + PARK_Z1) * 0.5f;
        tbox(cx, 0, cz, PARK_X1 - PARK_X0, 0.06f, PARK_Z1 - PARK_Z0, S.m_grass, 4);
        tbox(cx, 0, cz, 3.0f, 0.075f, PARK_Z1 - PARK_Z0, S.m_sidewalk, 3);    /* paden */
        tbox(cx, 0, cz, PARK_X1 - PARK_X0, 0.074f, 3.0f, S.m_sidewalk, 3);
        RInstance *pond = box(cx + 18.0f, 0.0f, cz + 40.0f, 22.0f, 0.08f, 16.0f, 0.03f, 0.05f, 0.06f, 0.03f, 0);
        if (pond && S.m_water >= 0) pond->pattern = 100.0f + S.m_water;
        solid(cx + 18.0f, cz + 40.0f, 10.5f, 7.5f);
        unsigned pr = 99u;
        static const char *pt[] = {"tree_oak_0", "tree_oak_1", "tree_linden_0", "tree_linden_1", "tree_pine_0"};
        for (int i = 0; i < 70; i++) {
            float x = rng_range(&pr, PARK_X0 + 4.0f, PARK_X1 - 4.0f), z = rng_range(&pr, PARK_Z0 + 4.0f, PARK_Z1 - 4.0f);
            if (fabsf(x - cx) < 4.0f || fabsf(z - cz) < 4.0f) continue;
            if (fabsf(x - cx - 18.0f) < 14.0f && fabsf(z - cz - 40.0f) < 11.0f) continue;
            place(pt[rng_next(&pr) % 5], x, 0.06f, z, rng_range(&pr, 0, 6.28f), 0.4f);
        }
        for (int i = 0; i < 8; i++) {
            place("prop_bench", cx + 2.6f, 0.07f, PARK_Z0 + 15.0f + i * 20.0f, -SGB_PI * 0.5f, 0.3f);
            if (i % 2 == 0) lamp_post(cx - 2.2f, PARK_Z0 + 10.0f + i * 20.0f, SGB_PI * 0.5f);
        }
    }

    /* ---- JACKPOT CASINO (noordwest): goud en neon */
    {
        float cx = -105.0f, cz = 150.0f;
        tbox(cx, 0, cz, 120.0f, 0.04f, 110.0f, S.m_asphalt, 1);                 /* parkeerterrein */
        box(cx, 0.0f, cz + 15.0f, 70.0f, 26.0f, 44.0f, 0.06f, 0.05f, 0.05f, 0.35f, 0);
        solid(cx, cz + 15.0f, 35.5f, 22.5f);
        for (int k = 0; k < 5; k++) {   /* gouden banden */
            RInstance *b = box(cx, 3.0f + k * 5.0f, cz - 7.1f, 70.4f, 0.5f, 0.3f, 0.9f, 0.7f, 0.2f, 0.25f, 0);
            if (b) { b->metal = 1.0f; b->emis_color[0] = 1.0f; b->emis_color[1] = 0.55f; b->emis_color[2] = 0.08f; b->emissive = 0.35f; }
        }
        RInstance *sign = box(cx, 27.0f, cz - 5.0f, 40.0f, 6.0f, 1.0f, 0.1f, 0.1f, 0.1f, 0.3f, 0);
        if (sign) { sign->emis_color[0] = 1.0f; sign->emis_color[1] = 0.62f; sign->emis_color[2] = 0.1f; sign->emissive = 0.9f; }
        lamp(cx, 26.0f, cz - 12.0f, 40.0f, 1.0f, 0.65f, 0.2f, 90.0f, 1);
        RInstance *door = box(cx, 0.0f, cz - 7.3f, 10.0f, 4.0f, 0.4f, 0.9f, 0.6f, 0.2f, 0.3f, 0);
        if (door) { door->emis_color[0] = 1.0f; door->emis_color[1] = 0.5f; door->emis_color[2] = 0.15f; door->emissive = 0.6f; }
        for (int i = 0; i < 6; i++) lamp_post(cx - 50.0f + i * 20.0f, cz - 40.0f, 0.0f);
        for (int i = 0; i < 10; i++)   /* parkeervakken */
            box(cx - 45.0f + i * 10.0f, 0.0f, cz - 30.0f, 0.15f, 0.045f, 5.0f, 0.8f, 0.8f, 0.75f, 0.6f, 0);
    }

    /* straatlantaarns */
    for (float z = -150; z < 340; z += 18) {
        if (z > -14 && z < 14) continue;
        if (z > 158 && z < 242) continue;
        lamp_post(8.7f, z, -SGB_PI * 0.5f);
        lamp_post(-8.7f, z + 9, SGB_PI * 0.5f);
    }
    for (float x = -150; x < 150; x += 18) {
        if (x > -16 && x < 16) continue;
        lamp_post(x, 8.7f, SGB_PI);
        lamp_post(x + 9, -8.7f, 0.0f);
    }

    /* tunnel: 80 m lang, donker binnen */
    float tz0 = 160, tz1 = 240;
    tbox(-9.2f, 0, (tz0 + tz1) * 0.5f, 1.2f, 7.5f, tz1 - tz0, S.m_concrete, 4);
    tbox(9.2f, 0, (tz0 + tz1) * 0.5f, 1.2f, 7.5f, tz1 - tz0, S.m_concrete, 4);
    tbox(0, 7.5f, (tz0 + tz1) * 0.5f, 19.6f, 1.5f, tz1 - tz0, S.m_concrete, 4);
    tbox(-40, 0, (tz0 + tz1) * 0.5f, 60, 9.0f, tz1 - tz0, S.m_grass, 4);
    tbox(40, 0, (tz0 + tz1) * 0.5f, 60, 9.0f, tz1 - tz0, S.m_grass, 4);
    for (float z = tz0 + 6; z < tz1; z += 12) {
        RInstance *t = box(0, 7.3f, z, 3.0f, 0.15f, 0.4f, 0.9f, 0.8f, 0.6f, 0.3f, 0);
        if (t) { t->emis_color[0] = 1.0f; t->emis_color[1] = 0.6f; t->emis_color[2] = 0.25f; t->emissive = 4.0f; }
        lamp(0, 6.8f, z, 13.0f, 1.0f, 0.6f, 0.25f, 50.0f, 2);
    }

    /* plein met materiaalbollen (ruwheid links -> rechts, achter: metaal) */
    float pz = -175;
    tbox(0, 0, pz, 60, 0.12f, 40, S.m_sidewalk, 3);
    for (int row = 0; row < 2; row++)
        for (int i = 0; i < 7; i++) {
            float rough = 0.05f + 0.95f * i / 6.0f;
            M4 m = m4_translate(v3(-15.0f + i * 5.0f, 1.12f, pz - 4.0f + row * 6.0f));
            if (row == 0) add(MESH_SPHERE, m, 0.65f, 0.08f, 0.06f, rough, 0.0f, 0);
            else add(MESH_SPHERE, m, 0.95f, 0.72f, 0.38f, rough, 1.0f, 0);
        }
    for (int i = 0; i < 3; i++) {
        lamp_post(29.0f, pz - 12.0f + i * 12.0f, -SGB_PI * 0.5f);
        lamp_post(-29.0f, pz - 12.0f + i * 12.0f, SGB_PI * 0.5f);
    }
    box(14, 0.12f, pz + 8, 1.2f, 1.2f, 1.2f, 0.45f, 0.32f, 0.2f, 0.8f, 0);
    box(15.3f, 0.12f, pz + 8.3f, 1.2f, 1.2f, 1.2f, 0.45f, 0.32f, 0.2f, 0.8f, 0);
    box(14.6f, 1.32f, pz + 8.1f, 1.2f, 1.2f, 1.2f, 0.45f, 0.32f, 0.2f, 0.8f, 0);
    box(-14, 0.12f, pz + 9, 4.0f, 0.5f, 1.0f, 0.3f, 0.2f, 0.12f, 0.7f, 0);
    M4 col = m4_mul(m4_translate(v3(20, 0.12f, pz - 8)), m4_scale(v3(0.6f, 12.0f, 0.6f)));
    add(MESH_CYL, col, 0.5f, 0.5f, 0.5f, 0.6f, 0, S.m_concrete >= 0 ? 100 + S.m_concrete : 4);

    /* bomen langs de stoepen (tussen de lantaarns) en rond het plein */
    static const char *treesn[] = {"tree_linden_0", "tree_linden_1", "tree_oak_0", "tree_oak_1"};
    int ti = 0;
    for (float z = -133; z < 150; z += 24) {
        if (fabsf(z) < 16) continue;
        place(treesn[ti++ % 4], 11.9f, 0.15f, z, rng_range(&rng, 0, 6.28f), 0.35f);
        place(treesn[ti++ % 4], -11.9f, 0.15f, z + 12, rng_range(&rng, 0, 6.28f), 0.35f);
    }
    for (float x = -140; x < 140; x += 24) {
        if (fabsf(x) < 18) continue;
        if (fabsf(x + 6) > 15) place(treesn[ti++ % 4], x + 6, 0.15f, 11.9f, rng_range(&rng, 0, 6.28f), 0.35f);
        if (fabsf(x + 18) > 15) place(treesn[ti++ % 4], x + 18, 0.15f, -11.9f, rng_range(&rng, 0, 6.28f), 0.35f);
    }
    for (int i = 0; i < 10; i++) {
        float a = i / 10.0f * 6.28f;
        const char *tn = i % 3 == 0 ? "tree_pine_0" : (i % 3 == 1 ? "tree_oak_1" : "tree_linden_0");
        place(tn, 24.0f * cosf(a) * 1.05f, 0.12f, pz + 15.0f * sinf(a), rng_range(&rng, 0, 6.28f), 0.4f);
    }
    /* straatmeubilair */
    for (float z = -126; z < 140; z += 48) {
        if (fabsf(z) < 20) continue;
        place("prop_bench", 12.3f, 0.15f, z, -SGB_PI * 0.5f, 0.3f);
        place("prop_bin", 12.4f, 0.15f, z + 1.6f, 0, 0.3f);
        place("prop_bench", -12.3f, 0.15f, z + 20, SGB_PI * 0.5f, 0.3f);
        place("prop_bin", -12.4f, 0.15f, z + 21.6f, 0, 0.3f);
        place("prop_hydrant", 8.6f, 0.15f, z + 7, 0, 0.2f);
        place("prop_hydrant", -8.6f, 0.15f, z + 31, 0, 0.2f);
        place("prop_bike_rack", 12.2f, 0.15f, z + 30, SGB_PI * 0.5f, 0.0f);
        place("prop_street_sign", 8.9f, 0.15f, z + 14, 0, 0.1f);
    }
    place("prop_bus_stop", 11.6f, 0.15f, -62.0f, -SGB_PI * 0.5f, 0.0f);
    place("prop_phone_booth", -12.2f, 0.15f, -40.0f, SGB_PI * 0.5f, 0.5f);
    place("prop_phone_booth", 12.2f, 0.15f, 54.0f, -SGB_PI * 0.5f, 0.5f);
    place("prop_kiosk", -18.0f, 0.12f, pz + 12.0f, 0.3f, 1.3f);
    place("prop_dumpster", 40.0f, 0.15f, -11.5f, 0, 1.0f);
    place("prop_dumpster", -60.0f, 0.15f, 11.6f, SGB_PI, 1.0f);
    for (int i = 0; i < 6; i++) {
        place("prop_planter", -26.0f + i * 10.0f, 0.12f, pz - 18.5f, 0, 0.8f);
        place("prop_fence", -26.0f + i * 10.0f + 5.0f, 0.12f, pz - 19.5f, 0, 0.0f);
    }
    /* verkeerslichten op de hoeken van de kruising, arm boven de rijbaan */
    place("prop_traffic_light", 8.8f, 0.15f, -8.8f, -SGB_PI * 0.5f, 0.2f);
    place("prop_traffic_light", -8.8f, 0.15f, 8.8f, SGB_PI * 0.5f, 0.2f);
    place("prop_traffic_light", 8.8f, 0.15f, 8.8f, SGB_PI, 0.2f);
    place("prop_traffic_light", -8.8f, 0.15f, -8.8f, 0.0f, 0.2f);

    /* winkels: bord boven de deur, gloeiende deurmarkering, interieur ver buiten de stad */
    int m_wood = assets_material("wood"), m_plaster = assets_material("plaster"), m_metal = assets_material("metal_black");
    for (int i = 0; i < SH_COUNT; i++) {
        const ShopDef *d = &SHOPS[i];
        float side = sinf(d->door_yaw) < 0 ? 1.0f : -1.0f;   /* +1: winkel aan de +x-kant */
        if (shops_drive_in(i)) {
            /* drive-in garage aan de dwarsstraat (open kant naar de straat) */
            float gx = d->door.x, s = d->door.z < 0 ? -1.0f : 1.0f, z0 = d->door.z;
            tbox(gx, 0, z0 + s * 10.5f, 9.0f, 5.0f, 0.4f, S.m_concrete, 4);
            tbox(gx - 4.4f, 0, z0 + s * 7.0f, 0.4f, 5.0f, 7.0f, S.m_concrete, 4);
            tbox(gx + 4.4f, 0, z0 + s * 7.0f, 0.4f, 5.0f, 7.0f, S.m_concrete, 4);
            tbox(gx, 5.0f, z0 + s * 7.0f, 9.2f, 0.4f, 7.4f, S.m_concrete, 4);
            RInstance *sg = box(gx, 5.4f, z0 + s * 3.4f, 6.0f, 1.0f, 0.2f, 0.1f, 0.1f, 0.1f, 0.4f, 0);
            if (sg) { sg->emis_color[0] = d->r; sg->emis_color[1] = d->g; sg->emis_color[2] = d->b; sg->emissive = 2.5f; }
            RInstance *mk = box(gx, 0.03f, z0, 4.0f, 0.02f, 4.0f, 0.2f, 0.2f, 0.2f, 0.5f, 0);
            if (mk) { mk->emis_color[0] = d->r; mk->emis_color[1] = d->g; mk->emis_color[2] = d->b; mk->emissive = 0.6f; }
            lamp(gx, 4.2f, z0 + s * 7.0f, 9.0f, 1.0f, 0.85f, 0.95f, 40.0f, 2);
            continue;
        }
        float fx = d->door.x + side * 0.6f;
        RInstance *sg = box(fx, 3.0f, d->door.z, 0.25f, 0.7f, 3.2f, 0.1f, 0.1f, 0.1f, 0.4f, 0);
        if (sg) { sg->emis_color[0] = d->r; sg->emis_color[1] = d->g; sg->emis_color[2] = d->b; sg->emissive = 3.0f; }
        RInstance *mk = box(d->door.x, 0.155f, d->door.z, 1.0f, 0.01f, 1.0f, 0.2f, 0.2f, 0.2f, 0.5f, 0);
        if (mk) { mk->emis_color[0] = 1.0f; mk->emis_color[1] = 0.85f; mk->emis_color[2] = 0.3f; mk->emissive = 0.8f; }
        lamp(fx - side * 1.2f, 3.2f, d->door.z, 6.0f, d->r, d->g, d->b, 25.0f, 2);
        /* interieur: 12 x 10 x 3,5 m */
        V3 c = d->room;
        tbox(c.x, -0.1f, c.z, 12.0f, 0.1f, 10.0f, i == SH_MART || i == SH_BURGER || i == SH_BANK ? S.m_sidewalk : m_wood, 3);
        tbox(c.x, 3.5f, c.z, 12.0f, 0.15f, 10.0f, m_plaster, 4);
        tbox(c.x - 6.0f, 0, c.z, 0.2f, 3.5f, 10.0f, m_plaster, 4);
        tbox(c.x + 6.0f, 0, c.z, 0.2f, 3.5f, 10.0f, m_plaster, 4);
        tbox(c.x, 0, c.z - 5.0f, 12.0f, 3.5f, 0.2f, m_plaster, 4);
        tbox(c.x - 3.5f, 0, c.z + 5.0f, 5.0f, 3.5f, 0.2f, m_plaster, 4);
        tbox(c.x + 3.5f, 0, c.z + 5.0f, 5.0f, 3.5f, 0.2f, m_plaster, 4);
        tbox(c.x, 2.6f, c.z + 5.0f, 2.0f, 0.9f, 0.2f, m_plaster, 4);
        /* accentstrook in de huiskleur en de toonbank */
        box(c.x, 2.9f, c.z - 4.85f, 11.6f, 0.4f, 0.05f, d->r, d->g, d->b, 0.4f, 0);
        tbox(c.x, 0, c.z - 1.9f, 6.0f, 1.05f, 0.8f, m_wood, 0);
        box(c.x, 1.05f, c.z - 1.9f, 6.1f, 0.05f, 0.9f, 0.15f, 0.15f, 0.15f, 0.2f, 0);
        RInstance *mb = box(c.x, 2.2f, c.z - 4.85f, 3.0f, 0.7f, 0.05f, 0.1f, 0.1f, 0.1f, 0.3f, 0);   /* menubord / logo */
        if (mb) { mb->emis_color[0] = d->r; mb->emis_color[1] = d->g; mb->emis_color[2] = d->b; mb->emissive = 2.0f; }
        /* schappen langs de zijmuren met "producten" in kleur */
        unsigned r2 = 777u + (unsigned)i * 31u;
        for (int sd = -1; sd <= 1; sd += 2)
            for (int k = 0; k < 4; k++) {
                float sz = c.z - 3.0f + k * 1.9f;
                tbox(c.x + sd * 5.5f, 0, sz, 0.7f, 2.2f, 1.6f, m_metal, 0);
                for (int lv = 0; lv < 4; lv++)
                    for (int q = 0; q < 4; q++) {
                        float pr = rng_f(&r2);
                        float col[3] = {0.3f + 0.6f * pr, 0.2f + 0.6f * rng_f(&r2), 0.2f + 0.6f * rng_f(&r2)};
                        if (i == SH_ARMS) { col[0] = col[1] = col[2] = 0.05f; }
                        if (i == SH_BLING) { col[0] = 0.9f; col[1] = 0.75f; col[2] = 0.3f; }
                        RInstance *it = box(c.x + sd * 5.25f, 0.25f + lv * 0.5f, sz - 0.6f + q * 0.4f, 0.25f, 0.28f, 0.3f, col[0], col[1], col[2], 0.5f, 0);
                        if (it && i == SH_BLING) it->metal = 1.0f;
                    }
            }
        if (i == SH_MART)   /* gangpad met schappen en koelingen */
            for (int k = -1; k <= 1; k += 2) {
                tbox(c.x + k * 1.8f, 0, c.z + 1.8f, 0.8f, 1.6f, 3.6f, m_metal, 0);
                RInstance *fr = box(c.x + k * 1.8f, 1.6f, c.z + 1.8f, 0.85f, 0.05f, 3.6f, 0.8f, 0.9f, 1.0f, 0.1f, 0);
                if (fr) { fr->emis_color[0] = 0.6f; fr->emis_color[1] = 0.8f; fr->emis_color[2] = 1.0f; fr->emissive = 1.2f; }
            }
        if (i == SH_BURGER)
            for (int k = 0; k < 3; k++) {
                tbox(c.x - 3.0f + k * 3.0f, 0, c.z + 2.2f, 1.0f, 0.75f, 1.0f, m_wood, 0);
                tbox(c.x - 3.0f + k * 3.0f + 0.8f, 0, c.z + 2.2f, 0.4f, 0.45f, 0.4f, m_metal, 0);
                tbox(c.x - 3.0f + k * 3.0f - 0.8f, 0, c.z + 2.2f, 0.4f, 0.45f, 0.4f, m_metal, 0);
            }
        if (i == SH_GYM)
            for (int k = 0; k < 3; k++) {
                tbox(c.x - 2.5f + k * 2.5f, 0, c.z + 2.0f, 0.6f, 0.45f, 1.8f, m_metal, 0);
                M4 bar = m4_mul(m4_translate(v3(c.x - 2.5f + k * 2.5f - 0.9f, 1.1f, c.z + 2.0f)), m4_mul(m4_rot_y(0), m4_scale(v3(1.8f, 0.03f, 0.03f))));
                add(MESH_BOX, bar, 0.6f, 0.6f, 0.6f, 0.3f, 1.0f, 0);
            }
        if (i == SH_BANK) {   /* kluisdeur in de achterwand */
            M4 vd = m4_trs_q(v3(c.x + 3.5f, 1.4f, c.z - 4.8f), q_axis(v3(1, 0, 0), SGB_PI * 0.5f), v3(1.2f, 0.25f, 1.2f));
            RInstance *vt = add(MESH_CYL, vd, 0.55f, 0.56f, 0.58f, 0.25f, 1.0f, 0);
            (void)vt;
            tbox(c.x - 2.0f, 0, c.z + 2.0f, 2.4f, 1.0f, 0.6f, m_wood, 0);
        }
        if (i == SH_DEALER || i == SH_BIKES) {   /* showroomvloer met podium */
            RInstance *pd = box(c.x, 0.0f, c.z + 2.0f, 4.5f, 0.2f, 2.5f, 0.8f, 0.8f, 0.82f, 0.15f, 0);
            if (pd) { pd->emis_color[0] = d->r; pd->emis_color[1] = d->g; pd->emis_color[2] = d->b; pd->emissive = 0.4f; }
        }
        if (i == SH_HOME) {   /* bank, tafel, bed, tv */
            tbox(c.x - 3.0f, 0, c.z + 2.5f, 2.6f, 0.75f, 0.95f, m_wood, 0);
            box(c.x - 3.0f, 0.45f, c.z + 2.5f, 2.5f, 0.35f, 0.9f, 0.25f, 0.28f, 0.35f, 0.9f, 0);
            tbox(c.x - 3.0f, 0, c.z + 0.6f, 1.2f, 0.45f, 0.7f, m_wood, 0);
            box(c.x + 3.2f, 0.0f, c.z + 2.0f, 2.0f, 0.55f, 2.4f, 0.85f, 0.85f, 0.88f, 0.9f, 0);
            RInstance *tv = box(c.x - 3.0f, 1.0f, c.z - 4.85f, 1.8f, 1.0f, 0.06f, 0.02f, 0.02f, 0.03f, 0.2f, 0);
            if (tv) { tv->emis_color[0] = 0.2f; tv->emis_color[1] = 0.35f; tv->emis_color[2] = 0.6f; tv->emissive = 1.0f; }
        }
        if (i == SH_DRIP)
            for (int k = 0; k < 6; k++) {
                float col[3] = {rng_f(&r2), rng_f(&r2), rng_f(&r2)};
                box(c.x - 2.5f + k, 0.4f, c.z + 2.0f, 0.5f, 1.2f, 0.08f, col[0], col[1], col[2], 0.9f, 0);
            }
        lamp(c.x - 2.5f, 3.2f, c.z, 9.0f, 1.0f, 0.92f, 0.82f, 55.0f, 2);
        lamp(c.x + 2.5f, 3.2f, c.z, 9.0f, 1.0f, 0.92f, 0.82f, 55.0f, 2);
        RInstance *dm = box(c.x, 0.005f, c.z + 4.3f, 1.0f, 0.01f, 1.0f, 0.2f, 0.2f, 0.2f, 0.5f, 0);
        if (dm) { dm->emis_color[0] = 0.3f; dm->emis_color[1] = 1.0f; dm->emis_color[2] = 0.4f; dm->emissive = 0.8f; }
    }

    log_msg("testscène: %d gebouwen (%d soorten), %d losse objecten, %d lampen", S.nplace, S.nkinds,
            S.ninst[0] + S.ninst[1] + S.ninst[2] + S.ninst[3], S.nlamps);
}

void testscene_start(void) {
    memset(&S, 0, sizeof S);
    S.m_asphalt = assets_material("asphalt");
    S.m_sidewalk = assets_material("sidewalk");
    S.m_concrete = assets_material("concrete");
    S.m_grass = assets_material("grass");
    S.m_water = assets_material("water");
    S.m_metal = assets_material("metal_black");
    job_push(&S.jobs, build_job, NULL);
}

int testscene_ready(void) { return job_done(&S.jobs); }

void testscene_upload(void) {
    if (S.uploaded) return;
    for (int i = 0; i < MESH_COUNT; i++) {
        int m = r_mesh_add(&S.md[i]);
        if (S.ninst[i] > 0) r_batch_add(m, S.inst[i], S.ninst[i]);
        md_free(&S.md[i]);
        free(S.inst[i]);
        S.inst[i] = NULL;
    }
    /* per gebouwsoort: 3 LOD-batches voor het beeld en 2 voor de schaduw (elke frame gevuld) */
    for (int k = 0; k < S.nkinds; k++) {
        int mi = assets_find_model(S.kinds[k].name);
        S.model_of_kind[k] = mi;
        const AssetModel *am = assets_model(mi);
        for (int l = 0; l < 3; l++) S.batch_view[k][l] = am && am->mesh[l] >= 0 ? r_batch_dynamic(am->mesh[l], MAX_PLACE, R_PASS_GBUF) : -1;
        for (int l = 0; l < 2; l++) S.batch_shadow[k][l] = am && am->mesh[l + 1] >= 0 ? r_batch_dynamic(am->mesh[l + 1], MAX_PLACE, R_PASS_SHADOW) : -1;
    }
    S.tmp = (RInstance *)calloc((size_t)MAX_PLACE * 5, sizeof(RInstance));
    S.uploaded = 1;
}

/* ------------------------------------------------------------------ per frame: LOD + culling */
typedef struct { float a, b, c, d; } Plane;

static void frustum(const M4 *vp, Plane pl[6]) {
    const float *m = vp->m;
    for (int i = 0; i < 3; i++)
        for (int s = 0; s < 2; s++) {
            float sg = s ? -1.0f : 1.0f;
            Plane *p = &pl[i * 2 + s];
            p->a = m[3] + sg * m[i];
            p->b = m[7] + sg * m[4 + i];
            p->c = m[11] + sg * m[8 + i];
            p->d = m[15] + sg * m[12 + i];
            float l = sqrtf(p->a * p->a + p->b * p->b + p->c * p->c);
            p->a /= l; p->b /= l; p->c /= l; p->d /= l;
        }
}

void testscene_update(const RCamera *cam, float shadow_dist) {
    S.cam = cam->pos;
    if (!S.uploaded) return;
    M4 vp = m4_mul(cam->proj, cam->view);
    Plane pl[6];
    frustum(&vp, pl);
    for (int k = 0; k < S.nkinds; k++) {
        const AssetModel *am = assets_model(S.model_of_kind[k]);
        if (!am) continue;
        RInstance *lists[5];
        int cnt[5] = {0};
        for (int i = 0; i < 5; i++) lists[i] = S.tmp + i * MAX_PLACE;
        V3 lc = v3scale(v3add(am->bmin, am->bmax), 0.5f);
        for (int i = 0; i < S.nplace; i++) {
            Place *p = &S.place[i];
            if (p->kind != k) continue;
            V3 c = m4_mulp(p->m, lc);
            float dist = v3len(v3sub(c, cam->pos)) - am->radius;
            if (dist < 0) dist = 0;
            RInstance in;
            memset(&in, 0, sizeof in);
            in.model = p->m;
            in.albedo[0] = in.albedo[1] = in.albedo[2] = 0.5f;
            in.rough = 0.8f;
            in.ao = 1.0f;
            if (S.kinds[k].kind[0] == 'p' || S.kinds[k].kind[0] == 't') {
                in.pattern = 9.0f;
                /* verkeerslicht: arm langs x regelt het verkeer langs z (seed 0), arm langs z het verkeer langs x (seed 1) */
                in.seed = fabsf(p->m.m[8]) > 0.5f ? 0.0f : 1.0f;
            }
            in.seed = (float)(i % 97);
            int vis = 1;
            for (int j = 0; j < 6 && vis; j++)
                if (pl[j].a * c.x + pl[j].b * c.y + pl[j].c * c.z + pl[j].d < -am->radius) vis = 0;
            if (vis) {
                int l = dist < 70.0f ? 0 : (dist < 220.0f ? 1 : 2);
                lists[l][cnt[l]++] = in;
            }
            if (dist < shadow_dist) {
                int l = dist < 90.0f ? 0 : 1;
                lists[3 + l][cnt[3 + l]++] = in;
            }
        }
        for (int l = 0; l < 3; l++) r_batch_update(S.batch_view[k][l], lists[l], cnt[l]);
        for (int l = 0; l < 2; l++) r_batch_update(S.batch_shadow[k][l], lists[3 + l], cnt[3 + l]);
    }
}

int testscene_lamp_count(void) { return S.nlamps; }

int testscene_blocked(float x, float z, float r) {
    if (x > NL_OFX * 0.5f) return nl_blocked(x, z, r);   /* REAL NL ligt ver weg */
    for (int i = 0; i < S.nsolid; i++)
        if (fabsf(x - S.solid[i][0]) < S.solid[i][2] + r && fabsf(z - S.solid[i][1]) < S.solid[i][3] + r) return 1;
    for (int i = 0; i < S.nplace; i++) {
        const Place *p = &S.place[i];
        if (fabsf(x - p->c.x) < p->hx + r && fabsf(z - p->c.z) < p->hz + r) return 1;
    }
    /* winkelinterieurs: muren en toonbank */
    for (int i = 0; i < SH_COUNT; i++) {
        if (shops_drive_in(i)) continue;
        V3 c = SHOPS[i].room;
        float dx = fabsf(x - c.x), dz = z - c.z;
        if (dx < 7.0f && fabsf(dz) < 6.0f) {
            if (dx > 5.6f - r || dz < -4.7f + r || (dz > 4.7f - r && dx > 0.9f)) return 1;
            if (dx < 3.0f + r && fabsf(dz + 1.9f) < 0.4f + r) return 1;
            if (dx > 4.9f - r && fabsf(dz) < 4.0f) return 1;   /* schappen */
        }
    }
    /* tunnelwanden */
    if (z > 160 && z < 240 && fabsf(fabsf(x) - 9.2f) < 0.6f + r) return 1;
    return 0;
}

/* ------------------------------------------------------------------ tijd van de dag */
typedef struct { V3 sun, sun_col, zen, hor, gnd, fog; float fog_d, night; } Tod;

static const Tod TODS[3] = {
    {{0.42f, 0.72f, 0.55f}, {8.5f, 7.9f, 6.9f}, {0.26f, 0.45f, 0.88f}, {0.62f, 0.70f, 0.82f}, {0.30f, 0.28f, 0.25f}, {0.50f, 0.57f, 0.66f}, 0.0020f, 0.0f},
    {{-0.85f, 0.10f, 0.30f}, {5.0f, 2.4f, 1.1f}, {0.12f, 0.17f, 0.36f}, {0.95f, 0.52f, 0.30f}, {0.12f, 0.10f, 0.09f}, {0.55f, 0.42f, 0.38f}, 0.0045f, 0.65f},
    {{0.30f, 0.60f, -0.50f}, {0.10f, 0.12f, 0.17f}, {0.004f, 0.007f, 0.018f}, {0.025f, 0.030f, 0.045f}, {0.008f, 0.008f, 0.010f}, {0.030f, 0.034f, 0.045f}, 0.0060f, 1.0f},
};

void testscene_lighting(float tod, RLighting *L) {
    tod = clampf(tod, 0.0f, 2.0f);
    int a = tod >= 1.0f ? 1 : 0;
    float t = tod - (float)a;
    const Tod *A = &TODS[a], *B = &TODS[a + 1 > 2 ? 2 : a + 1];
    L->sun_dir = v3norm(v3lerp(A->sun, B->sun, t));
    L->sun_color = v3lerp(A->sun_col, B->sun_col, t);
    L->sky_zenith = v3lerp(A->zen, B->zen, t);
    L->sky_horizon = v3lerp(A->hor, B->hor, t);
    L->ground = v3lerp(A->gnd, B->gnd, t);
    L->fog_color = v3lerp(A->fog, B->fog, t);
    L->fog_density = lerpf(A->fog_d, B->fog_d, t);
    L->fog_falloff = 0.018f;
    L->night = lerpf(A->night, B->night, t);
    L->sun_size = 0.025f;
}

const RPointLight *testscene_lights(float night, int *n) {
    int k = 0;
    if (night > 0.05f) {
        for (int i = 0; i < S.nlamps; i++) {
            RPointLight l = S.lamps[i];
            float dx = l.pos[0] - S.cam.x, dz = l.pos[2] - S.cam.z;
            if (dx * dx + dz * dz > 170.0f * 170.0f) continue;   /* ver weg: valt toch weg in de mist */
            if (S.lamp_kind[i] != 2) l.intensity *= smoothf(0.05f, 0.9f, night);
            S.frame_lights[k++] = l;
        }
    } else {
        for (int i = 0; i < S.nlamps; i++)
            if (S.lamp_kind[i] == 2) S.frame_lights[k++] = S.lamps[i];
    }
    *n = k;
    return S.frame_lights;
}

int testscene_footprints(float *out, int max) {
    int n = 0;
    for (int i = 0; i < S.nplace && n < max; i++) {
        const Place *p = &S.place[i];
        if (S.kinds[p->kind].kind[0] == 'p' || S.kinds[p->kind].kind[0] == 't') continue;   /* geen props/bomen */
        out[n * 4] = p->c.x; out[n * 4 + 1] = p->c.z; out[n * 4 + 2] = p->hx; out[n * 4 + 3] = p->hz;
        n++;
    }
    for (int i = 0; i < S.nsolid && n < max; i++) {
        if (S.solid[i][2] > 300.0f) continue;
        out[n * 4] = S.solid[i][0]; out[n * 4 + 1] = S.solid[i][1]; out[n * 4 + 2] = S.solid[i][2]; out[n * 4 + 3] = S.solid[i][3];
        n++;
    }
    return n;
}
