#include "nldata.h"
#include "json.h"
#include "../core/sgb_math.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAXP 4096

/* ------------------------------------------------------------------ TileData */

static void feat_free(TFeat *f, int n) {
    int i;
    for (i = 0; i < n; i++) { free(f[i].x); free(f[i].y); }
    free(f);
}

void td_free(TileData *td) {
    int i;
    feat_free(td->b, td->nb); feat_free(td->r, td->nr); feat_free(td->w, td->nw); feat_free(td->t, td->nt);
    for (i = 0; i < td->nnames; i++) free(td->names[i]);
    free(td->names);
    memset(td, 0, sizeof(*td));
}

static TFeat *feat_add(TFeat **arr, int *n, int *cap, int npts) {
    TFeat *f;
    if (*n >= *cap) {
        int nc = *cap ? *cap * 2 : 64;
        TFeat *na = (TFeat *)realloc(*arr, (size_t)nc * sizeof(TFeat));
        if (!na) return NULL;
        *arr = na; *cap = nc;
    }
    f = &(*arr)[(*n)++];
    memset(f, 0, sizeof(*f));
    f->n = npts;
    f->x = (float *)malloc(sizeof(float) * (size_t)(npts > 0 ? npts : 1));
    f->y = (float *)malloc(sizeof(float) * (size_t)(npts > 0 ? npts : 1));
    f->name = -1;
    return f;
}

/* --- binair: zie tools/build_region_pack.py */
typedef struct { const unsigned char *p, *end; int bad; } Rd;
static unsigned rd_u8(Rd *r) { if (r->p + 1 > r->end) { r->bad = 1; return 0; } return *r->p++; }
static unsigned rd_u16(Rd *r) { unsigned v; if (r->p + 2 > r->end) { r->bad = 1; return 0; } v = r->p[0] | (r->p[1] << 8); r->p += 2; return v; }
static int rd_i16(Rd *r) { int v = (int)rd_u16(r); return v >= 32768 ? v - 65536 : v; }

static int rd_pts(Rd *r, TFeat *f) {
    int i;
    for (i = 0; i < f->n; i++) { f->x[i] = rd_i16(r) * 0.1f; f->y[i] = rd_i16(r) * 0.1f; }
    return !r->bad;
}

int td_decode(const unsigned char *raw, long len, TileData *td) {
    Rd r;
    int i, n, cb = 0, cr = 0, cw = 0, ct = 0;
    memset(td, 0, sizeof(*td));
    r.p = raw; r.end = raw + len; r.bad = 0;
    n = (int)rd_u16(&r);
    if (n == 0xFFF5) {   /* v5.5-formaat: daken, bouwjaar */
        rd_u8(&r);       /* versie */
        td->roofs = 1;
        n = (int)rd_u16(&r);
        for (i = 0; i < n && !r.bad; i++) {
            int kind = (int)rd_u8(&r);
            float h = rd_u16(&r) * 0.1f, h0 = rd_u16(&r) * 0.1f, az = rd_u16(&r) * 0.1f, sl = (float)rd_u8(&r);
            int year = (int)rd_u16(&r), grp = (int)rd_u16(&r);
            TFeat *f = feat_add(&td->b, &td->nb, &cb, (int)rd_u16(&r));
            if (!f) break;
            f->code = kind; f->h = h; f->h0 = h0; f->az = az; f->sl = sl; f->year = year; f->grp = grp;
            rd_pts(&r, f);
        }
    } else for (i = 0; i < n && !r.bad; i++) {   /* oud formaat (meegeleverd kaartpakket): alleen hoogte */
        float h = rd_u16(&r) * 0.1f;
        TFeat *f = feat_add(&td->b, &td->nb, &cb, (int)rd_u16(&r));
        if (!f) break;
        f->h = h;
        f->grp = i;
        rd_pts(&r, f);
    }
    n = (int)rd_u16(&r);
    for (i = 0; i < n && !r.bad; i++) {
        float w = rd_u8(&r) / 5.0f;
        int kind = (int)rd_u8(&r), name = (int)rd_u16(&r);
        TFeat *f = feat_add(&td->r, &td->nr, &cr, (int)rd_u16(&r));
        if (!f) break;
        f->w = w; f->code = kind; f->name = name == 0xFFFF ? -1 : name;
        rd_pts(&r, f);
    }
    n = (int)rd_u16(&r);
    for (i = 0; i < n && !r.bad; i++) {
        TFeat *f = feat_add(&td->w, &td->nw, &cw, (int)rd_u16(&r));
        if (!f) break;
        rd_pts(&r, f);
    }
    n = (int)rd_u16(&r);
    for (i = 0; i < n && !r.bad; i++) {
        int code = (int)rd_u8(&r);
        TFeat *f = feat_add(&td->t, &td->nt, &ct, (int)rd_u16(&r));
        if (!f) break;
        f->code = code;
        rd_pts(&r, f);
    }
    n = (int)rd_u16(&r);
    if (n > 0 && !r.bad) {
        td->names = (char **)calloc((size_t)n, sizeof(char *));
        for (i = 0; i < n && !r.bad; i++) {
            int l = (int)rd_u8(&r);
            char *s = (char *)malloc((size_t)l + 1);
            if (r.p + l > r.end) { r.bad = 1; free(s); break; }
            memcpy(s, r.p, (size_t)l); s[l] = 0; r.p += l;
            td->names[td->nnames++] = s;
        }
    }
    for (i = 0; i < td->nr; i++) if (td->r[i].name >= td->nnames) td->r[i].name = -1;
    return !r.bad;
}

typedef struct { unsigned char *p; long n, cap; } Wb;
static void wb_put(Wb *w, const void *d, long n) {
    if (w->n + n > w->cap) {
        long nc = w->cap ? w->cap * 2 : 65536;
        while (nc < w->n + n) nc *= 2;
        w->p = (unsigned char *)realloc(w->p, (size_t)nc);
        w->cap = nc;
    }
    memcpy(w->p + w->n, d, (size_t)n);
    w->n += n;
}
static void wb_u8(Wb *w, unsigned v) { unsigned char b = (unsigned char)v; wb_put(w, &b, 1); }
static void wb_u16(Wb *w, unsigned v) { unsigned char b[2]; b[0] = (unsigned char)(v & 255); b[1] = (unsigned char)((v >> 8) & 255); wb_put(w, b, 2); }
static int q16(float v) { int q = (int)(v * 10.0f + (v >= 0 ? 0.5f : -0.5f)); return q < -32767 ? -32767 : (q > 32767 ? 32767 : q); }
static void wb_pts(Wb *w, const TFeat *f) {
    int i, n = f->n > 4000 ? 4000 : f->n;
    wb_u16(w, (unsigned)n);
    for (i = 0; i < n; i++) { wb_u16(w, (unsigned)(q16(f->x[i]) & 0xFFFF)); wb_u16(w, (unsigned)(q16(f->y[i]) & 0xFFFF)); }
}

long td_encode(const TileData *td, unsigned char **out) {
    Wb w = {0};
    int i;
    wb_u16(&w, 0xFFF5);
    wb_u8(&w, 1);
    wb_u16(&w, (unsigned)td->nb);
    for (i = 0; i < td->nb; i++) {
        const TFeat *f = &td->b[i];
        wb_u8(&w, (unsigned)f->code);
        wb_u16(&w, (unsigned)clampf(f->h * 10.0f + 0.5f, 0, 65535));
        wb_u16(&w, (unsigned)clampf(f->h0 * 10.0f + 0.5f, 0, 65535));
        wb_u16(&w, (unsigned)clampf(f->az * 10.0f + 0.5f, 0, 3600));
        wb_u8(&w, (unsigned)clampf(f->sl + 0.5f, 0, 90));
        wb_u16(&w, (unsigned)clampf((float)f->year, 0, 65535));
        wb_u16(&w, (unsigned)(f->grp & 0xFFFF));
        wb_pts(&w, f);
    }
    wb_u16(&w, (unsigned)td->nr);
    for (i = 0; i < td->nr; i++) {
        wb_u8(&w, (unsigned)clampf(td->r[i].w * 5.0f + 0.5f, 0, 255));
        wb_u8(&w, (unsigned)td->r[i].code);
        wb_u16(&w, td->r[i].name < 0 ? 0xFFFF : (unsigned)td->r[i].name);
        wb_pts(&w, &td->r[i]);
    }
    wb_u16(&w, (unsigned)td->nw);
    for (i = 0; i < td->nw; i++) wb_pts(&w, &td->w[i]);
    wb_u16(&w, (unsigned)td->nt);
    for (i = 0; i < td->nt; i++) { wb_u8(&w, (unsigned)td->t[i].code); wb_pts(&w, &td->t[i]); }
    wb_u16(&w, (unsigned)td->nnames);
    for (i = 0; i < td->nnames; i++) {
        int l = (int)strlen(td->names[i]);
        if (l > 255) l = 255;
        wb_u8(&w, (unsigned)l);
        wb_put(&w, td->names[i], l);
    }
    *out = w.p;
    return w.n;
}

/* ------------------------------------------------------------------ JSON -> TileData */

static float g_px[MAXP * 2], g_py[MAXP * 2];

static int ring_pts(const JV *ring, double ox, double oy, float *xs, float *ys, int max) {
    const JV *p;
    int n = 0;
    if (!ring || ring->type != J_ARR) return 0;
    for (p = ring->child; p && n < max; p = p->next) {
        const JV *a = p->child;
        if (!a || !a->next) continue;
        xs[n] = (float)(a->num - ox);
        ys[n] = (float)(a->next->num - oy);
        if (n > 0 && fabsf(xs[n] - xs[n - 1]) < 0.05f && fabsf(ys[n] - ys[n - 1]) < 0.05f) continue;
        n++;
    }
    if (n > 1 && fabsf(xs[n - 1] - xs[0]) < 0.05f && fabsf(ys[n - 1] - ys[0]) < 0.05f) n--;
    return n;
}

static int clip_sq(float *x, float *y, int n, float lo, float hi) {
    static float tx[MAXP * 2], ty[MAXP * 2];
    int e;
    for (e = 0; e < 4 && n > 0; e++) {
        int i, m = 0;
        for (i = 0; i < n; i++) {
            int j = (i + 1) % n;
            float a = e == 0 ? x[i] - lo : e == 1 ? hi - x[i] : e == 2 ? y[i] - lo : hi - y[i];
            float b = e == 0 ? x[j] - lo : e == 1 ? hi - x[j] : e == 2 ? y[j] - lo : hi - y[j];
            if (a >= 0 && m < MAXP * 2) { tx[m] = x[i]; ty[m] = y[i]; m++; }
            if ((a >= 0) != (b >= 0) && m < MAXP * 2) {
                float t = a / (a - b);
                tx[m] = x[i] + (x[j] - x[i]) * t; ty[m] = y[i] + (y[j] - y[i]) * t; m++;
            }
        }
        n = m < MAXP ? m : MAXP;
        memcpy(x, tx, sizeof(float) * (size_t)n);
        memcpy(y, ty, sizeof(float) * (size_t)n);
    }
    return n;
}

static void feat_copy(TFeat *f, const float *x, const float *y) {
    memcpy(f->x, x, sizeof(float) * (size_t)f->n);
    memcpy(f->y, y, sizeof(float) * (size_t)f->n);
}

static int landuse(const char *t) {
    if (!t) return 0;
    if (strstr(t, "grasland")) return 1;
    if (strstr(t, "bos")) return 2;
    if (strstr(t, "akker")) return 3;
    if (strstr(t, "bebouwd")) return 4;
    if (strstr(t, "zand")) return 5;
    if (strstr(t, "kwekerij") || strstr(t, "boomgaard")) return 6;
    if (strstr(t, "dodenakker")) return 7;
    if (strstr(t, "spoor")) return 8;
    if (strstr(t, "heide")) return 9;
    return 0;
}

static int name_index(TileData *td, const char *s, int *cap) {
    int i;
    if (!s || !*s) return -1;
    for (i = 0; i < td->nnames; i++) if (strcmp(td->names[i], s) == 0) return i;
    if (td->nnames >= *cap) {
        int nc = *cap ? *cap * 2 : 32;
        char **nn = (char **)realloc(td->names, sizeof(char *) * (size_t)nc);
        if (!nn) return -1;
        td->names = nn; *cap = nc;
    }
    {
        size_t l = strlen(s);
        char *c = (char *)malloc(l + 1);
        memcpy(c, s, l + 1);
        td->names[td->nnames] = c;
    }
    return td->nnames++;
}

static JV *features_of(char *buf, long len, JArena *a) {
    if (!buf || len <= 0) return NULL;
    return json_get(json_parse(buf, len, a), "features");
}

static void each_poly(const JV *geom, double ox, double oy, void (*fn)(TileData *, float *, float *, int, const JV *, void *), TileData *td, const JV *props, void *ctx) {
    const char *t = json_str(json_get(geom, "type"));
    const JV *co = json_get(geom, "coordinates"), *p;
    int n;
    if (!t || !co) return;
    if (strcmp(t, "Polygon") == 0) {
        n = ring_pts(co->child, ox, oy, g_px, g_py, MAXP);
        if (n >= 3) fn(td, g_px, g_py, n, props, ctx);
    } else if (strcmp(t, "MultiPolygon") == 0) {
        for (p = co->child; p; p = p->next) {
            n = ring_pts(p->child, ox, oy, g_px, g_py, MAXP);
            if (n >= 3) fn(td, g_px, g_py, n, props, ctx);
        }
    }
}

typedef struct { int cb, cr, cw, ct, cn; int bagPdok, idx; } JCtx;

static unsigned str_hash(const char *s) {
    unsigned h = 2166136261u;
    while (s && *s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h;
}

static void j_building(TileData *td, float *x, float *y, int n, const JV *p, void *vc) {
    JCtx *c = (JCtx *)vc;
    float cx = 0, cy = 0, h, mv;
    int i, kind = BK_FLAT, year;
    float h0 = 0, az = 0, sl = 0;
    const char *id;
    TFeat *f;
    for (i = 0; i < n; i++) { cx += x[i]; cy += y[i]; }
    cx /= n; cy /= n;
    if (cx < 0 || cy < 0 || cx >= TILE_M || cy >= TILE_M) return;   /* hoort bij de buurtegel */
    year = (int)json_num(json_get(p, "oorspronkelijkbouwjaar"), 0.0);
    if (!year) year = (int)json_num(json_get(p, "oorspronkelijkBouwjaar"), 0.0);
    if (year < 1000 || year > 2100) year = 0;
    id = json_str(json_get(p, "identificatie"));
    mv = (float)json_num(json_get(p, "b3_h_maaiveld"), 0.0);
    if (c->bagPdok) h = 7.0f + (float)((c->idx * 37) % 7);
    else if (json_get(p, "b3_azimut")) {
        /* 3D BAG LoD 2.2: een dakvlak van een pand */
        double a = json_num(json_get(p, "b3_azimut"), -1.0);
        kind = BK_FACE;
        h = (float)(json_num(json_get(p, "b3_h_max"), 9.0) - mv);
        h0 = (float)(json_num(json_get(p, "b3_h_min"), 9.0) - mv);
        sl = (float)json_num(json_get(p, "b3_hellingshoek"), 0.0);
        az = a < 0 ? 0.0f : (float)a;
        if (sl < 4.0f || a < 0) { sl = 0; h = (float)(json_num(json_get(p, "b3_h_70p"), h + mv) - mv); h0 = h; }
        h = clampf(h, 1.0f, 200.0f); h0 = clampf(h0, 0.5f, h);
    } else {
        /* 3D BAG LoD 1.2: een hoogte per pand, plus daktype en nokhoogte */
        const char *dt = json_str(json_get(p, "b3_dak_type"));
        float h70 = (float)(json_num(json_get(p, "b3_h_70p"), 9.0) - mv);
        float nok = (float)(json_num(json_get(p, "b3_h_nok"), -999.0) - mv);
        float hmin = (float)(json_num(json_get(p, "b3_h_min"), -999.0) - mv);
        h = h70;
        if (dt && strcmp(dt, "slanted") == 0 && nok > h70 && nok < h70 * 2.0f + 6.0f && h70 < 30.0f) {
            float eave = (h70 - 0.7f * nok) / 0.3f;   /* bij een schuin dak ligt 70% van de dakpunten onder h70 */
            if (hmin > 1.5f && hmin > eave) eave = hmin;
            eave = clampf(eave, 2.6f, nok - 1.2f);
            if (eave < nok - 1.0f) { kind = BK_HIP; h = nok; h0 = eave; }
        }
    }
    h = clampf(h, kind == BK_FACE ? 1.0f : 2.5f, 160.0f);
    f = feat_add(&td->b, &td->nb, &c->cb, n);
    if (!f) return;
    f->h = h; f->code = kind; f->h0 = h0; f->az = az; f->sl = sl; f->year = year;
    f->grp = id ? (int)(str_hash(id) & 0xFFFF) : (c->idx & 0xFFFF);
    feat_copy(f, x, y);
}

static void j_water(TileData *td, float *x, float *y, int n, const JV *p, void *vc) {
    JCtx *c = (JCtx *)vc;
    TFeat *f;
    (void)p;
    n = clip_sq(x, y, n, 0, TILE_M);
    if (n < 3) return;
    f = feat_add(&td->w, &td->nw, &c->cw, n);
    if (f) feat_copy(f, x, y);
}

static void j_terrain(TileData *td, float *x, float *y, int n, const JV *p, void *vc) {
    JCtx *c = (JCtx *)vc;
    TFeat *f;
    n = clip_sq(x, y, n, 0, TILE_M);
    if (n < 3) return;
    f = feat_add(&td->t, &td->nt, &c->ct, n);
    if (!f) return;
    f->code = landuse(json_str(json_get(p, "typelandgebruik")));
    feat_copy(f, x, y);
}

static void j_road_line(TileData *td, const JV *line, double ox, double oy, const JV *p, JCtx *c) {
    const char *br = json_str(json_get(p, "verhardingsbreedteklasse"));
    const char *g = json_str(json_get(p, "hoofdverkeersgebruik"));
    const char *tw = json_str(json_get(p, "typeweg"));
    float w = 4.5f;
    int kind = ROAD_CAR, n, i, start = -1, name = -2;
    if (br) {
        if (strstr(br, "< 2")) w = 1.8f;
        else if (strstr(br, "2 - 4")) w = 3.4f;
        else if (strstr(br, "4 - 7")) w = 5.8f;
        else if (strstr(br, "> 7")) w = 8.5f;
    }
    if (g && strstr(g, "fiets")) kind = ROAD_BIKE;
    else if (g && strstr(g, "voetgang")) kind = ROAD_FOOT;
    else if (tw && (strstr(tw, "hoofdweg") || strstr(tw, "autosnelweg") || strstr(tw, "regionale"))) kind = ROAD_MAIN;
    n = ring_pts(line, ox, oy, g_px, g_py, MAXP);
    /* lijnstukken waarvan het midden in deze tegel ligt, aaneengesloten */
    for (i = 0; i <= n - 1; i++) {
        int in = 0;
        if (i < n - 1) {
            float mx = (g_px[i] + g_px[i + 1]) * 0.5f, my = (g_py[i] + g_py[i + 1]) * 0.5f;
            in = mx >= 0 && my >= 0 && mx < TILE_M && my < TILE_M;
        }
        if (in && start < 0) start = i;
        if ((!in || i == n - 1) && start >= 0) {
            int end = in ? i + 1 : i;   /* laatste punt inclusief */
            int cnt = end - start + 1;
            if (cnt >= 2) {
                TFeat *f = feat_add(&td->r, &td->nr, &c->cr, cnt);
                if (f) {
                    if (name == -2) name = name_index(td, json_str(json_get(p, "naam")), &c->cn);
                    f->w = w; f->code = kind; f->name = name;
                    feat_copy(f, g_px + start, g_py + start);
                }
            }
            start = -1;
        }
    }
}

int td_from_json(double tminx, double tminy, char *bag, long bagLen, int bagPdok,
                 char *roads, long roadsLen, char *water, long waterLen, char *terrain, long terrainLen, TileData *td) {
    JArena a;
    JV *fs, *f;
    JCtx c;
    memset(td, 0, sizeof(*td));
    memset(&c, 0, sizeof(c));
    memset(&a, 0, sizeof(a));
    c.bagPdok = bagPdok;
    td->heightsEstimated = bagPdok;
    td->roofs = 1;
    if ((fs = features_of(terrain, terrainLen, &a)) != NULL)
        for (f = fs->child; f; f = f->next) each_poly(json_get(f, "geometry"), tminx, tminy, j_terrain, td, json_get(f, "properties"), &c);
    json_free(&a);
    if ((fs = features_of(water, waterLen, &a)) != NULL)
        for (f = fs->child; f; f = f->next) each_poly(json_get(f, "geometry"), tminx, tminy, j_water, td, json_get(f, "properties"), &c);
    json_free(&a);
    if ((fs = features_of(roads, roadsLen, &a)) != NULL)
        for (f = fs->child; f; f = f->next) {
            const JV *g = json_get(f, "geometry"), *p = json_get(f, "properties"), *co = json_get(g, "coordinates"), *l;
            const char *t = json_str(json_get(g, "type"));
            if (!t || !co) continue;
            if (strcmp(t, "LineString") == 0) j_road_line(td, co, tminx, tminy, p, &c);
            else if (strcmp(t, "MultiLineString") == 0) for (l = co->child; l; l = l->next) j_road_line(td, l, tminx, tminy, p, &c);
        }
    json_free(&a);
    if ((fs = features_of(bag, bagLen, &a)) != NULL)
        for (f = fs->child; f; f = f->next) {
            each_poly(json_get(f, "geometry"), tminx, tminy, j_building, td, json_get(f, "properties"), &c);
            c.idx++;
        }
    json_free(&a);
    return 1;
}


/* ------------------------------------------------------------------ url's en postcodes (uit nlmap.c) */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define CRS "http%3A%2F%2Fwww.opengis.net%2Fdef%2Fcrs%2FEPSG%2F0%2F28992"


/* ------------------------------------------------------------------ url's */

int nl_normalize_postcode(const char *in, char *out) {
    int n = 0, i;
    for (i = 0; in[i] && n < 6; i++) {
        char c = (char)toupper((unsigned char)in[i]);
        if (c == ' ') continue;
        out[n++] = c;
    }
    out[n] = 0;
    if (n != 6) return 0;
    for (i = 0; i < 4; i++) if (!isdigit((unsigned char)out[i])) return 0;
    if (out[0] == '0') return 0;
    for (i = 4; i < 6; i++) if (out[i] < 'A' || out[i] > 'Z') return 0;
    return 1;
}

void nl_url_geocode(char *buf, int n, const char *pc) {
    snprintf(buf, n, "https://api.pdok.nl/bzk/locatieserver/search/v3_1/free?q=postcode:%s&fq=type:postcode&rows=1&fl=centroide_rd,weergavenaam", pc);
}

void nl_url_bag3d(char *buf, int n, double cx, double cy) {
    snprintf(buf, n, "https://data.3dbag.nl/api/BAG3D/wfs?service=WFS&version=2.0.0&request=GetFeature&typeNames=BAG3D:lod12"
             "&outputFormat=application/json&srsName=EPSG:28992&bbox=%.0f,%.0f,%.0f,%.0f,EPSG:28992"
             "&propertyName=geom,b3_h_70p,b3_h_maaiveld&count=3000",
             cx - NL_HALF, cy - NL_HALF, cx + NL_HALF, cy + NL_HALF);
}

void nl_url_bagpdok(char *buf, int n, double cx, double cy) {
    snprintf(buf, n, "https://api.pdok.nl/kadaster/bag/ogc/v2/collections/pand/items?bbox=%.0f,%.0f,%.0f,%.0f"
             "&bbox-crs=%s&crs=%s&limit=1000&f=json",
             cx - NL_HALF, cy - NL_HALF, cx + NL_HALF, cy + NL_HALF, CRS, CRS);
}

void nl_url_top10(char *buf, int n, const char *collection, double cx, double cy) {
    snprintf(buf, n, "https://api.pdok.nl/brt/top10nl/ogc/v1/collections/%s/items?bbox=%.0f,%.0f,%.0f,%.0f"
             "&bbox-crs=%s&crs=%s&limit=1000&f=json",
             collection, cx - NL_HALF, cy - NL_HALF, cx + NL_HALF, cy + NL_HALF, CRS, CRS);
}

void nl_url_bag3d_bbox(char *buf, int n, double x0, double y0, double x1, double y1) {
    snprintf(buf, n, "https://data.3dbag.nl/api/BAG3D/wfs?service=WFS&version=2.0.0&request=GetFeature&typeNames=BAG3D:lod12"
             "&outputFormat=application/json&srsName=EPSG:28992&bbox=%.0f,%.0f,%.0f,%.0f,EPSG:28992"
             "&propertyName=geom,b3_h_70p,b3_h_maaiveld,b3_h_min,b3_h_nok,b3_dak_type,oorspronkelijkbouwjaar&count=3000", x0, y0, x1, y1);
}

/* v5.5: echte dakvlakken (3D BAG LoD 2.2): per vlak de vorm, helling, richting en laagste/hoogste punt */
void nl_url_bag3d_lod22_bbox(char *buf, int n, double x0, double y0, double x1, double y1) {
    snprintf(buf, n, "https://data.3dbag.nl/api/BAG3D/wfs?service=WFS&version=2.0.0&request=GetFeature&typeNames=BAG3D:lod22"
             "&outputFormat=application/json&srsName=EPSG:28992&bbox=%.0f,%.0f,%.0f,%.0f,EPSG:28992"
             "&propertyName=geom,b3_h_min,b3_h_max,b3_h_70p,b3_h_maaiveld,b3_azimut,b3_hellingshoek,identificatie,oorspronkelijkbouwjaar&count=20000",
             x0, y0, x1, y1);
}

void nl_url_bagpdok_bbox(char *buf, int n, double x0, double y0, double x1, double y1) {
    snprintf(buf, n, "https://api.pdok.nl/kadaster/bag/ogc/v2/collections/pand/items?bbox=%.0f,%.0f,%.0f,%.0f"
             "&bbox-crs=%s&crs=%s&limit=1000&f=json", x0, y0, x1, y1, CRS, CRS);
}

void nl_url_top10_bbox(char *buf, int n, const char *collection, double x0, double y0, double x1, double y1) {
    snprintf(buf, n, "https://api.pdok.nl/brt/top10nl/ogc/v1/collections/%s/items?bbox=%.0f,%.0f,%.0f,%.0f"
             "&bbox-crs=%s&crs=%s&limit=1000&f=json", collection, x0, y0, x1, y1, CRS, CRS);
}

int nl_parse_geocode(char *json, long len, NLGeo *out) {
    JArena a = {0};
    JV *root = json_parse(json, len, &a), *resp, *docs, *d;
    const char *pt, *nm;
    int ok = 0;
    memset(out, 0, sizeof(*out));
    resp = json_get(root, "response");
    docs = json_get(resp, "docs");
    d = docs ? docs->child : NULL;
    pt = json_str(json_get(d, "centroide_rd"));
    nm = json_str(json_get(d, "weergavenaam"));
    if (pt) {
        const char *p = strchr(pt, '(');
        if (p && sscanf(p + 1, "%lf %lf", &out->cx, &out->cy) == 2) ok = 1;
    }
    if (nm) snprintf(out->name, sizeof(out->name), "%s", nm);
    json_free(&a);
    return ok;
}

