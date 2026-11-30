#include "gamestate.h"
#include <stdio.h>
#include <string.h>

GameState GS;

void gs_new(void) {
    memset(&GS, 0, sizeof GS);
    GS.cash = 500;
    GS.health = 100.0f;
    GS.hour = 13.0f;
}

int gs_pay(int a) {
    if (a > GS.cash) return 0;
    GS.cash -= a;
    return 1;
}

void gs_add_cash(int a) { GS.cash += a; }
void gs_damage(float hp) { GS.health = GS.health - hp < 0 ? 0 : GS.health - hp; }
void gs_heal(float hp) { GS.health = GS.health + hp > 100 ? 100 : GS.health + hp; }

static void slot_path(const char *appdata, int slot, char *buf, int n) { snprintf(buf, (size_t)n, "%ssave%d.txt", appdata, slot); }

int gs_save(const char *appdata, int slot) {
    char p[1200];
    slot_path(appdata, slot, p, sizeof p);
    FILE *f = fopen(p, "w");
    if (!f) return 0;
    fprintf(f, "sgb2save 1\ncash %d\nhealth %.1f\nmissions %d\nwalk %d\nshirt %d\npants %d\nhour %.2f\nweather %d\n", GS.cash, GS.health,
            GS.missions_done, GS.walk_style, GS.shirt_color, GS.pants_color, GS.hour, GS.weather);
    for (int i = 0; i < 4; i++) fprintf(f, "weapon %d %d %d\n", i, GS.weapons[i], GS.ammo[i]);
    fclose(f);
    return 1;
}

int gs_load(const char *appdata, int slot) {
    char p[1200], key[32];
    slot_path(appdata, slot, p, sizeof p);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    gs_new();
    char line[256];
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%31s", key) != 1) continue;
        if (!strcmp(key, "cash")) sscanf(line, "%*s %d", &GS.cash);
        else if (!strcmp(key, "health")) sscanf(line, "%*s %f", &GS.health);
        else if (!strcmp(key, "missions")) sscanf(line, "%*s %d", &GS.missions_done);
        else if (!strcmp(key, "walk")) sscanf(line, "%*s %d", &GS.walk_style);
        else if (!strcmp(key, "shirt")) sscanf(line, "%*s %d", &GS.shirt_color);
        else if (!strcmp(key, "pants")) sscanf(line, "%*s %d", &GS.pants_color);
        else if (!strcmp(key, "hour")) sscanf(line, "%*s %f", &GS.hour);
        else if (!strcmp(key, "weather")) sscanf(line, "%*s %d", &GS.weather);
        else if (!strcmp(key, "weapon")) {
            int i, o, a;
            if (sscanf(line, "%*s %d %d %d", &i, &o, &a) == 3 && i >= 0 && i < 4) { GS.weapons[i] = o; GS.ammo[i] = a; }
        }
    }
    fclose(f);
    return 1;
}

int gs_slot_exists(const char *appdata, int slot, char *info, int n) {
    GameState keep = GS;
    int ok = gs_load(appdata, slot);
    if (ok && info) {
        int m = 0;
        for (int i = 0; i < 8; i++) m += (GS.missions_done >> i) & 1;
        snprintf(info, (size_t)n, "$%d  missies %d/3", GS.cash, m);
    }
    GS = keep;
    return ok;
}
