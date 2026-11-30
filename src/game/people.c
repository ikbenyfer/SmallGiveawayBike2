#include "people.h"
#include "../anim/anim.h"
#include "../assets/assets.h"
#include "../core/log.h"
#include "testscene.h"
#include <stdlib.h>
#include <string.h>

#define MAX_PEOPLE 160
#define MAX_HUM 24
#define BATCH_CAP 96

typedef struct {
    int model;            /* index in assets */
    int hair;
    V3 pos;
    float yaw, vy;
    float target_speed;
    int dir;              /* voetgangers: +1 / -1 langs de stoep */
    float lane_x, lane_z0, lane_z1;
    int along_x;          /* voetganger loopt langs de x-as (dwarsstraat) */
    float skin, hairc, code;
    float shirt[3], pants[3];
    AnimState an;
    float flee_t, down_t, down_ang;
    V3 flee_dir;
} Person;

static struct {
    Person p[MAX_PEOPLE];
    int n;                /* p[0] = speler */
    int hum[MAX_HUM];     /* asset-indices van mensen */
    int nhum;
    AnimRig rig[MAX_HUM];
    int batch[MAX_HUM][3], hbatch[MAX_HUM][ASSET_HAIRS];
    RInstance *lists;
    float *rows;
    float cam_yaw, cam_pitch;
    int ready;
} P;

static float ground_y(float x, float z) {
    float ax = fabsf(x), az = fabsf(z);
    if (z < -155 && z > -195 && ax < 30) return 0.12f;      /* plein */
    if (ax < 8.0f || az < 8.0f) return 0.03f;              /* rijbaan */
    if (ax < 13.0f || az < 13.0f) return 0.15f;            /* stoep */
    return 0.0f;
}

static void random_look(Person *q, unsigned *rng, char sex) {
    static const float shirts[10][3] = {{0.75f, 0.75f, 0.72f}, {0.12f, 0.12f, 0.13f}, {0.55f, 0.08f, 0.07f}, {0.12f, 0.22f, 0.45f},
                                        {0.20f, 0.35f, 0.22f}, {0.75f, 0.62f, 0.32f}, {0.45f, 0.45f, 0.48f}, {0.60f, 0.30f, 0.45f},
                                        {0.85f, 0.55f, 0.15f}, {0.28f, 0.18f, 0.12f}};
    static const float pantsc[6][3] = {{0.35f, 0.42f, 0.60f}, {0.10f, 0.10f, 0.12f}, {0.38f, 0.32f, 0.24f}, {0.25f, 0.27f, 0.30f},
                                       {0.55f, 0.52f, 0.45f}, {0.18f, 0.22f, 0.35f}};
    memcpy(q->shirt, shirts[rng_next(rng) % 10], sizeof q->shirt);
    memcpy(q->pants, pantsc[rng_next(rng) % 6], sizeof q->pants);
    q->skin = rng_f(rng);
    q->hairc = rng_f(rng);
    if (q->hairc > 0.83f && rng_f(rng) < 0.5f) q->hairc = rng_f(rng) * 0.5f;   /* minder grijs */
    int shirt = (int)(rng_next(rng) % 3), pants = (int)(rng_next(rng) % 3), eye = (int)(rng_next(rng) % 4);
    int stubble = sex == 'm' && rng_f(rng) < 0.45f;
    q->code = (float)(shirt + 3 * pants + 9 * eye + 36 * stubble);
    /* kapsels: 0 kaal, 1 stoppel, 2 kort, 3 slordig, 4 zijscheiding, 5 halflang, 6 lang, 7 staart, 8 bob, 9 krul */
    static const int male[] = {0, 1, 2, 2, 3, 4, 9, 5};
    static const int fem[] = {5, 6, 6, 7, 8, 9, 2, 6};
    q->hair = sex == 'm' ? male[rng_next(rng) % 8] : fem[rng_next(rng) % 8];
}

void people_init(int pedestrians) {
    memset(&P, 0, sizeof P);
    for (int i = 0; i < assets_model_count() && P.nhum < MAX_HUM; i++) {
        const AssetModel *am = assets_model(i);
        if (am && am->human && am->skel && am->mesh[0] >= 0) {
            P.hum[P.nhum] = i;
            anim_rig(am->skel, &P.rig[P.nhum]);
            for (int l = 0; l < 3; l++) P.batch[P.nhum][l] = am->mesh[l] >= 0 ? r_batch_dynamic(am->mesh[l], BATCH_CAP, R_PASS_ALL) : -1;
            for (int h = 0; h < ASSET_HAIRS; h++) P.hbatch[P.nhum][h] = am->hair[h] >= 0 ? r_batch_dynamic(am->hair[h], BATCH_CAP, R_PASS_ALL) : -1;
            P.nhum++;
        }
    }
    log_msg("mensen: %d lichaamstypes, skelet %d botten", P.nhum, P.nhum ? assets_model(P.hum[0])->skel->nbones : 0);
    if (P.nhum == 0) return;
    P.lists = (RInstance *)calloc((size_t)MAX_HUM * (3 + ASSET_HAIRS) * BATCH_CAP, sizeof(RInstance));
    P.rows = (float *)calloc((size_t)R_MAX_CHARS * R_MAX_BONES * 12, sizeof(float));
    unsigned rng = 777u;
    /* speler: man, gemiddeld, lang */
    Person *pl = &P.p[0];
    int pm = 0;
    for (int i = 0; i < P.nhum; i++)
        if (strstr(assets_model(P.hum[i])->name, "_m_avg_18")) pm = i;
    pl->model = pm;
    random_look(pl, &rng, 'm');
    pl->hair = 3;
    pl->code = 1 + 3 * 1 + 9 * 0 + 36;
    pl->shirt[0] = 0.55f; pl->shirt[1] = 0.08f; pl->shirt[2] = 0.07f;   /* rood shirt, zoals deel 1 */
    pl->skin = 0.3f;
    pl->hairc = 0.2f;
    pl->pos = v3(4, ground_y(4, -120), -120);
    pl->an.style = WS_NORMAL;
    P.n = 1;
    /* voetgangers op de stoepen */
    for (int i = 0; i < pedestrians && P.n < MAX_PEOPLE; i++) {
        Person *q = &P.p[P.n++];
        q->model = (int)(rng_next(&rng) % (unsigned)P.nhum);
        random_look(q, &rng, assets_model(P.hum[q->model])->sex);
        q->along_x = rng_f(&rng) < 0.3f;
        float side = rng_f(&rng) < 0.5f ? -1.0f : 1.0f;
        q->lane_x = side * rng_range(&rng, 9.0f, 12.3f);
        q->lane_z0 = q->along_x ? -140.0f : -145.0f;
        q->lane_z1 = q->along_x ? 140.0f : 150.0f;
        float t = rng_range(&rng, q->lane_z0, q->lane_z1);
        if (q->along_x && fabsf(t) < 14) t = 20;
        if (!q->along_x && fabsf(t) < 14) t = -20;
        q->pos = q->along_x ? v3(t, 0, q->lane_x) : v3(q->lane_x, 0, t);
        q->pos.y = ground_y(q->pos.x, q->pos.z);
        q->dir = rng_f(&rng) < 0.5f ? -1 : 1;
        q->target_speed = rng_range(&rng, 1.05f, 1.55f);
        q->an.speed = q->target_speed;
        q->an.phase = rng_f(&rng) * 6.28f;
        int r = (int)(rng_next(&rng) % 20);
        q->an.style = r < 9 ? WS_NORMAL : r < 13 ? WS_RELAXED : r < 15 ? WS_SWAGGER : r < 16 ? WS_CATWALK : r < 17 ? WS_TOUGH : r < 18 ? WS_ATHLETIC : WS_NORMAL;
        if (assets_model(P.hum[q->model])->sex == 'f' && q->an.style == WS_TOUGH) q->an.style = WS_CATWALK;
        q->yaw = q->along_x ? (q->dir > 0 ? SGB_PI * 0.5f : -SGB_PI * 0.5f) : (q->dir > 0 ? 0.0f : SGB_PI);
    }
    P.cam_yaw = 0.0f;
    P.cam_pitch = -0.15f;
    P.ready = 1;
}

static float wrap_pi(float a) {
    while (a > SGB_PI) a -= 2 * SGB_PI;
    while (a < -SGB_PI) a += 2 * SGB_PI;
    return a;
}

void people_update(float dt, const PlayerInput *in) {
    if (!P.ready) return;
    /* speler */
    Person *pl = &P.p[0];
    if (in) {
        P.cam_yaw -= in->look_dx * 0.0025f;
        P.cam_pitch = clampf(P.cam_pitch - in->look_dy * 0.0025f, -1.2f, 0.6f);
        V3 fwd = v3(sinf(P.cam_yaw), 0, cosf(P.cam_yaw));
        V3 right = v3(-fwd.z, 0, fwd.x);
        V3 mv = v3add(v3scale(fwd, in->move_z), v3scale(right, in->move_x));
        float len = v3len(mv);
        float want = 0;
        if (len > 0.1f) {
            mv = v3scale(mv, 1.0f / len);
            want = in->sprint ? 7.0f : (in->run ? 4.4f : 1.55f);
            float ty = atan2f(mv.x, mv.z);
            float d = wrap_pi(ty - pl->yaw);
            float turn = clampf(d, -dt * 9.0f, dt * 9.0f);
            pl->yaw = wrap_pi(pl->yaw + turn);
            pl->an.turn = turn / fmaxf(dt, 1e-4f);
        } else pl->an.turn = 0;
        pl->an.speed += (want - pl->an.speed) * (1.0f - expf(-dt * 5.0f));
        V3 f = v3(sinf(pl->yaw), 0, cosf(pl->yaw));
        V3 np = v3add(pl->pos, v3scale(f, pl->an.speed * dt));
        if (!testscene_blocked(np.x, pl->pos.z, 0.35f)) pl->pos.x = np.x;
        if (!testscene_blocked(pl->pos.x, np.z, 0.35f)) pl->pos.z = np.z;
        float gy = ground_y(pl->pos.x, pl->pos.z);
        if (in->jump && pl->pos.y <= gy + 0.02f) pl->vy = 4.3f;
        pl->vy -= 9.81f * dt;
        pl->pos.y += pl->vy * dt;
        if (pl->pos.y <= gy) { pl->pos.y = gy; pl->vy = 0; }
        float air = pl->pos.y > gy + 0.05f ? 1.0f : 0.0f;
        pl->an.air += (air - pl->an.air) * (1.0f - expf(-dt * 10.0f));
        pl->an.fall = smoothf(-3.0f, -8.0f, pl->vy);
    }
    anim_step(&pl->an, dt);
    /* voetgangers: heen en weer over de stoep */
    for (int i = 1; i < P.n; i++) {
        Person *q = &P.p[i];
        if (q->down_t > 0) {   /* aangereden: vallen, blijven liggen, opstaan */
            q->down_t -= dt;
            float target = q->down_t > 0.8f ? 1.0f : 0.0f;
            q->down_ang += (target - q->down_ang) * (1.0f - expf(-dt * (target > 0.5f ? 9.0f : 3.0f)));
            q->an.speed = 0;
            q->an.fall = q->down_ang;
            anim_step(&q->an, dt);
            continue;
        }
        if (q->flee_t > 0) {   /* wegrennen van het gevaar */
            q->flee_t -= dt;
            V3 np = v3add(q->pos, v3scale(q->flee_dir, 4.5f * dt));
            if (!testscene_blocked(np.x, np.z, 0.3f)) { q->pos.x = np.x; q->pos.z = np.z; }
            float wy = atan2f(q->flee_dir.x, q->flee_dir.z);
            q->yaw = wrap_pi(q->yaw + clampf(wrap_pi(wy - q->yaw), -dt * 8, dt * 8));
            q->an.speed = 4.5f;
            q->pos.y = ground_y(q->pos.x, q->pos.z);
            anim_step(&q->an, dt);
            if (q->flee_t <= 0) {   /* terug naar de stoep-rij */
                if (q->along_x) q->lane_x = clampf(q->pos.z, -12.3f, 12.3f); else q->lane_x = clampf(q->pos.x, -12.3f, 12.3f);
                if (fabsf(q->lane_x) < 9.0f) q->lane_x = q->lane_x < 0 ? -10.5f : 10.5f;
                if (q->along_x) q->pos.z = q->lane_x; else q->pos.x = q->lane_x;
                q->an.speed = q->target_speed;
            }
            continue;
        }
        float *t = q->along_x ? &q->pos.x : &q->pos.z;
        *t += q->dir * q->an.speed * dt;
        if ((q->dir > 0 && *t > q->lane_z1) || (q->dir < 0 && *t < q->lane_z0)) q->dir = -q->dir;
        /* niet midden op de kruising blijven staan: kruising oversteken mag */
        float want_yaw = q->along_x ? (q->dir > 0 ? SGB_PI * 0.5f : -SGB_PI * 0.5f) : (q->dir > 0 ? 0.0f : SGB_PI);
        float d = wrap_pi(want_yaw - q->yaw);
        q->yaw = wrap_pi(q->yaw + clampf(d, -dt * 3.0f, dt * 3.0f));
        q->an.speed = fabsf(d) > 0.5f ? q->target_speed * 0.4f : q->target_speed;
        q->pos.y = ground_y(q->pos.x, q->pos.z);
        anim_step(&q->an, dt);
    }
}

void people_prepare(const RCamera *cam) {
    if (!P.ready) return;
    int cnt[MAX_HUM][3 + ASSET_HAIRS];
    memset(cnt, 0, sizeof cnt);
    int row = 0;
    for (int i = 0; i < P.n && row < R_MAX_CHARS; i++) {
        Person *q = &P.p[i];
        V3 c = v3add(q->pos, v3(0, 0.9f, 0));
        float dist = v3len(v3sub(c, cam->pos));
        if (dist > 160.0f) continue;
        /* zichtbaar? (camera kijkt naar -z van de view) */
        V3 vc = m4_mulp(cam->view, c);
        if (vc.z > 1.2f && dist > 3.0f) continue;
        const AssetModel *am = assets_model(P.hum[q->model]);
        anim_pose(am->skel, &P.rig[q->model], &q->an, P.rows + (size_t)row * R_MAX_BONES * 12);
        RInstance in;
        memset(&in, 0, sizeof in);
        in.model = m4_mul(m4_translate(q->pos), m4_rot_y(q->yaw));
        if (q->down_ang > 0.01f)   /* omvallen: om de voeten naar achteren kantelen */
            in.model = m4_mul(in.model, m4_trs_q(v3(0, 0, 0), q_axis(v3(1, 0, 0), -q->down_ang * 1.45f), v3(1, 1, 1)));
        in.albedo[0] = q->shirt[0]; in.albedo[1] = q->shirt[1]; in.albedo[2] = q->shirt[2];
        in.rough = q->skin;
        in.metal = q->hairc;
        in.emissive = q->code;
        in.pattern = 7.0f;
        in.ao = 1.0f;
        in.emis_color[0] = q->pants[0]; in.emis_color[1] = q->pants[1]; in.emis_color[2] = q->pants[2];
        in.seed = (float)row;
        int lod = dist < 12.0f ? 0 : (dist < 45.0f ? 1 : 2);
        int m = q->model;
        RInstance *base = P.lists + (size_t)m * (3 + ASSET_HAIRS) * BATCH_CAP;
        if (cnt[m][lod] < BATCH_CAP) base[lod * BATCH_CAP + cnt[m][lod]++] = in;
        if (lod < 2 && q->hair > 0) {
            int h = 3 + q->hair;
            if (cnt[m][h] < BATCH_CAP) base[h * BATCH_CAP + cnt[m][h]++] = in;
        }
        row++;
    }
    r_set_bones(P.rows, row);
    for (int m = 0; m < P.nhum; m++) {
        RInstance *base = P.lists + (size_t)m * (3 + ASSET_HAIRS) * BATCH_CAP;
        for (int l = 0; l < 3; l++) r_batch_update(P.batch[m][l], base + l * BATCH_CAP, cnt[m][l]);
        for (int h = 0; h < ASSET_HAIRS; h++) r_batch_update(P.hbatch[m][h], base + (3 + h) * BATCH_CAP, cnt[m][3 + h]);
    }
}

void people_camera(int first_person, V3 *pos, V3 *at) {
    Person *pl = &P.p[0];
    const AssetModel *am = P.nhum ? assets_model(P.hum[pl->model]) : NULL;
    float eye = am ? am->height * 0.93f : 1.65f;
    V3 dir = v3(sinf(P.cam_yaw) * cosf(P.cam_pitch), sinf(P.cam_pitch), cosf(P.cam_yaw) * cosf(P.cam_pitch));
    if (first_person) {
        V3 f = v3(sinf(pl->yaw), 0, cosf(pl->yaw));
        *pos = v3add(v3add(pl->pos, v3(0, eye + 0.04f, 0)), v3scale(f, 0.13f));
        *at = v3add(*pos, dir);
        return;
    }
    V3 tgt = v3add(pl->pos, v3(0, eye - 0.1f, 0));
    V3 right = v3(-cosf(P.cam_yaw), 0, sinf(P.cam_yaw));
    float dist = 3.1f;
    *pos = v3add(v3sub(tgt, v3scale(dir, dist)), v3scale(right, 0.35f));
    if (pos->y < 0.4f) pos->y = 0.4f;
    *at = v3add(v3add(tgt, v3scale(dir, 2.0f)), v3scale(right, 0.35f));
}

void people_place_player(V3 pos, float yaw, int style, int idle) {
    if (!P.ready) return;
    Person *pl = &P.p[0];
    pl->pos = pos;
    pl->yaw = yaw;
    pl->an.style = style;
    pl->an.speed = idle ? 0.0f : 1.5f;
    pl->an.blend_run = 0;
}

int people_player_style(void) { return P.p[0].an.style; }
void people_set_player_style(int s) { P.p[0].an.style = s % WS_COUNT; }
V3 people_player_pos(void) { return P.p[0].pos; }
int people_count(void) { return P.n; }

void people_set_ride(int ride, V3 pos, float yaw, float speed, float lean) {
    if (!P.ready) return;
    Person *pl = &P.p[0];
    pl->an.ride = ride;
    if (!ride) { pl->an.speed = 0; return; }
    pl->pos = pos;
    pl->yaw = yaw;
    pl->an.speed = fabsf(speed);
    pl->vy = 0;
    (void)lean;
}

int people_vehicle_threat(V3 pos, V3 vel, float half_len) {
    if (!P.ready) return 0;
    float sp = v3len(vel);
    if (sp < 2.0f) return 0;
    V3 f = v3scale(vel, 1.0f / sp);
    int hit = 0;
    for (int i = 1; i < P.n; i++) {
        Person *q = &P.p[i];
        if (q->down_t > 0) continue;
        V3 d = v3sub(q->pos, pos);
        d.y = 0;
        float ahead = v3dot(d, f);
        float side = v3len(v3sub(d, v3scale(f, ahead)));
        if (fabsf(ahead) < half_len + 0.3f && side < 1.25f && sp > 3.0f) {
            q->down_t = 4.5f;
            q->flee_t = 0;
            hit++;
            continue;
        }
        if (ahead > 0 && ahead < 6.0f + sp * 0.8f && side < 4.0f && q->flee_t <= 0) {
            /* opzij springen, weg van de rijlijn */
            V3 r = v3(-f.z, 0, f.x);
            q->flee_dir = v3dot(d, r) > 0 ? r : v3scale(r, -1);
            q->flee_t = 2.5f;
        }
    }
    return hit;
}
