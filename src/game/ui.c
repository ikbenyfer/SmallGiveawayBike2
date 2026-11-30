#include "ui.h"
#include "../anim/anim.h"
#include "../audio/audio.h"
#include "../core/log.h"
#include "../render/renderer.h"
#include "gamestate.h"
#include "people.h"
#include "shops.h"
#include "roads.h"
#include "../nl/nlworld.h"
#include "testscene.h"
#include <stdio.h>
#include <string.h>

SDL_Scancode BIND[ACT_COUNT] = {SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_LCTRL,
                                SDL_SCANCODE_SPACE, SDL_SCANCODE_F, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_X, SDL_SCANCODE_L,
                                SDL_SCANCODE_H, SDL_SCANCODE_M, SDL_SCANCODE_V, SDL_SCANCODE_G};
const char *ACT_NAME[ACT_COUNT] = {"VOORUIT / GAS", "ACHTERUIT / REM", "LINKS", "RECHTS", "RENNEN", "SPRINTEN (MET RENNEN)", "SPRINGEN / HANDREM",
                                   "IN-/UITSTAPPEN", "GEBRUIKEN", "HERLADEN", "WAPEN WISSELEN", "LICHTEN", "SIRENE", "KAART",
                                   "CAMERA (1E PERSOON)", "LOOPSTIJL"};

static struct {
    int mode, prev_mode, sel, rebinding;
    char appdata[1024];
    float vol[4];
    float dead;
    int traffic_density;
} U = {UI_NONE, UI_NONE, 0, -1};

/* ------------------------------------------------------------------ settings */
enum { S_QUALITY, S_SCALE, S_SHADOW, S_AO, S_SSR, S_AA, S_BLOOM, S_FLARE, S_MBLUR, S_DOF, S_GRAIN, S_CA, S_VSYNC,
       S_VMASTER, S_VSFX, S_VAMB, S_VVOICE, S_WALK, S_DEAD, S_KEYS, S_BACK, S_COUNT };

void ui_settings_save(void) {
    char p[1200];
    snprintf(p, sizeof p, "%ssettings.txt", U.appdata);
    FILE *f = fopen(p, "w");
    if (!f) return;
    const RSettings *s = r_settings();
    fprintf(f, "quality %d\nscale %.2f\nshadow %d %d\nao %d\nssr %d\naa %d\nbloom %d\nflare %d\nmblur %d\ndof %d\ngrain %d\nca %d\nvsync %d\n",
            s->quality, s->res_scale, s->shadow_res, s->shadow_cascades, s->ssao, s->ssr, s->aa, s->bloom, s->flare, s->mblur, s->dof, s->grain, s->ca, s->vsync);
    fprintf(f, "volume %.2f %.2f %.2f %.2f\nwalk %d\ndeadzone %.2f\n", U.vol[0], U.vol[1], U.vol[2], U.vol[3], people_player_style(), U.dead);
    for (int i = 0; i < ACT_COUNT; i++) fprintf(f, "key %d %d\n", i, (int)BIND[i]);
    fclose(f);
}

static void settings_load(void) {
    char p[1200], line[256], key[32];
    snprintf(p, sizeof p, "%ssettings.txt", U.appdata);
    FILE *f = fopen(p, "r");
    if (!f) return;
    RSettings s = *r_settings();
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%31s", key) != 1) continue;
        int a, b;
        if (!strcmp(key, "quality") && sscanf(line, "%*s %d", &a) == 1) { int sc = 0; (void)sc; s.quality = a; }
        else if (!strcmp(key, "scale")) sscanf(line, "%*s %f", &s.res_scale);
        else if (!strcmp(key, "shadow") && sscanf(line, "%*s %d %d", &a, &b) == 2) { s.shadow_res = a; s.shadow_cascades = b; }
        else if (!strcmp(key, "ao")) sscanf(line, "%*s %d", &s.ssao);
        else if (!strcmp(key, "ssr")) sscanf(line, "%*s %d", &s.ssr);
        else if (!strcmp(key, "aa")) sscanf(line, "%*s %d", &s.aa);
        else if (!strcmp(key, "bloom")) sscanf(line, "%*s %d", &s.bloom);
        else if (!strcmp(key, "flare")) sscanf(line, "%*s %d", &s.flare);
        else if (!strcmp(key, "mblur")) sscanf(line, "%*s %d", &s.mblur);
        else if (!strcmp(key, "dof")) sscanf(line, "%*s %d", &s.dof);
        else if (!strcmp(key, "grain")) sscanf(line, "%*s %d", &s.grain);
        else if (!strcmp(key, "ca")) sscanf(line, "%*s %d", &s.ca);
        else if (!strcmp(key, "vsync")) sscanf(line, "%*s %d", &s.vsync);
        else if (!strcmp(key, "volume")) sscanf(line, "%*s %f %f %f %f", &U.vol[0], &U.vol[1], &U.vol[2], &U.vol[3]);
        else if (!strcmp(key, "walk") && sscanf(line, "%*s %d", &a) == 1) people_set_player_style(a);
        else if (!strcmp(key, "deadzone")) sscanf(line, "%*s %f", &U.dead);
        else if (!strcmp(key, "key") && sscanf(line, "%*s %d %d", &a, &b) == 2 && a >= 0 && a < ACT_COUNT) BIND[a] = (SDL_Scancode)b;
    }
    fclose(f);
    if (s.ssr && s.ssr_steps < 16) s.ssr_steps = 24;
    r_apply_settings(&s);
    audio_volume(U.vol[0], U.vol[1], U.vol[2], U.vol[3]);
}

void ui_init(const char *appdata) {
    snprintf(U.appdata, sizeof U.appdata, "%s", appdata);
    U.vol[0] = 0.8f; U.vol[1] = 1.0f; U.vol[2] = 0.8f; U.vol[3] = 1.0f;
    U.dead = 0.2f;
    settings_load();
}

float ui_deadzone(void) { return U.dead; }
int ui_mode(void) { return U.mode; }

void ui_open(int m) {
    if (m == UI_SETTINGS || m == UI_SAVE || m == UI_LOAD) U.prev_mode = U.mode;
    U.mode = m;
    U.sel = 0;
    U.rebinding = -1;
}

static char nl_pc[8];
static int nl_choice;
int ui_nl_choice(void) { return nl_choice; }
const char *ui_nl_postcode(void) { return nl_pc; }
static int nl_items(void) { int n = nl_pack_starts(); return (n > 8 ? 8 : n) + 2; }   /* startpunten, postcode, terug */

static int menu_count(void) {
    switch (U.mode) {
    case UI_MAIN: return 6;
    case UI_PAUSE: return 6;
    case UI_NL: return nl_items();
    case UI_SAVE: case UI_LOAD: return 4;
    case UI_SETTINGS: return U.rebinding == -2 ? ACT_COUNT + 1 : S_COUNT;
    default: return 0;
    }
}

static const char *onoff(int v) { return v ? "AAN" : "UIT"; }

static void setting_text(int i, char *b, int n) {
    const RSettings *s = r_settings();
    static const char *AAN[3] = {"UIT", "FXAA", "TAA"};
    switch (i) {
    case S_QUALITY: snprintf(b, (size_t)n, "KWALITEIT            %s", rs_name(s->quality)); break;
    case S_SCALE: snprintf(b, (size_t)n, "RESOLUTIESCHAAL      %.0f%%", s->res_scale * 100); break;
    case S_SHADOW: snprintf(b, (size_t)n, "SCHADUWKWALITEIT     %d x%d", s->shadow_res, s->shadow_cascades); break;
    case S_AO: snprintf(b, (size_t)n, "AMBIENT OCCLUSION    %s", onoff(s->ssao)); break;
    case S_SSR: snprintf(b, (size_t)n, "REFLECTIES (SSR)     %s", onoff(s->ssr)); break;
    case S_AA: snprintf(b, (size_t)n, "ANTI-ALIASING        %s", AAN[s->aa % 3]); break;
    case S_BLOOM: snprintf(b, (size_t)n, "BLOOM                %s", onoff(s->bloom)); break;
    case S_FLARE: snprintf(b, (size_t)n, "LENS FLARE           %s", onoff(s->flare)); break;
    case S_MBLUR: snprintf(b, (size_t)n, "MOTION BLUR          %s", onoff(s->mblur)); break;
    case S_DOF: snprintf(b, (size_t)n, "SCHERPTEDIEPTE       %s", onoff(s->dof)); break;
    case S_GRAIN: snprintf(b, (size_t)n, "FILMKORREL           %s", onoff(s->grain)); break;
    case S_CA: snprintf(b, (size_t)n, "CHROM. ABERRATIE     %s", onoff(s->ca)); break;
    case S_VSYNC: snprintf(b, (size_t)n, "VSYNC                %s", onoff(s->vsync)); break;
    case S_VMASTER: snprintf(b, (size_t)n, "VOLUME               %.0f%%", U.vol[0] * 100); break;
    case S_VSFX: snprintf(b, (size_t)n, "EFFECTEN             %.0f%%", U.vol[1] * 100); break;
    case S_VAMB: snprintf(b, (size_t)n, "OMGEVING             %.0f%%", U.vol[2] * 100); break;
    case S_VVOICE: snprintf(b, (size_t)n, "STEMMEN              %.0f%%", U.vol[3] * 100); break;
    case S_WALK: snprintf(b, (size_t)n, "LOOPSTIJL            %s", anim_style_name(people_player_style())); break;
    case S_DEAD: snprintf(b, (size_t)n, "CONTROLLER DODE ZONE %.0f%%", U.dead * 100); break;
    case S_KEYS: snprintf(b, (size_t)n, "BESTURING (TOETSEN) >"); break;
    default: snprintf(b, (size_t)n, "TERUG"); break;
    }
}

static void setting_change(int i, int d) {
    RSettings s = *r_settings();
    switch (i) {
    case S_QUALITY: { int q = (s.quality + d + Q_COUNT) % Q_COUNT; rs_preset(&s, q); break; }
    case S_SCALE: s.res_scale = clampf(s.res_scale + d * 0.05f, 0.5f, 2.0f); break;
    case S_SHADOW: {
        static const int res[4] = {1024, 1536, 2048, 4096};
        int k = 0;
        for (int j = 0; j < 4; j++) if (res[j] == s.shadow_res) k = j;
        k = (k + d + 4) % 4;
        s.shadow_res = res[k];
        s.shadow_cascades = k < 1 ? 2 : (k < 2 ? 3 : 4);
        s.shadow_soft = k < 1 ? 0 : (k < 2 ? 1 : 2);
        break;
    }
    case S_AO: s.ssao = !s.ssao; if (s.ssao_samples < 6) s.ssao_samples = 8; break;
    case S_SSR: s.ssr = !s.ssr; if (s.ssr_steps < 16) s.ssr_steps = 24; break;
    case S_AA: s.aa = (s.aa + d + 3) % 3; break;
    case S_BLOOM: s.bloom = !s.bloom; break;
    case S_FLARE: s.flare = !s.flare; break;
    case S_MBLUR: s.mblur = !s.mblur; break;
    case S_DOF: s.dof = !s.dof; break;
    case S_GRAIN: s.grain = !s.grain; break;
    case S_CA: s.ca = !s.ca; break;
    case S_VSYNC: s.vsync = !s.vsync; SDL_GL_SetSwapInterval(s.vsync); break;
    case S_VMASTER: case S_VSFX: case S_VAMB: case S_VVOICE:
        U.vol[i - S_VMASTER] = clampf(U.vol[i - S_VMASTER] + d * 0.1f, 0, 1);
        audio_volume(U.vol[0], U.vol[1], U.vol[2], U.vol[3]);
        return;
    case S_WALK: people_set_player_style((people_player_style() + d + WS_COUNT) % WS_COUNT); return;
    case S_DEAD: U.dead = clampf(U.dead + d * 0.05f, 0.05f, 0.5f); return;
    default: return;
    }
    r_apply_settings(&s);
}

static int activate(void) {
    switch (U.mode) {
    case UI_MAIN:
        if (U.sel == 0) return UA_CONTINUE;
        if (U.sel == 1) return UA_NEW;
        if (U.sel == 2) { U.prev_mode = UI_MAIN; U.mode = UI_NL; U.sel = 0; return UA_NONE; }
        if (U.sel == 3) { ui_open(UI_LOAD); return UA_NONE; }
        if (U.sel == 4) { ui_open(UI_SETTINGS); return UA_NONE; }
        return UA_QUIT;
    case UI_PAUSE:
        if (U.sel == 0) return UA_RESUME;
        if (U.sel == 1) { ui_open(UI_SAVE); return UA_NONE; }
        if (U.sel == 2) { if (nl_active()) return UA_NL_LEAVE; U.prev_mode = UI_PAUSE; U.mode = UI_NL; U.sel = 0; return UA_NONE; }
        if (U.sel == 3) { ui_open(UI_SETTINGS); return UA_NONE; }
        if (U.sel == 4) return UA_TO_MAIN;
        return UA_QUIT;
    case UI_NL: {
        int ns = nl_items() - 2;
        if (U.sel < ns) { nl_choice = U.sel; return UA_NL_START; }
        if (U.sel == ns) return nl_pc[0] ? UA_NL_POSTCODE : UA_NONE;
        U.mode = U.prev_mode; U.sel = 0;
        return UA_NONE;
    }
    case UI_SAVE:
        if (U.sel == 3) { U.mode = U.prev_mode; U.sel = 0; return UA_NONE; }
        return UA_SAVE1 + U.sel;
    case UI_LOAD:
        if (U.sel == 3) { U.mode = U.prev_mode; U.sel = 0; return UA_NONE; }
        return UA_LOAD1 + U.sel;
    case UI_SETTINGS:
        if (U.rebinding == -2) {
            if (U.sel == ACT_COUNT) { U.rebinding = -1; U.sel = S_KEYS; return UA_NONE; }
            U.rebinding = U.sel;   /* wacht op de volgende toets */
            return UA_NONE;
        }
        if (U.sel == S_KEYS) { U.rebinding = -2; U.sel = 0; return UA_NONE; }
        if (U.sel == S_BACK) { ui_settings_save(); U.mode = U.prev_mode; U.sel = 0; return UA_NONE; }
        setting_change(U.sel, 1);
        return UA_NONE;
    }
    return UA_NONE;
}

int ui_key(SDL_Scancode sc) {
    if (U.mode == UI_SETTINGS && U.rebinding >= 0) {
        if (sc != SDL_SCANCODE_ESCAPE) BIND[U.rebinding] = sc;
        U.rebinding = -2;
        return UA_NONE;
    }
    if (U.mode == UI_MAP) {
        if (sc == SDL_SCANCODE_ESCAPE || sc == BIND[ACT_MAP] || sc == SDL_SCANCODE_TAB) U.mode = UI_NONE;
        return UA_NONE;
    }
    int n = menu_count();
    if (U.mode == UI_NL && U.sel == nl_items() - 2) {   /* postcodeveld: letters en cijfers typen */
        int l = (int)strlen(nl_pc);
        char ch = 0;
        if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) ch = (char)('A' + (sc - SDL_SCANCODE_A));
        else if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) ch = (char)('1' + (sc - SDL_SCANCODE_1));
        else if (sc == SDL_SCANCODE_0) ch = '0';
        else if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) ch = (char)('1' + (sc - SDL_SCANCODE_KP_1));
        else if (sc == SDL_SCANCODE_KP_0) ch = '0';
        if (ch) { if (l < 6) { nl_pc[l] = ch; nl_pc[l + 1] = 0; } return UA_NONE; }
        if (sc == SDL_SCANCODE_BACKSPACE) { if (l > 0) nl_pc[l - 1] = 0; return UA_NONE; }
    }
    if (U.mode == UI_NL && sc == SDL_SCANCODE_ESCAPE) { U.mode = U.prev_mode; U.sel = 0; return UA_NONE; }
    switch (sc) {
    case SDL_SCANCODE_UP: case SDL_SCANCODE_W: U.sel = (U.sel + n - 1) % n; break;
    case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: U.sel = (U.sel + 1) % n; break;
    case SDL_SCANCODE_LEFT: case SDL_SCANCODE_A: if (U.mode == UI_SETTINGS && U.rebinding == -1) setting_change(U.sel, -1); break;
    case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_D: if (U.mode == UI_SETTINGS && U.rebinding == -1) setting_change(U.sel, 1); break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: return activate();
    case SDL_SCANCODE_ESCAPE:
        if (U.mode == UI_SETTINGS) {
            if (U.rebinding == -2) { U.rebinding = -1; U.sel = S_KEYS; break; }
            ui_settings_save();
            U.mode = U.prev_mode;
            U.sel = 0;
        } else if (U.mode == UI_SAVE || U.mode == UI_LOAD) { U.mode = U.prev_mode; U.sel = 0; }
        else if (U.mode == UI_PAUSE) return UA_RESUME;
        break;
    default: break;
    }
    return UA_NONE;
}

static float item_y(int i, int h) { return h * 0.3f + i * 34.0f; }

int ui_mouse(int x, int y, int click, int w, int h) {
    if (U.mode == UI_NONE || U.mode == UI_MAP) return UA_NONE;
    int n = menu_count();
    for (int i = 0; i < n; i++) {
        float yy = item_y(i, h) - (U.mode == UI_SETTINGS ? U.sel * 0.0f : 0);
        if (U.mode == UI_SETTINGS) yy = h * 0.14f + i * 28.0f;
        if (U.mode == UI_NL) yy = h * 0.26f + i * 34.0f;
        if (y >= yy - 4 && y < yy + 26 && x > w * 0.5f - 320 && x < w * 0.5f + 320) {
            U.sel = i;
            if (click) return activate();
        }
    }
    return UA_NONE;
}

static void title(int w, int h) {
    r_text(w * 0.5f - 330, h * 0.12f, 6.0f, "SMALL GIVEAWAY BIKE II", 255, 255, 255);
    r_text(w * 0.5f - 160, h * 0.12f + 52, 2.0f, "BIG GIVEAWAY CITY", 230, 80, 60);
}

/* winkelicoon: zwarte rand, vlak in de huiskleur, letter */
static void shop_icon(float x, float y, float s, int i) {
    const ShopDef *d = &SHOPS[i];
    r_rect(x - s * 0.5f - 2, y - s * 0.5f - 2, s + 4, s + 4, 0, 0, 0, 230);
    r_rect(x - s * 0.5f, y - s * 0.5f, s, s, (Uint8)(d->r * 255), (Uint8)(d->g * 255), (Uint8)(d->b * 255), 255);
    float ts = s / 11.0f;
    int dark = d->r * 0.3f + d->g * 0.6f + d->b * 0.1f > 0.55f;
    r_text(x - ts * 2.5f, y - ts * 3.5f, ts, d->icon, dark ? 10 : 255, dark ? 10 : 255, dark ? 10 : 255);
}

/* REAL NL op de kaart: wegen (stippen langs elk stuk) en gevels, rond (cx, cz) met schaal sc (pixels per meter) */
static void nl_map(float ox, float oy, float sw, float sh, float cx, float cz, float sc, float radius) {
    static float seg[6000 * 6], bld[12000 * 4];
    int nb = nl_buildings_near(cx, cz, radius, bld, 12000);
    for (int i = 0; i < nb; i++) {
        float *b = bld + i * 4;
        float len = sqrtf((b[2] - b[0]) * (b[2] - b[0]) + (b[3] - b[1]) * (b[3] - b[1])) * sc;
        int st = (int)(len / 2.0f) + 1;
        for (int k = 0; k <= st; k++) {
            float t = (float)k / st;
            float x = ox + sw * 0.5f + (b[0] + (b[2] - b[0]) * t - cx) * sc, y = oy + sh * 0.5f + (b[1] + (b[3] - b[1]) * t - cz) * sc;
            if (x < ox || y < oy || x > ox + sw - 2 || y > oy + sh - 2) continue;
            r_rect(x, y, 2, 2, 90, 92, 104, 255);
        }
    }
    int n = nl_roads_near(cx, cz, radius, seg, 6000);
    for (int i = 0; i < n; i++) {
        float *s = seg + i * 6;
        int type = (int)s[5];
        unsigned char r = type == 1 ? 170 : (type == 2 ? 120 : 200), g = type == 1 ? 90 : (type == 2 ? 120 : 200), bl = type == 1 ? 80 : (type == 2 ? 110 : 205);
        float wpx = fmaxf(2.0f, s[4] * sc * (type == 2 ? 0.6f : 1.0f));
        float len = sqrtf((s[2] - s[0]) * (s[2] - s[0]) + (s[3] - s[1]) * (s[3] - s[1])) * sc;
        int st = (int)(len / fmaxf(1.5f, wpx * 0.5f)) + 1;
        for (int k = 0; k <= st; k++) {
            float t = (float)k / st;
            float x = ox + sw * 0.5f + (s[0] + (s[2] - s[0]) * t - cx) * sc, y = oy + sh * 0.5f + (s[1] + (s[3] - s[1]) * t - cz) * sc;
            if (x < ox || y < oy || x > ox + sw - wpx || y > oy + sh - wpx) continue;
            r_rect(x - wpx * 0.5f, y - wpx * 0.5f, wpx, wpx, r, g, bl, 255);
        }
    }
}

void ui_draw(int w, int h, V3 pl, float yaw, const V3 *marks, const int *mcol, int nm) {
    if (U.mode == UI_NONE) return;
    if (U.mode == UI_MAP && nl_active()) {
        float sz = fminf(w * 0.9f, h * 0.84f), ox = (w - sz) * 0.5f, oy = h * 0.1f, sc = sz / 900.0f;
        r_rect(0, 0, (float)w, (float)h, 10, 12, 16, 230);
        r_rect(ox, oy, sz, sz, 34, 40, 36, 255);
        nl_map(ox, oy, sz, sz, pl.x, pl.z, sc, 640.0f);
        r_rect(ox + sz * 0.5f - 6, oy + sz * 0.5f - 6, 12, 12, 255, 255, 255, 255);
        r_rect(ox + sz * 0.5f + sinf(yaw) * 14 - 3, oy + sz * 0.5f + cosf(yaw) * 14 - 3, 6, 6, 230, 60, 50, 255);   /* noorden (-z) boven */
        char b[128];
        snprintf(b, sizeof b, "KAART - REAL NL  %s", nl_place());
        r_text(20, 20, 3.0f, b, 255, 255, 255);
        r_text(20, 56, 1.8f, "wit = jij   grijs = auto   rood = fietspad   donker = voetpad   (900 m breed)   M = sluiten", 200, 200, 200);
        r_overlay_flush();
        return;
    }
    if (U.mode == UI_MAP) {
        /* grote kaart: hele stad (ongeveer 460 x 660 m), noorden (+z) boven, +x links */
        float sc = fminf(w * 0.92f / 470.0f, h * 0.86f / 680.0f);
        float cx = w * 0.5f, cy = h * 0.53f - 30.0f * sc;   /* kaartmidden op z = 30 */
#define KX(x) (cx - (x) * sc)
#define KZ(z) (cy - ((z) - 30.0f) * sc)
        r_rect(0, 0, (float)w, (float)h, 10, 12, 16, 220);
        static float fp[4096 * 4];
        int nf = testscene_footprints(fp, 4096);
        r_rect(KX(235), KZ(DOCKS_Z), 470 * sc, (DOCKS_Z + 330.0f) * sc, 18, 40, 58, 255);               /* water */
        r_rect(KX(PARK_X1), KZ(PARK_Z1), (PARK_X1 - PARK_X0) * sc, (PARK_Z1 - PARK_Z0) * sc, 30, 62, 34, 255);   /* park */
        for (int r = 0; r < NROADS; r++) {
            const Road *Rd = &ROADS[r];
            if (Rd->axis == 0) r_rect(KX(Rd->c + 8), KZ(Rd->a1 + 8), 16 * sc, (Rd->a1 - Rd->a0 + 16) * sc, 70, 70, 75, 255);
            else r_rect(KX(Rd->a1 + 8), KZ(Rd->c + 8), (Rd->a1 - Rd->a0 + 16) * sc, 16 * sc, 70, 70, 75, 255);
        }
        for (int i = 0; i < nf; i++)
            r_rect(KX(fp[i * 4] + fp[i * 4 + 2]), KZ(fp[i * 4 + 1] + fp[i * 4 + 3]), fp[i * 4 + 2] * 2 * sc, fp[i * 4 + 3] * 2 * sc, 40, 44, 52, 255);
        static const struct { const char *n; float x, z; } DIST[] = {{"OLD GIVEAWAY", -60, 40}, {"FREEBIE HEIGHTS", 130, -130}, {"RAFFLE ROW", -110, -130},
                                                                    {"BONUS PARK", 112, 222}, {"JACKPOT CASINO", -105, 205}, {"PRIZE DOCKS", 0, -290}};
        for (int i = 0; i < 6; i++) r_text(KX(DIST[i].x) - strlen(DIST[i].n) * 4.5f, KZ(DIST[i].z), 1.5f, DIST[i].n, 150, 160, 175);
        for (int i = 0; i < SH_COUNT; i++) {
            float sx = KX(SHOPS[i].door.x), sy = KZ(SHOPS[i].door.z);
            shop_icon(sx, sy, 22.0f, i);
            int left = SHOPS[i].door.x > 0;   /* +x ligt links op de kaart: naam naar buiten */
            float tw = (float)strlen(SHOPS[i].name) * 1.5f * 6.0f;
            r_text(left ? sx - 16 - tw : sx + 16, sy - 6, 1.5f, SHOPS[i].name, 235, 235, 235);
        }
        for (int i = 0; i < nm; i++)
            r_rect(KX(marks[i].x) - 7, KZ(marks[i].z) - 7, 14, 14, 255, mcol[i] == 1 ? 210 : (mcol[i] == 3 ? 150 : 120), mcol[i] == 3 ? 90 : 40, 255);
        r_rect(KX(pl.x) - 6, KZ(pl.z) - 6, 12, 12, 255, 255, 255, 255);
        r_rect(KX(pl.x + sinf(yaw) * 9) - 3, KZ(pl.z + cosf(yaw) * 9) - 3, 6, 6, 230, 60, 50, 255);
#undef KX
#undef KZ
        r_text(20, 20, 3.0f, "KAART - OLD GIVEAWAY", 255, 255, 255);
        r_text(20, 56, 1.8f, "wit = jij   geel = missie   letters = winkels   M = sluiten", 200, 200, 200);
        r_overlay_flush();
        return;
    }
    r_rect(0, 0, (float)w, (float)h, 0, 0, 0, U.mode == UI_MAIN ? 70 : 150);
    char b[160];
    if (U.mode == UI_SETTINGS) {
        r_text(w * 0.5f - 320, h * 0.06f, 3.5f, U.rebinding == -2 || U.rebinding >= 0 ? "BESTURING" : "SETTINGS", 255, 255, 255);
        if (U.rebinding == -2 || U.rebinding >= 0) {
            for (int i = 0; i <= ACT_COUNT; i++) {
                float yy = h * 0.14f + i * 28.0f;
                if (i == ACT_COUNT) snprintf(b, sizeof b, "TERUG");
                else snprintf(b, sizeof b, "%-24s %s", ACT_NAME[i], U.rebinding == i ? "... druk een toets" : SDL_GetScancodeName(BIND[i]));
                if (i == U.sel) r_rect(w * 0.5f - 330, yy - 4, 660, 26, 200, 60, 40, 200);
                r_text(w * 0.5f - 320, yy, 2.0f, b, 240, 240, 240);
            }
            r_text(w * 0.5f - 320, h * 0.14f + (ACT_COUNT + 1) * 28.0f + 10, 1.6f,
                   "ENTER = toets wijzigen. Controller: linkerstick lopen/sturen, rechterstick kijken, RT gas/schieten, LT rem/richten, A springen, Y instappen, X gebruiken",
                   180, 180, 180);
        } else {
            for (int i = 0; i < S_COUNT; i++) {
                float yy = h * 0.14f + i * 28.0f;
                setting_text(i, b, sizeof b);
                if (i == U.sel) r_rect(w * 0.5f - 330, yy - 4, 660, 26, 200, 60, 40, 200);
                r_text(w * 0.5f - 320, yy, 2.0f, b, 240, 240, 240);
            }
            r_text(w * 0.5f - 320, h * 0.14f + S_COUNT * 28.0f + 10, 1.6f, "PIJLTJES = kiezen en wijzigen, ENTER = wijzigen, ESC = terug (wordt bewaard)", 180, 180, 180);
        }
        r_overlay_flush();
        return;
    }
    if (U.mode != UI_NL) title(w, h);
    const char *items_main[6] = {"DOORGAAN", "NIEUW SPEL", "REAL NL", "LADEN", "SETTINGS", "AFSLUITEN"};
    const char *items_pause[6] = {"HERVATTEN", "OPSLAAN", nl_active() ? "TERUG NAAR BIG GIVEAWAY CITY" : "REAL NL", "SETTINGS", "HOOFDMENU", "AFSLUITEN"};
    if (U.mode == UI_NL) {
        r_text(w * 0.5f - 300, h * 0.12f, 3.5f, "REAL NL", 255, 255, 255);
        r_text(w * 0.5f - 300, h * 0.12f + 44, 1.7f, "rijd door het echte Nederland: echte straten, gebouwen en postcodes", 200, 200, 200);
        int ns = nl_items() - 2;
        for (int i = 0; i < ns + 2; i++) {
            char b[96];
            if (i < ns) snprintf(b, sizeof b, "%s", nl_pack_start_name(i));
            else if (i == ns) snprintf(b, sizeof b, "POSTCODE:  %s%s", nl_pc, (U.sel == ns && ((SDL_GetTicks() / 400) & 1)) ? "_" : "");
            else snprintf(b, sizeof b, "TERUG");
            float yy = h * 0.26f + i * 34.0f;
            if (i == U.sel) r_rect(w * 0.5f - 320, yy - 6, 640, 32, 200, 60, 40, 210);
            r_text(w * 0.5f - 300, yy, 2.4f, b, 255, 255, 255);
        }
        float yb = h * 0.26f + (ns + 2) * 34.0f + 14;
        r_text(w * 0.5f - 300, yb, 1.6f, "Heemskerk en Beverwijk zitten ingebouwd (ook zonder internet).", 190, 190, 190);
        r_text(w * 0.5f - 300, yb + 22, 1.6f, "Andere postcodes laden van internet (3D BAG, PDOK) en worden bewaard.", 190, 190, 190);
        r_text(w * 0.5f - 300, yb + 44, 1.4f, "Kaartdata: 3D BAG (TU Delft / 3DGI), BAG en TOP10NL (Kadaster, PDOK), CC BY 4.0", 150, 150, 150);
        r_text(20, (float)h - 30, 1.6f, "pijltjes = kiezen, ENTER = start, typ een postcode op de postcoderegel, ESC = terug", 170, 170, 170);
        r_overlay_flush();
        return;
    }
    int n = menu_count();
    for (int i = 0; i < n; i++) {
        const char *t;
        char slot[96];
        if (U.mode == UI_MAIN) t = items_main[i];
        else if (U.mode == UI_PAUSE) t = items_pause[i];
        else {
            if (i == 3) t = "TERUG";
            else {
                char info[64] = "";
                int ex = gs_slot_exists(U.appdata, i + 1, info, sizeof info);
                snprintf(slot, sizeof slot, "SLOT %d   %s", i + 1, ex ? info : "(leeg)");
                t = slot;
            }
        }
        float yy = item_y(i, h);
        if (i == U.sel) r_rect(w * 0.5f - 220, yy - 6, 440, 32, 200, 60, 40, 210);
        r_text(w * 0.5f - 200, yy, 2.6f, t, 255, 255, 255);
    }
    if (U.mode == UI_SAVE) r_text(w * 0.5f - 200, item_y(4, h) + 10, 1.8f, "kies een slot om op te slaan", 200, 200, 200);
    if (U.mode == UI_LOAD) r_text(w * 0.5f - 200, item_y(4, h) + 10, 1.8f, "kies een slot om te laden", 200, 200, 200);
    r_text(20, (float)h - 30, 1.6f, "pijltjes/muis = kiezen, ENTER = kies", 170, 170, 170);
    r_overlay_flush();
}

void ui_minimap(int w, int h, V3 pl, float yaw, const V3 *marks, const int *mcol, int nm) {
    (void)w;
    if (nl_active()) {
        float size = 210, x0 = 16, y0 = (float)h - size - 16;
        r_rect(x0 - 3, y0 - 3, size + 6, size + 6, 0, 0, 0, 170);
        r_rect(x0, y0, size, size, 34, 40, 36, 225);
        nl_map(x0, y0, size, size, pl.x, pl.z, size / 160.0f, 130.0f);
        r_rect(x0 + size * 0.5f - 4, y0 + size * 0.5f - 4, 8, 8, 255, 255, 255, 255);
        r_rect(x0 + size * 0.5f + sinf(yaw) * 9 - 2, y0 + size * 0.5f + cosf(yaw) * 9 - 2, 4, 4, 230, 60, 50, 255);
        (void)marks; (void)mcol; (void)nm;
        return;
    }
    float size = 210, x0 = 16, y0 = (float)h - size - 16, sc = size / 160.0f;   /* 160 m breed */
    float cx = x0 + size * 0.5f, cy = y0 + size * 0.5f;
    r_rect(x0 - 3, y0 - 3, size + 6, size + 6, 0, 0, 0, 170);
    r_rect(x0, y0, size, size, 26, 30, 36, 220);
#define MX(q_) (cx - ((q_) - pl.x) * sc)
#define MZ(q_) (cy - ((q_) - pl.z) * sc)
#define CLIPR(x, y, ww, hh, r, g, b) do { float ax = fmaxf(x, x0), ay = fmaxf(y, y0), bx = fminf((x) + (ww), x0 + size), by = fminf((y) + (hh), y0 + size); \
    if (bx > ax && by > ay) r_rect(ax, ay, bx - ax, by - ay, r, g, b, 255); } while (0)
    CLIPR(MX(700), MZ(DOCKS_Z), 1400 * sc, 600 * sc, 20, 44, 62);
    CLIPR(MX(PARK_X1), MZ(PARK_Z1), (PARK_X1 - PARK_X0) * sc, (PARK_Z1 - PARK_Z0) * sc, 34, 68, 38);
    for (int r = 0; r < NROADS; r++) {
        const Road *Rd = &ROADS[r];
        if (Rd->axis == 0) CLIPR(MX(Rd->c + 8), MZ(Rd->a1 + 8), 16 * sc, (Rd->a1 - Rd->a0 + 16) * sc, 75, 75, 80);
        else CLIPR(MX(Rd->a1 + 8), MZ(Rd->c + 8), (Rd->a1 - Rd->a0 + 16) * sc, 16 * sc, 75, 75, 80);
    }
    static float fp[4096 * 4];
    int nf = testscene_footprints(fp, 4096);
    for (int i = 0; i < nf; i++) CLIPR(MX(fp[i * 4] + fp[i * 4 + 2]), MZ(fp[i * 4 + 1] + fp[i * 4 + 3]), fp[i * 4 + 2] * 2 * sc, fp[i * 4 + 3] * 2 * sc, 48, 52, 62);
    for (int i = 0; i < nm; i++) {
        float mx = clampf(MX(marks[i].x), x0 + 4, x0 + size - 10), mz = clampf(MZ(marks[i].z), y0 + 4, y0 + size - 10);
        r_rect(mx - 4, mz - 4, 9, 9, 255, mcol[i] == 1 ? 210 : 120, 40, 255);
    }
    for (int i = 0; i < SH_COUNT; i++) {   /* alle winkels, aan de rand als ze buiten beeld zijn */
        float mx = clampf(MX(SHOPS[i].door.x), x0 + 9, x0 + size - 9), mz = clampf(MZ(SHOPS[i].door.z), y0 + 9, y0 + size - 9);
        shop_icon(mx, mz, 16.0f, i);
    }
    r_rect(cx - 4, cy - 4, 8, 8, 255, 255, 255, 255);
    r_rect(cx - sinf(yaw) * 9 - 2, cy - cosf(yaw) * 9 - 2, 4, 4, 230, 60, 50, 255);
#undef CLIPR
#undef MX
#undef MZ
}
