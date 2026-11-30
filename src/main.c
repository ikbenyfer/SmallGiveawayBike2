/* Small Giveaway Bike II - mijlpaal 1: renderer-basis met testscène.
 *
 * Opties:
 *   --appdata <map>     aparte opslagmap (log, screenshots, bench-resultaat)
 *   --quality <naam>    low | medium | high | ultra | ultra+
 *   --size <b>x<h>      venstergrootte;  --fullscreen  volledig scherm (bureaubladresolutie)
 *   --scale <0.5-2>     resolutieschaal
 *   --tod <0-2>         tijd: 0 dag, 1 schemer, 2 nacht
 *   --shot all          vaste screenshots maken en afsluiten
 *   --bench <sec>       vaste camerarit, meet fps, schrijft bench.txt en sluit af
 *   --novsync           geen vsync
 */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/assets.h"
#include "core/jobs.h"
#include "core/log.h"
#include "core/sgb_math.h"
#include "core/util.h"
#include "game/camera.h"
#include "game/people.h"
#include "game/vehicles.h"
#include "game/traffic.h"
#include "game/weather.h"
#include "game/weapons.h"
#include "game/shops.h"
#include "nl/nlworld.h"
#include "game/gamestate.h"
#include "audio/audio.h"
#include "game/ui.h"
#include "game/missions.h"
#include "anim/anim.h"
#include "game/testscene.h"
#include "platform/gl.h"
#include "render/r_grade.h"
#include "render/renderer.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#ifndef SGB_VERSION
#define SGB_VERSION "dev"
#endif

/* ------------------------------------------------------------------ opties */
static struct {
    char appdata[1024];
    int quality, width, height, fullscreen, vsync;
    float scale, tod;
    int shot, bench_sec;
} O;

static float tod_hour(float tod) {   /* 0 = dag (13:00), 1 = schemer (19:40), 2 = nacht (23:30) */
    if (tod <= 1.0f) return 13.0f + tod * 6.67f;
    return 19.67f + (tod - 1.0f) * 3.83f;
}

static void parse_args(int argc, char **argv) {
    O.quality = Q_HIGH;
    O.width = 1600;
    O.height = 900;
    O.vsync = 1;
    O.scale = -1.0f;   /* -1 = de schaal van de kwaliteit */
    O.tod = 0.0f;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *n = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(a, "--appdata") && n) { snprintf(O.appdata, sizeof O.appdata, "%s", n); i++; }
        else if (!strcmp(a, "--quality") && n) { int q = rs_parse(n); if (q >= 0) O.quality = q; i++; }
        else if (!strcmp(a, "--size") && n) { sscanf(n, "%dx%d", &O.width, &O.height); i++; }
        else if (!strcmp(a, "--scale") && n) { O.scale = (float)atof(n); i++; }
        else if (!strcmp(a, "--tod") && n) { O.tod = (float)atof(n); i++; }
        else if (!strcmp(a, "--shot") && n) { O.shot = 1; i++; }
        else if (!strcmp(a, "--bench") && n) { O.bench_sec = atoi(n); i++; }
        else if (!strcmp(a, "--fullscreen")) O.fullscreen = 1;
        else if (!strcmp(a, "--novsync")) O.vsync = 0;
    }
    if (O.bench_sec > 0 || O.shot) O.vsync = 0;
}

static void setup_appdata(void) {
    if (!O.appdata[0]) {
        char *p = SDL_GetPrefPath("SmallGiveawayBike2", "SGB2");
        snprintf(O.appdata, sizeof O.appdata, "%s", p ? p : "./");
        SDL_free(p);
    }
    size_t l = strlen(O.appdata);
    if (l && O.appdata[l - 1] != '/' && O.appdata[l - 1] != '\\') strncat(O.appdata, "/", sizeof O.appdata - l - 1);
    util_mkdir(O.appdata);
}

static const char *appdata_file(const char *name, char *buf, size_t n) {
    snprintf(buf, n, "%s%s", O.appdata, name);
    return buf;
}

/* ------------------------------------------------------------------ laden op de achtergrond */
static struct {
    unsigned char *logo;
    int logo_w, logo_h;
    unsigned char lut[32 * 32 * 32 * 3];
    JobGroup jobs;
} LD;

static void job_logo(void *u) {
    (void)u;
    char p[1024];
    int c;
    LD.logo = stbi_load(util_path("data/logo.png", p, sizeof p), &LD.logo_w, &LD.logo_h, &c, 4);
    if (!LD.logo) log_msg("logo niet geladen (%s)", p);
}

static void job_lut(void *u) { (void)u; grade_build_lut(LD.lut, 32); }

/* ------------------------------------------------------------------ camerarit (bench) */
static const V3 PATH[] = {
    {0, 1.8f, -145}, {1.5f, 1.8f, -90}, {3, 2.0f, -30}, {0, 1.8f, 20}, {-2, 1.9f, 80},
    {0, 1.8f, 140}, {0, 1.8f, 180}, {0, 1.8f, 220}, {0, 2.0f, 260}, {0, 2.5f, 320}};
#define NPATH ((int)(sizeof PATH / sizeof PATH[0]))

static V3 path_at(float t) {
    t = clampf(t, 0, 0.9999f) * (NPATH - 1);
    int i = (int)t;
    float f = t - i;
    V3 p0 = PATH[i > 0 ? i - 1 : 0], p1 = PATH[i], p2 = PATH[i + 1], p3 = PATH[i + 2 < NPATH ? i + 2 : NPATH - 1];
    float f2 = f * f, f3 = f2 * f;
    V3 r;
    r.x = 0.5f * (2 * p1.x + (-p0.x + p2.x) * f + (2 * p0.x - 5 * p1.x + 4 * p2.x - p3.x) * f2 + (-p0.x + 3 * p1.x - 3 * p2.x + p3.x) * f3);
    r.y = 0.5f * (2 * p1.y + (-p0.y + p2.y) * f + (2 * p0.y - 5 * p1.y + 4 * p2.y - p3.y) * f2 + (-p0.y + 3 * p1.y - 3 * p2.y + p3.y) * f3);
    r.z = 0.5f * (2 * p1.z + (-p0.z + p2.z) * f + (2 * p0.z - 5 * p1.z + 4 * p2.z - p3.z) * f2 + (-p0.z + 3 * p1.z - 3 * p2.z + p3.z) * f3);
    return r;
}

/* ------------------------------------------------------------------ vaste screenshots */
typedef struct { const char *name; V3 pos, at; float tod; int overlay, ssr_off, person, veh, wx; } Shot;
static const Shot SHOTS[] = {
    {"01_dag_straat", {2, 1.7f, -125}, {0, 9, 0}, 0.0f, 0},
    {"02_dag_overzicht", {-30, 55, -150}, {5, 5, 40}, 0.0f, 0},
    {"03_dag_bollen", {0, 4.0f, -195}, {0, 0.5f, -172}, 0.0f, 0},
    {"04_dag_schaduw_ao", {10.5f, 2.0f, -159}, {14.5f, 0.8f, -167}, 0.0f, 0},
    {"05_schemer", {-4, 25, -140}, {6, 12, 40}, 1.0f, 0},
    {"06_nacht_straat", {2.5f, 1.8f, -70}, {0, 4, 20}, 2.0f, 0},
    {"07_nacht_overzicht", {45, 60, -110}, {0, 0, 30}, 2.0f, 0},
    {"08_tunnel_uitgang", {0, 1.8f, 190}, {0, 2.5f, 300}, 0.0f, 0},
    {"09_f3_overlay", {2.5f, 1.8f, -70}, {0, 4, 20}, 2.0f, 1},
    {"10_gevel_closeup", {7.5f, 2.2f, 40}, {14, 5.5f, 47}, 0.0f, 0},
    {"11_winkelpui", {6.0f, 1.7f, 70}, {13, 2.2f, 74}, 0.0f, 0},
    {"12_gevel_nacht", {7.5f, 2.2f, 40}, {14, 5.5f, 47}, 2.0f, 0},
    {"13_daken", {-70, 110, -60}, {10, 20, 60}, 0.0f, 0},
    {"14_ssr_plassen", {1.5f, 1.6f, -40}, {0, 0.5f, -10}, 0.0f, 0},
    {"15_ssr_nacht", {1.5f, 1.6f, -40}, {0, 0.5f, -10}, 2.0f, 0},
    {"16_zonder_ssr", {1.5f, 1.6f, -40}, {0, 0.5f, -10}, 0.0f, 0, 1},
    {"17_etalages", {-3.0f, 1.8f, 60}, {13, 2.0f, 78}, 0.0f, 0},
    {"18_etalages_nacht", {-3.0f, 1.8f, 60}, {13, 2.0f, 78}, 2.0f, 0},
    {"19_gezicht", {3.25f, 1.69f, -99.32f}, {3.0f, 1.67f, -100.0f}, 0.0f, 0, 0, 1},
    {"20_gezicht_zij", {3.62f, 1.70f, -99.75f}, {3.0f, 1.67f, -100.0f}, 0.0f, 0, 0, 1},
    {"21_lichaam", {3.9f, 1.15f, -97.4f}, {3.0f, 0.95f, -100.0f}, 0.0f, 0, 0, 1},
    {"22_voetgangers", {7.0f, 1.7f, -45}, {10.5f, 1.1f, 0}, 0.0f, 0},
    {"23_voetgangers_nacht", {7.0f, 1.7f, -45}, {10.5f, 1.1f, 0}, 2.0f, 0},
    {"24_speler_3e_persoon", {0, 0, 0}, {4, 0, -120}, 0.0f, 0, 0, 2},
    {"25_auto_34", {-65.3f, 1.4f, -4.6f}, {-70, 0.7f, 0}, 0.0f, 0, 0, 0, 1},
    {"26_auto_interieur", {-69.6f, 1.32f, 2.3f}, {-70.3f, 0.95f, 0.0f}, 0.0f, 0, 0, 0, 1},
    {"27_auto_schade", {-66.2f, 1.25f, 2.6f}, {-70, 0.7f, 0}, 0.0f, 0, 0, 0, 2},
    {"28_auto_schade_nacht", {-66.2f, 1.25f, 2.6f}, {-70, 0.7f, 0}, 2.0f, 0, 0, 0, 2},
    {"29_alle_voertuigen", {-55.0f, 3.2f, 7.0f}, {-80, 0.6f, -1.0f}, 0.0f, 0, 0, 0, 3},
    {"30_fiets", {-61.2f, 1.1f, 2.6f}, {-63.5f, 0.7f, 0.0f}, 0.0f, 0, 0, 0, 3},
    {"31_bomen_straat", {3.0f, 1.8f, -100.0f}, {11.0f, 3.5f, -70.0f}, 0.0f, 0},
    {"32_plein_bomen", {0.0f, 6.0f, -150.0f}, {0.0f, 1.0f, -175.0f}, 0.0f, 0},
    {"33_props_kruising", {-5.0f, 1.7f, -22.0f}, {6.0f, 2.5f, -6.0f}, 0.0f, 0},
    {"34_nacht_lantaarns", {3.0f, 1.8f, -100.0f}, {11.0f, 3.5f, -70.0f}, 2.0f, 0},
    {"35_regen_dag", {1.5f, 1.6f, -40}, {0, 1.0f, 0}, 0.4f, 0, 0, 0, 0, WX_RAIN},
    {"36_regen_nacht", {3.0f, 1.6f, -100.0f}, {2.0f, 1.5f, -40.0f}, 2.0f, 0, 0, 0, 0, WX_RAIN},
    {"37_mist", {-4, 20, -140}, {6, 10, 40}, 0.3f, 0, 0, 0, 0, WX_FOG},
    {"38_zonsondergang", {-4, 25, -140}, {6, 12, 40}, 1.0f, 0, 0, 0, 0, WX_SUNNY},
    {"39_bewolkt", {2, 1.7f, -125}, {0, 9, 0}, 0.0f, 0, 0, 0, 0, WX_CLOUDY},
    {"40_lucht_sterren", {0, 2.0f, -60}, {0, 40.0f, 40}, 2.0f, 0, 0, 0, 0, WX_SUNNY},
    {"41_winkel_block_arms", {400.0f, 1.7f, 403.5f}, {400.0f, 1.2f, 396.0f}, 0.0f, 0, 0, 0, 0, WX_SUNNY},
    {"42_winkel_mart", {600.0f, 1.7f, 403.5f}, {600.0f, 1.2f, 396.0f}, 0.0f, 0, 0, 0, 0, WX_SUNNY},
    {"43_richten_pistool", {0, 0, 0}, {5.0f, 0, -60.0f}, 0.0f, 0, 0, 4, 0, WX_SUNNY},
    {"44_cutscene_missie1", {0, 0, 0}, {0, 0, 0}, 1.0f, 0, 0, 5, 0, WX_SUNNY},
    {"45_hoofdmenu", {0, 0, 0}, {0, 0, 0}, 1.0f, 0, 0, 6, 0, WX_SUNNY},
    {"46_kaart", {0, 0, 0}, {0, 0, 0}, 0.0f, 0, 0, 7, 0, WX_SUNNY},
    {"47_prize_docks", {-60, 14, -225}, {20, 4, -268}, 0.6f, 0, 0, 0, 0, WX_SUNNY},
    {"48_bonus_park", {95, 5, 60}, {125, 2, 140}, 0.3f, 0, 0, 0, 0, WX_SUNNY},
    {"49_jackpot_casino_nacht", {-70, 6, 95}, {-105, 10, 150}, 2.0f, 0, 0, 0, 0, WX_SUNNY},
    {"50_stad_overzicht", {260, 160, -330}, {0, 0, 20}, 0.2f, 0, 0, 0, 0, WX_SUNNY},
    {"51_freebie_heights", {200, 1.8f, -60}, {200, 12, -200}, 0.0f, 0, 0, 0, 0, WX_SUNNY},
    /* REAL NL (person 8): pos = (achter, hoogte, opzij) en at = (vooruit, hoogte, 0) t.o.v. de startplek */
    {"52_real_nl_straat", {9, 2.2f, 0}, {25, 2.0f, 0}, 0.25f, 0, 0, 8, 0, WX_SUNNY},
    {"53_real_nl_boven", {40, 60, 20}, {30, 0, 0}, 0.3f, 0, 0, 8, 0, WX_SUNNY},
    {"54_real_nl_nacht", {9, 2.2f, 0}, {25, 2.0f, 0}, 2.0f, 0, 0, 8, 0, WX_SUNNY},
};

/* ------------------------------------------------------------------ overlay */
static void draw_overlay(SDL_Window *win, float fps, float ms, float ms_max, float tod, double load_s) {
    const RStats *st = r_stats();
    const RSettings *rs = r_settings();
    int w, h;
    SDL_GL_GetDrawableSize(win, &w, &h);
    char line[256];
    float x = 12, y = 12, s = 2.0f, lh = 20;
    r_text_panel(6, 6, 860, lh * 10 + 12);
    snprintf(line, sizeof line, "SMALL GIVEAWAY BIKE II  v%s   kwaliteit: %s", SGB_VERSION, rs_name(rs->quality));
    r_text(x, y, s, line, 255, 210, 120); y += lh;
    snprintf(line, sizeof line, "FPS %.1f   frametijd %.2f ms (max %.1f)", fps, ms, ms_max);
    r_text(x, y, s, line, fps >= 30 ? 140 : 255, fps >= 30 ? 255 : 120, 140); y += lh;
    snprintf(line, sizeof line, "draw calls %d   driehoeken %.2f M   lichten %d", st->draw_calls, st->triangles / 1e6, st->lights);
    r_text(x, y, s, line, 230, 230, 230); y += lh;
    if (st->vram_free_mb >= 0)
        snprintf(line, sizeof line, "RAM %.0f MB   VRAM (eigen, geschat) %.0f MB   VRAM vrij (driver) %d MB", util_ram_mb(), st->vram_mb, st->vram_free_mb);
    else
        snprintf(line, sizeof line, "RAM %.0f MB   VRAM (eigen, geschat) %.0f MB", util_ram_mb(), st->vram_mb);
    r_text(x, y, s, line, 230, 230, 230); y += lh;
    static const char *AAN[3] = {"uit", "FXAA", "TAA"};
    snprintf(line, sizeof line, "scherm %dx%d  render %.0f%%  schaduw %d x%d  AO %s  SSR %s  AA %s", w, h, rs->res_scale * 100,
             rs->shadow_res, rs->shadow_cascades, rs->ssao ? "aan" : "uit", rs->ssr ? "aan" : "uit", AAN[rs->aa % 3]);
    r_text(x, y, s, line, 230, 230, 230); y += lh;
    snprintf(line, sizeof line, "tijd %02d:%02d (T loopt)  weer %s (Y)   gem. luminantie %.3f   laadtijd %.2f s", (int)weather_hour(),
             (int)(fmodf(weather_hour(), 1.0f) * 60.0f), weather_name(weather_type()), st->avg_lum, load_s);
    r_text(x, y, s, line, 230, 230, 230); y += lh;
    snprintf(line, sizeof line, "%.120s", r_gl_info());
    r_text(x, y, s * 0.8f, line, 170, 170, 170); y += lh;
    snprintf(line, sizeof line, "mensen %d   voertuigen %d   loopstijl %s (G)   F in-/uitstappen  L lichten  H sirene", people_count(), vehicles_count(), anim_style_name(people_player_style()));
    r_text(x, y, s * 0.8f, line, 200, 200, 200); y += lh;
    r_text(x, y, s * 0.8f, "WASD lopen  SHIFT rennen  +CTRL sprint  SPATIE springen  V 1e persoon  TAB vrije camera  1/2/3 tijd  F5/F6/F7 grafisch", 170, 170, 170);
}

static void save_png(const char *path) {
    int w, h;
    unsigned char *px = r_read_screen(&w, &h);
    if (stbi_write_png(path, w, h, 3, px, w * 3)) log_msg("screenshot: %s", path);
    else log_msg("screenshot mislukt: %s", path);
    free(px);
}

/* ------------------------------------------------------------------ main */
int main(int argc, char **argv) {
    double t_start = util_time();
    parse_args(argc, argv);
    /* echte pixels bij Windows-schaal 125/150%: anders rendert het spel op een lagere resolutie */
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");
    SDL_SetHint("SDL_WINDOWS_DPI_SCALING", "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    setup_appdata();
    char fbuf[1200];
    log_open(appdata_file("log.txt", fbuf, sizeof fbuf));
    log_msg("Small Giveaway Bike II v%s - opslagmap: %s", SGB_VERSION, O.appdata);
    job_init(0);
    if (!O.shot && O.bench_sec <= 0) audio_init();

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (O.fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_Window *win = SDL_CreateWindow("Small Giveaway Bike II", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, O.width, O.height, flags);
    if (!win) { log_msg("venster: %s", SDL_GetError()); return 1; }
    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) {
        log_msg("OpenGL 3.3 core niet beschikbaar: %s", SDL_GetError());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Small Giveaway Bike II",
                                 "Deze videokaart ondersteunt geen OpenGL 3.3. Werk de videodriver bij.", win);
        return 1;
    }
    if (!gl_load()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Small Giveaway Bike II", "OpenGL-functies ontbreken (zie log.txt).", win);
        return 1;
    }
    SDL_GL_SetSwapInterval(O.vsync ? 1 : 0);

    /* achtergrondwerk starten voordat de renderer zijn shaders compileert */
    job_push(&LD.jobs, job_logo, NULL);
    job_push(&LD.jobs, job_lut, NULL);
    assets_start(O.quality);
    testscene_start();

    RSettings rs;
    rs_preset(&rs, O.quality);
    if (O.scale > 0) rs.res_scale = O.scale;
    rs.vsync = O.vsync;
    int dw, dh;
    SDL_GL_GetDrawableSize(win, &dw, &dh);
    if (!r_init(&rs, dw, dh)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Small Giveaway Bike II", "De renderer kon niet starten (zie log.txt in de opslagmap).", win);
        return 1;
    }
    log_msg("renderer klaar na %.2f s", util_time() - t_start);

    weather_init(tod_hour(O.tod), WX_SUNNY);
    FreeCam cam = {{2, 1.8f, -140}, 0, 0, 60.0f * SGB_PI / 180.0f};
    const float FOV0 = 60.0f * SGB_PI / 180.0f;
    cam_look_at(&cam, v3(2, 1.8f, -140), v3(0, 6, 0));
    float tod = O.tod, tod_target = O.tod;
    int loaded = 0, overlay = 0, running = 1, free_cam = 0, first_person = 0, in_veh = -1, key_lights = 0, key_siren = 0;
    int nl_wait = 0;            /* REAL NL: wachten op de eerste tegel */
    char nl_msg[128] = "";
    float nl_msg_t = 0;
    int ui_pending = UA_NONE;
    int key_use = 0, key_reload = 0;
    const char *hint = NULL;
    SDL_GameController *pad = NULL;
    for (int j = 0; j < SDL_NumJoysticks(); j++) if (SDL_IsGameController(j)) { pad = SDL_GameControllerOpen(j); break; }
    int menu_started = 0;
    float menu_t = 0;
    double load_s = 0, last = util_time();
    float fps_acc_t = 0, fps = 0, ms = 0, ms_max = 0, ms_max_acc = 0;
    int fps_acc_n = 0;
    int shot_i = 0, shot_frame = 0;
    double bench_t0 = 0;
    float *bench_ms = NULL;
    int bench_n = 0, bench_cap = 0;
    int mouse_look = !(O.shot || O.bench_sec);
    SDL_SetRelativeMouseMode(mouse_look ? SDL_TRUE : SDL_FALSE);

    while (running) {
        double now = util_time();
        float dt = (float)(now - last);
        last = now;
        if (dt > 0.25f) dt = 0.25f;
        float mdx = 0, mdy = 0;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            else if (e.type == SDL_MOUSEMOTION && mouse_look) { mdx += (float)e.motion.xrel; mdy += (float)e.motion.yrel; }
            else if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
                SDL_GL_GetDrawableSize(win, &dw, &dh);
                r_resize(dw, dh);
            } else if (e.type == SDL_MOUSEWHEEL) {
                weapons_next(e.wheel.y > 0 ? 1 : -1);
            } else if (e.type == SDL_MOUSEBUTTONDOWN && !mouse_look && !(O.shot || O.bench_sec)) {
                mouse_look = 1;
                SDL_SetRelativeMouseMode(SDL_TRUE);
            } else if (e.type == SDL_CONTROLLERDEVICEADDED && !pad) {
                pad = SDL_GameControllerOpen(e.cdevice.which);
            } else if (loaded && ui_mode() != UI_NONE && (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN)) {
                int act = ui_mouse(e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x, e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y,
                                   e.type == SDL_MOUSEBUTTONDOWN, dw, dh);
                ui_pending = act ? act : ui_pending;
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat && loaded && ui_mode() != UI_NONE) {
                int act = ui_key(e.key.keysym.scancode);
                ui_pending = act ? act : ui_pending;
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat && loaded && missions_view()->cutscene &&
                       (e.key.keysym.scancode == SDL_SCANCODE_RETURN || e.key.keysym.scancode == SDL_SCANCODE_SPACE)) {
                missions_skip_cutscene();
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                SDL_Scancode sc0 = e.key.keysym.scancode;
                if (sc0 == BIND[ACT_MAP]) { ui_open(UI_MAP); continue; }
                if (sc0 == BIND[ACT_VEHICLE] && sc0 != SDL_SCANCODE_F) sc0 = SDL_SCANCODE_F;
                else if (sc0 == BIND[ACT_USE] && sc0 != SDL_SCANCODE_E) sc0 = SDL_SCANCODE_E;
                else if (sc0 == BIND[ACT_CAMERA] && sc0 != SDL_SCANCODE_V) sc0 = SDL_SCANCODE_V;
                else if (sc0 == BIND[ACT_STYLE] && sc0 != SDL_SCANCODE_G) sc0 = SDL_SCANCODE_G;
                else if (sc0 == BIND[ACT_RELOAD] && sc0 != SDL_SCANCODE_R) sc0 = SDL_SCANCODE_R;
                else if (sc0 == BIND[ACT_WEAPON] && sc0 != SDL_SCANCODE_X) sc0 = SDL_SCANCODE_X;
                else if (sc0 == BIND[ACT_LIGHTS] && sc0 != SDL_SCANCODE_L) sc0 = SDL_SCANCODE_L;
                else if (sc0 == BIND[ACT_SIREN] && sc0 != SDL_SCANCODE_H) sc0 = SDL_SCANCODE_H;
                switch (sc0) {
                case SDL_SCANCODE_ESCAPE:
                    if (shops_menu_open()) { shops_menu_key(0); break; }
                    if (O.shot || O.bench_sec) { running = 0; break; }
                    ui_open(UI_PAUSE);
                    break;
                case SDL_SCANCODE_F3: overlay = !overlay; break;
                case SDL_SCANCODE_TAB: free_cam = !free_cam; break;
                case SDL_SCANCODE_L: key_lights = 1; break;
                case SDL_SCANCODE_E: key_use = 1; break;
                case SDL_SCANCODE_R: key_reload = 1; break;
                case SDL_SCANCODE_X: weapons_next(1); break;
                case SDL_SCANCODE_0: case SDL_SCANCODE_KP_0: shops_menu_key(0); break;
                case SDL_SCANCODE_4: shops_menu_key(4); break;
                case SDL_SCANCODE_5: shops_menu_key(5); break;
                case SDL_SCANCODE_H: key_siren = 1; break;
                case SDL_SCANCODE_F:
                    if (in_veh >= 0) {   /* uitstappen: naast het voertuig */
                        float y = vehicles_yaw(in_veh);
                        V3 p = v3add(vehicles_pos(in_veh), v3(-cosf(y) * 1.6f, 0.15f, sinf(y) * 1.6f));
                        people_set_ride(0, p, y, 0, 0);
                        people_place_player(p, y, people_player_style(), 1);
                        in_veh = -1;
                    } else {
                        in_veh = vehicles_nearest(people_player_pos(), 3.5f);
                    }
                    break;
                case SDL_SCANCODE_V: first_person = !first_person; break;
                case SDL_SCANCODE_G: people_set_player_style(people_player_style() + 1); log_msg("loopstijl: %s", anim_style_name(people_player_style())); break;
                case SDL_SCANCODE_1: if (shops_menu_open()) shops_menu_key(1); else weather_set_hour(13.0f); break;
                case SDL_SCANCODE_2: if (shops_menu_open()) shops_menu_key(2); else weather_set_hour(19.6f); break;
                case SDL_SCANCODE_3: if (shops_menu_open()) shops_menu_key(3); else weather_set_hour(23.5f); break;
                case SDL_SCANCODE_T: { static int run = 0; run = !run; weather_run_clock(run); break; }
                case SDL_SCANCODE_Y: weather_set(weather_type() + 1, 0); log_msg("weer: %s", weather_name(weather_type())); break;
                case SDL_SCANCODE_F5: {
                    RSettings n;
                    rs_preset(&n, (r_settings()->quality + 1) % Q_COUNT);
                    n.vsync = r_settings()->vsync;
                    r_apply_settings(&n);
                    log_msg("kwaliteit: %s", rs_name(n.quality));
                    break;
                }
                case SDL_SCANCODE_F6: {
                    RSettings n = *r_settings();
                    n.aa = (n.aa + 1) % 3;
                    r_apply_settings(&n);
                    break;
                }
                case SDL_SCANCODE_F7: {
                    RSettings n = *r_settings();
                    n.ssr = !n.ssr;
                    if (n.ssr_steps < 16) n.ssr_steps = 24;
                    r_apply_settings(&n);
                    break;
                }
                case SDL_SCANCODE_F11: {
                    Uint32 fs = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    break;
                }
                case SDL_SCANCODE_F12: {
                    char sb[1200], nm[64];
                    util_mkdir(appdata_file("shots", sb, sizeof sb));
                    snprintf(nm, sizeof nm, "shots/foto_%u.png", (unsigned)SDL_GetTicks());
                    save_png(appdata_file(nm, sb, sizeof sb));
                    break;
                }
                default: break;
                }
            }
        }

        /* ---------------- laden: laadscherm tot alles klaar is (venster blijft reageren) */
        if (!loaded) {
            int assets_ok = assets_upload_step();   /* zet per frame een stukje op de GPU */
            if (assets_ok && job_done(&LD.jobs) && testscene_ready()) {
                r_set_lut(LD.lut, 32);
                testscene_upload();
                people_init(O.bench_sec > 0 || O.shot ? 60 : 60);
                vehicles_init();
                {
                    /* geparkeerd langs de stoep + een rij op het plein voor de shots */
                    static const char *names[] = {"veh_ardent", "veh_volta_cab", "veh_interceptor", "veh_kestrel_gt"};
                    static const float cols[][3] = {{0.45f, 0.05f, 0.04f}, {0.85f, 0.62f, 0.05f}, {-1, -1, -1}, {0.06f, 0.12f, 0.30f},
                                                    {0.55f, 0.55f, 0.58f}, {0.08f, 0.08f, 0.09f}, {0.20f, 0.30f, 0.22f}, {0.70f, 0.68f, 0.62f}};
                    /* toonbank in de dwarsstraat (x -90..-60, z = 0) */
                    const float E = SGB_PI * 0.5f;
                    vehicles_spawn("veh_ardent", v3(-70, 0, 0), E, cols[0]);
                    vehicles_spawn("veh_volta_cab", v3(-77, 0, -3.2f), E, cols[1]);
                    vehicles_spawn("veh_interceptor", v3(-84, 0, 0.5f), E, cols[2]);
                    vehicles_spawn("veh_kestrel_gt", v3(-91, 0, -3.0f), E, cols[3]);
                    float gb[3] = {0.55f, 0.06f, 0.05f}, tr[3] = {0.1f, 0.35f, 0.55f}, mo[3] = {0.1f, 0.1f, 0.12f};
                    vehicles_spawn("veh_giveaway", v3(-63.5f, 0, 0.0f), E, gb);
                    vehicles_spawn("veh_trail", v3(-63.5f, 0, -1.6f), E, tr);
                    vehicles_spawn("veh_rattler", v3(-64.0f, 0, 3.0f), E, mo);
                    unsigned rr = 99u;
                    for (int k = 0; k < 14; k++) {
                        int side = k & 1;
                        float z = -140.0f + k * 19.0f + rng_f(&rr) * 4.0f;
                        if (fabsf(z) < 14) z += 20;
                        vehicles_spawn(names[(k / 2) % 4 == 2 ? 0 : (k / 2) % 4], v3(side ? 6.6f : -6.6f, 0, z), side ? 0.0f : SGB_PI,
                                       cols[(k + 3) % 8][0] < 0 ? cols[4] : cols[(k + 3) % 8]);
                    }
                    traffic_init(O.shot ? 18 : 22);
                    gs_new();
                    weapons_init();
                    shops_init();
                    nl_init(O.appdata);
                    if (O.shot) weapons_give(WP_PISTOL, 30);
                    char vd[1024];
                    missions_init(util_path("data/voice/", vd, sizeof vd));
                    ui_init(O.appdata);
                    if (!O.shot && O.bench_sec <= 0) { ui_open(UI_MAIN); menu_started = 1; }
                    /* speler begint naast de Giveaway Bike II */
                    people_place_player(v3(-62.5f, 0.03f, 1.6f), -1.6f, WS_NORMAL, 1);
                }
                loaded = 1;
                load_s = util_time() - t_start;
                log_msg("scène klaar: laadtijd %.2f s", load_s);
                FILE *f = fopen(appdata_file("ready.txt", fbuf, sizeof fbuf), "w");
                if (f) { fprintf(f, "load_s=%.3f\n", load_s); fclose(f); }
                bench_t0 = util_time();
            } else {
                r_draw_splash(job_done(&LD.jobs) ? LD.logo : NULL, LD.logo_w, LD.logo_h, assets_progress());
                SDL_GL_SwapWindow(win);
                SDL_Delay(1);
                continue;
            }
        }

        /* ---------------- menu-acties */
        if (ui_pending != UA_NONE) {
            int act = ui_pending;
            ui_pending = UA_NONE;
            if (act == UA_QUIT) running = 0;
            else if (act == UA_RESUME) ui_open(UI_NONE);
            else if (act == UA_TO_MAIN) ui_open(UI_MAIN);
            else if (act == UA_NEW || act == UA_CONTINUE || (act >= UA_LOAD1 && act <= UA_LOAD3)) {
                int slot = act >= UA_LOAD1 ? act - UA_LOAD1 + 1 : 0;
                if (act == UA_CONTINUE) for (int k = 3; k >= 1; k--) if (gs_slot_exists(O.appdata, k, NULL, 0)) { slot = k; break; }
                if (slot && gs_load(O.appdata, slot)) {
                    weapons_import(GS.weapons, GS.ammo);
                    missions_set_done_mask(GS.missions_done);
                    people_set_player_style(GS.walk_style);
                    weather_set_hour(GS.hour);
                    weather_set(GS.weather, 1);
                } else { gs_new(); missions_set_done_mask(0); }
                in_veh = -1;
                people_set_ride(0, v3(-62.5f, 0.03f, 1.6f), -1.6f, 0, 0);
                people_place_player(v3(-62.5f, 0.03f, 1.6f), -1.6f, people_player_style(), 1);
                ui_open(UI_NONE);
                mouse_look = 1;
                SDL_SetRelativeMouseMode(SDL_TRUE);
            } else if (act == UA_NL_START || act == UA_NL_POSTCODE) {
                if (in_veh >= 0) { people_set_ride(0, people_player_pos(), 0, 0, 0); in_veh = -1; }
                while (traffic_stars() > 0) traffic_clear_stars();
                missions_cancel();
                if (act == UA_NL_START) nl_begin_start(ui_nl_choice()); else nl_begin_postcode(ui_nl_postcode());
                nl_wait = 1;
                ui_open(UI_NONE);
                menu_started = 1;
                mouse_look = 1;
                SDL_SetRelativeMouseMode(SDL_TRUE);
            } else if (act == UA_NL_LEAVE) {
                nl_end();
                nl_wait = 0;
                if (in_veh >= 0) { people_set_ride(0, people_player_pos(), 0, 0, 0); in_veh = -1; }
                people_place_player(v3(-62.5f, 0.03f, 1.6f), -1.6f, people_player_style(), 1);
                ui_open(UI_NONE);
            } else if (act >= UA_SAVE1 && act <= UA_SAVE3) {
                weapons_export(GS.weapons, GS.ammo);
                GS.missions_done = missions_done_mask();
                GS.walk_style = people_player_style();
                GS.hour = weather_hour();
                GS.weather = weather_type();
                gs_save(O.appdata, act - UA_SAVE1 + 1);
                ui_open(UI_PAUSE);
            }
        }
        if (ui_mode() != UI_NONE && mouse_look) { mouse_look = 0; SDL_SetRelativeMouseMode(SDL_FALSE); }
        if (ui_mode() == UI_NONE && !mouse_look && menu_started && !O.shot && !O.bench_sec) { mouse_look = 1; SDL_SetRelativeMouseMode(SDL_TRUE); }

        /* ---------------- camera en tijd */
        if (O.shot) {
            const Shot *s = &SHOTS[shot_i];
            cam_look_at(&cam, s->pos, s->at);
            if (s->person == 8) {   /* REAL NL: eerst laden, dan vanaf de speler kijken */
                if (!nl_active()) {
                    missions_cancel();
                    if (in_veh >= 0) { people_set_ride(0, people_player_pos(), 0, 0, 0); in_veh = -1; }
                    nl_begin_start(0);
                    nl_wait = 1;
                }
                if (!nl_wait) {
                    V3 p = people_player_pos();
                    float y = 0;
                    for (int k = 0; k < vehicles_count(); k++) if (v3len(v3sub(vehicles_pos(k), p)) < 5.0f) y = vehicles_yaw(k);
                    V3 f = v3(sinf(y), 0, cosf(y)), r = v3(-cosf(y), 0, sinf(y));
                    V3 cp = v3add(v3add(p, v3scale(f, -s->pos.x)), v3add(v3(0, s->pos.y, 0), v3scale(r, s->pos.z)));
                    V3 ca = v3add(p, v3add(v3scale(f, s->at.x), v3(0, s->at.y, 0)));
                    cam_look_at(&cam, cp, ca);
                }
            }
            if (s->veh == 2 && shot_frame == 0) {   /* schade aan de sedan op het plein */
                static int hit_done = 0;
                if (!hit_done) {
                    hit_done = 1;
                    vehicles_hit(0, v3(-67.7f, 0.75f, 0.1f), v3(-1, -0.15f, 0), 1.2f);
                    vehicles_hit(0, v3(-67.9f, 0.7f, 0.8f), v3(-1, 0, -0.35f), 1.0f);
                    vehicles_hit(0, v3(-70.6f, 0.85f, 0.95f), v3(0, 0, -1), 0.9f);
                    vehicles_hit(0, v3(-67.7f, 0.8f, 0.0f), v3(-1, -0.2f, 0), 1.3f);
                }
            }
            if (s->person == 1) {   /* speler stilstaand, naar de camera gedraaid */
                float yaw = atan2f(s->pos.x - s->at.x, s->pos.z - s->at.z);
                people_place_player(v3(s->at.x, 0.03f, s->at.z), yaw, WS_NORMAL, 1);
            } else if (s->person == 5) {   /* cutscene van missie 1 */
                static int st5 = 0;
                if (!st5) { st5 = 1; missions_debug_start(0); }
                missions_update(0.6f, people_player_pos(), -1, 0);
                cam_look_at(&cam, missions_view()->cam_pos, missions_view()->cam_at);
            } else if (s->person == 6 || s->person == 7) {   /* hoofdmenu en kaart (met de stad erachter) */
                if (missions_view()->cutscene) missions_skip_cutscene();
                if (ui_mode() != (s->person == 6 ? UI_MAIN : UI_MAP)) ui_open(s->person == 6 ? UI_MAIN : UI_MAP);
                cam_look_at(&cam, v3(60, 38, -120), v3(0, 12, 0));
            } else if (s->person == 4) {   /* richten met het pistool (over de schouder) */
                people_place_player(v3(s->at.x, 0.03f, s->at.z), 0.0f, WS_NORMAL, 1);
                PlayerInput pin;
                memset(&pin, 0, sizeof pin);
                pin.aim = 1;
                people_update(0.2f, &pin);
                V3 cp, ca;
                people_camera(0, &cp, &ca);
                cam_look_at(&cam, cp, ca);
            } else if (s->person == 2) {   /* lopend, gezien door de spelercamera */
                people_place_player(v3(s->at.x, 0.15f, s->at.z), 0.3f, WS_NORMAL, 0);
                V3 cp, ca;
                people_camera(0, &cp, &ca);
                cam_look_at(&cam, cp, ca);
            }
            tod = tod_target = s->tod;
            weather_set_hour(tod_hour(s->tod));
            if (weather_type() != s->wx) weather_set(s->wx, 1);
            overlay = s->overlay;
            r_instant_adapt(1);
            static int base_ssr = -1;
            if (base_ssr < 0) base_ssr = r_settings()->ssr;
            if (r_settings()->ssr != (s->ssr_off ? 0 : base_ssr)) {
                RSettings n = *r_settings();
                n.ssr = s->ssr_off ? 0 : base_ssr;
                r_apply_settings(&n);
            }
        } else if (O.bench_sec > 0) {
            float t = (float)((util_time() - bench_t0) / O.bench_sec);
            V3 p = path_at(t), q = path_at(t + 0.01f);
            cam_look_at(&cam, p, v3add(q, v3(0, -0.05f, 0)));
        } else if (ui_mode() == UI_MAIN) {
            /* hoofdmenu: de stad draait langzaam rond */
            menu_t += dt;
            V3 cpm = v3(sinf(menu_t * 0.05f) * 90.0f, 38.0f, -60.0f + cosf(menu_t * 0.05f) * 90.0f);
            cam_look_at(&cam, cpm, v3(0, 12, 0));
        } else if (ui_mode() != UI_NONE) {
            /* pauze/kaart/settings: niets bewegen */
        } else if (missions_view()->cutscene) {
            cam_look_at(&cam, missions_view()->cam_pos, missions_view()->cam_at);
        } else if (in_veh >= 0) {
            const unsigned char *k = SDL_GetKeyboardState(NULL);
            DriveInput di;
            memset(&di, 0, sizeof di);
            di.throttle = (k[BIND[ACT_FWD]] || k[SDL_SCANCODE_UP]) ? 1.0f : 0.0f;
            di.brake = (k[BIND[ACT_BACK]] || k[SDL_SCANCODE_DOWN]) ? 1.0f : 0.0f;
            di.steer = ((k[BIND[ACT_RIGHT]] || k[SDL_SCANCODE_RIGHT]) ? 1.0f : 0.0f) - ((k[BIND[ACT_LEFT]] || k[SDL_SCANCODE_LEFT]) ? 1.0f : 0.0f);
            di.handbrake = k[BIND[ACT_JUMP]];
            if (pad) {   /* controller: RT gas, LT rem, linkerstick sturen, A handrem */
                float lx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
                if (fabsf(lx) > ui_deadzone()) di.steer = lx;
                float rt = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) / 32767.0f, lt = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) / 32767.0f;
                if (rt > 0.05f) di.throttle = rt;
                if (lt > 0.05f) di.brake = lt;
                di.handbrake |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A);
            }
            di.lights_toggle = key_lights;
            di.siren_toggle = key_siren;
            di.steer = -di.steer;   /* positieve stuurhoek = links in de voertuigfysica; toets/stick rechts = rechts */
            vehicles_drive(in_veh, &di, dt);
            V3 cp, ca;
            float fov_add = 0;
            vehicles_camera(in_veh, dt, &cp, &ca, &fov_add);
            cam_look_at(&cam, cp, ca);
            cam.fovy = FOV0 + fov_add;
        } else if (free_cam) {
            cam.fovy = FOV0;
            const unsigned char *keys = SDL_GetKeyboardState(NULL);
            cam_update(&cam, keys, mdx, mdy, dt);
        } else {
            /* speler besturen: WASD, Shift rennen, Shift+Ctrl sprinten, spatie springen */
            const unsigned char *k = SDL_GetKeyboardState(NULL);
            cam.fovy += (FOV0 - cam.fovy) * fminf(1.0f, dt * 3.0f);   /* na het uitstappen terug naar normaal */
            PlayerInput in;
            memset(&in, 0, sizeof in);
            in.move_z = (k[BIND[ACT_FWD]] || k[SDL_SCANCODE_UP]) - (k[BIND[ACT_BACK]] || k[SDL_SCANCODE_DOWN]);
            in.move_x = (k[BIND[ACT_RIGHT]] || k[SDL_SCANCODE_RIGHT]) - (k[BIND[ACT_LEFT]] || k[SDL_SCANCODE_LEFT]);
            in.run = k[BIND[ACT_RUN]];
            in.sprint = k[BIND[ACT_RUN]] && k[BIND[ACT_SPRINT]];
            in.jump = k[BIND[ACT_JUMP]];
            if (pad) {   /* controller: linkerstick lopen, rechterstick kijken, A springen, B rennen */
                float lx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f, ly = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
                if (fabsf(lx) > ui_deadzone()) in.move_x += lx;
                if (fabsf(ly) > ui_deadzone()) in.move_z -= ly;
                float rx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX) / 32767.0f, ry = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY) / 32767.0f;
                if (fabsf(rx) > ui_deadzone()) mdx += rx * 900.0f * dt;
                if (fabsf(ry) > ui_deadzone()) mdy += ry * 600.0f * dt;
                in.jump |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A);
                in.run |= SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B) || SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSTICK);
            }
            in.look_dx = mdx;
            in.look_dy = mdy;
            in.look_dx = mdx;
            in.look_dy = mdy;
            Uint32 mb = SDL_GetMouseState(NULL, NULL);
            int pad_aim = pad && SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 12000;
            int pad_fire = pad && SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 12000;
            if (pad_fire) mb |= SDL_BUTTON(SDL_BUTTON_LEFT);
            in.aim = ((mb & SDL_BUTTON(SDL_BUTTON_RIGHT)) || pad_aim) && weapons_current() >= 0;
            in.aim_two = weapons_current() >= 0 && WEAPONS[weapons_current()].two_handed;
            if (shops_menu_open()) { in.move_x = in.move_z = 0; in.aim = 0; }
            people_update(dt, &in);
            V3 cpos, cat;
            people_camera(first_person, &cpos, &cat);
            weapons_update(dt, in.aim, (mb & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0, key_reload, cpos, v3norm(v3sub(cat, cpos)), people_player_pos());
            V3 cp, ca;
            people_camera(first_person, &cp, &ca);
            cam_look_at(&cam, cp, ca);
        }
        if (O.shot || O.bench_sec > 0 || free_cam || in_veh >= 0 || missions_view()->cutscene || ui_mode() == UI_MAIN) people_update(dt, NULL);
        /* missies */
        if (loaded && ui_mode() == UI_NONE && !nl_active()) {   /* missies horen bij Big Giveaway City */
            missions_update(dt, in_veh >= 0 ? vehicles_pos(in_veh) : people_player_pos(), in_veh, key_use);
            const MissionView *mv = missions_view();
            if (mv->force_player_veh >= 0 && in_veh != mv->force_player_veh) { in_veh = mv->force_player_veh; }
            ((MissionView *)mv)->force_player_veh = -1;
        }
        /* geluid */
        {
            V3 fwdc = v3(-sinf(cam.yaw), 0, -cosf(cam.yaw));
            audio_listener(cam.pos, fwdc);
            if (in_veh >= 0) {
                const char *ty = vehicles_type(in_veh);
                float sp = fabsf(vehicles_speed(in_veh));
                int kind = !strcmp(ty, "car") ? ENG_CAR : (!strcmp(ty, "motor") ? ENG_MOTOR : ENG_BIKE);
                float gear = sp / (kind == ENG_MOTOR ? 13.0f : 11.0f);
                float rpm = gear < 5.0f ? 0.18f + 0.82f * fmodf(gear, 1.0f) * (0.6f + 0.08f * floorf(gear)) : 1.0f;
                const unsigned char *kk = SDL_GetKeyboardState(NULL);
                audio_engine(kind, rpm, kk[SDL_SCANCODE_W] ? 1.0f : 0.15f, sp);
                audio_skid(kind == ENG_BIKE ? 0.0f : smoothf(0.25f, 0.6f, vehicles_slip(in_veh)));
            } else {
                audio_engine(ENG_NONE, 0, 0, 0);
                audio_skid(0);
            }
            RLighting al;
            weather_lighting(&al);
            audio_ambient(1.0f - al.night, al.rain, 1.0f, shops_inside() >= 0);
            audio_siren(traffic_stars() > 0);
        }
        hint = shops_update(dt, in_veh >= 0 ? vehicles_pos(in_veh) : people_player_pos(), key_use, in_veh >= 0, in_veh);
        if (shops_take_save_request()) ui_open(UI_SAVE);
        key_lights = key_siren = key_use = key_reload = 0;
        {
            static float clock = 0;
            clock += dt;
            V3 pp = in_veh >= 0 ? vehicles_pos(in_veh) : people_player_pos();
            traffic_update(dt, clock, pp, in_veh);
            r_set_clock(clock);
            /* aanrijdingen en botsingen met de politie zijn misdaden */
            if (in_veh >= 0) {
                int hits = people_vehicle_threat(vehicles_pos(in_veh), vehicles_velocity(in_veh), 2.3f);
                if (hits) traffic_crime(hits > 1 ? 2 : 1, pp);
                static float last_dmg = 0;
                float dmg = vehicles_damage(in_veh);
                if (dmg > last_dmg + 0.08f) {
                    for (int j = 0; j < vehicles_count(); j++)
                        if (j != in_veh && traffic_is_ai(j) && v3len(v3sub(vehicles_pos(j), pp)) < 7.0f) { traffic_crime(1, pp); break; }
                }
                last_dmg = dmg;
            }
            for (int j = 0; j < vehicles_count(); j++)   /* ook AI-verkeer laat mensen schrikken */
                if (j != in_veh && traffic_is_ai(j)) people_vehicle_threat(vehicles_pos(j), vehicles_velocity(j), 2.3f);
        }
        vehicles_update(dt);
        if (in_veh >= 0) {
            /* speler zit op/in het voertuig */
            const char *ty = vehicles_type(in_veh);
            float y = vehicles_yaw(in_veh);
            int car = !strcmp(ty, "car"), bike = !strcmp(ty, "bike");
            V3 seat = v3add(vehicles_pos(in_veh), car ? v3(cosf(y) * 0.38f + sinf(y) * -0.22f, -0.45f, -sinf(y) * 0.38f + cosf(y) * -0.22f)
                                                      : v3(sinf(y) * -0.15f, bike ? -0.02f : 0.0f, cosf(y) * -0.15f));
            people_set_ride(car ? 2 : (bike ? 1 : 3), seat, y, vehicles_speed(in_veh), 0);
        }
        if (tod < tod_target) tod = fminf(tod + dt * 0.5f, tod_target);
        if (tod > tod_target) tod = fmaxf(tod - dt * 0.5f, tod_target);

        RLighting lit;
        weather_update(dt);
        weather_lighting(&lit);
        (void)testscene_lighting;
        int nl = 0;
        if (nl_active()) {
            V3 pp = in_veh >= 0 ? vehicles_pos(in_veh) : people_player_pos();
            if (nl_wait) pp = v3(NL_OFX, 0, NL_OFZ);
            nl_update(pp);
            if (nl_wait) {
                V3 sp;
                float sy = 0;
                const char *err = NULL;
                int r = nl_spawn(&sp, &sy, &err);
                if (r == 1) {
                    nl_wait = 0;
                    people_place_player(v3(sp.x, 0.03f, sp.z), sy, people_player_style(), 1);
                    float col[3] = {0.12f, 0.2f, 0.38f};
                    V3 side = v3(cosf(sy) * 3.2f, 0, -sinf(sy) * 3.2f);
                    vehicles_spawn("veh_ardent", v3add(v3(sp.x, 0, sp.z), side), sy, col);
                    snprintf(nl_msg, sizeof nl_msg, "REAL NL: %s", nl_place());
                    nl_msg_t = 5.0f;
                } else if (r < 0) {
                    nl_wait = 0;
                    snprintf(nl_msg, sizeof nl_msg, "REAL NL: %s", err ? err : "mislukt");
                    nl_msg_t = 6.0f;
                    nl_end();
                }
            }
        }
        if (nl_msg_t > 0) nl_msg_t -= dt;
        const RPointLight *lights = testscene_lights(lit.night, &nl);
        static RPointLight all_l[1024];
        memcpy(all_l, lights, sizeof(RPointLight) * (size_t)nl);
        vehicles_lights(all_l, &nl, 1024, lit.night);
        weapons_lights(all_l, &nl, 1024);
        nl_lights(all_l, &nl, 1024, lit.night, cam.pos);
        r_set_lights(all_l, nl);
        RCamera rc;
        SDL_GL_GetDrawableSize(win, &dw, &dh);
        cam_to_render(&cam, dw, dh, &rc);
        testscene_update(&rc, r_settings()->shadow_dist);
        people_prepare(&rc);
        nl_prepare(&rc);
        weapons_prepare();
        vehicles_prepare(&rc, lit.night);
        {
            static RParticle allp[2048];
            const RParticle *vp;
            int nv = vehicles_particles(&vp);
            if (nv > 512) nv = 512;
            memcpy(allp, vp, sizeof(RParticle) * (size_t)nv);
            nv += weapons_particles(allp + nv, 128);
            nv += missions_particles(allp + nv, 160);
            int nr = shops_inside() >= 0 ? 0 : weather_rain_particles(allp + nv, 1400, rc.pos);
            r_set_particles(allp, nv + nr);
        }
        r_render(&rc, &lit, dt);

        /* ---------------- fps */
        fps_acc_t += dt;
        fps_acc_n++;
        if (dt * 1000.0f > ms_max_acc) ms_max_acc = dt * 1000.0f;
        if (fps_acc_t >= 0.5f) {
            fps = fps_acc_n / fps_acc_t;
            ms = fps_acc_t * 1000.0f / fps_acc_n;
            ms_max = ms_max_acc;
            fps_acc_t = 0;
            fps_acc_n = 0;
            ms_max_acc = 0;
        }
        r_debug_readback(overlay);
        if ((!O.shot || overlay) && ui_mode() == UI_NONE && !missions_view()->cutscene) {
            /* HUD: sterren (politie) en snelheid */
            char hud[96];
            int st = traffic_stars();
            if (st > 0) {
                float pr = traffic_escape_progress();
                snprintf(hud, sizeof hud, "%s%s%s", st > 0 ? "* " : "", st > 1 ? "* " : "", st > 2 ? "*" : "");
                r_text_panel((float)dw - 190, 14, 176, 54);
                r_text((float)dw - 180, 20, 4.0f, hud, 255, 220, 60);
                if (pr > 0.01f) { snprintf(hud, sizeof hud, "uit zicht %3.0f%%", pr * 100); r_text((float)dw - 180, 52, 1.6f, hud, 200, 200, 200); }
            }
            snprintf(hud, sizeof hud, "$%d", GS.cash);
            r_text((float)dw - 190, st > 0 ? 80.0f : 20.0f, 3.0f, hud, 120, 230, 120);
            r_rect((float)dw - 190, st > 0 ? 112.0f : 52.0f, 150, 10, 0, 0, 0, 170);
            r_rect((float)dw - 188, st > 0 ? 114.0f : 54.0f, 146.0f * GS.health / 100.0f, 6, 220, 50, 40, 230);
            if (weapons_current() >= 0 && in_veh < 0) {
                int mg, rs;
                weapons_ammo(&mg, &rs);
                snprintf(hud, sizeof hud, "%s  %d / %d", WEAPONS[weapons_current()].name, mg, rs);
                r_text((float)dw - 300, (float)dh - 50, 2.2f, hud, 240, 240, 240);
                Uint32 mbs = SDL_GetMouseState(NULL, NULL);
                if (mbs & SDL_BUTTON(SDL_BUTTON_RIGHT)) r_text((float)dw * 0.5f - 6, (float)dh * 0.5f - 8, 2.5f, "+", 255, 255, 255);
            }
            if (hint) r_text((float)dw * 0.5f - 150, (float)dh - 110, 2.2f, hint, 255, 230, 150);
            if (shops_message()) r_text((float)dw * 0.5f - 200, (float)dh * 0.28f, 2.4f, shops_message(), 255, 255, 255);
            const char *menu = shops_menu_text();
            if (menu) {
                r_text_panel((float)dw * 0.5f - 300, (float)dh * 0.32f, 600, 260);
                float yy = (float)dh * 0.32f + 14;
                char linebuf[160];
                const char *q = menu;
                while (*q) {
                    const char *e2 = strchr(q, '\n');
                    size_t ln = e2 ? (size_t)(e2 - q) : strlen(q);
                    if (ln > sizeof linebuf - 1) ln = sizeof linebuf - 1;
                    memcpy(linebuf, q, ln);
                    linebuf[ln] = 0;
                    r_text((float)dw * 0.5f - 285, yy, 2.0f, linebuf, 240, 240, 240);
                    yy += 22;
                    q = e2 ? e2 + 1 : q + ln;
                }
            }
            if (in_veh >= 0) {
                snprintf(hud, sizeof hud, "%3.0f km/h", fabsf(vehicles_speed(in_veh)) * 3.6f);
                r_text((float)dw - 190, (float)dh - 50, 3.0f, hud, 240, 240, 240);
            }
        }
        if (loaded && !O.shot && ui_mode() == UI_NONE) {
            const MissionView *mv = missions_view();
            if (mv->objective) r_text((float)dw * 0.5f - 300, 24, 2.2f, mv->objective, 255, 230, 120);
            if (mv->timer > 0) { char tb[32]; snprintf(tb, sizeof tb, "%d:%02d", (int)mv->timer / 60, (int)mv->timer % 60); r_text((float)dw * 0.5f - 30, 54, 3.0f, tb, 255, 255, 255); }
            if (mv->line) {
                r_rect((float)dw * 0.5f - 420, (float)dh - 150, 840, 64, 0, 0, 0, 150);
                r_text((float)dw * 0.5f - 400, (float)dh - 142, 2.0f, mv->speaker, 255, 200, 80);
                r_text((float)dw * 0.5f - 400, (float)dh - 114, 2.2f, mv->line, 255, 255, 255);
            }
            if (missions_result()) r_text((float)dw * 0.5f - 260, (float)dh * 0.4f, 4.0f, missions_result(), 255, 220, 80);
            if (!mv->cutscene) {
                V3 mk[8];
                int mc[8], nmk;
                missions_markers(mk, mc, &nmk, 8);
                V3 pp = in_veh >= 0 ? vehicles_pos(in_veh) : people_player_pos();
                ui_minimap(dw, dh, pp, in_veh >= 0 ? vehicles_yaw(in_veh) : cam.yaw * -1.0f + SGB_PI, mk, mc, nmk);
            }
        }
        if (loaded && ui_mode() == UI_NONE && (nl_active() || nl_msg_t > 0)) {
            if (nl_wait) {
                r_rect((float)dw * 0.5f - 260, (float)dh * 0.45f, 520, 60, 0, 0, 0, 170);
                r_text((float)dw * 0.5f - 240, (float)dh * 0.45f + 18, 2.4f, "REAL NL: de kaart wordt geladen...", 255, 255, 255);
            } else if (nl_active()) {
                V3 pp = in_veh >= 0 ? vehicles_pos(in_veh) : people_player_pos();
                const char *st = nl_street(pp.x, pp.z);
                char b[160];
                snprintf(b, sizeof b, "%s", st ? st : "");
                r_text(20, 20, 2.4f, b, 255, 255, 255);
                snprintf(b, sizeof b, "REAL NL  %s%s", nl_place(), nl_loading() ? "   (kaart laadt...)" : "");
                r_text(20, 52, 1.6f, b, 200, 200, 200);
            }
            if (nl_msg_t > 0) r_text((float)dw * 0.5f - 260, (float)dh * 0.3f, 2.4f, nl_msg, 255, 220, 120);
            r_overlay_flush();
        }
        if (overlay) draw_overlay(win, fps, ms, ms_max, tod, load_s);
        r_overlay_flush();
        if (loaded && ui_mode() != UI_NONE) {
            V3 mk[8];
            int mc[8], nmk;
            missions_markers(mk, mc, &nmk, 8);
            ui_draw(dw, dh, in_veh >= 0 ? vehicles_pos(in_veh) : people_player_pos(), in_veh >= 0 ? vehicles_yaw(in_veh) : 0.0f, mk, mc, nmk);
        }

        /* ---------------- screenshots */
        if (O.shot && loaded) {
            /* menu/kaart/ondertitels ook in de shots tekenen */
            const MissionView *mv = missions_view();
            if (mv->line && ui_mode() == UI_NONE) {
                r_rect((float)dw * 0.5f - 420, (float)dh - 150, 840, 64, 0, 0, 0, 150);
                r_text((float)dw * 0.5f - 400, (float)dh - 142, 2.0f, mv->speaker, 255, 200, 80);
                r_text((float)dw * 0.5f - 400, (float)dh - 114, 2.2f, mv->line, 255, 255, 255);
                r_overlay_flush();
            }
        }
        if (O.shot) {
            static double hold_t0 = 0;
            if (SHOTS[shot_i].person == 8 && hold_t0 == 0) hold_t0 = util_time();
            int hold = SHOTS[shot_i].person == 8 && (nl_wait || nl_loading() > 0) && util_time() - hold_t0 < 300.0;
            if (hold) shot_frame++;
            else if (shot_frame > 4) shot_frame = 3;
            if (!hold && ++shot_frame >= 4) {
                char sb[1200], nm[128];
                util_mkdir(appdata_file("shots", sb, sizeof sb));
                snprintf(nm, sizeof nm, "shots/%s.png", SHOTS[shot_i].name);
                save_png(appdata_file(nm, sb, sizeof sb));
                shot_frame = 0;
                if (ui_mode() != UI_NONE) ui_open(UI_NONE);
                if (++shot_i >= (int)(sizeof SHOTS / sizeof SHOTS[0])) running = 0;
            }
        }

        SDL_GL_SwapWindow(win);

        /* ---------------- bench: frametijden na 2 s opwarmen */
        if (O.bench_sec > 0) {
            double el = util_time() - bench_t0;
            if (el > 2.0) {
                if (bench_n == bench_cap) {
                    bench_cap = bench_cap ? bench_cap * 2 : 4096;
                    bench_ms = (float *)realloc(bench_ms, sizeof(float) * (size_t)bench_cap);
                }
                bench_ms[bench_n++] = dt * 1000.0f;
            }
            if (el >= O.bench_sec + 2.0) running = 0;
        }
    }

    if (O.bench_sec > 0 && bench_n > 0) {
        double sum = 0;
        float mx = 0;
        for (int i = 0; i < bench_n; i++) { sum += bench_ms[i]; if (bench_ms[i] > mx) mx = bench_ms[i]; }
        /* 1%-laagste fps: gemiddelde van de 1% traagste frames */
        float *sorted = (float *)malloc(sizeof(float) * (size_t)bench_n);
        memcpy(sorted, bench_ms, sizeof(float) * (size_t)bench_n);
        for (int i = 1; i < bench_n; i++) {   /* insertion sort is snel genoeg voor een paar duizend */
            float v = sorted[i];
            int j = i - 1;
            while (j >= 0 && sorted[j] < v) { sorted[j + 1] = sorted[j]; j--; }
            sorted[j + 1] = v;
        }
        int k = bench_n / 100;
        if (k < 1) k = 1;
        double slow = 0;
        for (int i = 0; i < k; i++) slow += sorted[i];
        free(sorted);
        double avg_ms = sum / bench_n;
        const RStats *st = r_stats();
        FILE *f = fopen(appdata_file("bench.txt", fbuf, sizeof fbuf), "w");
        if (f) {
            fprintf(f, "version=%s\nquality=%s\nwidth=%d\nheight=%d\nscale=%.2f\ntod=%.1f\nframes=%d\n", SGB_VERSION,
                    rs_name(r_settings()->quality), dw, dh, r_settings()->res_scale, O.tod, bench_n);
            fprintf(f, "avg_fps=%.1f\nlow1_fps=%.1f\navg_ms=%.2f\nmax_ms=%.1f\n", 1000.0 / avg_ms, 1000.0 / (slow / k), avg_ms, mx);
            fprintf(f, "draw_calls=%d\ntriangles=%d\nlights=%d\nram_mb=%.0f\nvram_est_mb=%.0f\nload_s=%.2f\ngl=%s\n", st->draw_calls,
                    st->triangles, st->lights, util_ram_mb(), st->vram_mb, load_s, r_gl_info());
            fclose(f);
        }
        log_msg("bench: %.1f fps gemiddeld, %.1f fps (1%% laagste), %d frames", 1000.0 / avg_ms, 1000.0 / (slow / k), bench_n);
        free(bench_ms);
    }

    if (pad) SDL_GameControllerClose(pad);
    audio_shutdown();
    r_shutdown();
    job_shutdown();
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
    log_msg("afgesloten");
    log_close();
    SDL_Quit();
    return 0;
}
