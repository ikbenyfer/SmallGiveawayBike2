#include "people.h"
#include "../anim/anim.h"
#include "../assets/assets.h"
#include "../core/log.h"
#include "testscene.h"
#include "gamestate.h"
#include "../audio/audio.h"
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
    int is_static;
    int hostile;          /* 1 = vijand, 2 = vijand neer */
    float fire_t;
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
    int ready, player_row, hidden;
    float aim_amt;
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
            float ty = in->aim ? P.cam_yaw : atan2f(mv.x, mv.z);
            float d = wrap_pi(ty - pl->yaw);
            float turn = clampf(d, -dt * 9.0f, dt * 9.0f);
            pl->yaw = wrap_pi(pl->yaw + turn);
            pl->an.turn = turn / fmaxf(dt, 1e-4f);
        } else pl->an.turn = 0;
        /* richten: naar de camera kijken, langzamer lopen */
        pl->an.aim += ((in->aim ? 1.0f : 0.0f) - pl->an.aim) * (1.0f - expf(-dt * 12.0f));
        pl->an.aim_two = in->aim_two;
        pl->an.aim_pitch = clampf(-P.cam_pitch, -0.6f, 0.8f);
        if (in->aim) {
            pl->yaw = wrap_pi(pl->yaw + clampf(wrap_pi(P.cam_yaw - pl->yaw), -dt * 14.0f, dt * 14.0f));
            if (want > 1.6f) want = 1.6f;
        }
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
    {
        /* voetstappen: bij elke halve loopcyclus, geluid naar de ondergrond */
        static float last = 0;
        float ph = pl->an.phase;
        if (pl->an.ride == 0 && pl->an.speed > 0.4f && pl->an.air < 0.5f && ((last < SGB_PI && ph >= SGB_PI) || ph < last)) {
            float ax = fabsf(pl->pos.x), az = fabsf(pl->pos.z);
            int surf = pl->pos.x > 300 ? SURF_WOOD : (pl->pos.z > 160 && pl->pos.z < 240 && ax > 10 ? SURF_GRASS : (ax < 8 || az < 8 ? SURF_ASPHALT : SURF_STONE));
            audio_footstep(pl->pos, surf, pl->an.speed > 3.0f ? 1.0f : 0.6f);
        }
        last = ph;
    }
    anim_step(&pl->an, dt);
    /* voetgangers: heen en weer over de stoep */
    for (int i = 1; i < P.n; i++) {
        Person *q = &P.p[i];
        if (q->hostile == 1 && q->down_t <= 0) {   /* vijand: naderen tot ~11 m, dan stilstaan en schieten */
            V3 d = v3sub(pl->pos, q->pos);
            d.y = 0;
            float dist = v3len(d);
            float wy = atan2f(d.x, d.z);
            q->yaw = wrap_pi(q->yaw + clampf(wrap_pi(wy - q->yaw), -dt * 5, dt * 5));
            if (dist > 11.0f) {
                V3 np = v3add(q->pos, v3scale(v3norm(d), 3.2f * dt));
                if (!testscene_blocked(np.x, np.z, 0.3f)) { q->pos.x = np.x; q->pos.z = np.z; }
                q->an.speed = 3.2f;
                q->an.aim = 0;
            } else {
                q->an.speed = 0;
                q->an.aim = 1;
                q->fire_t -= dt;
                if (q->fire_t <= 0) {
                    q->fire_t = 1.1f + (float)(i % 5) * 0.25f;
                    audio_shot(q->pos, 0);
                    if (dist < 30.0f && (i * 7 + (int)(q->pos.x * 3)) % 3 != 0) gs_damage(4.0f);   /* niet elk schot raakt */
                }
            }
            q->pos.y = ground_y(q->pos.x, q->pos.z);
            anim_step(&q->an, dt);
            continue;
        }
        if (q->is_static && q->down_t <= 0) { q->an.speed = 0; anim_step(&q->an, dt); continue; }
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
        if (i == 0 && GS.shirt_color > 0) {   /* DRIP: gekochte kleding */
            static const float sc[10][3] = {{0.55f, 0.08f, 0.07f}, {0.75f, 0.75f, 0.72f}, {0.12f, 0.12f, 0.13f}, {0.12f, 0.22f, 0.45f}, {0.2f, 0.35f, 0.22f},
                                            {0.75f, 0.62f, 0.32f}, {0.45f, 0.45f, 0.48f}, {0.6f, 0.3f, 0.45f}, {0.85f, 0.55f, 0.15f}, {0.28f, 0.18f, 0.12f}};
            in.albedo[0] = sc[GS.shirt_color % 10][0]; in.albedo[1] = sc[GS.shirt_color % 10][1]; in.albedo[2] = sc[GS.shirt_color % 10][2];
        }
        in.rough = q->skin;
        in.metal = q->hairc;
        in.emissive = q->code;
        in.pattern = 7.0f;
        in.ao = 1.0f;
        in.emis_color[0] = q->pants[0]; in.emis_color[1] = q->pants[1]; in.emis_color[2] = q->pants[2];
        in.seed = (float)row;
        if (i == 0) P.player_row = row;
        if (i == 0 && P.hidden) { row++; continue; }
        int lod = dist < 9.0f ? 0 : (dist < 30.0f ? 1 : 2);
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
    P.aim_amt = pl->an.aim;
    V3 dir = v3(sinf(P.cam_yaw) * cosf(P.cam_pitch), sinf(P.cam_pitch), cosf(P.cam_yaw) * cosf(P.cam_pitch));
    if (first_person) {
        V3 f = v3(sinf(pl->yaw), 0, cosf(pl->yaw));
        *pos = v3add(v3add(pl->pos, v3(0, eye + 0.04f, 0)), v3scale(f, 0.13f));
        *at = v3add(*pos, dir);
        return;
    }
    V3 tgt = v3add(pl->pos, v3(0, eye - 0.1f, 0));
    V3 right = v3(-cosf(P.cam_yaw), 0, sinf(P.cam_yaw));
    float dist = 3.1f - 1.5f * P.aim_amt;                 /* richten: dichter over de schouder */
    float sh = 0.35f + 0.25f * P.aim_amt;
    *pos = v3add(v3sub(tgt, v3scale(dir, dist)), v3scale(right, sh));
    if (pos->y < 0.4f) pos->y = 0.4f;
    *at = v3add(v3add(tgt, v3scale(dir, 2.0f)), v3scale(right, sh));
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
    pl->an.aim = 0;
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

int people_hit_test(V3 p, float r) {
    for (int i = 1; i < P.n; i++) {
        Person *q = &P.p[i];
        if (q->down_t > 0) continue;
        float h = assets_model(P.hum[q->model])->height;
        if (p.y < q->pos.y || p.y > q->pos.y + h) continue;
        float dx = p.x - q->pos.x, dz = p.z - q->pos.z;
        float rr = p.y > q->pos.y + h * 0.82f ? 0.14f : 0.22f;   /* hoofd smaller dan de romp */
        if (dx * dx + dz * dz < (rr + r * 0.3f) * (rr + r * 0.3f)) return i;
    }
    return 0;
}

void people_shot(int idx, V3 dir, float dmg) {
    if (idx <= 0 || idx >= P.n) return;
    Person *q = &P.p[idx];
    q->down_t = dmg > 30 ? 30.0f : 6.0f;   /* zwaar geraakt: blijft liggen */
    if (q->hostile == 1) { q->hostile = 2; q->down_t = 1e6f; q->an.aim = 0; }
    q->is_static = 0;
    /* paniek: iedereen in de buurt rent weg */
    for (int i = 1; i < P.n; i++) {
        Person *o = &P.p[i];
        if (o->down_t > 0 || o->hostile) continue;
        V3 d = v3sub(o->pos, q->pos);
        d.y = 0;
        if (v3len(d) < 30.0f) {
            o->flee_dir = v3norm(v3len(d) > 0.1f ? d : dir);
            o->flee_t = 6.0f;
            o->is_static = 0;
        }
    }
}

int people_near(V3 p, float r) {
    int n = 0;
    for (int i = 1; i < P.n; i++) if (v3len(v3sub(P.p[i].pos, p)) < r) n++;
    return n;
}

static V3 hand_model_pos(M4 *inst) {
    Person *pl = &P.p[0];
    const AssetModel *am = assets_model(P.hum[pl->model]);
    *inst = m4_mul(m4_translate(pl->pos), m4_rot_y(pl->yaw));
    int hb = anim_hand_r(&P.rig[pl->model]);
    if (!am || hb < 0) return m4_mulp(*inst, v3(-0.3f, 1.0f, 0.2f));
    const float *r = P.rows + (size_t)P.player_row * R_MAX_BONES * 12 + hb * 12;
    V3 rp = P.rig[pl->model].rest[hb];
    V3 mp = v3(r[0] * rp.x + r[1] * rp.y + r[2] * rp.z + r[3], r[4] * rp.x + r[5] * rp.y + r[6] * rp.z + r[7],
               r[8] * rp.x + r[9] * rp.y + r[10] * rp.z + r[11]);
    return m4_mulp(*inst, mp);
}

V3 people_player_hand_pos(void) { M4 m; return hand_model_pos(&m); }

M4 people_player_hand_matrix(void) {
    M4 inst;
    V3 hp = hand_model_pos(&inst);
    V3 f = people_aim_dir();
    if (P.p[0].an.aim < 0.3f) {   /* niet richten: wapen omlaag langs het lichaam */
        float y = P.p[0].yaw;
        f = v3norm(v3(sinf(y) * 0.3f, -1.0f, cosf(y) * 0.3f));
    }
    V3 up0 = fabsf(f.y) > 0.95f ? v3(0, 0, 1) : v3(0, 1, 0);
    V3 x = v3norm(v3cross(up0, f));
    V3 y = v3cross(f, x);
    M4 m = m4_identity();
    m.m[0] = x.x; m.m[1] = x.y; m.m[2] = x.z;
    m.m[4] = y.x; m.m[5] = y.y; m.m[6] = y.z;
    m.m[8] = f.x; m.m[9] = f.y; m.m[10] = f.z;
    m.m[12] = hp.x; m.m[13] = hp.y; m.m[14] = hp.z;
    return m;
}

int people_player_visible(void) { return !P.hidden && P.p[0].an.ride == 0; }

V3 people_aim_dir(void) {
    return v3norm(v3(sinf(P.cam_yaw) * cosf(P.cam_pitch), sinf(P.cam_pitch), cosf(P.cam_yaw) * cosf(P.cam_pitch)));
}

int people_spawn_hostile(V3 pos, int seed) {
    /* hergebruik een opgeruimde vijand als die er is */
    int idx = -1;
    for (int i = 1; i < P.n; i++) if (P.p[i].hostile == 3) { idx = i; break; }
    if (idx < 0) {
        if (!P.ready || P.n >= MAX_PEOPLE) return -1;
        idx = P.n++;
    }
    Person *q = &P.p[idx];
    memset(q, 0, sizeof *q);
    unsigned rng = (unsigned)seed * 104729u + 7u;
    q->model = (int)(rng_next(&rng) % (unsigned)P.nhum);
    random_look(q, &rng, assets_model(P.hum[q->model])->sex);
    q->shirt[0] = 0.05f; q->shirt[1] = 0.05f; q->shirt[2] = 0.06f;   /* Jackpot: zwart met goud */
    q->pants[0] = 0.55f; q->pants[1] = 0.42f; q->pants[2] = 0.12f;
    q->pos = pos;
    q->pos.y = ground_y(pos.x, pos.z);
    q->hostile = 1;
    q->fire_t = 1.5f + (float)(seed % 4) * 0.4f;
    q->an.style = WS_TOUGH;
    return idx;
}

int people_hostiles_left(void) {
    int n = 0;
    for (int i = 1; i < P.n; i++) if (P.p[i].hostile == 1) n++;
    return n;
}

void people_clear_hostiles(void) {
    for (int i = 1; i < P.n; i++)
        if (P.p[i].hostile == 1 || P.p[i].hostile == 2) {
            P.p[i].hostile = 3;
            P.p[i].is_static = 1;
            P.p[i].down_t = 0;
            P.p[i].down_ang = 0;
            P.p[i].an.fall = 0;
            P.p[i].pos = v3(1000.0f + i, 0, 1000.0f);   /* weg uit de wereld */
        }
}

void people_spawn_static(V3 pos, float yaw, int seed) {
    if (!P.ready || P.n >= MAX_PEOPLE) return;
    Person *q = &P.p[P.n++];
    memset(q, 0, sizeof *q);
    unsigned rng = (unsigned)seed * 7919u + 13u;
    q->model = (int)(rng_next(&rng) % (unsigned)P.nhum);
    random_look(q, &rng, assets_model(P.hum[q->model])->sex);
    q->pos = pos;
    q->yaw = yaw;
    q->is_static = 1;
    q->an.style = WS_RELAXED;
}
