#include "traffic.h"
#include "../core/log.h"
#include "roads.h"
#include "testscene.h"
#include "vehicles.h"
#include <stdlib.h>
#include <string.h>

#define MAX_AI 40
#define LANE 3.5f
#define STOP 10.5f          /* stopstreep: zoveel meter voor het midden van de kruising */

typedef struct {
    int veh, police;
    int road, next_road;    /* straat (ROADS) */
    int axis;               /* 0 = rijdt langs z, 1 = langs x */
    int dir;                /* +1 of -1 */
    float speed, target;
    int turning;            /* 0 rechtdoor, 1 rechts, 2 links (bij de volgende kruising) */
    int in_turn;
    float turn_t, turn_r;
    V3 turn_c;
    float turn_a0, turn_da;
    int next_axis, next_dir;
    float stuck;
} AI;

static struct {
    AI ai[MAX_AI];
    int n;
    int stars;
    float heat;            /* tijd zonder zicht */
    float since_seen;
    unsigned rng;
    float clock;
} T;

static float lane_off(int axis, int dir) {
    /* rechts rijden: langs +z op x = -3.5; langs -z op x = +3.5; langs +x op z = +3.5; langs -x op z = -3.5 */
    if (axis == 0) return dir > 0 ? -LANE : LANE;
    return dir > 0 ? LANE : -LANE;
}

static float yaw_of(int axis, int dir) {
    if (axis == 0) return dir > 0 ? 0.0f : SGB_PI;
    return dir > 0 ? SGB_PI * 0.5f : -SGB_PI * 0.5f;
}

int traffic_light_state(int axis, float clock) {
    /* één cyclus van 24 s: as 0 groen 40%, oranje 7%, alles rood 3%, daarna as 1 */
    float ph = fmodf(clock / 24.0f + (axis ? 0.5f : 0.0f), 1.0f);
    if (ph < 0.40f) return 0;
    if (ph < 0.47f) return 1;
    return 2;
}

static V3 lane_point(const AI *a, float along) {
    float off = ROADS[a->road].c + lane_off(a->axis, a->dir);
    return a->axis == 0 ? v3(off, 0, along) : v3(along, 0, off);
}

static void place_on_lane(AI *a, float along) {
    a->axis = ROADS[a->road].axis;
    V3 p = lane_point(a, along);
    float paint[3];
    static const float cols[][3] = {{0.45f, 0.05f, 0.04f}, {0.55f, 0.55f, 0.58f}, {0.08f, 0.08f, 0.09f}, {0.06f, 0.12f, 0.3f},
                                    {0.7f, 0.68f, 0.62f}, {0.2f, 0.3f, 0.22f}, {0.85f, 0.62f, 0.05f}, {0.35f, 0.18f, 0.08f}};
    memcpy(paint, cols[rng_next(&T.rng) % 8], sizeof paint);
    if (a->veh < 0) {
        const char *m = a->police ? "veh_interceptor" : (rng_f(&T.rng) < 0.25f ? "veh_volta_cab" : (rng_f(&T.rng) < 0.15f ? "veh_kestrel_gt" : "veh_ardent"));
        if (a->police) paint[0] = paint[1] = paint[2] = -1;
        if (!strcmp(m, "veh_volta_cab")) { paint[0] = 0.85f; paint[1] = 0.62f; paint[2] = 0.05f; }
        a->veh = vehicles_spawn(m, p, yaw_of(a->axis, a->dir), paint);
    } else {
        vehicles_teleport(a->veh, p, yaw_of(a->axis, a->dir));
    }
    a->speed = a->target = 9.0f + rng_f(&T.rng) * 4.0f;
    a->in_turn = 0;
    a->turning = (int)(rng_next(&T.rng) % 4);
    if (a->turning == 3) a->turning = 0;
}

void traffic_init(int cars) {
    memset(&T, 0, sizeof T);
    T.rng = 4242u;
    for (int i = 0; i < cars && T.n < MAX_AI; i++) {
        AI *a = &T.ai[T.n++];
        a->veh = -1;
        a->road = i % NROADS;
        a->dir = (i / NROADS) % 2 ? 1 : -1;
        const Road *R = &ROADS[a->road];
        float along = R->a0 + 25.0f + rng_f(&T.rng) * (R->a1 - R->a0 - 50.0f);
        float k;
        int q = roads_next_cross(a->road, along - 30.0f * a->dir, a->dir, &k);
        if (q >= 0 && fabsf(along - k) < 22.0f) along = k - 26.0f * a->dir;   /* niet op een kruising */
        place_on_lane(a, along);
    }
    log_msg("verkeer: %d auto's", T.n);
}

int traffic_is_ai(int v) {
    for (int i = 0; i < T.n; i++)
        if (T.ai[i].veh == v) return 1;
    return 0;
}

void traffic_crime(int add, V3 where) {
    (void)where;
    if (add <= 0) return;
    int before = T.stars;
    T.stars = T.stars + add > 3 ? 3 : T.stars + add;
    T.since_seen = 0;
    if (T.stars > before) log_msg("politie: %d ster(ren)", T.stars);
    /* politieauto's erbij (max 1 per ster) */
    int have = 0;
    for (int i = 0; i < T.n; i++) have += T.ai[i].police != 0;
    for (int i = 0; i < T.n; i++) if (T.ai[i].police == 2) { T.ai[i].police = 1; vehicles_set_siren(T.ai[i].veh, 1); }
    for (int k = have; k < T.stars && T.n < MAX_AI; k++) {
        AI *a = &T.ai[T.n++];
        memset(a, 0, sizeof *a);
        a->veh = -1;
        a->police = 1;
        a->road = k % 2;
        a->dir = k % 2 ? -1 : 1;
        place_on_lane(a, a->dir > 0 ? -120.0f : 120.0f);
        vehicles_set_siren(a->veh, 1);
    }
}

int traffic_stars(void) { return T.stars; }
float traffic_escape_progress(void) { return T.stars ? clampf(T.since_seen / (8.0f + 4.0f * T.stars), 0, 1) : 0; }

/* afstand tot de auto voor je op dezelfde rijstrook (groot als er niemand is) */
static float gap_ahead(const AI *a, V3 pos) {
    float best = 1e9f;
    V3 f = a->axis == 0 ? v3(0, 0, (float)a->dir) : v3((float)a->dir, 0, 0);
    for (int j = 0; j < vehicles_count(); j++) {
        if (j == a->veh) continue;
        V3 d = v3sub(vehicles_pos(j), pos);
        float ahead = v3dot(d, f);
        float side = v3len(v3sub(d, v3scale(f, ahead)));
        if (ahead > 0 && side < 2.2f && ahead < best) best = ahead;
    }
    return best;
}

static int oncoming_near(const AI *a, V3 pos) {
    V3 f = a->axis == 0 ? v3(0, 0, (float)a->dir) : v3((float)a->dir, 0, 0);
    for (int j = 0; j < vehicles_count(); j++) {
        if (j == a->veh) continue;
        V3 d = v3sub(vehicles_pos(j), pos);
        float ahead = v3dot(d, f);
        float side = v3len(v3sub(d, v3scale(f, ahead)));
        float vf = vehicles_speed(j);
        if (ahead > 0 && ahead < 35 && side > 2.0f && side < 9.0f && fabsf(vf) > 1.0f) return 1;
    }
    return 0;
}

void traffic_update(float dt, float clock, V3 pp, int pveh) {
    T.clock = clock;
    for (int i = 0; i < T.n; i++) {
        AI *a = &T.ai[i];
        if (a->veh < 0 || a->veh == pveh) continue;
        V3 pos = vehicles_pos(a->veh);
        if (a->police && T.stars == 0) {   /* geen sterren meer: gewoon meerijden met het verkeer */
            a->police = 2;
        }
        if (a->police == 1) {
            /* achtervolging: rij naar de speler (eenvoudig zoeken, langzamer om bochten) */
            V3 to = v3sub(pp, pos);
            to.y = 0;
            float dist = v3len(to);
            float want = atan2f(to.x, to.z);
            float yaw = vehicles_yaw(a->veh);
            float dy = want - yaw;
            while (dy > SGB_PI) dy -= 2 * SGB_PI;
            while (dy < -SGB_PI) dy += 2 * SGB_PI;
            DriveInput di;
            memset(&di, 0, sizeof di);
            di.steer = clampf(dy * 1.5f, -1, 1);
            di.throttle = dist > 8.0f ? (fabsf(dy) > 1.2f ? 0.4f : 1.0f) : 0.0f;
            di.brake = dist < 6.0f ? 1.0f : 0.0f;
            if (vehicles_speed(a->veh) < 0.5f && dist > 8.0f) { a->stuck += dt; if (a->stuck > 2.5f) { di.throttle = 0; di.brake = 1; di.steer = -di.steer; } if (a->stuck > 4.0f) a->stuck = 0; }
            else a->stuck = 0;
            vehicles_drive(a->veh, &di, dt);
            continue;
        }
        float along = a->axis == 0 ? pos.z : pos.x;
        const Road *R = &ROADS[a->road];
        float kx = 0;
        int cross = roads_next_cross(a->road, along, a->dir, &kx);
        float d_to_x = cross >= 0 ? (kx - along) * (float)a->dir : 1e9f;   /* afstand tot het midden van de kruising */
        if (cross >= 0 && d_to_x < STOP + 30.0f && !a->in_turn) {
            /* kan de gekozen richting hier? (T-kruising, einde van de straat) */
            const Road *Q = &ROADS[cross];
            int straight_ok = (a->dir > 0 ? R->a1 - kx : kx - R->a0) > 25.0f;
            V3 rv = v3(-cosf(yaw_of(a->axis, a->dir)), 0, sinf(yaw_of(a->axis, a->dir)));   /* rechts van de rijrichting */
            float rq = Q->axis == 0 ? rv.z : rv.x;   /* rechtsaf: richting langs de kruisende straat */
            int right_ok = (rq > 0 ? Q->a1 - R->c : R->c - Q->a0) > 25.0f;
            int left_ok = (rq > 0 ? R->c - Q->a0 : Q->a1 - R->c) > 25.0f;
            if ((a->turning == 0 && !straight_ok) || (a->turning == 1 && !right_ok) || (a->turning == 2 && !left_ok))
                a->turning = right_ok ? 1 : (left_ok ? 2 : 0);
            a->next_road = cross;
        }
        if (a->in_turn) {
            /* bocht over een cirkelboog */
            a->turn_t += a->speed * dt / fmaxf(1.0f, a->turn_r * fabsf(a->turn_da));
            float t = fminf(a->turn_t, 1.0f);
            float ang = a->turn_a0 + a->turn_da * t;
            V3 np = v3add(a->turn_c, v3(sinf(ang) * a->turn_r, 0, cosf(ang) * a->turn_r));
            float yaw = yaw_of(a->axis, a->dir) + (a->turning == 1 ? -1.0f : 1.0f) * SGB_PI * 0.5f * t;
            vehicles_set_ai(a->veh, np, yaw, a->speed * 0.6f, 0);
            if (a->turn_t >= 1.0f) {
                a->in_turn = 0;
                a->road = a->next_road;
                a->axis = a->next_axis;
                a->dir = a->next_dir;
                a->turning = (int)(rng_next(&T.rng) % 4);
                if (a->turning == 3) a->turning = 0;
            }
            continue;
        }
        /* snelheid: afstand houden, stoppen voor rood */
        float want = a->target;
        float gap = gap_ahead(a, pos);
        if (gap < 30.0f) want = fminf(want, (gap - 7.0f) * 0.9f);
        int light = traffic_light_state(a->axis, clock);
        if (d_to_x > STOP - 0.5f && d_to_x < STOP + 25.0f && light != 0)
            want = fminf(want, (d_to_x - STOP) * 0.8f);
        /* links afslaan: wachten op tegemoetkomend verkeer */
        if (a->turning == 2 && d_to_x > 2.0f && d_to_x < STOP + 1.0f && oncoming_near(a, pos)) want = 0;
        /* voetganger/speler vlak voor de auto: remmen */
        V3 f = a->axis == 0 ? v3(0, 0, (float)a->dir) : v3((float)a->dir, 0, 0);
        V3 dp = v3sub(pp, pos);
        float pa = v3dot(dp, f);
        if (pa > 0 && pa < 9.0f && v3len(v3sub(dp, v3scale(f, pa))) < 1.8f && pveh < 0) want = 0;
        if (want < 0) want = 0;
        a->speed += clampf(want - a->speed, -9.0f * dt, 3.5f * dt);
        if (a->speed < 0) a->speed = 0;
        along += a->speed * dt * (float)a->dir;
        /* begin van de bocht op het juiste punt */
        float turn_start = a->turning == 1 ? 7.0f : (a->turning == 2 ? -0.5f : -99.0f);
        if (a->turning && cross >= 0 && d_to_x <= turn_start + 0.5f && d_to_x > turn_start - 2.0f && light != 2) {
            a->in_turn = 1;
            a->turn_t = 0;
            int right = a->turning == 1;
            /* nieuwe as/richting: rechtsaf = met de klok mee (van bovenaf) */
            V3 nf;   /* nieuwe rijrichting */
            V3 cf = f;
            V3 rv = v3(-cf.z, 0, cf.x);   /* rechts van de rijrichting? (y omhoog): rechts = (-fz, 0, fx) */
            rv = v3(cf.z * -1.0f, 0, cf.x);
            V3 rightv = v3(-cosf(yaw_of(a->axis, a->dir)), 0, sinf(yaw_of(a->axis, a->dir)));
            nf = right ? rightv : v3scale(rightv, -1.0f);
            (void)rv;
            a->next_axis = 1 - a->axis;
            a->next_dir = (a->next_axis == 0 ? nf.z : nf.x) > 0 ? 1 : -1;
            float r = right ? (8.0f - LANE) : (8.0f + LANE);
            /* middelpunt van de boog: naast de huidige positie, aan de kant van de bocht */
            a->turn_r = r;
            a->turn_c = v3add(pos, v3scale(nf, r));
            V3 from = v3sub(pos, a->turn_c);
            a->turn_a0 = atan2f(from.x, from.z);
            a->turn_da = (right ? -1.0f : 1.0f) * SGB_PI * 0.5f;
            /* draairichting van de hoek: kies het teken dat de auto vooruit laat rijden */
            V3 test = v3add(a->turn_c, v3(sinf(a->turn_a0 + a->turn_da * 0.1f) * r, 0, cosf(a->turn_a0 + a->turn_da * 0.1f) * r));
            if (v3dot(v3sub(test, pos), f) < 0) a->turn_da = -a->turn_da;
            continue;
        }
        if ((a->dir > 0 && along > R->a1 - 6.0f) || (a->dir < 0 && along < R->a0 + 6.0f)) {
            /* doodlopend eind: keren (andere rijstrook) */
            a->dir = -a->dir;
            place_on_lane(a, along);
            continue;
        }
        V3 np = lane_point(a, along);
        np.y = pos.y;
        vehicles_set_ai(a->veh, np, yaw_of(a->axis, a->dir), a->speed, a->speed < 0.5f && want < 0.5f);
    }
    /* politie: zicht op de speler? */
    if (T.stars > 0) {
        int seen = 0;
        for (int i = 0; i < T.n; i++) {
            AI *a = &T.ai[i];
            if (!a->police || a->veh < 0) continue;
            V3 pos = vehicles_pos(a->veh);
            float d = v3len(v3sub(pp, pos));
            if (d > 90.0f) continue;
            /* zichtlijn: stapjes, geblokkeerd door gebouwen */
            int blocked = 0;
            for (int s = 1; s < 16 && !blocked; s++) {
                V3 q = v3lerp(pos, pp, s / 16.0f);
                if (testscene_blocked(q.x, q.z, 0.0f)) blocked = 1;
            }
            if (!blocked) seen = 1;
        }
        T.since_seen = seen ? 0 : T.since_seen + dt;
        if (T.since_seen > 8.0f + 4.0f * T.stars) {
            T.stars--;
            T.since_seen = 0;
            log_msg("politie: ontsnapt, nog %d ster(ren)", T.stars);
            if (T.stars == 0)
                for (int i = 0; i < T.n; i++) if (T.ai[i].police && T.ai[i].veh >= 0) vehicles_set_siren(T.ai[i].veh, 0);
        }
    }
}

void traffic_clear_stars(void) {
    T.stars = 0;
    T.since_seen = 0;
    for (int i = 0; i < T.n; i++) if (T.ai[i].police && T.ai[i].veh >= 0) vehicles_set_siren(T.ai[i].veh, 0);
}
