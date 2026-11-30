/* Testscène voor mijlpaal 1: een straat in "Freebie Heights" met hoge gebouwen, een kruising,
 * een tunnel (eye adaptation), een plein met materiaalbollen en ongeveer 200 lampen.
 * Alles is placeholder-geometrie: echte modellen en textures komen in mijlpaal 2 en 3. */
#include "testscene.h"
#include "../core/jobs.h"
#include "../core/log.h"
#include <stdlib.h>
#include <string.h>

enum { MESH_PLANE, MESH_BOX, MESH_SPHERE, MESH_CYL, MESH_COUNT };

#define MAX_INST 4096
#define MAX_LAMPS 512

static struct {
    MeshData md[MESH_COUNT];
    RInstance *inst[MESH_COUNT];
    int ninst[MESH_COUNT];
    RPointLight lamps[MAX_LAMPS];
    int lamp_kind[MAX_LAMPS];      /* 0 straat, 1 neon, 2 tunnel */
    int nlamps;
    RPointLight frame_lights[MAX_LAMPS];
    JobGroup jobs;
    int uploaded;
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

static void building(unsigned *rng, float x, float z, float w, float d, float h) {
    static const float pal[6][3] = {
        {0.42f, 0.20f, 0.15f}, {0.36f, 0.17f, 0.13f}, {0.50f, 0.47f, 0.43f},
        {0.58f, 0.51f, 0.40f}, {0.26f, 0.26f, 0.28f}, {0.47f, 0.36f, 0.28f}};
    const float *c = pal[rng_next(rng) % 6];
    RInstance *b = box(x, 0, z, w, h, d, c[0], c[1], c[2], 0.85f, 2);
    if (b) b->seed = rng_range(rng, 0, 100);
    /* dakrand en een opbouw op het dak (schaduw + AO op het dak) */
    box(x, h, z, w + 0.4f, 0.6f, d + 0.4f, c[0] * 0.8f, c[1] * 0.8f, c[2] * 0.8f, 0.9f, 4);
    if (rng_f(rng) < 0.7f) box(x + rng_range(rng, -w * 0.2f, w * 0.2f), h + 0.6f, z, w * 0.35f, 3.0f, d * 0.3f, 0.4f, 0.4f, 0.4f, 0.9f, 4);
    /* neon-bord aan de straatkant */
    int nsigns = 1 + (rng_f(rng) < 0.6f);
    for (int sgn = 0; sgn < nsigns; sgn++) {
        static const float neon[5][3] = {{1.0f, 0.15f, 0.55f}, {0.15f, 0.8f, 1.0f}, {0.3f, 1.0f, 0.35f}, {1.0f, 0.55f, 0.1f}, {0.7f, 0.3f, 1.0f}};
        const float *n = neon[rng_next(rng) % 5];
        float side = x > 0 ? -1.0f : 1.0f;
        float fx = x + side * (w * 0.5f + 0.15f);
        float fy = rng_range(rng, 4.0f, 8.0f);
        float fz = z + rng_range(rng, -d * 0.3f, d * 0.3f);
        RInstance *s = box(fx, fy, fz, 0.25f, 1.2f, 3.0f, 0.1f, 0.1f, 0.1f, 0.4f, 0);
        if (s) { s->emis_color[0] = n[0]; s->emis_color[1] = n[1]; s->emis_color[2] = n[2]; s->emissive = -2; }
        lamp(fx + side * 1.2f, fy + 0.6f, fz, 9.0f, n[0], n[1], n[2], 45.0f, 1);
    }
}

static void build_job(void *unused) {
    (void)unused;
    md_plane(&S.md[MESH_PLANE], 8);
    md_box_ground(&S.md[MESH_BOX]);   /* onderkant op y = 0 */
    md_sphere(&S.md[MESH_SPHERE], 48, 24);
    md_cylinder(&S.md[MESH_CYL], 16);
    for (int i = 0; i < MESH_COUNT; i++) S.inst[i] = (RInstance *)calloc(MAX_INST, sizeof(RInstance));

    unsigned rng = 12345u;
    /* grond */
    add(MESH_PLANE, m4_scale(v3(1200, 1, 1200)), 0.17f, 0.17f, 0.16f, 0.95f, 0, 4);
    /* hoofdstraat (z) en dwarsstraat (x) */
    box(0, 0, 90, 16, 0.03f, 520, 0.11f, 0.11f, 0.115f, 0.75f, 1);
    box(0, 0, 0, 320, 0.032f, 16, 0.11f, 0.11f, 0.115f, 0.75f, 1);
    /* stoepen */
    for (int s = -1; s <= 1; s += 2) {
        box(s * 10.5f, 0, -84, 5, 0.15f, 142, 0.5f, 0.49f, 0.46f, 0.8f, 3);
        box(s * 10.5f, 0, 84, 5, 0.15f, 142, 0.5f, 0.49f, 0.46f, 0.8f, 3);
        box(-84, 0, s * 10.5f, 142, 0.15f, 5, 0.5f, 0.49f, 0.46f, 0.8f, 3);
        box(84, 0, s * 10.5f, 142, 0.15f, 5, 0.5f, 0.49f, 0.46f, 0.8f, 3);
    }
    /* middenstreep */
    for (float z = -165; z < 345; z += 6) {
        if (z > -10 && z < 10) continue;
        box(0, 0, z, 0.15f, 0.04f, 3.0f, 0.75f, 0.73f, 0.68f, 0.6f, 0);
    }
    for (float x = -155; x < 155; x += 6) {
        if (x > -10 && x < 10) continue;
        box(x, 0, 0, 3.0f, 0.042f, 0.15f, 0.75f, 0.73f, 0.68f, 0.6f, 0);
    }

    /* gebouwen langs de hoofdstraat: hoog bij de kruising (centrum), lager verder weg */
    for (int s = -1; s <= 1; s += 2) {
        for (int seg = 0; seg < 2; seg++) {
            float z = seg == 0 ? -14.0f : 14.0f, dir = seg == 0 ? -1.0f : 1.0f;
            float zend = seg == 0 ? -150.0f : 145.0f;
            while ((dir < 0 && z > zend) || (dir > 0 && z < zend)) {
                float w = rng_range(&rng, 14, 26), dd = rng_range(&rng, 18, 30);
                if ((dir < 0 && z - w < zend) || (dir > 0 && z + w > zend)) break;   /* niet over het plein/de tunnel */
                float dist = fabsf(z);
                float h = rng_range(&rng, 12, 30) + 70.0f * expf(-dist / 60.0f) * rng_f(&rng);
                building(&rng, s * (13.0f + dd * 0.5f), z + dir * w * 0.5f, dd, w, h);
                z += dir * (w + rng_range(&rng, 0.0f, 1.5f));
            }
        }
        /* langs de dwarsstraat */
        for (int seg = 0; seg < 2; seg++) {
            float x = seg == 0 ? -14.0f - 30.0f : 14.0f + 30.0f, dir = seg == 0 ? -1.0f : 1.0f;
            for (int i = 0; i < 5; i++) {
                float w = rng_range(&rng, 16, 24), dd = rng_range(&rng, 16, 24);
                float h = rng_range(&rng, 10, 26);
                building(&rng, x + dir * w * 0.5f, s * (13.0f + dd * 0.5f), w, dd, h);
                x += dir * (w + 1.0f);
            }
        }
    }

    /* straatlantaarns */
    for (float z = -150; z < 340; z += 18) {
        if (z > -14 && z < 14) continue;
        if (z > 158 && z < 242) continue;   /* in de tunnel hangen eigen lampen */
        street_lamp(8.7f, z, 1);
        street_lamp(-8.7f, z + 9, -1);
    }
    for (float x = -150; x < 150; x += 18) {
        if (x > -16 && x < 16) continue;
        street_lamp(x, 8.7f, 1);
        street_lamp(x + 9, -8.7f, -1);
    }

    /* tunnel (eye adaptation): 80 m lang, donker binnen */
    float tz0 = 160, tz1 = 240;
    box(-9.2f, 0, (tz0 + tz1) * 0.5f, 1.2f, 7.5f, tz1 - tz0, 0.4f, 0.39f, 0.37f, 0.9f, 4);
    box(9.2f, 0, (tz0 + tz1) * 0.5f, 1.2f, 7.5f, tz1 - tz0, 0.4f, 0.39f, 0.37f, 0.9f, 4);
    box(0, 7.5f, (tz0 + tz1) * 0.5f, 19.6f, 1.5f, tz1 - tz0, 0.4f, 0.39f, 0.37f, 0.9f, 4);
    /* heuvel over de tunnel heen */
    box(-40, 0, (tz0 + tz1) * 0.5f, 60, 9.0f, tz1 - tz0, 0.22f, 0.27f, 0.16f, 0.95f, 4);
    box(40, 0, (tz0 + tz1) * 0.5f, 60, 9.0f, tz1 - tz0, 0.22f, 0.27f, 0.16f, 0.95f, 4);
    for (float z = tz0 + 6; z < tz1; z += 12) {
        RInstance *t = box(0, 7.3f, z, 3.0f, 0.15f, 0.4f, 0.9f, 0.8f, 0.6f, 0.3f, 0);
        if (t) { t->emis_color[0] = 1.0f; t->emis_color[1] = 0.6f; t->emis_color[2] = 0.25f; t->emissive = 4.0f; }
        lamp(0, 6.8f, z, 13.0f, 1.0f, 0.6f, 0.25f, 50.0f, 2);
    }

    /* plein met materiaalbollen (ruwheid links -> rechts, onder: metaal) */
    float pz = -175;
    box(0, 0, pz, 60, 0.12f, 40, 0.45f, 0.44f, 0.42f, 0.8f, 3);
    for (int row = 0; row < 2; row++)
        for (int i = 0; i < 7; i++) {
            float rough = 0.05f + 0.95f * i / 6.0f;
            M4 m = m4_mul(m4_translate(v3(-15.0f + i * 5.0f, 1.12f, pz - 4.0f + row * 6.0f)), m4_scale(v3(1, 1, 1)));
            if (row == 0) add(MESH_SPHERE, m, 0.65f, 0.08f, 0.06f, rough, 0.0f, 0);
            else add(MESH_SPHERE, m, 0.95f, 0.72f, 0.38f, rough, 1.0f, 0);
        }
    for (int i = 0; i < 3; i++) {   /* langs de randen van het plein */
        street_lamp(29.0f, pz - 12.0f + i * 12.0f, 1);
        street_lamp(-29.0f, pz - 12.0f + i * 12.0f, -1);
    }
    /* kisten en een bank voor schaduw en AO */
    box(14, 0.12f, pz + 8, 1.2f, 1.2f, 1.2f, 0.45f, 0.32f, 0.2f, 0.8f, 0);
    box(15.3f, 0.12f, pz + 8.3f, 1.2f, 1.2f, 1.2f, 0.45f, 0.32f, 0.2f, 0.8f, 0);
    box(14.6f, 1.32f, pz + 8.1f, 1.2f, 1.2f, 1.2f, 0.45f, 0.32f, 0.2f, 0.8f, 0);
    box(-14, 0.12f, pz + 9, 4.0f, 0.5f, 1.0f, 0.3f, 0.2f, 0.12f, 0.7f, 0);
    M4 col = m4_mul(m4_translate(v3(20, 0.12f, pz - 8)), m4_scale(v3(0.6f, 12.0f, 0.6f)));
    add(MESH_CYL, col, 0.7f, 0.7f, 0.68f, 0.6f, 0, 4);

    log_msg("testscène: %d+%d+%d+%d objecten, %d lampen", S.ninst[0], S.ninst[1], S.ninst[2], S.ninst[3], S.nlamps);
}

void testscene_start(void) {
    memset(&S, 0, sizeof S);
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
    S.uploaded = 1;
}

int testscene_lamp_count(void) { return S.nlamps; }

/* ------------------------------------------------------------------ tijd van de dag */
typedef struct { V3 sun, sun_col, zen, hor, gnd, fog; float fog_d, night; } Tod;

static const Tod TODS[3] = {
    /* dag: zon hoog, warm wit, lichte blauwgrijze waas */
    {{0.42f, 0.72f, 0.55f}, {8.5f, 7.9f, 6.9f}, {0.26f, 0.45f, 0.88f}, {0.62f, 0.70f, 0.82f}, {0.30f, 0.28f, 0.25f}, {0.50f, 0.57f, 0.66f}, 0.0020f, 0.0f},
    /* schemer: lage oranje zon, ramen gaan aan */
    {{-0.85f, 0.10f, 0.30f}, {5.0f, 2.4f, 1.1f}, {0.12f, 0.17f, 0.36f}, {0.95f, 0.52f, 0.30f}, {0.12f, 0.10f, 0.09f}, {0.55f, 0.42f, 0.38f}, 0.0045f, 0.65f},
    /* nacht: zwak blauw maanlicht, alle lampen aan */
    {{0.30f, 0.60f, -0.50f}, {0.10f, 0.12f, 0.17f}, {0.004f, 0.007f, 0.018f}, {0.025f, 0.030f, 0.045f}, {0.008f, 0.008f, 0.010f}, {0.030f, 0.034f, 0.045f}, 0.0060f, 1.0f},
};

void testscene_lighting(float tod, RLighting *L) {
    tod = clampf(tod, 0.0f, 2.0f);
    int a = tod >= 1.0f ? 1 : 0;
    float t = tod - (float)a;
    if (a == 1 && t >= 1.0f) { a = 1; t = 1.0f; }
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
    /* lampen staan alleen aan als het donker genoeg is (overdag: geen kosten) */
    int k = 0;
    if (night > 0.05f) {
        for (int i = 0; i < S.nlamps; i++) {
            RPointLight l = S.lamps[i];
            if (S.lamp_kind[i] != 2) l.intensity *= smoothf(0.05f, 0.9f, night);
            S.frame_lights[k++] = l;
        }
    } else {
        for (int i = 0; i < S.nlamps; i++)
            if (S.lamp_kind[i] == 2) S.frame_lights[k++] = S.lamps[i];   /* tunnel altijd aan */
    }
    *n = k;
    return S.frame_lights;
}
