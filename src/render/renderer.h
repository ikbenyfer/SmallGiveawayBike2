/* Deferred HDR-renderer (OpenGL 3.3 core).
 *
 * Per frame:
 *   1. schaduwkaarten: zon in 2..4 cascades (texture array)
 *   2. G-buffer: albedo+AO | normaal | rough/metal/spec | emissie | diepte
 *   3. SSAO op halve resolutie + bilaterale blur (horizontaal, verticaal)
 *   4. zonlicht + omgevingslicht + lucht + mist (volledig scherm) -> HDR RGBA16F
 *   5. puntlichten als lichtvolumes (instanced bollen, additief)
 *   6. luminantie -> eye adaptation (1x1)
 *   7. ACES-tonemapping + 3D-LUT (kleurgrading) -> scherm
 */
#ifndef SGB_RENDERER_H
#define SGB_RENDERER_H

#include "../core/sgb_math.h"
#include "r_mesh.h"

/* ------------------------------------------------------------------ instellingen */
enum { Q_LOW, Q_MEDIUM, Q_HIGH, Q_ULTRA, Q_ULTRAPLUS, Q_COUNT };
enum { AA_OFF, AA_FXAA, AA_TAA };

typedef struct {
    int quality;          /* Q_* (preset waar de rest van afgeleid is) */
    float res_scale;      /* 0.5 .. 2.0 */
    int shadow_res;       /* breedte van een cascade in texels */
    int shadow_cascades;  /* 2 .. 4 */
    float shadow_dist;    /* meter */
    int shadow_soft;      /* 0 = 4 taps, 1 = 16 taps PCF, 2 = PCSS */
    int ssao;             /* 0/1 */
    int ssao_samples;     /* 6 .. 16 */
    int vsync;            /* 0/1 */
    int aa;               /* AA_OFF, AA_FXAA, AA_TAA */
    int ssr;              /* screen-space reflections 0/1 */
    int ssr_steps;        /* stappen per straal */
    int bloom, flare, mblur, dof, grain, ca;   /* nabewerking, los aan/uit */
} RSettings;

void rs_preset(RSettings *s, int quality);
const char *rs_name(int quality);
int rs_parse(const char *name);   /* "low" .. "ultra+" -> Q_*; -1 als onbekend */

/* ------------------------------------------------------------------ scène-invoer */
typedef struct {
    M4 view, proj;
    V3 pos;
    float fovy, znear, zfar;
} RCamera;

typedef struct {
    V3 sun_dir;        /* richting NAAR de zon/maan (genormaliseerd) */
    V3 sun_color;      /* kleur x sterkte */
    V3 sky_zenith, sky_horizon, ground;
    V3 fog_color;
    float fog_density, fog_falloff;
    float night;       /* 0..1: ramen en neon aan */
    float sun_size;    /* hoekgrootte in radialen (zachtheid PCSS + zonneschijf) */
    V3 moon_dir;
    float cloud;       /* bewolking 0..1 */
    float wet;         /* natte straten 0..1 */
    float rain;        /* regen 0..1 (strepen, druppels op de camera) */
    float night_sky;   /* sterren 0..1 */
} RLighting;

/* Eén object in een batch. pattern: 0 effen, 1 asfalt, 2 gevel met ramen, 3 stoeptegels, 4 beton */
typedef struct {
    M4 model;
    float albedo[3], rough;
    float metal, emissive, pattern, ao;
    float emis_color[3], seed;
} RInstance;

typedef struct {
    float pos[3], radius;
    float color[3], intensity;
} RPointLight;

/* deeltje: kind 0 = rook/stof, 1 = vuur */
typedef struct { float pos[3], size, vel[3], life, age, kind; } RParticle;

typedef struct {
    int draw_calls, triangles, lights;
    double vram_mb;        /* geschat: alles wat de renderer zelf alloceert */
    int vram_free_mb;      /* volgens de driver (-1 als die het niet zegt) */
    float exposure, avg_lum;
} RStats;

/* ------------------------------------------------------------------ API */
int  r_init(const RSettings *s, int win_w, int win_h);   /* 0 = mislukt (log zegt waarom) */
void r_shutdown(void);
void r_resize(int win_w, int win_h);
void r_apply_settings(const RSettings *s);
const RSettings *r_settings(void);

int  r_mesh_add(const MeshData *md);                       /* uploadt; geeft mesh-id */
enum { R_PASS_GBUF = 1, R_PASS_SHADOW = 2, R_PASS_ALL = 3, R_PASS_FORWARD = 4 };
int  r_batch_add(int mesh, const RInstance *inst, int n);  /* statische batch (alle passes); geeft batch-id */
int  r_batch_dynamic(int mesh, int capacity, int pass_mask); /* wordt elk frame gevuld (LOD, culling) */
void r_batch_update(int batch, const RInstance *inst, int n);

/* Materialen: texture arrays (albedo sRGB, normal, R=AO G=ruwheid B=metaal), allemaal size x size RGBA8. */
void r_mat_begin(int layers, int size);
void r_mat_layer(int layer, const unsigned char *albedo, const unsigned char *normal, const unsigned char *orm);
void r_mat_finish(const float *tile_m, int n, int glass_layer);
void r_set_detail(const unsigned char *rgba, int size);
void r_mat_special(int hair, int skin, int cotton, int denim, int leather);   /* lagen voor mensen */
void r_mat_leaves(int layer);   /* bladkaarten: alpha-test en wind */

/* Geskinde meshes (mensen): bot-matrices staan in een texture, één rij per personage (seed = rij).
 * Per bot 3 texels: de rijen van een 3x4-matrix (modelruimte x inverse bind). */
#define R_MAX_BONES 64
#define R_MAX_CHARS 256
void r_mesh_set_skinned(int mesh);
void r_mesh_update(int mesh, const MeshData *md);   /* vertices opnieuw uploaden (deuken) */
void r_mesh_replace(int mesh, const MeshData *md);  /* alles vervangen, andere grootte mag (kaarttegels) */
void r_set_bones(const float *rows, int nrows);   /* rows: nrows x R_MAX_BONES x 12 floats */
void r_set_lights(const RPointLight *l, int n);
void r_set_particles(const RParticle *p, int n);
void r_set_lut(const unsigned char *rgb, int size);        /* size^3 RGB8 */

void r_render(const RCamera *cam, const RLighting *lit, float dt);
void r_instant_adapt(int on);                              /* screenshots: belichting meteen goed */
void r_set_clock(float t);
void r_set_dof(float focus_m, float range_m);   /* 0 = uit (cutscenes zetten dit aan) */   /* speltijd (verkeerslichten in shader en logica gelijk) */
void r_debug_readback(int on);                             /* belichting uitlezen voor F3 (kost een GPU-sync) */

/* Schermvullend plaatje (laadscherm/logo). rgba mag NULL zijn (dan alleen achtergrond). */
void r_draw_splash(const unsigned char *rgba, int w, int h, float progress);

/* Tekst-overlay (F3). Coördinaten in pixels vanaf linksboven. */
void r_text(float x, float y, float scale, const char *text, unsigned char r, unsigned char g, unsigned char b);
void r_text_panel(float x, float y, float w, float h);
void r_rect(float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void r_overlay_flush(void);

const RStats *r_stats(void);
const char *r_gl_info(void);
/* Leest het scherm uit (RGB8, bovenste rij eerst). Vrijgeven met free(). */
unsigned char *r_read_screen(int *w, int *h);

#endif
