#include "missions.h"
#include "../audio/audio.h"
#include "../core/log.h"
#include "../core/util.h"
#include "gamestate.h"
#include "people.h"
#include "shops.h"
#include "traffic.h"
#include "vehicles.h"
#include "weapons.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>

/* Verhaal (zie docs/gameplan.md, "Verhaal"):
 * Je komt aan in Big Giveaway City en gaat werken voor de Giveaway Guy, die de stad al jaren gratis spullen geeft.
 * Via Coach Dre (straatracer) en Nina (de crew) ontdek je dat Vince Jackpot elke giveaway in de stad wil inpikken:
 * Rico steelt de kas, Jackpot hangt nep-posters op, zijn geldwagen vervoert het geld, zijn mannen vallen Dre's garage aan.
 * Finale: je rijdt Jackpot klem in zijn gouden Kestrel. Daarna een slotscène.
 * Missies gaan op volgorde open; gedane missies kun je opnieuw spelen. */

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
static const Shot CUT4[] = {
    {0.0f, {15, 2.0f, -14}, {8, 1.0f, -20}, "NINA", "Goed werk met Rico. Maar hij werkte niet alleen.", "m4_01"},
    {4.0f, {13, 1.6f, -26}, {9, 1.3f, -20}, "NINA", "Vince Jackpot wil elke giveaway in deze stad voor zichzelf.", "m4_02"},
    {8.5f, {11, 2.4f, -12}, {6.4f, 0.8f, -20}, "NINA", "Breng de kas in die auto naar de bank. Zijn mensen zitten erachter. Geen krassen!", "m4_03"},
    {14.0f, {0}, {0}, NULL, NULL, NULL},
};
static const Shot CUT5[] = {
    {0.0f, {-5, 1.8f, 66}, {-10.5f, 1.4f, 60}, "GIVEAWAY GUY", "Kijk dit. Nep-posters: 'Gratis auto bij Jackpot'. Allemaal oplichterij.", "m5_01"},
    {5.0f, {-14, 2.4f, 52}, {-10.5f, 1.2f, 60}, "GIVEAWAY GUY", "Haal ze weg, te voet, voordat de hele stad erin trapt.", "m5_02"},
    {9.5f, {0}, {0}, NULL, NULL, NULL},
};
static const Shot CUT6[] = {
    {0.0f, {-24, 2.2f, 16}, {-30, 1.2f, 10.5f}, "NINA", "Jackpot's geldwagen rijdt elke avond dezelfde ronde.", "m6_01"},
    {4.0f, {-36, 1.6f, 14}, {-30, 1.3f, 10.5f}, "NINA", "Ram hem tot hij stilstaat, pak de tas en schud de politie af.", "m6_02"},
    {8.5f, {-26, 1.7f, 6}, {-30, 1.5f, 10.5f}, "JIJ", "Dat geld gaat terug naar de stad.", "m6_03"},
    {11.5f, {0}, {0}, NULL, NULL, NULL},
};
static const Shot CUT7[] = {
    {0.0f, {72, 2.5f, -2}, {80, 1.5f, -10}, "COACH DRE", "Ze weten dat jij het was. Jackpot stuurt zijn jongens naar mijn garage.", "m7_01"},
    {5.0f, {68, 1.7f, -14}, {72, 1.4f, -10.5f}, "COACH DRE", "Hier, een Hollis P9. Hou ze tegen!", "m7_02"},
    {8.5f, {0}, {0}, NULL, NULL, NULL},
};
static const Shot CUT8[] = {
    {0.0f, {4, 1.3f, 146}, {1.8f, 1.0f, 152}, "VINCE JACKPOT", "Jij bent dat joch met die fiets? Deze stad is van mij.", "m8_01"},
    {5.0f, {16, 3.0f, 134}, {10.5f, 1.2f, 140}, "NINA", "Hij vlucht in zijn gouden Kestrel. Dit is het. Pak hem!", "m8_02"},
    {10.0f, {0}, {0}, NULL, NULL, NULL},
};
static const Shot CUT_END[] = {
    {0.0f, {-8, 3.0f, -6}, {0, 1.5f, 0}, "GIVEAWAY GUY", "Het is voorbij. Jackpot zit vast en de kas is terug.", "end_01"},
    {4.5f, {-30, 14.0f, 30}, {0, 4.0f, -40}, "GIVEAWAY GUY", "Big Giveaway City geeft weer weg. Aan iedereen.", "end_02"},
    {9.0f, {6, 1.7f, 4}, {0, 1.4f, 0}, "JIJ", "En ik? Ik hou de fiets.", "end_03"},
    {12.5f, {0}, {0}, NULL, NULL, NULL},
};

/* ------------------------------------------------------------------ racebaan (wegmiddens) */
static const V3 RACE[] = {
    {-1.8f, 0, -60}, {-1.8f, 0, -12}, {30, 0, 1.8f}, {118, 0, 0}, {60, 0, -1.8f}, {0, 0, -1.8f},
    {-60, 0, 1.8f}, {-118, 0, 0}, {-60, 0, -1.8f}, {1.8f, 0, -12}, {1.8f, 0, -60}, {1.8f, 0, -116}};
#define NRACE ((int)(sizeof RACE / sizeof RACE[0]))
/* vluchtroute van de geldwagen en Jackpot: lange lus over beide straten */
static const V3 LOOP[] = {
    {1.8f, 0, 60}, {1.8f, 0, 140}, {-1.8f, 0, 140}, {-1.8f, 0, 12}, {-60, 0, 1.8f}, {-140, 0, 1.8f}, {-140, 0, -1.8f},
    {-12, 0, -1.8f}, {-1.8f, 0, -60}, {-1.8f, 0, -140}, {1.8f, 0, -140}, {1.8f, 0, -12}, {60, 0, 1.8f}, {140, 0, 1.8f},
    {140, 0, -1.8f}, {12, 0, -1.8f}};
#define NLOOP ((int)(sizeof LOOP / sizeof LOOP[0]))
/* nep-posters (stoepen) */
static const V3 POSTERS[] = {{10.5f, 0.15f, 95}, {-60, 0.15f, -10.5f}, {100, 0.15f, 10.5f}, {-10.5f, 0.15f, -110}};
#define NPOST ((int)(sizeof POSTERS / sizeof POSTERS[0]))

enum { M_NONE, M_COURIER, M_RACE, M_CHASE, M_CASH, M_POSTERS, M_VAN, M_DEFEND, M_FINALE, M_COUNT };
#define NMIS (M_COUNT - 1)

static const V3 START[NMIS] = {{-61.0f, 0, 4.0f}, {-2.0f, 0, -112.0f}, {6.0f, 0, 34.0f}, {10.5f, 0.15f, -20.0f},
                               {-10.5f, 0.15f, 60.0f}, {-30.0f, 0.15f, 10.5f}, {72.0f, 0.15f, -10.5f}, {10.5f, 0.15f, 140.0f}};
static const char *NAME[NMIS] = {"EERSTE RIT", "STRAATRACE", "ACHTERVOLGING", "GELDTRANSPORT", "NEP-POSTERS",
                                 "DE GELDWAGEN", "DRE'S GARAGE", "JACKPOT"};
static const Shot *CUTS[NMIS] = {CUT1, CUT2, CUT3, CUT4, CUT5, CUT6, CUT7, CUT8};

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
    int target;        /* achtervolging: auto van Rico / geldwagen / Jackpot */
    int target_cp;
    int car;           /* geldtransport: auto van de speler */
    int posters;       /* bitmasker opgehaalde posters */
    int ending;        /* slotscène bezig */
    char result[64];
    float result_t;
    int bike;
} M;

void missions_init(const char *voice_dir) {
    memset(&M, 0, sizeof M);
    snprintf(M.voice_dir, sizeof M.voice_dir, "%s", voice_dir);
    M.target = -1;
    M.car = -1;
    M.bike = vehicles_nearest(v3(-63.5f, 0, 0), 2.0f);
}

int missions_done_mask(void) { return M.done; }
void missions_set_done_mask(int m) { M.done = m; }
const MissionView *missions_view(void) { return &M.view; }
const char *missions_result(void) { return M.result_t > 0 ? M.result : NULL; }

/* missie i (0-based) is te spelen: de eerste, of de vorige is gedaan */
static int unlocked(int i) { return i == 0 || ((M.done >> (i - 1)) & 1); }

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
    begin_cut(CUTS[m - 1]);
}

void missions_debug_start(int idx) { start(idx + 1); }

void missions_skip_cutscene(void) {
    if (!M.view.cutscene || !M.cut) return;
    while (M.cut[M.cut_i + 1].who) M.cut_i++;
    M.t = M.cut[M.cut_i + 1].t;
}

static void cleanup(void) {
    if (M.target >= 0) vehicles_set_siren(M.target, 0);
    M.target = -1;
    people_clear_hostiles();
}

static void finish(int ok, int reward) {
    int was = M.cur;
    if (ok) {
        M.done |= 1 << (M.cur - 1);
        gs_add_cash(reward);
        char b[64];
        snprintf(b, sizeof b, "MISSIE GESLAAGD  +$%d", reward);
        result(b);
    } else result("MISSIE MISLUKT");
    cleanup();
    M.cur = M_NONE;
    M.view.active = 0;
    M.view.objective = NULL;
    M.view.timer = 0;
    M.view.want_vehicle = -1;
    if (ok && was == M_FINALE) {   /* slotscène */
        M.ending = 1;
        M.view.active = 1;
        begin_cut(CUT_END);
    }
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

static void flee_loop(float speed, float dt) {
    V3 t = LOOP[M.target_cp % NLOOP];
    drive_to(M.target, t, speed, dt);
    if (v3len(v3sub(vehicles_pos(M.target), t)) < 9.0f) M.target_cp++;
}

/* missie echt beginnen na de cutscene */
static void begin_play(V3 pl) {
    MissionView *V = &M.view;
    switch (M.cur) {
    case M_COURIER:
        M.stage = 0;
        V->want_vehicle = M.bike;
        V->objective = "Stap op de Giveaway Bike II (F)";
        break;
    case M_RACE: {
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
        break;
    }
    case M_CHASE: {
        float col[3] = {0.5f, 0.04f, 0.03f};
        M.target = vehicles_spawn("veh_ardent", v3(1.8f, 0, 24.0f), 0.0f, col);
        M.target_cp = 0;
        V->objective = "Rij Rico klem! (ramm zijn auto)";
        V->timer = 150.0f;
        traffic_crime(1, pl);
        break;
    }
    case M_CASH: {
        float col[3] = {0.1f, 0.12f, 0.14f};
        M.car = vehicles_spawn("veh_volta_cab", v3(6.4f, 0, -20.0f), 0.0f, col);
        V->want_vehicle = M.car;
        V->objective = "Stap in de auto met de kas (F)";
        M.stage = 0;
        break;
    }
    case M_POSTERS:
        M.posters = 0;
        V->timer = 150.0f;
        V->objective = "Haal de 4 nep-posters weg (te voet)";
        break;
    case M_VAN: {
        float col[3] = {0.04f, 0.04f, 0.045f};
        M.target = vehicles_spawn("veh_interceptor", v3(1.8f, 0, 40.0f), 0.0f, col);
        M.target_cp = 0;
        M.stage = 0;
        V->timer = 180.0f;
        V->objective = "Ram de zwarte geldwagen tot hij stilstaat";
        break;
    }
    case M_DEFEND: {
        if (!weapons_owned(WP_PISTOL)) weapons_give(WP_PISTOL, 60);
        else weapons_give(WP_PISTOL, 30);
        static const V3 sp[6] = {{110, 0, 4}, {118, 0, -3}, {104, 0, 6}, {126, 0, 1}, {114, 0, -6}, {132, 0, 3}};
        for (int k = 0; k < 6; k++) people_spawn_hostile(sp[k], 900 + k);
        V->objective = "Hou Jackpot's mannen tegen! (rechtermuis = richten, links = schieten)";
        break;
    }
    case M_FINALE: {
        float col[3] = {0.85f, 0.65f, 0.08f};
        M.target = vehicles_spawn("veh_kestrel_gt", v3(1.8f, 0, 152.0f), 0.0f, col);
        M.target_cp = 2;
        V->timer = 200.0f;
        V->objective = "Rij Vince Jackpot klem!";
        traffic_crime(2, pl);
        break;
    }
    }
}

void missions_update(float dt, V3 pl, int pveh, int use) {
    if (M.result_t > 0) M.result_t -= dt;
    MissionView *V = &M.view;
    /* neergegaan: wakker worden bij je huis */
    if (GS.health <= 0.0f) {
        if (M.cur != M_NONE) finish(0, 0);
        gs_heal(100);
        gs_pay(GS.cash >= 100 ? 100 : GS.cash);
        while (traffic_stars() > 0) traffic_clear_stars();
        const ShopDef *h = &SHOPS[SH_HOME];
        if (pveh < 0) people_place_player(v3add(h->door, v3(-sinf(h->door_yaw) * 1.6f, 0, -cosf(h->door_yaw) * 1.6f)), h->door_yaw + SGB_PI, people_player_style(), 1);
        result("NEERGEGAAN - wakker bij je huis (-$100)");
        return;
    }
    if (M.cur == M_NONE && !M.ending) {
        V->cutscene = 0;
        V->line = V->speaker = NULL;
        /* missie starten bij een gele markering */
        for (int i = 0; i < NMIS; i++) {
            if (!unlocked(i)) continue;
            if (v3len(v3sub(pl, START[i])) < 3.0f) {
                static char obj[96];
                snprintf(obj, sizeof obj, "E: missie %d starten - %s%s", i + 1, NAME[i], (M.done >> i) & 1 ? " (gedaan)" : "");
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
            if (M.ending) {
                M.ending = 0;
                V->active = 0;
                result("VERHAAL UITGESPEELD - de stad is weer van iedereen");
                M.result_t = 8.0f;
                return;
            }
            begin_play(pl);
        }
        return;
    }
    M.t += dt;
    switch (M.cur) {
    case M_COURIER: {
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
        break;
    }
    case M_RACE:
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
        break;
    case M_CHASE:
        V->timer -= dt;
        if (V->timer <= 0) { finish(0, 0); return; }
        if (M.target >= 0) {
            M.cp = vehicles_pos(M.target);
            if (vehicles_damage(M.target) > 0.6f) { finish(1, 2000); return; }
            V3 t = RACE[M.target_cp % NRACE];
            drive_to(M.target, t, 21.0f, dt);
            if (v3len(v3sub(vehicles_pos(M.target), t)) < 9.0f) M.target_cp++;
        }
        break;
    case M_CASH: {
        static const V3 BANK = {8.0f, 0.0f, -130.0f};
        if (M.stage == 0 && pveh == M.car) {
            M.stage = 1;
            V->want_vehicle = -1;
            V->timer = 100.0f;
            M.cp = BANK;
            traffic_crime(2, pl);
        }
        if (M.stage == 1) {
            V->timer -= dt;
            float dmg = vehicles_damage(M.car);
            static char obj[96];
            snprintf(obj, sizeof obj, "Breng de kas naar de GIVEAWAY BANK - schade %d%% (max 50%%)", (int)(dmg * 100));
            V->objective = pveh == M.car ? obj : "Stap weer in de auto met de kas!";
            if (dmg > 0.5f) { finish(0, 0); result("MISSIE MISLUKT - de kas is beschadigd"); return; }
            if (V->timer <= 0) { finish(0, 0); return; }
            if (pveh == M.car && v3len(v3sub(pl, BANK)) < 6.0f) finish(1, 3000);
        }
        break;
    }
    case M_POSTERS: {
        V->timer -= dt;
        if (V->timer <= 0) { finish(0, 0); return; }
        int left = 0, near = -1;
        float best = 1e9f;
        for (int k = 0; k < NPOST; k++) {
            if ((M.posters >> k) & 1) continue;
            left++;
            float d = v3len(v3sub(pl, POSTERS[k]));
            if (d < best) { best = d; near = k; }
        }
        if (near >= 0) M.cp = POSTERS[near];
        static char obj[96];
        if (pveh >= 0 && best < 8.0f) V->objective = "Stap af: posters weghalen gaat alleen te voet";
        else { snprintf(obj, sizeof obj, "Haal de nep-posters weg: nog %d", left); V->objective = obj; }
        if (near >= 0 && pveh < 0 && best < 2.5f) {
            M.posters |= 1 << near;
            audio_impact(pl, 0.05f);
            if (left == 1) finish(1, 1500);
        }
        break;
    }
    case M_VAN:
        V->timer -= dt;
        if (V->timer <= 0 && M.stage < 2) { finish(0, 0); return; }
        if (M.stage == 0) {   /* rammen */
            M.cp = vehicles_pos(M.target);
            flee_loop(19.0f, dt);
            if (vehicles_damage(M.target) > 0.5f) {
                M.stage = 1;
                V->objective = "Hij staat stil! Pak de geldtas uit de wagen (te voet)";
            }
        } else if (M.stage == 1) {   /* tas pakken */
            DriveInput s0 = {0};
            s0.brake = 1;
            vehicles_drive(M.target, &s0, dt);
            M.cp = vehicles_pos(M.target);
            if (pveh < 0 && v3len(v3sub(pl, M.cp)) < 3.5f) {
                M.stage = 2;
                traffic_crime(3, pl);
                V->timer = 0;
                audio_impact(pl, 0.1f);
            }
        } else {   /* politie kwijtraken */
            V->objective = "Je hebt de tas! Schud de politie af (buiten zicht blijven)";
            M.cp = pl;
            if (traffic_stars() == 0) finish(1, 8000);
        }
        break;
    case M_DEFEND: {
        int left = people_hostiles_left();
        static char obj[96];
        snprintf(obj, sizeof obj, "Hou Jackpot's mannen tegen! Nog %d", left);
        V->objective = obj;
        M.cp = v3(115, 0, 0);
        if (left == 0) finish(1, 4000);
        break;
    }
    case M_FINALE:
        V->timer -= dt;
        if (V->timer <= 0) { finish(0, 0); return; }
        M.cp = vehicles_pos(M.target);
        flee_loop(27.0f, dt);
        if (vehicles_damage(M.target) > 0.7f) finish(1, 25000);
        break;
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
        for (int i = 0; i < NMIS; i++) if (unlocked(i)) n += ring(out + n, max - n, START[i], 1.4f, 1.6f, 1);
    } else if (!M.view.cutscene && (M.cur != M_COURIER || M.stage >= 1) && !(M.cur == M_CASH && M.stage == 0) &&
               M.cur != M_DEFEND && !(M.cur == M_VAN && M.stage == 2)) {
        n += ring(out + n, max - n, M.cp, M.cur == M_RACE ? 6.0f : 2.5f, 3.0f, 1);
    }
    return n;
}

void missions_markers(V3 *out, int *col, int *n, int max) {
    *n = 0;
    if (M.cur == M_NONE) {
        for (int i = 0; i < NMIS && *n < max; i++)
            if (unlocked(i)) { out[*n] = START[i]; col[(*n)++] = (M.done >> i) & 1 ? 3 : 1; }
    } else if (!M.view.cutscene) { out[*n] = M.cp; col[(*n)++] = 2; }
}

void missions_cancel(void) {
    if (M.cur == M_NONE && !M.ending) return;
    M.ending = 0;
    finish(0, 0);
    M.view.cutscene = 0;
    M.view.line = M.view.speaker = NULL;
    M.view.force_player_veh = -1;
    M.result_t = 0;
    r_set_dof(0, 1);
}
