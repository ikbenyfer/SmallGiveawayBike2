/* Deferred HDR-renderer: zie renderer.h voor de volgorde van de passes. */
#include "renderer.h"
#include "../platform/gl.h"
#include "../core/log.h"
#include "../core/util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_EASY_FONT_IMPLEMENTATION
#include "stb_easy_font.h"

#ifndef GL_DEPTH_CLAMP
#define GL_DEPTH_CLAMP 0x864F
#endif
#define GL_TEXTURE_FREE_MEMORY_ATI 0x87FC
#define GL_GPU_MEM_INFO_CURRENT_AVAILABLE_NVX 0x9049

#define MAX_MESH 512
#define MAX_BATCH 640
#define MAX_LIGHTS 1024
#define LUM_SIZE 128
#define OV_MAX_VERTS 60000

typedef struct { GLuint vao, vbo, ibo; int count, skinned; } GMesh;
typedef struct { int mesh; GLuint vao, ibuf; int n, cap, mask; } GBatch;
typedef struct { GLuint id; double bytes; } TrackedTex;
typedef struct { float x, y; unsigned char c[4]; } OvVtx;

static struct {
    RSettings set;
    int win_w, win_h, w, h, aw, ah;
    GLuint empty_vao;
    GLuint p_gbuf, p_shadow, p_ssao, p_blur, p_sun, p_point, p_lum, p_adapt, p_tonemap, p_blit, p_overlay;
    GLuint p_ssr, p_ssr_comp, p_taa, p_fxaa, p_gbuf_skin, p_shadow_skin, p_glass;
    float time, clock_ext;
    int has_clock;
    GLuint p_part, part_vao, part_vbo, p_bdown, p_bup;
    GLuint fb_bl[6], t_bl[6];
    int bl_w[6], bl_h[6], nbl;
    float dof_focus, dof_range;
    int npart;
    GLuint t_bones;
    int bone_rows;
    GLuint fb_ssr, t_ssr, fb_taa[2], t_taa[2], fb_ldr, t_ldr;
    int taa_idx, taa_reset, ldr_w, ldr_h;
    M4 prev_vp, prev_vp_mb;
    M4 nc_vp[4];
    float nc_split[4], nc_width[4], nc_depth[4];

    GLuint fb_g, t_albedo, t_normal, t_mat, t_emis, t_depth;
    GLuint fb_hdr, t_hdr, t_hdr_depth;
    GLuint fb_ao[2], t_ao[2];
    GLuint fb_shadow[4], t_shadow, samp_cmp, samp_raw;
    int shadow_res, shadow_layers;
    GLuint fb_lum, t_lum;
    GLuint fb_adapt[2], t_adapt[2];
    int adapt_idx, first_frame, instant, readback;
    GLuint t_lut;
    int lut_size;
    GLuint t_splash;
    const unsigned char *splash_src;
    int splash_w, splash_h;

    GMesh mesh[MAX_MESH];
    int nmesh;
    GBatch batch[MAX_BATCH];
    int nbatch;

    GLuint t_mat_a, t_mat_n, t_mat_m, t_detail, t_dummy_arr;
    int mat_layers, mat_size, glass_layer, aniso, hair_layer, leaf_layer;
    int cloth_layers[4];
    float mat_tile[64];

    int light_mesh;
    GLuint light_vao, light_ibuf;
    int nlights;

    GLuint ov_vao, ov_vbo;
    OvVtx *ov;
    int ov_n;

    M4 cascade_vp[4];
    float cascade_split[4], cascade_width[4], cascade_depth[4];

    double vram_static;     /* meshes, batches, LUT, schaduwkaart */
    double vram_screen;     /* schermdoelen (veranderen met de resolutie) */
    RStats stats;
    int frame;
    char info[512];
} R;

/* ------------------------------------------------------------------ hulpjes */
static GLint U(GLuint p, const char *n) { return glGetUniformLocation(p, n); }
static void u1i(GLuint p, const char *n, int v) { glUniform1i(U(p, n), v); }
static void u1f(GLuint p, const char *n, float v) { glUniform1f(U(p, n), v); }
static void u2f(GLuint p, const char *n, float a, float b) { glUniform2f(U(p, n), a, b); }
static void u3v(GLuint p, const char *n, V3 v) { glUniform3f(U(p, n), v.x, v.y, v.z); }
static void um4(GLuint p, const char *n, const M4 *m) { glUniformMatrix4fv(U(p, n), 1, GL_FALSE, m->m); }

static void bind_tex(int unit, GLenum target, GLuint t) {
    glActiveTexture(GL_TEXTURE0 + (GLenum)unit);
    glBindTexture(target, t);
}

/* ------------------------------------------------------------------ shaders */
static char *load_src(const char *name, int depth) {
    char path[1024];
    util_path("shaders/", path, sizeof path);
    strncat(path, name, sizeof path - strlen(path) - 1);
    char *src = util_read_file(path, NULL);
    if (!src) { log_msg("shader niet gevonden: %s", path); return NULL; }
    if (depth > 4) return src;
    /* #include "x" vervangen door de inhoud van x */
    char *inc = strstr(src, "#include \"");
    while (inc) {
        char *q0 = inc + 10, *q1 = strchr(q0, '"');
        if (!q1) break;
        char inc_name[128];
        size_t l = (size_t)(q1 - q0);
        if (l >= sizeof inc_name) l = sizeof inc_name - 1;
        memcpy(inc_name, q0, l);
        inc_name[l] = 0;
        char *body = load_src(inc_name, depth + 1);
        if (!body) { free(src); return NULL; }
        size_t pre = (size_t)(inc - src), blen = strlen(body), post = strlen(q1 + 1);
        char *n = (char *)malloc(pre + blen + post + 2);
        memcpy(n, src, pre);
        memcpy(n + pre, body, blen);
        n[pre + blen] = '\n';
        memcpy(n + pre + blen + 1, q1 + 1, post + 1);
        size_t next = pre + blen + 1;
        free(src);
        free(body);
        src = n;
        inc = strstr(src + next, "#include \"");
    }
    return src;
}

static GLuint compile(GLenum type, const char *name) {
    char *src = load_src(name, 0);
    if (!src) return 0;
    GLuint s = glCreateShader(type);
    const char *cs = src;
    glShaderSource(s, 1, &cs, NULL);
    glCompileShader(s);
    free(src);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char logb[4096];
        glGetShaderInfoLog(s, sizeof logb, NULL, logb);
        log_msg("shaderfout in %s:\n%s", name, logb);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint program(const char *vs, const char *fs) {
    GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char logb[4096];
        glGetProgramInfoLog(p, sizeof logb, NULL, logb);
        log_msg("linkfout %s + %s:\n%s", vs, fs, logb);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

/* ------------------------------------------------------------------ textures en framebuffers */
static GLuint tex2d(GLint ifmt, int w, int h, GLenum fmt, GLenum type, GLint filter, double bpp, double *acc) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, fmt, type, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter == GL_LINEAR_MIPMAP_LINEAR ? GL_LINEAR : filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (acc) *acc += (double)w * h * bpp;
    return t;
}

static int fb_check(const char *what) {
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) { log_msg("framebuffer %s onvolledig: 0x%x", what, st); return 0; }
    return 1;
}

static void delete_tex(GLuint *t) { if (*t) { glDeleteTextures(1, t); *t = 0; } }
static void delete_fb(GLuint *f) { if (*f) { glDeleteFramebuffers(1, f); *f = 0; } }

static void destroy_screen_targets(void) {
    delete_fb(&R.fb_g); delete_fb(&R.fb_hdr); delete_fb(&R.fb_ao[0]); delete_fb(&R.fb_ao[1]);
    delete_tex(&R.t_albedo); delete_tex(&R.t_normal); delete_tex(&R.t_mat); delete_tex(&R.t_emis);
    delete_tex(&R.t_depth); delete_tex(&R.t_hdr); delete_tex(&R.t_hdr_depth); delete_tex(&R.t_ao[0]); delete_tex(&R.t_ao[1]);
    delete_fb(&R.fb_ssr); delete_tex(&R.t_ssr); delete_fb(&R.fb_ldr); delete_tex(&R.t_ldr);
    for (int i = 0; i < 2; i++) { delete_fb(&R.fb_taa[i]); delete_tex(&R.t_taa[i]); }
    for (int i = 0; i < 6; i++) { delete_fb(&R.fb_bl[i]); delete_tex(&R.t_bl[i]); }
    R.vram_screen = 0;
}

static int create_screen_targets(void) {
    destroy_screen_targets();
    float s = clampf(R.set.res_scale, 0.5f, 2.0f);
    R.w = (int)(R.win_w * s + 0.5f); if (R.w < 64) R.w = 64;
    R.h = (int)(R.win_h * s + 0.5f); if (R.h < 64) R.h = 64;
    R.aw = (R.w + 1) / 2;
    R.ah = (R.h + 1) / 2;
    double *acc = &R.vram_screen;

    R.t_albedo = tex2d(GL_RGBA8, R.w, R.h, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST, 4, acc);
    R.t_normal = tex2d(GL_RG16F, R.w, R.h, GL_RG, GL_FLOAT, GL_NEAREST, 4, acc);
    R.t_mat = tex2d(GL_RGBA8, R.w, R.h, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST, 4, acc);
    R.t_emis = tex2d(GL_R11F_G11F_B10F, R.w, R.h, GL_RGB, GL_FLOAT, GL_NEAREST, 4, acc);
    R.t_depth = tex2d(GL_DEPTH_COMPONENT32F, R.w, R.h, GL_DEPTH_COMPONENT, GL_FLOAT, GL_NEAREST, 4, acc);
    glGenFramebuffers(1, &R.fb_g);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_g);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_albedo, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, R.t_normal, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, R.t_mat, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, R.t_emis, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, R.t_depth, 0);
    GLenum bufs[4] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
    glDrawBuffers(4, bufs);
    if (!fb_check("gbuffer")) return 0;

    R.t_hdr = tex2d(GL_RGBA16F, R.w, R.h, GL_RGBA, GL_FLOAT, GL_LINEAR, 8, acc);
    /* kopie van de diepte, zodat de lichtvolumes een dieptetest krijgen (geen werk voor lucht en verre pixels) */
    R.t_hdr_depth = tex2d(GL_DEPTH_COMPONENT32F, R.w, R.h, GL_DEPTH_COMPONENT, GL_FLOAT, GL_NEAREST, 4, acc);
    glGenFramebuffers(1, &R.fb_hdr);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_hdr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_hdr, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, R.t_hdr_depth, 0);
    if (!fb_check("hdr")) return 0;

    for (int i = 0; i < 2; i++) {
        R.t_ao[i] = tex2d(GL_RG16F, R.aw, R.ah, GL_RG, GL_FLOAT, GL_NEAREST, 4, acc);
        glGenFramebuffers(1, &R.fb_ao[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_ao[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_ao[i], 0);
        if (!fb_check("ao")) return 0;
    }
    R.t_ssr = tex2d(GL_RGBA16F, R.aw, R.ah, GL_RGBA, GL_FLOAT, GL_LINEAR, 8, acc);
    glGenFramebuffers(1, &R.fb_ssr);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_ssr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_ssr, 0);
    if (!fb_check("ssr")) return 0;
    for (int i = 0; i < 2; i++) {
        R.t_taa[i] = tex2d(GL_RGBA16F, R.w, R.h, GL_RGBA, GL_FLOAT, GL_LINEAR, 8, acc);
        glGenFramebuffers(1, &R.fb_taa[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_taa[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_taa[i], 0);
        if (!fb_check("taa")) return 0;
    }
    R.ldr_w = R.win_w;
    R.ldr_h = R.win_h;
    R.t_ldr = tex2d(GL_RGBA8, R.ldr_w, R.ldr_h, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, 4, acc);
    glGenFramebuffers(1, &R.fb_ldr);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_ldr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_ldr, 0);
    if (!fb_check("ldr")) return 0;
    /* bloom-keten: halve resolutie en kleiner */
    R.nbl = 0;
    for (int i = 0; i < 6; i++) {
        int w = R.w >> (i + 1), h = R.h >> (i + 1);
        if (w < 8 || h < 8) break;
        R.bl_w[i] = w;
        R.bl_h[i] = h;
        R.t_bl[i] = tex2d(GL_R11F_G11F_B10F, w, h, GL_RGB, GL_FLOAT, GL_LINEAR, 4, acc);
        glGenFramebuffers(1, &R.fb_bl[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_bl[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_bl[i], 0);
        if (!fb_check("bloom")) return 0;
        R.nbl++;
    }
    R.taa_reset = 1;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    log_msg("schermdoelen: %dx%d (venster %dx%d, schaal %.0f%%), %.1f MB", R.w, R.h, R.win_w, R.win_h, s * 100, R.vram_screen / 1048576.0);
    return 1;
}

static void destroy_shadow(void) {
    for (int i = 0; i < 4; i++) delete_fb(&R.fb_shadow[i]);
    if (R.t_shadow) R.vram_static -= (double)R.shadow_res * R.shadow_res * R.shadow_layers * 4;
    delete_tex(&R.t_shadow);
}

static int create_shadow(void) {
    destroy_shadow();
    R.shadow_res = R.set.shadow_res;
    R.shadow_layers = R.set.shadow_cascades;
    glGenTextures(1, &R.t_shadow);
    glBindTexture(GL_TEXTURE_2D_ARRAY, R.t_shadow);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, R.shadow_res, R.shadow_res, R.shadow_layers, 0,
                 GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    R.vram_static += (double)R.shadow_res * R.shadow_res * R.shadow_layers * 4;
    for (int i = 0; i < R.shadow_layers; i++) {
        glGenFramebuffers(1, &R.fb_shadow[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_shadow[i]);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, R.t_shadow, 0, i);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        if (!fb_check("schaduw")) return 0;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return 1;
}

static void set_identity_lut(void) {
    int n = 16;
    unsigned char *d = (unsigned char *)malloc((size_t)n * n * n * 3);
    for (int b = 0; b < n; b++)
        for (int g = 0; g < n; g++)
            for (int r = 0; r < n; r++) {
                unsigned char *o = d + ((b * n + g) * n + r) * 3;
                o[0] = (unsigned char)(r * 255 / (n - 1));
                o[1] = (unsigned char)(g * 255 / (n - 1));
                o[2] = (unsigned char)(b * 255 / (n - 1));
            }
    r_set_lut(d, n);
    free(d);
}

/* ------------------------------------------------------------------ instellingen */
void rs_preset(RSettings *s, int q) {
    memset(s, 0, sizeof *s);
    if (q < 0) q = Q_HIGH;
    if (q >= Q_COUNT) q = Q_ULTRAPLUS;
    s->quality = q;
    s->res_scale = 1.0f;
    s->vsync = 1;
    static const int res[Q_COUNT] = {1024, 1536, 2048, 3072, 4096};
    static const int casc[Q_COUNT] = {2, 3, 4, 4, 4};
    static const float dist[Q_COUNT] = {90, 150, 220, 320, 450};
    static const int soft[Q_COUNT] = {0, 1, 2, 2, 2};
    static const int ao[Q_COUNT] = {0, 1, 1, 1, 1};
    static const int aos[Q_COUNT] = {6, 8, 10, 14, 16};
    s->shadow_res = res[q];
    s->shadow_cascades = casc[q];
    s->shadow_dist = dist[q];
    s->shadow_soft = soft[q];
    s->ssao = ao[q];
    s->ssao_samples = aos[q];
    static const int aa[Q_COUNT] = {AA_FXAA, AA_TAA, AA_TAA, AA_TAA, AA_TAA};
    static const int ssr[Q_COUNT] = {0, 0, 1, 1, 1};
    static const int ssrs[Q_COUNT] = {0, 0, 20, 32, 48};
    /* HIGH en lager: intern iets kleiner renderen, TAA reconstrueert naar de schermresolutie */
    static const float scale[Q_COUNT] = {1.0f, 0.85f, 0.85f, 1.0f, 1.0f};
    s->res_scale = scale[q];
    s->aa = aa[q];
    s->bloom = 1;
    s->flare = q >= Q_HIGH;
    s->mblur = q >= Q_MEDIUM;
    s->dof = q >= Q_MEDIUM;
    s->grain = 1;
    s->ca = q >= Q_HIGH;
    s->ssr = ssr[q];
    s->ssr_steps = ssrs[q];
}

static const char *QNAMES[Q_COUNT] = {"LOW", "MEDIUM", "HIGH", "ULTRA", "ULTRA+"};
const char *rs_name(int q) { return (q >= 0 && q < Q_COUNT) ? QNAMES[q] : "?"; }

int rs_parse(const char *n) {
    for (int i = 0; i < Q_COUNT; i++)
        if (SDL_strcasecmp(n, QNAMES[i]) == 0) return i;
    if (SDL_strcasecmp(n, "ultraplus") == 0) return Q_ULTRAPLUS;
    return -1;
}

const RSettings *r_settings(void) { return &R.set; }

/* ------------------------------------------------------------------ init */
int r_init(const RSettings *s, int win_w, int win_h) {
    memset(&R, 0, sizeof R);
    R.set = *s;
    R.win_w = win_w;
    R.win_h = win_h;
    R.first_frame = 1;
    snprintf(R.info, sizeof R.info, "%s | %s | GL %s", (const char *)glGetString(GL_VENDOR),
             (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
    log_msg("OpenGL: %s", R.info);

    glGenVertexArrays(1, &R.empty_vao);

    struct { GLuint *p; const char *v, *f; } progs[] = {
        {&R.p_gbuf, "gbuffer.vert", "gbuffer.frag"},
        {&R.p_shadow, "shadow.vert", "shadow.frag"},
        {&R.p_ssao, "fullscreen.vert", "ssao.frag"},
        {&R.p_blur, "fullscreen.vert", "ssao_blur.frag"},
        {&R.p_sun, "fullscreen.vert", "light_sun.frag"},
        {&R.p_point, "light_point.vert", "light_point.frag"},
        {&R.p_lum, "fullscreen.vert", "lum.frag"},
        {&R.p_adapt, "fullscreen.vert", "adapt.frag"},
        {&R.p_tonemap, "fullscreen.vert", "tonemap.frag"},
        {&R.p_blit, "fullscreen.vert", "blit.frag"},
        {&R.p_overlay, "overlay.vert", "overlay.frag"},
        {&R.p_ssr, "fullscreen.vert", "ssr.frag"},
        {&R.p_ssr_comp, "fullscreen.vert", "ssr_comp.frag"},
        {&R.p_taa, "fullscreen.vert", "taa.frag"},
        {&R.p_fxaa, "fullscreen.vert", "fxaa.frag"},
        {&R.p_gbuf_skin, "gbuffer_skin.vert", "gbuffer.frag"},
        {&R.p_shadow_skin, "shadow_skin.vert", "shadow.frag"},
        {&R.p_glass, "gbuffer.vert", "glass_fwd.frag"},
        {&R.p_part, "particle.vert", "particle.frag"},
        {&R.p_bdown, "fullscreen.vert", "bloom_down.frag"},
        {&R.p_bup, "fullscreen.vert", "bloom_up.frag"},
    };
    int ok = 1;
    for (size_t i = 0; i < sizeof progs / sizeof progs[0]; i++) {
        *progs[i].p = program(progs[i].v, progs[i].f);
        if (!*progs[i].p) ok = 0;
    }
    if (!ok) return 0;

    /* samplers voor de schaduwkaart: vergelijkend (PCF) en ruw (PCSS) */
    glGenSamplers(1, &R.samp_cmp);
    glSamplerParameteri(R.samp_cmp, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(R.samp_cmp, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(R.samp_cmp, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(R.samp_cmp, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(R.samp_cmp, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glSamplerParameteri(R.samp_cmp, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenSamplers(1, &R.samp_raw);
    glSamplerParameteri(R.samp_raw, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(R.samp_raw, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(R.samp_raw, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(R.samp_raw, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(R.samp_raw, GL_TEXTURE_COMPARE_MODE, GL_NONE);

    if (!create_screen_targets() || !create_shadow()) return 0;

    /* luminantie (met mipmaps) en twee 1x1-doelen voor de aanpassing */
    R.t_lum = tex2d(GL_R16F, LUM_SIZE, LUM_SIZE, GL_RED, GL_FLOAT, GL_LINEAR_MIPMAP_LINEAR, 2.7, &R.vram_static);
    glGenerateMipmap(GL_TEXTURE_2D);
    glGenFramebuffers(1, &R.fb_lum);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_lum);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_lum, 0);
    if (!fb_check("lum")) return 0;
    for (int i = 0; i < 2; i++) {
        R.t_adapt[i] = tex2d(GL_R32F, 1, 1, GL_RED, GL_FLOAT, GL_NEAREST, 4, &R.vram_static);
        glGenFramebuffers(1, &R.fb_adapt[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_adapt[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.t_adapt[i], 0);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        if (!fb_check("adapt")) return 0;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    set_identity_lut();
    for (int i = 0; i < 64; i++) R.mat_tile[i] = 1.0f;
    {
        unsigned char px[4] = {128, 128, 255, 255};
        r_set_detail(px, 1);
        glGenTextures(1, &R.t_dummy_arr);
        glBindTexture(GL_TEXTURE_2D_ARRAY, R.t_dummy_arr);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, 1, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }

    /* lichtvolume: lage bol */
    MeshData sp = {0};
    md_sphere(&sp, 12, 8);
    R.light_mesh = r_mesh_add(&sp);
    md_free(&sp);
    glGenVertexArrays(1, &R.light_vao);
    glBindVertexArray(R.light_vao);
    glBindBuffer(GL_ARRAY_BUFFER, R.mesh[R.light_mesh].vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, R.mesh[R.light_mesh].ibo);
    glGenBuffers(1, &R.light_ibuf);
    glBindBuffer(GL_ARRAY_BUFFER, R.light_ibuf);
    glBufferData(GL_ARRAY_BUFFER, sizeof(RPointLight) * MAX_LIGHTS, NULL, GL_DYNAMIC_DRAW);
    R.vram_static += sizeof(RPointLight) * MAX_LIGHTS;
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(RPointLight), (void *)0);
    glVertexAttribDivisor(3, 1);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(RPointLight), (void *)16);
    glVertexAttribDivisor(4, 1);
    glBindVertexArray(0);

    /* overlay */
    R.ov = (OvVtx *)malloc(sizeof(OvVtx) * OV_MAX_VERTS);
    glGenVertexArrays(1, &R.ov_vao);
    glBindVertexArray(R.ov_vao);
    glGenBuffers(1, &R.ov_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, R.ov_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(OvVtx) * OV_MAX_VERTS, NULL, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(OvVtx), (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(OvVtx), (void *)8);
    glBindVertexArray(0);

    R.stats.vram_free_mb = -1;
    GLenum e = glGetError();
    if (e != GL_NO_ERROR) log_msg("GL-fout na init: 0x%x", e);
    return 1;
}

void r_shutdown(void) {
    destroy_screen_targets();
    destroy_shadow();
    free(R.ov);
    R.ov = NULL;
}

void r_resize(int win_w, int win_h) {
    if (win_w == R.win_w && win_h == R.win_h) return;
    R.win_w = win_w;
    R.win_h = win_h;
    create_screen_targets();
}

void r_apply_settings(const RSettings *s) {
    RSettings old = R.set;
    R.set = *s;
    R.taa_reset = 1;
    if (old.res_scale != s->res_scale) create_screen_targets();
    if (old.shadow_res != s->shadow_res || old.shadow_cascades != s->shadow_cascades) create_shadow();
}

/* ------------------------------------------------------------------ meshes en batches */
static void mesh_attribs(void) {
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)12);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)24);
    glEnableVertexAttribArray(10);
    glVertexAttribPointer(10, 4, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)32);
    glEnableVertexAttribArray(11);
    glVertexAttribPointer(11, 1, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)48);
    glEnableVertexAttribArray(12);
    glVertexAttribPointer(12, 2, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)52);
    glEnableVertexAttribArray(13);
    glVertexAttribPointer(13, 4, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)60);
    glEnableVertexAttribArray(14);
    glVertexAttribPointer(14, 4, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)76);
}

int r_mesh_add(const MeshData *md) {
    if (R.nmesh >= MAX_MESH) return -1;
    GMesh *m = &R.mesh[R.nmesh];
    glGenVertexArrays(1, &m->vao);
    glBindVertexArray(m->vao);
    glGenBuffers(1, &m->vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(Vtx) * (size_t)md->nv, md->v, GL_STATIC_DRAW);
    glGenBuffers(1, &m->ibo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(unsigned) * (size_t)md->ni, md->idx, GL_STATIC_DRAW);
    mesh_attribs();
    glBindVertexArray(0);
    m->count = md->ni;
    m->skinned = 0;
    R.vram_static += sizeof(Vtx) * (double)md->nv + sizeof(unsigned) * (double)md->ni;
    return R.nmesh++;
}

static int batch_new(int mesh, const RInstance *inst, int n, int cap, int mask, int dyn) {
    if (R.nbatch >= MAX_BATCH || mesh < 0 || mesh >= R.nmesh) return -1;
    GBatch *b = &R.batch[R.nbatch];
    GMesh *m = &R.mesh[mesh];
    b->mesh = mesh;
    b->n = n;
    b->cap = n > cap ? n : cap;
    b->mask = mask;
    n = b->cap > 0 ? b->cap : 1;
    if (dyn) inst = NULL;
    glGenVertexArrays(1, &b->vao);
    glBindVertexArray(b->vao);
    glBindBuffer(GL_ARRAY_BUFFER, m->vbo);
    mesh_attribs();
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ibo);
    glGenBuffers(1, &b->ibuf);
    glBindBuffer(GL_ARRAY_BUFFER, b->ibuf);
    glBufferData(GL_ARRAY_BUFFER, sizeof(RInstance) * (size_t)n, inst, dyn ? GL_STREAM_DRAW : GL_STATIC_DRAW);
    for (int i = 0; i < 7; i++) {
        glEnableVertexAttribArray((GLuint)(3 + i));
        glVertexAttribPointer((GLuint)(3 + i), 4, GL_FLOAT, GL_FALSE, sizeof(RInstance), (void *)(size_t)(i * 16));
        glVertexAttribDivisor((GLuint)(3 + i), 1);
    }
    glBindVertexArray(0);
    R.vram_static += sizeof(RInstance) * (double)n;
    return R.nbatch++;
}

void r_mesh_update(int mesh, const MeshData *md) {
    if (mesh < 0 || mesh >= R.nmesh) return;
    glBindBuffer(GL_ARRAY_BUFFER, R.mesh[mesh].vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(Vtx) * (size_t)md->nv, md->v);
}

/* inhoud volledig vervangen (andere grootte mag): voor gestreamde kaarttegels */
void r_mesh_replace(int mesh, const MeshData *md) {
    if (mesh < 0 || mesh >= R.nmesh) return;
    GMesh *m = &R.mesh[mesh];
    glBindVertexArray(m->vao);
    glBindBuffer(GL_ARRAY_BUFFER, m->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(Vtx) * (size_t)(md->nv > 0 ? md->nv : 1), md->nv > 0 ? md->v : NULL, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(unsigned) * (size_t)(md->ni > 0 ? md->ni : 1), md->ni > 0 ? md->idx : NULL, GL_STATIC_DRAW);
    glBindVertexArray(0);
    m->count = md->ni;
}

void r_mesh_set_skinned(int mesh) { if (mesh >= 0 && mesh < R.nmesh) R.mesh[mesh].skinned = 1; }

#define BONE_TEX_W (R_MAX_BONES * 3)
#define BONE_TEX_H R_MAX_CHARS
void r_set_bones(const float *rows, int nrows) {
    if (!R.t_bones) {
        glGenTextures(1, &R.t_bones);
        glBindTexture(GL_TEXTURE_2D, R.t_bones);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, BONE_TEX_W, BONE_TEX_H, 0, GL_RGBA, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        R.vram_static += (double)BONE_TEX_W * BONE_TEX_H * 16;
    }
    if (nrows <= 0) return;
    if (nrows > BONE_TEX_H) nrows = BONE_TEX_H;
    glBindTexture(GL_TEXTURE_2D, R.t_bones);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, BONE_TEX_W, nrows, GL_RGBA, GL_FLOAT, rows);
    R.bone_rows = nrows;
}

int r_batch_add(int mesh, const RInstance *inst, int n) {
    if (n <= 0) return -1;
    return batch_new(mesh, inst, n, n, R_PASS_ALL, 0);
}

int r_batch_dynamic(int mesh, int capacity, int pass_mask) { return batch_new(mesh, NULL, 0, capacity, pass_mask, 1); }

void r_batch_update(int id, const RInstance *inst, int n) {
    if (id < 0 || id >= R.nbatch) return;
    GBatch *b = &R.batch[id];
    if (n > b->cap) n = b->cap;
    b->n = n;
    if (n <= 0) return;
    glBindBuffer(GL_ARRAY_BUFFER, b->ibuf);
    glBufferData(GL_ARRAY_BUFFER, sizeof(RInstance) * (size_t)b->cap, NULL, GL_STREAM_DRAW);   /* oude buffer loslaten */
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(RInstance) * (size_t)n, inst);
}

/* ------------------------------------------------------------------ materialen (texture arrays) */
#define SGB_TEX_MAX_ANISO 0x84FE
#define SGB_MAX_TEX_MAX_ANISO 0x84FF

static GLuint new_array(GLint ifmt, int size, int layers) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D_ARRAY, t);
    int lv = 0;
    for (int sz = size; sz >= 1; sz /= 2, lv++)
        glTexImage3D(GL_TEXTURE_2D_ARRAY, lv, ifmt, sz, sz, layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (R.aniso > 1) glTexParameterf(GL_TEXTURE_2D_ARRAY, SGB_TEX_MAX_ANISO, (float)R.aniso);
    R.vram_static += (double)size * size * layers * 4 * 1.34;
    return t;
}

void r_mat_begin(int layers, int size) {
    if (R.t_mat_a) {
        R.vram_static -= (double)R.mat_size * R.mat_size * R.mat_layers * 4 * 1.34 * 3;
        glDeleteTextures(1, &R.t_mat_a);
        glDeleteTextures(1, &R.t_mat_n);
        glDeleteTextures(1, &R.t_mat_m);
    }
    R.aniso = 1;
    if (gl_has_ext("GL_EXT_texture_filter_anisotropic") || gl_has_ext("GL_ARB_texture_filter_anisotropic")) {
        GLint mx = 1;
        glGetIntegerv(SGB_MAX_TEX_MAX_ANISO, &mx);
        int want = R.set.quality >= Q_HIGH ? 8 : 4;
        R.aniso = mx < want ? mx : want;
    }
    R.mat_layers = layers;
    R.mat_size = size;
    R.t_mat_a = new_array(GL_SRGB8_ALPHA8, size, layers);
    R.t_mat_n = new_array(GL_RGBA8, size, layers);
    R.t_mat_m = new_array(GL_RGBA8, size, layers);
}

void r_mat_layer(int layer, const unsigned char *a, const unsigned char *n, const unsigned char *m) {
    if (layer < 0 || layer >= R.mat_layers) return;
    const unsigned char *src[3] = {a, n, m};
    GLuint tex[3] = {R.t_mat_a, R.t_mat_n, R.t_mat_m};
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (int i = 0; i < 3; i++) {
        if (!src[i]) continue;
        glBindTexture(GL_TEXTURE_2D_ARRAY, tex[i]);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, layer, R.mat_size, R.mat_size, 1, GL_RGBA, GL_UNSIGNED_BYTE, src[i]);
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

void r_mat_special(int hair, int skin, int cotton, int denim, int leather) {
    R.hair_layer = hair;
    R.leaf_layer = -1;
    R.cloth_layers[0] = skin; R.cloth_layers[1] = cotton; R.cloth_layers[2] = denim; R.cloth_layers[3] = leather;
}

void r_mat_leaves(int layer) { R.leaf_layer = layer; }

void r_mat_finish(const float *tiles, int n, int glass_layer) {
    GLuint tex[3] = {R.t_mat_a, R.t_mat_n, R.t_mat_m};
    for (int i = 0; i < 3; i++) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, tex[i]);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    }
    for (int i = 0; i < n && i < 64; i++) R.mat_tile[i] = tiles[i];
    R.glass_layer = glass_layer;
    log_msg("materialen: %d lagen van %dx%d, anisotroop %dx", R.mat_layers, R.mat_size, R.mat_size, R.aniso);
}

void r_set_detail(const unsigned char *rgba, int size) {
    if (!R.t_detail) glGenTextures(1, &R.t_detail);
    glBindTexture(GL_TEXTURE_2D, R.t_detail);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    R.vram_static += (double)size * size * 4 * 1.34;
}

void r_set_lights(const RPointLight *l, int n) {
    if (n > MAX_LIGHTS) n = MAX_LIGHTS;
    R.nlights = n;
    if (n > 0) {
        glBindBuffer(GL_ARRAY_BUFFER, R.light_ibuf);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(RPointLight) * (size_t)n, l);
    }
}

#define MAX_PART 1024
void r_set_particles(const RParticle *p, int n) {
    if (!R.part_vao) {
        glGenVertexArrays(1, &R.part_vao);
        glBindVertexArray(R.part_vao);
        glGenBuffers(1, &R.part_vbo);
        glBindBuffer(GL_ARRAY_BUFFER, R.part_vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(RParticle) * MAX_PART, NULL, GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(RParticle), (void *)0);
        glVertexAttribDivisor(0, 1);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(RParticle), (void *)28);
        glVertexAttribDivisor(1, 1);
        glBindVertexArray(0);
    }
    if (n > MAX_PART) n = MAX_PART;
    R.npart = n;
    if (n > 0) {
        glBindBuffer(GL_ARRAY_BUFFER, R.part_vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(RParticle) * MAX_PART, NULL, GL_STREAM_DRAW);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(RParticle) * (size_t)n, p);
    }
}

void r_set_lut(const unsigned char *rgb, int size) {
    if (R.t_lut) { R.vram_static -= (double)R.lut_size * R.lut_size * R.lut_size * 4; glDeleteTextures(1, &R.t_lut); }
    glGenTextures(1, &R.t_lut);
    glBindTexture(GL_TEXTURE_3D, R.t_lut);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGB8, size, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    R.lut_size = size;
    R.vram_static += (double)size * size * size * 4;
}

void r_instant_adapt(int on) { R.instant = on; }
void r_set_dof(float focus, float range) { R.dof_focus = focus; R.dof_range = range > 0.1f ? range : 0.1f; }
void r_set_clock(float t) { R.clock_ext = t; R.has_clock = 1; }
void r_debug_readback(int on) { R.readback = on; }

/* ------------------------------------------------------------------ cascades */
static void compute_cascades(const RCamera *cam, V3 sun) {
    int n = R.set.shadow_cascades;
    float zn = cam->znear, zf = R.set.shadow_dist;
    float aspect = (float)R.w / (float)R.h;
    float th = tanf(cam->fovy * 0.5f);
    M4 inv_view = m4_inverse(cam->view);
    float prev = zn;
    for (int c = 0; c < n; c++) {
        float t = (float)(c + 1) / n;
        float lg = zn * powf(zf / zn, t), li = zn + (zf - zn) * t;
        float split = 0.78f * lg + 0.22f * li;
        /* 8 hoekpunten van dit stuk van het kijkvolume */
        V3 pts[8];
        float ds[2] = {prev, split};
        for (int k = 0; k < 2; k++) {
            float hh = ds[k] * th, hw = hh * aspect;
            for (int j = 0; j < 4; j++) {
                V3 vp = v3((j & 1) ? hw : -hw, (j & 2) ? hh : -hh, -ds[k]);
                pts[k * 4 + j] = m4_mulp(inv_view, vp);
            }
        }
        V3 ctr = v3(0, 0, 0);
        for (int j = 0; j < 8; j++) ctr = v3add(ctr, pts[j]);
        ctr = v3scale(ctr, 1.0f / 8.0f);
        float rad = 0;
        for (int j = 0; j < 8; j++) { float d = v3len(v3sub(pts[j], ctr)); if (d > rad) rad = d; }
        rad = ceilf(rad * 16.0f) / 16.0f;   /* vaste grootte = geen "zwemmende" randen */
        float back = 200.0f;                /* hoge gebouwen achter het volume werpen ook schaduw */
        V3 up = fabsf(sun.y) > 0.99f ? v3(1, 0, 0) : v3(0, 1, 0);
        M4 lv = m4_lookat(v3add(ctr, v3scale(sun, rad + back)), ctr, up);
        M4 lp = m4_ortho(-rad, rad, -rad, rad, 0.0f, 2.0f * rad + back);
        /* aan het texelraster vastzetten */
        M4 vp0 = m4_mul(lp, lv);
        V4 o = m4_mulv4(vp0, v4(0, 0, 0, 1));
        float half = R.shadow_res * 0.5f;
        float sx = o.x * half, sy = o.y * half;
        lp.m[12] += (roundf(sx) - sx) / half;
        lp.m[13] += (roundf(sy) - sy) / half;
        R.nc_vp[c] = m4_mul(lp, lv);
        R.nc_split[c] = split;
        R.nc_width[c] = 2.0f * rad;
        R.nc_depth[c] = 2.0f * rad + back;
        prev = split;
    }
}

/* ------------------------------------------------------------------ tekenen */
static void draw_batches_k(int mask, int skinned) {
    for (int i = 0; i < R.nbatch; i++) {
        GBatch *b = &R.batch[i];
        if (!(b->mask & mask) || b->n <= 0 || R.mesh[b->mesh].skinned != skinned) continue;
        glBindVertexArray(b->vao);
        glDrawElementsInstanced(GL_TRIANGLES, R.mesh[b->mesh].count, GL_UNSIGNED_INT, (void *)0, b->n);
        R.stats.draw_calls++;
        R.stats.triangles += R.mesh[b->mesh].count / 3 * b->n;
    }
}

static void draw_batches(int mask) { draw_batches_k(mask, 0); }

/* geskinde batches met hun eigen programma (bot-matrices uit de texture op unit 5) */
static void draw_skinned(int mask, GLuint prog, const M4 *vp) {
    if (!R.t_bones || R.bone_rows <= 0) return;
    glUseProgram(prog);
    um4(prog, "uViewProj", vp);
    bind_tex(5, GL_TEXTURE_2D, R.t_bones);
    u1i(prog, "uBones", 5);
    draw_batches_k(mask, 1);
}

static void fullscreen(void) {
    glBindVertexArray(R.empty_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    R.stats.draw_calls++;
    R.stats.triangles += 1;
}

static void set_sky_uniforms(GLuint p, const RLighting *L) {
    u3v(p, "uSkyZenith", L->sky_zenith);
    u3v(p, "uSkyHorizon", L->sky_horizon);
    u3v(p, "uGround", L->ground);
    u3v(p, "uSunDir", L->sun_dir);
    u3v(p, "uSunColor", L->sun_color);
    u1f(p, "uSunSize", L->sun_size);
    u3v(p, "uMoonDir", L->moon_dir);
    u1f(p, "uCloud", L->cloud);
    u1f(p, "uSkyTime", R.time);
    u1f(p, "uNightSky", L->night_sky);
}

void r_render(const RCamera *cam, const RLighting *L, float dt) {
    R.stats.draw_calls = 0;
    R.stats.triangles = 0;
    R.stats.lights = R.nlights;
    M4 proj = cam->proj;
    M4 vp_nojit = m4_mul(cam->proj, cam->view);
    if (R.set.aa == AA_TAA) {
        /* Halton(2,3): elk frame een andere subpixel-positie */
        static const float hx[8] = {0.5f, 0.25f, 0.75f, 0.125f, 0.625f, 0.375f, 0.875f, 0.0625f};
        static const float hy[8] = {0.333f, 0.667f, 0.111f, 0.444f, 0.778f, 0.222f, 0.556f, 0.889f};
        int k = R.frame & 7;
        proj.m[8] += (hx[k] - 0.5f) * 2.0f / R.w;
        proj.m[9] += (hy[k] - 0.5f) * 2.0f / R.h;
    }
    RCamera jc = *cam;
    jc.proj = proj;
    cam = &jc;
    M4 vp = m4_mul(cam->proj, cam->view);
    M4 inv_vp = m4_inverse(vp);
    M4 inv_proj = m4_inverse(cam->proj);

    /* 1. schaduwkaarten */
    compute_cascades(cam, L->sun_dir);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_CLAMP);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.0f);
    glViewport(0, 0, R.shadow_res, R.shadow_res);
    glUseProgram(R.p_shadow);
    /* bladkaarten: alpha-test ook in de schaduw */
    u1i(R.p_shadow, "uLeafLayer", R.t_mat_a ? R.leaf_layer : -1);
    u1i(R.p_shadow, "uMatA", 0);
    u1f(R.p_shadow, "uTime", R.time);
    glUniform1fv(U(R.p_shadow, "uTile"), 64, R.mat_tile);
    bind_tex(0, GL_TEXTURE_2D_ARRAY, R.t_mat_a ? R.t_mat_a : R.t_dummy_arr);
    if (L->sun_dir.y > 0.02f) {
        for (int c = 0; c < R.set.shadow_cascades; c++) {
            /* de twee verste cascades om en om verversen (scheelt veel tijd, zie je niet) */
            int update = c < 2 || R.instant || R.frame < 4 || ((R.frame + c) & 1) == 0;
            if (!update) continue;
            R.cascade_vp[c] = R.nc_vp[c];
            R.cascade_split[c] = R.nc_split[c];
            R.cascade_width[c] = R.nc_width[c];
            R.cascade_depth[c] = R.nc_depth[c];
            glBindFramebuffer(GL_FRAMEBUFFER, R.fb_shadow[c]);
            glClear(GL_DEPTH_BUFFER_BIT);
            glUseProgram(R.p_shadow);
            um4(R.p_shadow, "uViewProj", &R.cascade_vp[c]);
            draw_batches(R_PASS_SHADOW);
            draw_skinned(R_PASS_SHADOW, R.p_shadow_skin, &R.cascade_vp[c]);
        }
    } else {
        for (int c = 0; c < R.set.shadow_cascades; c++) {
            glBindFramebuffer(GL_FRAMEBUFFER, R.fb_shadow[c]);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisable(GL_DEPTH_CLAMP);

    /* 2. G-buffer */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_g);
    glViewport(0, 0, R.w, R.h);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glUseProgram(R.p_gbuf);
    um4(R.p_gbuf, "uViewProj", &vp);
    R.time += dt;
    if (R.has_clock) R.time = R.clock_ext;
    u1f(R.p_gbuf, "uNight", L->night);
    u1f(R.p_gbuf, "uTime", R.time);
    u1f(R.p_gbuf, "uWet", L->wet);
    u3v(R.p_gbuf, "uCamPos", cam->pos);
    u1i(R.p_gbuf, "uMatA", 0);
    u1i(R.p_gbuf, "uMatN", 1);
    u1i(R.p_gbuf, "uMatM", 2);
    u1i(R.p_gbuf, "uDetail", 3);
    u1i(R.p_gbuf, "uGlassLayer", R.glass_layer);
    u1i(R.p_gbuf, "uHasMats", R.t_mat_a != 0);
    u1i(R.p_gbuf, "uHairLayer", R.hair_layer);
    u1i(R.p_gbuf, "uLeafLayer", R.leaf_layer);
    glUniform4iv(U(R.p_gbuf, "uClothLayers"), 1, R.cloth_layers);
    glUniform1fv(U(R.p_gbuf, "uTile"), 64, R.mat_tile);
    if (R.t_mat_a) {
        bind_tex(0, GL_TEXTURE_2D_ARRAY, R.t_mat_a);
        bind_tex(1, GL_TEXTURE_2D_ARRAY, R.t_mat_n);
        bind_tex(2, GL_TEXTURE_2D_ARRAY, R.t_mat_m);
    } else {
        bind_tex(0, GL_TEXTURE_2D_ARRAY, R.t_dummy_arr);
        bind_tex(1, GL_TEXTURE_2D_ARRAY, R.t_dummy_arr);
        bind_tex(2, GL_TEXTURE_2D_ARRAY, R.t_dummy_arr);
    }
    bind_tex(3, GL_TEXTURE_2D, R.t_detail);
    draw_batches(R_PASS_GBUF);
    if (R.t_bones && R.bone_rows > 0) {
        /* zelfde fragment-shader: dezelfde uniforms zetten voor het skin-programma */
        GLuint ps = R.p_gbuf_skin;
        glUseProgram(ps);
        u1f(ps, "uNight", L->night);
        u3v(ps, "uCamPos", cam->pos);
        u1i(ps, "uMatA", 0); u1i(ps, "uMatN", 1); u1i(ps, "uMatM", 2); u1i(ps, "uDetail", 3);
        u1i(ps, "uGlassLayer", R.glass_layer);
        u1i(ps, "uHasMats", R.t_mat_a != 0);
        u1i(ps, "uHairLayer", R.hair_layer);
        u1f(ps, "uTime", R.time);
        u1f(ps, "uWet", 0.0f);
        glUniform4iv(U(ps, "uClothLayers"), 1, R.cloth_layers);
        glUniform1fv(U(ps, "uTile"), 64, R.mat_tile);
        draw_skinned(R_PASS_GBUF, ps, &vp);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);

    /* 3. SSAO */
    if (R.set.ssao) {
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_ao[0]);
        glViewport(0, 0, R.aw, R.ah);
        glUseProgram(R.p_ssao);
        bind_tex(0, GL_TEXTURE_2D, R.t_depth);
        bind_tex(1, GL_TEXTURE_2D, R.t_normal);
        u1i(R.p_ssao, "uDepth", 0);
        u1i(R.p_ssao, "uNormal", 1);
        um4(R.p_ssao, "uInvProj", &inv_proj);
        um4(R.p_ssao, "uProj", &cam->proj);
        um4(R.p_ssao, "uView", &cam->view);
        u1i(R.p_ssao, "uSamples", R.set.ssao_samples);
        u1f(R.p_ssao, "uRadius", 0.7f);
        u2f(R.p_ssao, "uHalfSize", (float)R.aw, (float)R.ah);
        fullscreen();
        glUseProgram(R.p_blur);
        u1i(R.p_blur, "uAo", 0);
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_ao[1]);
        bind_tex(0, GL_TEXTURE_2D, R.t_ao[0]);
        u2f(R.p_blur, "uDir", 1.0f / R.aw, 0);
        fullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_ao[0]);
        bind_tex(0, GL_TEXTURE_2D, R.t_ao[1]);
        u2f(R.p_blur, "uDir", 0, 1.0f / R.ah);
        fullscreen();
    }

    /* 4. zon + omgeving + lucht + mist */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_hdr);
    glViewport(0, 0, R.w, R.h);
    GLuint p = R.p_sun;
    glUseProgram(p);
    bind_tex(0, GL_TEXTURE_2D, R.t_albedo);
    bind_tex(1, GL_TEXTURE_2D, R.t_normal);
    bind_tex(2, GL_TEXTURE_2D, R.t_mat);
    bind_tex(3, GL_TEXTURE_2D, R.t_emis);
    bind_tex(4, GL_TEXTURE_2D, R.t_depth);
    bind_tex(5, GL_TEXTURE_2D, R.t_ao[0]);
    bind_tex(6, GL_TEXTURE_2D_ARRAY, R.t_shadow);
    glBindSampler(6, R.samp_cmp);
    bind_tex(7, GL_TEXTURE_2D_ARRAY, R.t_shadow);
    glBindSampler(7, R.samp_raw);
    u1i(p, "uAlbedo", 0); u1i(p, "uNormal", 1); u1i(p, "uMat", 2); u1i(p, "uEmis", 3);
    u1i(p, "uDepth", 4); u1i(p, "uAo", 5); u1i(p, "uShadow", 6); u1i(p, "uShadowRaw", 7);
    um4(p, "uInvViewProj", &inv_vp);
    um4(p, "uView", &cam->view);
    u3v(p, "uCamPos", cam->pos);
    u1i(p, "uUseAo", R.set.ssao);
    u1i(p, "uCascades", R.set.shadow_cascades);
    glUniformMatrix4fv(U(p, "uCascadeVP"), R.set.shadow_cascades, GL_FALSE, R.cascade_vp[0].m);
    glUniform4fv(U(p, "uCascadeSplit"), 1, R.cascade_split);
    glUniform4fv(U(p, "uCascadeWidth"), 1, R.cascade_width);
    glUniform4fv(U(p, "uCascadeDepth"), 1, R.cascade_depth);
    u1f(p, "uShadowDist", R.set.shadow_dist);
    u1f(p, "uShadowTexel", 1.0f / R.shadow_res);
    u1i(p, "uShadowSoft", R.set.shadow_soft);
    u3v(p, "uFogColor", L->fog_color);
    u1f(p, "uFogDensity", L->fog_density);
    u1f(p, "uFogFalloff", L->fog_falloff);
    set_sky_uniforms(p, L);
    fullscreen();
    glBindSampler(6, 0);
    glBindSampler(7, 0);

    /* 5. puntlichten (additief) */
    glBindFramebuffer(GL_READ_FRAMEBUFFER, R.fb_g);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, R.fb_hdr);
    glBlitFramebuffer(0, 0, R.w, R.h, 0, 0, R.w, R.h, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_hdr);
    if (R.nlights > 0) {
        /* achterkant van de bol, alleen waar de scène ervoor ligt */
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_GEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);   /* achterkant van de bol: werkt ook als de camera erin staat */
        p = R.p_point;
        glUseProgram(p);
        bind_tex(0, GL_TEXTURE_2D, R.t_albedo);
        bind_tex(1, GL_TEXTURE_2D, R.t_normal);
        bind_tex(2, GL_TEXTURE_2D, R.t_mat);
        bind_tex(3, GL_TEXTURE_2D, R.t_depth);
        u1i(p, "uAlbedo", 0); u1i(p, "uNormal", 1); u1i(p, "uMat", 2); u1i(p, "uDepth", 3);
        um4(p, "uViewProj", &vp);
        um4(p, "uInvViewProj", &inv_vp);
        u3v(p, "uCamPos", cam->pos);
        u2f(p, "uInvSize", 1.0f / R.w, 1.0f / R.h);
        u1f(p, "uFogDensity", L->fog_density * 0.6f);
        glBindVertexArray(R.light_vao);
        glDrawElementsInstanced(GL_TRIANGLES, R.mesh[R.light_mesh].count, GL_UNSIGNED_INT, (void *)0, R.nlights);
        R.stats.draw_calls++;
        R.stats.triangles += R.mesh[R.light_mesh].count / 3 * R.nlights;
        glDisable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
    }

    /* 5b. screen-space reflections (halve resolutie) + samenvoegen */
    if (R.set.ssr) {
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_ssr);
        glViewport(0, 0, R.aw, R.ah);
        p = R.p_ssr;
        glUseProgram(p);
        bind_tex(0, GL_TEXTURE_2D, R.t_depth);
        bind_tex(1, GL_TEXTURE_2D, R.t_normal);
        bind_tex(2, GL_TEXTURE_2D, R.t_mat);
        bind_tex(3, GL_TEXTURE_2D, R.t_hdr);
        u1i(p, "uDepth", 0); u1i(p, "uNormal", 1); u1i(p, "uMat", 2); u1i(p, "uHdr", 3);
        um4(p, "uProj", &cam->proj);
        um4(p, "uInvProj", &inv_proj);
        um4(p, "uView", &cam->view);
        u1i(p, "uSteps", R.set.ssr_steps);
        u1f(p, "uMaxRough", 0.45f);
        fullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_hdr);
        glViewport(0, 0, R.w, R.h);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        p = R.p_ssr_comp;
        glUseProgram(p);
        bind_tex(0, GL_TEXTURE_2D, R.t_ssr);
        bind_tex(1, GL_TEXTURE_2D, R.t_albedo);
        bind_tex(2, GL_TEXTURE_2D, R.t_normal);
        bind_tex(3, GL_TEXTURE_2D, R.t_mat);
        bind_tex(4, GL_TEXTURE_2D, R.t_depth);
        u1i(p, "uSsr", 0); u1i(p, "uAlbedo", 1); u1i(p, "uNormal", 2); u1i(p, "uMat", 3); u1i(p, "uDepth", 4);
        um4(p, "uInvViewProj", &inv_vp);
        u3v(p, "uCamPos", cam->pos);
        u1f(p, "uFogDensity", L->fog_density);
        set_sky_uniforms(p, L);
        fullscreen();
        glDisable(GL_BLEND);
    }

    /* 5d. doorzichtig glas (autoruiten) */
    {
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_hdr);
        glViewport(0, 0, R.w, R.h);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(R.p_glass);
        um4(R.p_glass, "uViewProj", &vp);
        u3v(R.p_glass, "uCamPos", cam->pos);
        u1f(R.p_glass, "uFogDensity", L->fog_density);
        set_sky_uniforms(R.p_glass, L);
        for (int i = 0; i < R.nbatch; i++) {
            GBatch *b = &R.batch[i];
            if (!(b->mask & R_PASS_FORWARD) || b->n <= 0) continue;
            glBindVertexArray(b->vao);
            glDrawElementsInstanced(GL_TRIANGLES, R.mesh[b->mesh].count, GL_UNSIGNED_INT, (void *)0, b->n);
            R.stats.draw_calls++;
        }
        /* deeltjes: zachte billboards, rook gemengd, vuur optellend */
        if (R.npart > 0) {
            glUseProgram(R.p_part);
            um4(R.p_part, "uViewProj", &vp);
            um4(R.p_part, "uView", &cam->view);
            bind_tex(0, GL_TEXTURE_2D, R.t_depth);
            u1i(R.p_part, "uDepth", 0);
            u2f(R.p_part, "uInvSize", 1.0f / R.w, 1.0f / R.h);
            um4(R.p_part, "uInvProj", &inv_proj);
            u3v(R.p_part, "uAmbient", v3add(v3scale(L->sky_horizon, 0.5f), v3scale(L->sun_color, 0.15f * fmaxf(L->sun_dir.y, 0.0f))));
            glBindVertexArray(R.part_vao);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);   /* voorvermenigvuldigd: rook dekt, vuur telt op */
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, R.npart);
            R.stats.draw_calls++;
        }
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
    }

    /* 5c. TAA: mengen met de vorige frames */
    GLuint final_hdr = R.t_hdr;
    if (R.set.aa == AA_TAA) {
        int cur = 1 - R.taa_idx;
        glBindFramebuffer(GL_FRAMEBUFFER, R.fb_taa[cur]);
        glViewport(0, 0, R.w, R.h);
        p = R.p_taa;
        glUseProgram(p);
        bind_tex(0, GL_TEXTURE_2D, R.t_hdr);
        bind_tex(1, GL_TEXTURE_2D, R.t_taa[R.taa_idx]);
        bind_tex(2, GL_TEXTURE_2D, R.t_depth);
        bind_tex(3, GL_TEXTURE_2D, R.t_mat);
        u1i(p, "uCur", 0); u1i(p, "uHist", 1); u1i(p, "uDepth", 2); u1i(p, "uMat", 3);
        um4(p, "uInvViewProj", &inv_vp);
        um4(p, "uPrevViewProj", &R.prev_vp);
        u2f(p, "uTexel", 1.0f / R.w, 1.0f / R.h);
        u1f(p, "uReset", (R.taa_reset || R.instant) ? 1.0f : 0.0f);
        fullscreen();
        R.taa_idx = cur;
        R.taa_reset = 0;
        final_hdr = R.t_taa[cur];
    }
    R.prev_vp = vp_nojit;

    /* 6. luminantie + eye adaptation */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_lum);
    glViewport(0, 0, LUM_SIZE, LUM_SIZE);
    glUseProgram(R.p_lum);
    bind_tex(0, GL_TEXTURE_2D, final_hdr);
    u1i(R.p_lum, "uHdr", 0);
    u2f(R.p_lum, "uTexel", 0.5f / LUM_SIZE, 0.5f / LUM_SIZE);
    fullscreen();
    bind_tex(0, GL_TEXTURE_2D, R.t_lum);
    glGenerateMipmap(GL_TEXTURE_2D);
    int nxt = 1 - R.adapt_idx;
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb_adapt[nxt]);
    glViewport(0, 0, 1, 1);
    glUseProgram(R.p_adapt);
    bind_tex(0, GL_TEXTURE_2D, R.t_lum);
    bind_tex(1, GL_TEXTURE_2D, R.t_adapt[R.adapt_idx]);
    u1i(R.p_adapt, "uLum", 0);
    u1i(R.p_adapt, "uPrev", 1);
    u1f(R.p_adapt, "uMaxLevel", 7.0f);
    u1f(R.p_adapt, "uDt", clampf(dt, 0.0f, 0.25f));
    u1f(R.p_adapt, "uInstant", (R.instant || R.first_frame) ? 1.0f : 0.0f);
    fullscreen();
    R.adapt_idx = nxt;
    R.first_frame = 0;

    /* 6b. bloom-keten: verkleinen, daarna optellend vergroten */
    if (R.nbl > 0) {
        glUseProgram(R.p_bdown);
        u1i(R.p_bdown, "uSrc", 0);
        GLuint src = final_hdr;
        int sw = R.w, sh = R.h;
        for (int i = 0; i < R.nbl; i++) {
            glBindFramebuffer(GL_FRAMEBUFFER, R.fb_bl[i]);
            glViewport(0, 0, R.bl_w[i], R.bl_h[i]);
            bind_tex(0, GL_TEXTURE_2D, src);
            u2f(R.p_bdown, "uTexel", 1.0f / sw, 1.0f / sh);
            u1i(R.p_bdown, "uFirst", i == 0);
            fullscreen();
            src = R.t_bl[i];
            sw = R.bl_w[i];
            sh = R.bl_h[i];
        }
        glUseProgram(R.p_bup);
        u1i(R.p_bup, "uSrc", 0);
        u1f(R.p_bup, "uRadius", 1.0f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (int i = R.nbl - 1; i > 0; i--) {
            glBindFramebuffer(GL_FRAMEBUFFER, R.fb_bl[i - 1]);
            glViewport(0, 0, R.bl_w[i - 1], R.bl_h[i - 1]);
            bind_tex(0, GL_TEXTURE_2D, R.t_bl[i]);
            u2f(R.p_bup, "uTexel", 1.0f / R.bl_w[i], 1.0f / R.bl_h[i]);
            fullscreen();
        }
        glDisable(GL_BLEND);
    }

    /* 7. tonemapping + kleurgrading -> scherm (of eerst naar LDR voor FXAA) */
    int fxaa = R.set.aa == AA_FXAA;
    glBindFramebuffer(GL_FRAMEBUFFER, fxaa ? R.fb_ldr : 0);
    glViewport(0, 0, R.win_w, R.win_h);
    glUseProgram(R.p_tonemap);
    u1f(R.p_tonemap, "uSharpen", R.set.aa == AA_TAA ? 0.35f : 0.0f);
    u2f(R.p_tonemap, "uTexel", 1.0f / R.w, 1.0f / R.h);
    bind_tex(0, GL_TEXTURE_2D, final_hdr);
    bind_tex(1, GL_TEXTURE_2D, R.t_adapt[R.adapt_idx]);
    bind_tex(2, GL_TEXTURE_3D, R.t_lut);
    u1i(R.p_tonemap, "uHdr", 0);
    u1i(R.p_tonemap, "uAdapted", 1);
    u1i(R.p_tonemap, "uLut", 2);
    u1f(R.p_tonemap, "uLutSize", (float)R.lut_size);
    bind_tex(3, GL_TEXTURE_2D, R.nbl > 0 ? R.t_bl[0] : final_hdr);
    bind_tex(4, GL_TEXTURE_2D, R.nbl > 1 ? R.t_bl[1] : final_hdr);
    bind_tex(5, GL_TEXTURE_2D, R.t_depth);
    u1i(R.p_tonemap, "uBloom", 3);
    u1i(R.p_tonemap, "uBlur1", 4);
    u1i(R.p_tonemap, "uDepth", 5);
    bind_tex(6, GL_TEXTURE_2D, R.t_mat);
    u1i(R.p_tonemap, "uMat", 6);
    /* bloom: ~3% van het licht verstrooid (meer in mist/regen); in het donker valt het vanzelf meer op */
    u1f(R.p_tonemap, "uBloomAmt", R.set.bloom ? (R.nbl > 0 ? (0.035f + 0.05f * L->rain + 0.4f * L->fog_density) : 0.0f) : 0.0f);
    u1f(R.p_tonemap, "uBloomNorm", R.nbl > 0 ? 1.0f / R.nbl : 1.0f);
    u1f(R.p_tonemap, "uFlare", R.set.flare ? 1.0f : 0.0f);
    u1f(R.p_tonemap, "uMblur", R.set.mblur ? 0.6f : 0.0f);
    um4(R.p_tonemap, "uInvViewProj", &inv_vp);
    um4(R.p_tonemap, "uPrevViewProj", &R.prev_vp_mb);
    um4(R.p_tonemap, "uInvProj", &inv_proj);
    u1f(R.p_tonemap, "uDofFocus", R.set.dof ? R.dof_focus : 0.0f);
    u1f(R.p_tonemap, "uDofRange", R.dof_range);
    u1f(R.p_tonemap, "uGrain", R.set.grain ? 1.0f : 0.0f);
    u1f(R.p_tonemap, "uCA", R.set.ca ? 1.0f : 0.0f);
    u1f(R.p_tonemap, "uRain", L->rain);
    u1f(R.p_tonemap, "uTimeT", R.time);
    fullscreen();
    R.prev_vp_mb = vp_nojit;
    if (fxaa) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glUseProgram(R.p_fxaa);
        bind_tex(0, GL_TEXTURE_2D, R.t_ldr);
        u1i(R.p_fxaa, "uTex", 0);
        u2f(R.p_fxaa, "uTexel", 1.0f / R.ldr_w, 1.0f / R.ldr_h);
        fullscreen();
    }
    glActiveTexture(GL_TEXTURE0);

    /* statistieken (belichting uitlezen kost een sync: alleen af en toe) */
    R.frame++;
    if (R.frame % 30 == 1) {
        if (R.readback) {
            float lum = 0;
            glBindFramebuffer(GL_FRAMEBUFFER, R.fb_adapt[R.adapt_idx]);
            glReadPixels(0, 0, 1, 1, GL_RED, GL_FLOAT, &lum);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            R.stats.avg_lum = expf(lum);
        }
        GLint mem[4] = {-1, 0, 0, 0};
        glGetError();
        glGetIntegerv(GL_TEXTURE_FREE_MEMORY_ATI, mem);
        if (glGetError() != GL_NO_ERROR || mem[0] <= 0) {
            mem[0] = -1;
            glGetIntegerv(GL_GPU_MEM_INFO_CURRENT_AVAILABLE_NVX, mem);
            if (glGetError() != GL_NO_ERROR) mem[0] = -1;
        }
        R.stats.vram_free_mb = mem[0] > 0 ? mem[0] / 1024 : -1;
    }
    R.stats.vram_mb = (R.vram_static + R.vram_screen) / 1048576.0;
}

/* ------------------------------------------------------------------ laadscherm */
void r_draw_splash(const unsigned char *rgba, int w, int h, float progress) {
    if (rgba && rgba != R.splash_src) {
        if (!R.t_splash) glGenTextures(1, &R.t_splash);
        glBindTexture(GL_TEXTURE_2D, R.t_splash);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        R.splash_src = rgba;
        R.splash_w = w;
        R.splash_h = h;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, R.win_w, R.win_h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glUseProgram(R.p_blit);
    float rect[4] = {2, 2, 2, 2};   /* buiten beeld = geen plaatje */
    if (R.t_splash) {
        float sa = (float)R.win_w / R.win_h, ia = (float)R.splash_w / R.splash_h;
        float sw = 1, sh = 1;
        if (ia > sa) sh = sa / ia; else sw = ia / sa;
        rect[0] = 0.5f - sw * 0.5f; rect[1] = 0.5f - sh * 0.5f;
        rect[2] = 0.5f + sw * 0.5f; rect[3] = 0.5f + sh * 0.5f;
        bind_tex(0, GL_TEXTURE_2D, R.t_splash);
    }
    u1i(R.p_blit, "uTex", 0);
    glUniform4fv(U(R.p_blit, "uRect"), 1, rect);
    glUniform3f(U(R.p_blit, "uBg"), 0.02f, 0.02f, 0.025f);
    u1f(R.p_blit, "uProgress", progress);
    fullscreen();
}

/* ------------------------------------------------------------------ overlay */
static void ov_quad(float x0, float y0, float x1, float y1, const unsigned char c[4]) {
    if (R.ov_n + 6 > OV_MAX_VERTS) return;
    float xs[6] = {x0, x1, x1, x0, x1, x0}, ys[6] = {y0, y0, y1, y0, y1, y1};
    for (int i = 0; i < 6; i++) {
        OvVtx *v = &R.ov[R.ov_n++];
        v->x = xs[i]; v->y = ys[i];
        memcpy(v->c, c, 4);
    }
}

void r_rect(float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    unsigned char c[4] = {r, g, b, a};
    ov_quad(x, y, x + w, y + h, c);
}

void r_text_panel(float x, float y, float w, float h) {
    unsigned char c[4] = {0, 0, 0, 170};
    ov_quad(x, y, x + w, y + h, c);
}

void r_text(float x, float y, float scale, const char *text, unsigned char r, unsigned char g, unsigned char b) {
    static float buf[16 * 4 * 2000];
    unsigned char col[4] = {r, g, b, 255};
    int quads = stb_easy_font_print(0, 0, (char *)text, col, buf, sizeof buf);
    for (int q = 0; q < quads; q++) {
        float *v = buf + q * 16;   /* 4 hoekpunten: x, y, z, kleur (als float-geheugen) */
        float x0 = x + v[0] * scale, y0 = y + v[1] * scale;
        float x1 = x + v[8] * scale, y1 = y + v[9] * scale;
        unsigned char sh[4] = {0, 0, 0, 200};
        ov_quad(x0 + scale, y0 + scale, x1 + scale, y1 + scale, sh);
        ov_quad(x0, y0, x1, y1, col);
    }
}

void r_overlay_flush(void) {
    if (R.ov_n == 0) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, R.win_w, R.win_h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(R.p_overlay);
    u2f(R.p_overlay, "uScreen", (float)R.win_w, (float)R.win_h);
    glBindVertexArray(R.ov_vao);
    glBindBuffer(GL_ARRAY_BUFFER, R.ov_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(OvVtx) * (size_t)R.ov_n, R.ov);
    glDrawArrays(GL_TRIANGLES, 0, R.ov_n);
    glDisable(GL_BLEND);
    R.ov_n = 0;
}

const RStats *r_stats(void) { return &R.stats; }
const char *r_gl_info(void) { return R.info; }

unsigned char *r_read_screen(int *w, int *h) {
    int W = R.win_w, H = R.win_h;
    unsigned char *px = (unsigned char *)malloc((size_t)W * H * 3);
    unsigned char *row = (unsigned char *)malloc((size_t)W * 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, W, H, GL_RGB, GL_UNSIGNED_BYTE, px);
    for (int y = 0; y < H / 2; y++) {   /* OpenGL begint onderaan: omdraaien */
        memcpy(row, px + (size_t)y * W * 3, (size_t)W * 3);
        memcpy(px + (size_t)y * W * 3, px + (size_t)(H - 1 - y) * W * 3, (size_t)W * 3);
        memcpy(px + (size_t)(H - 1 - y) * W * 3, row, (size_t)W * 3);
    }
    free(row);
    *w = W;
    *h = H;
    return px;
}
