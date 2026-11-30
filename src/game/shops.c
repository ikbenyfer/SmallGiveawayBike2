#include "shops.h"
#include "gamestate.h"
#include "people.h"
#include "traffic.h"
#include "vehicles.h"
#include "weapons.h"
#include <stdio.h>
#include <string.h>

/* deuren aan de stoep van de hoofdstraat (gebouwen staan vanaf |x| = 13), interieurs op x = 400.. */
const ShopDef SHOPS[SH_COUNT] = {
    {"BLOCK ARMS", {12.3f, 0.15f, -95.0f}, -SGB_PI * 0.5f, {400, 0.0f, 400}, 0.55f, 0.08f, 0.06f},
    {"GIVEAWAY BURGER", {-12.3f, 0.15f, -75.0f}, SGB_PI * 0.5f, {440, 0.0f, 400}, 0.95f, 0.6f, 0.1f},
    {"DRIP", {12.3f, 0.15f, 30.0f}, -SGB_PI * 0.5f, {480, 0.0f, 400}, 0.2f, 0.45f, 0.9f},
    {"BLING", {-12.3f, 0.15f, 50.0f}, SGB_PI * 0.5f, {520, 0.0f, 400}, 0.95f, 0.8f, 0.3f},
    {"BLOCK GYM", {12.3f, 0.15f, 75.0f}, -SGB_PI * 0.5f, {560, 0.0f, 400}, 0.3f, 0.8f, 0.3f},
    {"GIVEAWAY MART", {-12.3f, 0.15f, -30.0f}, SGB_PI * 0.5f, {600, 0.0f, 400}, 0.2f, 0.75f, 0.35f},
    {"BLOCK SPRAY", {80.0f, 0.03f, -4.0f}, 0.0f, {0, 0, 0}, 0.8f, 0.2f, 0.8f},
};

static struct {
    int inside;           /* -1 buiten */
    int menu;
    char text[1024];
    char msg[128];
    float msg_t;
    float mart_cool;
    int gym;
    float spray_cool;
} S = {-1, 0};

void shops_init(void) {
    S.inside = -1;
    for (int i = 0; i < SH_COUNT; i++) {
        if (i == SH_SPRAY) continue;
        V3 c = SHOPS[i].room;
        people_spawn_static(v3(c.x, 0.0f, c.z - 2.8f), 0.0f, 50 + i);   /* achter de toonbank, kijkt naar de deur (+z) */
    }
}

static void say(const char *m) {
    snprintf(S.msg, sizeof S.msg, "%s", m);
    S.msg_t = 3.0f;
}

const char *shops_message(void) { return S.msg_t > 0 ? S.msg : NULL; }
int shops_inside(void) { return S.inside; }
int shops_menu_open(void) { return S.menu; }
int shops_sprint_bonus(void) { return S.gym; }

static void build_menu(void) {
    char *t = S.text;
    size_t n = sizeof S.text;
    int i = S.inside;
    int w = snprintf(t, n, "%s   (geld: $%d)\n\n", SHOPS[i].name, GS.cash);
    t += w; n -= (size_t)w;
    switch (i) {
    case SH_ARMS:
        for (int k = 0; k < WP_COUNT; k++) {
            w = snprintf(t, n, "%d  %-10s $%-5d   munitie $%d\n", k + 1, WEAPONS[k].name, weapons_owned(k) ? 0 : WEAPONS[k].price,
                         WEAPONS[k].ammo_price);
            t += w; n -= (size_t)w;
        }
        snprintf(t, n, "\n(eigen wapen kiezen = munitie kopen)\n0  weg");
        break;
    case SH_BURGER: snprintf(t, n, "1  GIVEAWAY BURGER       $10   (+40 gezondheid)\n2  MENU XL                $25   (gezondheid vol)\n0  weg"); break;
    case SH_DRIP: snprintf(t, n, "1  ander shirt            $100\n2  andere broek           $80\n3  loopstijl wisselen     $50\n0  weg"); break;
    case SH_BLING: snprintf(t, n, "1  gouden ketting         $5000\n2  horloge                $2500\n0  weg"); break;
    case SH_GYM: snprintf(t, n, "1  training (sprint +10%%) $50\n0  weg"); break;
    case SH_MART:
        snprintf(t, n, "1  snack                  $5    (+10 gezondheid)\n2  energiedrank           $8    (+20 gezondheid)\n3  KASSA OVERVALLEN       ($10.000, 2 sterren)%s\n0  weg",
                 S.mart_cool > 0 ? "  (leeg, kom later terug)" : "");
        break;
    default: snprintf(t, n, "0  weg"); break;
    }
}

const char *shops_menu_text(void) {
    if (!S.menu) return NULL;
    build_menu();
    return S.text;
}

void shops_menu_key(int d) {
    if (!S.menu) return;
    if (d == 0) { S.menu = 0; return; }
    int i = S.inside;
    char m[128];
    switch (i) {
    case SH_ARMS:
        if (d >= 1 && d <= WP_COUNT) {
            int k = d - 1;
            if (!weapons_owned(k)) {
                if (gs_pay(WEAPONS[k].price)) { weapons_give(k, WEAPONS[k].mag * 3); snprintf(m, sizeof m, "%s gekocht", WEAPONS[k].name); say(m); }
                else say("te weinig geld");
            } else if (gs_pay(WEAPONS[k].ammo_price)) { weapons_give(k, WEAPONS[k].mag * 2); say("munitie gekocht"); }
            else say("te weinig geld");
        }
        break;
    case SH_BURGER:
        if (d == 1) { if (gs_pay(10)) { gs_heal(40); say("lekker!"); } else say("te weinig geld"); }
        if (d == 2) { if (gs_pay(25)) { gs_heal(100); say("helemaal vol"); } else say("te weinig geld"); }
        break;
    case SH_DRIP:
        if (d == 1) { if (gs_pay(100)) { GS.shirt_color = (GS.shirt_color + 1) % 10; say("nieuw shirt"); } else say("te weinig geld"); }
        if (d == 2) { if (gs_pay(80)) { GS.pants_color = (GS.pants_color + 1) % 6; say("nieuwe broek"); } else say("te weinig geld"); }
        if (d == 3) { if (gs_pay(50)) { people_set_player_style(people_player_style() + 1); say("nieuwe loopstijl"); } else say("te weinig geld"); }
        break;
    case SH_BLING:
        if (d == 1) { if (gs_pay(5000)) say("gouden ketting gekocht"); else say("te weinig geld"); }
        if (d == 2) { if (gs_pay(2500)) say("horloge gekocht"); else say("te weinig geld"); }
        break;
    case SH_GYM:
        if (d == 1) { if (gs_pay(50)) { if (S.gym < 5) S.gym++; say("getraind: je sprint harder"); } else say("te weinig geld"); }
        break;
    case SH_MART:
        if (d == 1) { if (gs_pay(5)) { gs_heal(10); say("snack"); } else say("te weinig geld"); }
        if (d == 2) { if (gs_pay(8)) { gs_heal(20); say("energiedrank"); } else say("te weinig geld"); }
        if (d == 3) {
            if (S.mart_cool > 0) say("de kassa is leeg");
            else {
                gs_add_cash(10000);
                S.mart_cool = 180.0f;
                traffic_crime(2, SHOPS[SH_MART].door);
                say("OVERVAL! +$10.000 - de politie komt eraan");
                S.menu = 0;
            }
        }
        break;
    }
}

const char *shops_update(float dt, V3 pl, int use, int in_vehicle, int veh) {
    if (S.msg_t > 0) S.msg_t -= dt;
    if (S.mart_cool > 0) S.mart_cool -= dt;
    if (S.spray_cool > 0) S.spray_cool -= dt;
    static char hint[128];
    if (in_vehicle) {
        /* BLOCK SPRAY: erin rijden */
        if (v3len(v3sub(pl, SHOPS[SH_SPRAY].door)) < 4.0f && S.spray_cool <= 0) {
            if (gs_pay(500)) {
                float c[3] = {0.1f + (GS.cash % 7) * 0.1f, 0.2f, 0.5f};
                vehicles_repair(veh, c);
                while (traffic_stars() > 0) traffic_clear_stars();
                say("BLOCK SPRAY: gespoten en gerepareerd - politie kwijt ($500)");
            } else say("BLOCK SPRAY kost $500");
            S.spray_cool = 10.0f;
        }
        return NULL;
    }
    if (S.inside < 0) {
        for (int i = 0; i < SH_COUNT; i++) {
            if (i == SH_SPRAY) continue;
            if (v3len(v3sub(pl, SHOPS[i].door)) < 1.8f) {
                if (use) {
                    S.inside = i;
                    V3 c = SHOPS[i].room;
                    people_place_player(v3(c.x, 0.0f, c.z + 3.5f), SGB_PI, people_player_style(), 1);
                    return NULL;
                }
                snprintf(hint, sizeof hint, "E: naar binnen - %s", SHOPS[i].name);
                return hint;
            }
        }
        return NULL;
    }
    V3 c = SHOPS[S.inside].room;
    if (v3len(v3sub(pl, v3(c.x, 0, c.z + 4.3f))) < 1.4f) {      /* deur van binnen */
        if (use) {
            const ShopDef *d = &SHOPS[S.inside];
            V3 out = v3add(d->door, v3(-sinf(d->door_yaw) * 1.6f, 0, -cosf(d->door_yaw) * 1.6f));
            people_place_player(out, d->door_yaw + SGB_PI, people_player_style(), 1);
            S.inside = -1;
            S.menu = 0;
            return NULL;
        }
        return "E: naar buiten";
    }
    if (v3len(v3sub(pl, v3(c.x, 0, c.z - 1.2f))) < 1.6f) {      /* toonbank */
        if (use) S.menu = 1;
        return S.menu ? NULL : "E: kopen";
    }
    return NULL;
}
