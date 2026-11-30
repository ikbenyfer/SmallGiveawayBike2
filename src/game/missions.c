#include "missions.h"
#include "../audio/audio.h"
#include "../core/log.h"
#include "../core/util.h"
#include "gamestate.h"
#include "people.h"
#include "traffic.h"
#include "vehicles.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ cutscenes */
typedef struct { float t; V3 pos, at; const char *who, *line, *voice; } Shot;

static const Shot CUT1[] = {
    {0.0f, {-55, 6, 12}, {-63, 1, 0}, "GIVEAWAY GUY", "Welkom in Big Giveaway City. Dit is jouw nieuwe stad.", "m1_01"},
    {4.0f, {-60.5f, 1.4f, 2.6f}, {-63.5f, 0.8f, 0}, "GIVEAWAY GUY", "En dit is de Giveaway Bike II. Speciaal voor jou.", "m1_02"},
    {8.0f, {-58, 2.2f, -3}, {-62.5f, 1.4f, 1.6f}, "JIJ", "Mooi ding. Wat moet ik doen?", "m1_03"},
    {11.5f, {-58, 2.2f, -3}, {-62.5f, 1.4f, 1.6f}, "GIVEAWAY GUY", "Haal een bestelling op bij Giveaway Burger en breng hem weg. Op tijd!", "m1_04"},
    {16.0f, {0}, {0}, NULL, NULL, NULL},
};
static const Shot CUT2[] = {
    {0.0f, {-6, 1.2f, -112}, {-2, 0.6f, -118}, "COACH DRE", "Vanavond rijden we een straatrace. Drie rijders, een rondje door de stad.", "m2_01"},
    {4.5f, {4, 1.0f, -125}, {-2, 0.7f, -118}, "COACH DRE", "Pak de Kestrel. Volg de checkpoints. Wie eerst is, wint.", "m2_02"},
    {9.0f, {0}, {0}, NULL, NULL, NULL},
};
static const Shot CUT3[] = {
    {0.0f, {9, 2.5f, 40}, {2, 1.0f, 30}, "NINA", "Rico heeft de kas van de crew meegenomen. Hij rijdt een rode Ardent.", "m3_01"},
    {4.5f, {9, 2.5f, 40}, {2, 1.0f, 30}, "NINA", "Rij hem klem voordat hij de stad uit is. Snel!", "m3_02"},
    {8.0f, {0}, {0}, NULL, NULL, NULL},
};

/* ------------------------------------------------------------------ racebaan (wegmiddens) */
static const V3 RACE[] = {
    {-1.8f, 0, -60}, {-1.8f, 0, -12}, {30, 0, 1.8f}, {118, 0, 0}, {60, 0, -1.8f}, {0, 0, -1.8f},
    {-60, 0, 1.8f}, {-118, 0, 0}, {-60, 0, -1.8f}, {1.8f, 0, -12}, {1.8f, 0, -60}, {1.8f, 0, -116}};
#define NRACE ((int)(sizeof RACE / sizeof RACE[0]))

enum { M_NONE, M_COURIER, M_RACE, M_CHASE };

static struct {
    int cur;           /* M_* */
    int stage;
    float t, timer;
    const Shot *cut;
    int cut_i;
    MissionView view;
    int done;
    char voice_dir[512];
    V3 cp;             /* huidig doel */
    int cp_i;
    int race_veh[4], race_cp[4];
    int target;        /* achtervolging: auto van Rico */
    int target_cp;
    char result[64];
    float result_t;
    int bike;
} M;

static const V3 START[3] = {{-61.0f, 0, 4.0f}, {-2.0f, 0, -112.0f}, {6.0f, 0, 34.0f}};
static const char *NAME[3] = {"EERSTE RIT", "STRAATRACE", "ACHTERVOLGING"};

void missions_init(const char *voice_dir) {
    memset(&M, 0, sizeof M);
    snprintf(M.voice_dir, sizeof M.voice_dir, "%s", voice_dir);
    M.target = -1;
    M.bike = vehicles_nearest(v3(-63.5f, 0, 0), 2.0f);
}

int missions_done_mask(void) { return M.done; }
void missions_set_done_mask(int m) { M.done = m; }
const MissionView *missions_view(void) { return &M.view; }
const char *missions_result(void) { return M.result_t > 0 ? M.result : NULL; }

static void result(const char *r) {
    snprintf(M.result, sizeof M.result, "%s", r);
    M.result_t = 4.0f;
}

static void begin_cut(const Shot *c) {
    M.cut = c;
    M.cut_i = -1;
    M.t = 0;
    M.view.cutscene = 1;
    r_set_dof(4.0f, 6.0f);
}

static void start(int m) {
    M.cur = m;
    M.stage = 0;
    M.t = 0;
    M.view.active = 1;
    M.view.timer = 0;
    M.view.want_vehicle = -1;
    M.view.force_player_veh = -1;
    log_msg("missie %d gestart: %s", m, NAME[m - 1]);
    begin_cut(m == M_COURIER ? CUT1 : (m == M_RACE ? CUT2 : CUT3));
}

void missions_debug_start(int idx) { start(idx + 1); }

void missions_skip_cutscene(void) {
    if (!M.view.cutscene || !M.cut) return;
    while (M.cut[M.cut_i + 1].who) M.cut_i++;
    M.t = M.cut[M.cut_i + 1].t;
}

static void finish(int ok, int reward) {
    if (ok) {
        M.done |= 1 << (M.cur - 1);
        gs_add_cash(reward);
        char b[64];
        snprintf(b, sizeof b, "MISSIE GESLAAGD  +$%d", reward);
        result(b);
    } else result("MISSIE MISLUKT");
    M.cur = M_NONE;
    M.view.active = 0;
    M.view.objective = NULL;
    M.view.timer = 0;
    M.view.want_vehicle = -1;
    if (M.target >= 0) vehicles_set_siren(M.target, 0);
}

/* AI-racer/vluchter: stuur naar het volgende punt op de baan */
static void drive_to(int veh, V3 target, float maxspeed, float dt) {
    V3 p = vehicles_pos(veh);
    V3 d = v3sub(target, p);
    float want = atan2f(d.x, d.z);
    float dy = want - vehicles_yaw(veh);
    while (dy > SGB_PI) dy -= 2 * SGB_PI;
    while (dy < -SGB_PI) dy += 2 * SGB_PI;
    DriveInput di;
    memset(&di, 0, sizeof di);
    di.steer = clampf(dy * 2.0f, -1, 1);
    float sp = vehicles_speed(veh);
    float limit = fabsf(dy) > 0.5f ? maxspeed * 0.45f : maxspeed;
    di.throttle = sp < limit ? 1.0f : 0.0f;
    di.brake = sp > limit + 3.0f ? 1.0f : 0.0f;
    vehicles_drive(veh, &di, dt);
}

void missions_update(float dt, V3 pl, int pveh, int use) {
    if (M.result_t > 0) M.result_t -= dt;
    MissionView *V = &M.view;
    if (M.cur == M_NONE) {
        V->cutscene = 0;
        V->line = V->speaker = NULL;
        /* missie starten bij een gele markering */
        for (int i = 0; i < 3; i++) {
            if (v3len(v3sub(pl, START[i])) < 3.0f) {
                static char obj[96];
                snprintf(obj, sizeof obj, "E: missie starten - %s%s", NAME[i], (M.done >> i) & 1 ? " (gedaan)" : "");
                V->objective = obj;
                if (use) start(i + 1);
                return;
            }
        }
        V->objective = NULL;
        return;
    }
    /* cutscene */
    if (V->cutscene) {
        M.t += dt;
        while (M.cut[M.cut_i + 1].who && M.t >= M.cut[M.cut_i + 1].t) {
            M.cut_i++;
            const Shot *c = &M.cut[M.cut_i];
            V->cam_pos = c->pos;
            V->cam_at = c->at;
            V->speaker = c->who;
            V->line = c->line;
            char path[700];
            snprintf(path, sizeof path, "%s%s.mp3", M.voice_dir, c->voice);
            audio_voice(path);
        }
        if (!M.cut[M.cut_i + 1].who && M.t >= M.cut[M.cut_i + 1].t) {
            V->cutscene = 0;
            V->speaker = V->line = NULL;
            r_set_dof(0, 1);
            /* missie echt beginnen */
            if (M.cur == M_COURIER) {
                M.stage = 0;
                V->want_vehicle = M.bike;
                V->objective = "Stap op de Giveaway Bike II (F)";
            } else if (M.cur == M_RACE) {
                static const char *models[4] = {"veh_kestrel_gt", "veh_ardent", "veh_kestrel_gt", "veh_volta_cab"};
                static const float cols[4][3] = {{0.06f, 0.12f, 0.3f}, {0.08f, 0.08f, 0.09f}, {0.55f, 0.06f, 0.05f}, {0.85f, 0.62f, 0.05f}};
                for (int k = 0; k < 4; k++) {
                    M.race_veh[k] = vehicles_spawn(models[k], v3(-1.8f + (k % 2) * 3.6f, 0, -118.0f - (k / 2) * 7.0f), 0.0f, cols[k]);
                    M.race_cp[k] = 0;
                }
                V->force_player_veh = M.race_veh[0];
                M.cp_i = 0;
                M.stage = 0;
                M.timer = 3.0f;   /* aftellen */
                V->objective = "Klaar...";
            } else {
                float col[3] = {0.5f, 0.04f, 0.03f};
                M.target = vehicles_spawn("veh_ardent", v3(1.8f, 0, 24.0f), 0.0f, col);
                M.target_cp = 0;
                V->objective = "Rij Rico klem! (ramm zijn auto)";
                V->timer = 150.0f;
                traffic_crime(1, pl);
            }
        }
        return;
    }
    M.t += dt;
    if (M.cur == M_COURIER) {
        static const V3 PICK = {-12.3f, 0.15f, -75.0f}, DROP = {11.0f, 0.15f, 118.0f};
        if (M.stage == 0 && pveh >= 0 && pveh == M.bike) { M.stage = 1; V->objective = "Rij naar GIVEAWAY BURGER (de gele markering)"; M.cp = PICK; }
        if (M.stage >= 1 && pveh != M.bike && v3len(v3sub(pl, M.cp)) > 6.0f && M.stage < 3) V->objective = "Stap weer op je fiets!";
        else if (M.stage == 1) V->objective = "Rij naar GIVEAWAY BURGER (de gele markering)";
        if (M.stage == 1 && v3len(v3sub(pl, PICK)) < 4.0f) {
            M.stage = 2;
            M.cp = DROP;
            V->timer = 75.0f;
            V->objective = "Bestelling opgehaald! Bezorg hem bij de klant voor de tijd op is";
            audio_impact(pl, 0.1f);
        }
        if (M.stage == 2) {
            V->timer -= dt;
            if (V->timer <= 0) { finish(0, 0); return; }
            if (v3len(v3sub(pl, DROP)) < 4.0f) finish(1, 500);
        }
    } else if (M.cur == M_RACE) {
        if (M.timer > 0) {
            M.timer -= dt;
            V->objective = M.timer > 2 ? "3" : (M.timer > 1 ? "2" : (M.timer > 0 ? "1" : "START!"));
            return;
        }
        V->objective = "Race! Volg de checkpoints";
        M.cp = RACE[M.cp_i];
        if (v3len(v3sub(pl, M.cp)) < 9.0f) {
            M.cp_i++;
            if (M.cp_i >= NRACE) {
                int place = 1;
                for (int k = 1; k < 4; k++) if (M.race_cp[k] >= NRACE) place++;
                finish(place == 1, place == 1 ? 1500 : 0);
                if (place > 1) { char b[64]; snprintf(b, sizeof b, "MISSIE MISLUKT - je werd %de", place); result(b); }
                return;
            }
        }
        for (int k = 1; k < 4; k++) {
            int v = M.race_veh[k];
            if (M.race_cp[k] >= NRACE) { DriveInput s0 = {0}; s0.brake = 1; vehicles_drive(v, &s0, dt); continue; }
            V3 t = RACE[M.race_cp[k]];
            drive_to(v, t, 26.0f + 2.0f * k, dt);
            if (v3len(v3sub(vehicles_pos(v), t)) < 9.0f) M.race_cp[k]++;
        }
    } else if (M.cur == M_CHASE) {
        V->timer -= dt;
        if (V->timer <= 0) { finish(0, 0); return; }
        if (M.target >= 0) {
            M.cp = vehicles_pos(M.target);
            if (vehicles_damage(M.target) > 0.6f) { finish(1, 2000); return; }
            V3 t = RACE[M.target_cp % NRACE];
            drive_to(M.target, t, 21.0f, dt);
            if (v3len(v3sub(vehicles_pos(M.target), t)) < 9.0f) M.target_cp++;
        }
    }
}

static int ring(RParticle *out, int max, V3 c, float r, float h, int kind) {
    int n = 0;
    float t = (float)(SDL_GetTicks() % 100000) / 1000.0f;
    for (int i = 0; i < 24 && n < max; i++) {
        float a = i / 24.0f * 6.2831f + t * 0.8f;
        RParticle *p = &out[n++];
        p->pos[0] = c.x + cosf(a) * r; p->pos[1] = c.y + 0.4f + h * (0.5f + 0.5f * sinf(t * 2.0f + i)); p->pos[2] = c.z + sinf(a) * r;
        p->size = 0.35f;
        p->vel[0] = p->vel[1] = p->vel[2] = 0;
        p->life = 1.0f;
        p->age = 0.35f;
        p->kind = (float)kind;
    }
    return n;
}

int missions_particles(RParticle *out, int max) {
    int n = 0;
    if (M.cur == M_NONE) {
        for (int i = 0; i < 3; i++) n += ring(out + n, max - n, START[i], 1.4f, 1.6f, 1);
    } else if (!M.view.cutscene && (M.cur != M_COURIER || M.stage >= 1)) {
        n += ring(out + n, max - n, M.cp, M.cur == M_RACE ? 6.0f : 2.5f, 3.0f, 1);
    }
    return n;
}

void missions_markers(V3 *out, int *col, int *n, int max) {
    *n = 0;
    if (M.cur == M_NONE) {
        for (int i = 0; i < 3 && *n < max; i++) { out[*n] = START[i]; col[(*n)++] = 1; }
    } else if (!M.view.cutscene) { out[*n] = M.cp; col[(*n)++] = 2; }
}
