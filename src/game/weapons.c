#include "weapons.h"
#include "../assets/assets.h"
#include "../core/log.h"
#include "gamestate.h"
#include "people.h"
#include "testscene.h"
#include "traffic.h"
#include "vehicles.h"
#include "../audio/audio.h"
#include <stdlib.h>
#include <string.h>

const WeaponDef WEAPONS[WP_COUNT] = {
    /* model, naam, prijs, munitieprijs, schade, magazijn, hagels, twee handen, tussen schoten, spreiding, bereik */
    {"wpn_pistol", "HOLLIS P9", 500, 60, 34, 15, 1, 0, 0.22f, 0.012f, 110.0f},
    {"wpn_smg", "VEKTOR 45", 1500, 120, 22, 30, 1, 1, 0.075f, 0.03f, 80.0f},
    {"wpn_rifle", "RANGER AR", 3000, 200, 45, 30, 1, 1, 0.11f, 0.008f, 200.0f},
    {"wpn_shotgun", "BRAKK 12", 2000, 150, 18, 6, 8, 1, 0.85f, 0.07f, 40.0f},
};

static struct {
    int owned[WP_COUNT], mag[WP_COUNT], res[WP_COUNT];
    int cur;
    float cool, reload_t, recoil, flash;
    V3 muzzle;
    int batch[WP_COUNT];
    RParticle part[128];
    int npart;
    unsigned rng;
} G;

void weapons_init(void) {
    memset(&G, 0, sizeof G);
    G.cur = -1;
    G.rng = 99u;
    for (int i = 0; i < WP_COUNT; i++) {
        int m = assets_find_model(WEAPONS[i].model);
        const AssetModel *am = assets_model(m);
        G.batch[i] = am && am->mesh[0] >= 0 ? r_batch_dynamic(am->mesh[0], 1, R_PASS_ALL) : -1;
    }
}

void weapons_give(int w, int ammo) {
    if (w < 0 || w >= WP_COUNT) return;
    if (!G.owned[w]) { G.owned[w] = 1; G.mag[w] = WEAPONS[w].mag; }
    G.res[w] += ammo;
    G.cur = w;
}

int weapons_owned(int w) { return w >= 0 && w < WP_COUNT && G.owned[w]; }
int weapons_current(void) { return G.cur; }
void weapons_ammo(int *mag, int *res) { *mag = G.cur >= 0 ? G.mag[G.cur] : 0; *res = G.cur >= 0 ? G.res[G.cur] : 0; }
float weapons_recoil(void) { return G.recoil; }

void weapons_next(int dir) {
    for (int k = 1; k <= WP_COUNT + 1; k++) {
        int w = ((G.cur + dir * k) % (WP_COUNT + 1) + WP_COUNT + 1) % (WP_COUNT + 1) - 1;   /* -1 = vuisten */
        if (w < 0 || G.owned[w]) { G.cur = w; return; }
    }
}

static void particle(V3 p, V3 v, float size, float life, int kind) {
    if (G.npart >= 128) return;
    RParticle *q = &G.part[G.npart++];
    q->pos[0] = p.x; q->pos[1] = p.y; q->pos[2] = p.z;
    q->vel[0] = v.x; q->vel[1] = v.y; q->vel[2] = v.z;
    q->size = size;
    q->life = life;
    q->age = 0;
    q->kind = (float)kind;
}

static void shoot_ray(V3 o, V3 d, const WeaponDef *w, V3 player) {
    float step = 0.5f;
    for (float t = 1.0f; t < w->range; t += step) {
        V3 p = v3add(o, v3scale(d, t));
        if (p.y < 0.05f) { particle(v3(p.x, 0.08f, p.z), v3(0, 1.2f, 0), 0.12f, 0.6f, 0); return; }
        /* mensen */
        int who = people_hit_test(p, 0.45f);
        if (who > 0) {
            people_shot(who, d, (float)w->damage);
            particle(p, v3scale(d, -1.0f), 0.1f, 0.4f, 0);
            traffic_crime(1, player);
            return;
        }
        /* voertuigen */
        int v = vehicles_nearest(p, 1.6f);
        if (v >= 0 && fabsf(p.y - vehicles_pos(v).y - 0.7f) < 0.8f) {
            vehicles_hit(v, p, d, (float)w->damage / 260.0f);
            particle(p, v3scale(d, -2.0f), 0.08f, 0.3f, 1);
            if (traffic_is_ai(v)) traffic_crime(1, player);
            return;
        }
        /* gebouwen */
        if (p.y < 30.0f && testscene_blocked(p.x, p.z, 0.0f)) {
            particle(v3sub(p, v3scale(d, 0.3f)), v3scale(d, -1.5f), 0.15f, 0.8f, 0);
            return;
        }
        if (t > 20.0f) step = 1.0f;
    }
}

void weapons_update(float dt, int aiming, int firing, int reload, V3 cam_pos, V3 cam_dir, V3 player) {
    G.cool -= dt;
    G.recoil *= expf(-dt * 10.0f);
    G.flash -= dt;
    for (int i = 0; i < G.npart;) {
        RParticle *q = &G.part[i];
        q->age += dt;
        if (q->age >= q->life) { G.part[i] = G.part[--G.npart]; continue; }
        for (int k = 0; k < 3; k++) q->pos[k] += q->vel[k] * dt;
        q->size += dt * 0.3f;
        i++;
    }
    if (G.cur < 0) return;
    const WeaponDef *w = &WEAPONS[G.cur];
    if (G.reload_t > 0) {
        G.reload_t -= dt;
        if (G.reload_t <= 0) {
            int need = w->mag - G.mag[G.cur];
            int take = need < G.res[G.cur] ? need : G.res[G.cur];
            G.mag[G.cur] += take;
            G.res[G.cur] -= take;
        }
        return;
    }
    if ((reload || G.mag[G.cur] == 0) && G.res[G.cur] > 0 && G.mag[G.cur] < w->mag) { G.reload_t = w->two_handed ? 2.1f : 1.4f; return; }
    if (firing && aiming && G.cool <= 0 && G.mag[G.cur] > 0) {
        G.cool = w->rate;
        G.mag[G.cur]--;
        G.recoil = fminf(1.0f, G.recoil + (w->two_handed ? 0.35f : 0.5f));
        G.flash = 0.05f;
        audio_shot(player, w->two_handed);
        V3 hand = people_player_hand_pos();
        G.muzzle = v3add(hand, v3scale(cam_dir, w->two_handed ? 0.55f : 0.2f));
        particle(G.muzzle, v3scale(cam_dir, 2.0f), 0.12f, 0.06f, 1);
        particle(G.muzzle, v3add(v3scale(cam_dir, 1.0f), v3(0, 0.5f, 0)), 0.1f, 0.5f, 0);
        for (int k = 0; k < w->pellets; k++) {
            V3 d = v3norm(v3add(cam_dir, v3((rng_f(&G.rng) - 0.5f) * 2 * w->spread, (rng_f(&G.rng) - 0.5f) * 2 * w->spread,
                                               (rng_f(&G.rng) - 0.5f) * 2 * w->spread)));
            shoot_ray(cam_pos, d, w, player);
        }
        /* schieten in het openbaar is altijd een misdaad */
        if (traffic_stars() == 0 && people_near(player, 30.0f)) traffic_crime(1, player);
    }
}

void weapons_prepare(void) {
    for (int i = 0; i < WP_COUNT; i++) {
        if (G.batch[i] < 0) continue;
        if (i != G.cur || !people_player_visible()) { r_batch_update(G.batch[i], NULL, 0); continue; }
        RInstance in;
        memset(&in, 0, sizeof in);
        in.model = people_player_hand_matrix();
        in.albedo[0] = in.albedo[1] = in.albedo[2] = 0.5f;
        in.rough = 0.5f;
        in.ao = 1.0f;
        in.pattern = 9.0f;
        r_batch_update(G.batch[i], &in, 1);
    }
}

void weapons_lights(RPointLight *out, int *n, int max) {
    if (G.flash <= 0 || *n >= max) return;
    RPointLight *l = &out[(*n)++];
    l->pos[0] = G.muzzle.x; l->pos[1] = G.muzzle.y; l->pos[2] = G.muzzle.z;
    l->radius = 7.0f;
    l->color[0] = 1.0f; l->color[1] = 0.7f; l->color[2] = 0.35f;
    l->intensity = 80.0f;
}

int weapons_particles(RParticle *out, int max) {
    int n = G.npart < max ? G.npart : max;
    memcpy(out, G.part, sizeof(RParticle) * (size_t)n);
    return n;
}

void weapons_export(int *owned, int *ammo) { for (int i = 0; i < WP_COUNT; i++) { owned[i] = G.owned[i]; ammo[i] = G.mag[i] + G.res[i]; } }
void weapons_import(const int *owned, const int *ammo) {
    for (int i = 0; i < WP_COUNT; i++) {
        G.owned[i] = owned[i];
        G.mag[i] = owned[i] ? (ammo[i] < WEAPONS[i].mag ? ammo[i] : WEAPONS[i].mag) : 0;
        G.res[i] = owned[i] ? ammo[i] - G.mag[i] : 0;
    }
    G.cur = -1;
}
