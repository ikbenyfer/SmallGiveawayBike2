#include "weather.h"
#include <string.h>

static struct {
    float hour;
    int run;
    int target;
    float cloud, fog, rain, wet;      /* huidige waarden (vloeiend naar het doel) */
    float t;
} W;

static const char *NAMES[WX_COUNT] = {"zonnig", "bewolkt", "mist", "regen"};
const char *weather_name(int wx) { return (wx >= 0 && wx < WX_COUNT) ? NAMES[wx] : "?"; }

static void targets(int wx, float *cloud, float *fog, float *rain) {
    static const float C[WX_COUNT] = {0.12f, 0.75f, 0.55f, 0.95f};
    static const float F[WX_COUNT] = {0.0018f, 0.0032f, 0.016f, 0.0065f};
    static const float R[WX_COUNT] = {0.0f, 0.0f, 0.0f, 1.0f};
    *cloud = C[wx];
    *fog = F[wx];
    *rain = R[wx];
}

void weather_init(float hour, int wx) {
    memset(&W, 0, sizeof W);
    W.hour = hour;
    weather_set(wx, 1);
}

void weather_set(int wx, int instant) {
    W.target = ((wx % WX_COUNT) + WX_COUNT) % WX_COUNT;
    if (instant) {
        targets(W.target, &W.cloud, &W.fog, &W.rain);
        W.wet = W.rain > 0.5f ? 1.0f : 0.0f;
    }
}

void weather_set_hour(float h) { W.hour = fmodf(h + 24.0f, 24.0f); }
void weather_run_clock(int on) { W.run = on; }
float weather_hour(void) { return W.hour; }
int weather_type(void) { return W.target; }

void weather_update(float dt) {
    W.t += dt;
    if (W.run) W.hour = fmodf(W.hour + dt / 60.0f, 24.0f);   /* 1 spelminuut per seconde */
    float c, f, r;
    targets(W.target, &c, &f, &r);
    float k = 1.0f - expf(-dt / 12.0f);                        /* overgang van ~30 s */
    W.cloud += (c - W.cloud) * k;
    W.fog += (f - W.fog) * k;
    W.rain += (r - W.rain) * (1.0f - expf(-dt / 6.0f));
    /* nat worden gaat snel, opdrogen langzaam */
    if (W.rain > 0.3f) W.wet = fminf(1.0f, W.wet + dt * 0.08f * W.rain);
    else W.wet = fmaxf(0.0f, W.wet - dt * 0.006f);
}

/* kleur van zonlicht bij een bepaalde hoogte (laag = oranje) */
static V3 sun_tint(float el) {
    float t = smoothf(-0.02f, 0.35f, el);
    return v3lerp(v3(1.0f, 0.42f, 0.18f), v3(1.0f, 0.93f, 0.82f), t);
}

void weather_lighting(RLighting *L) {
    memset(L, 0, sizeof *L);
    /* zonnebaan: op 6:00 op, 13:00 hoogst, 20:00 onder (stad aan het water, zomer) */
    float a = (W.hour - 6.0f) / 14.0f * SGB_PI;          /* 0 bij opkomst, pi bij ondergang */
    float el = sinf(a) * 0.95f;
    if (W.hour < 6.0f || W.hour > 20.0f) {
        float n = W.hour < 6.0f ? W.hour + 24.0f - 20.0f : W.hour - 20.0f;   /* 0..10 uur nacht */
        el = -sinf(n / 10.0f * SGB_PI) * 0.6f;
    }
    float az = (W.hour / 24.0f) * 2.0f * SGB_PI + 0.6f;
    V3 sun = v3norm(v3(cosf(az) * cosf(el), el, sinf(az) * cosf(el)));
    V3 moon = v3norm(v3(-sun.x, fabsf(sun.y) * 0.8f + 0.25f, -sun.z));
    float day = smoothf(-0.08f, 0.15f, el);
    float cl = W.cloud;
    float sun_strength = 8.5f * day * (1.0f - 0.8f * cl) * (1.0f - 0.5f * smoothf(0.004f, 0.02f, W.fog));
    V3 tint = sun_tint(el);
    if (day > 0.02f) {
        L->sun_dir = sun.y > 0.02f ? sun : v3norm(v3(sun.x, 0.02f, sun.z));
        L->sun_color = v3scale(tint, sun_strength);
    } else {   /* maan neemt het over */
        L->sun_dir = moon;
        L->sun_color = v3scale(v3(0.62f, 0.72f, 1.0f), 0.17f * (1.0f - 0.7f * cl));
    }
    L->moon_dir = moon;
    /* lucht (de atmosfeer in de shader rekent het meeste zelf uit; dit is het verloop als ondergrens) */
    V3 zen_day = v3(0.26f, 0.45f, 0.88f), hor_day = v3(0.62f, 0.70f, 0.82f);
    V3 zen_n = v3(0.004f, 0.007f, 0.018f), hor_n = v3(0.025f, 0.030f, 0.045f);
    V3 grey = v3(0.55f, 0.58f, 0.62f);
    V3 zen = v3lerp(zen_n, v3lerp(zen_day, v3scale(grey, 0.8f), cl), day);
    V3 hor = v3lerp(hor_n, v3lerp(hor_day, grey, cl), day);
    /* schemering: warme horizon */
    float dusk = smoothf(0.25f, 0.0f, fabsf(el)) * smoothf(-0.12f, 0.0f, el);
    hor = v3lerp(hor, v3(0.95f, 0.5f, 0.28f), dusk * (1.0f - cl) * 0.8f);
    L->sky_zenith = zen;
    L->sky_horizon = hor;
    L->ground = v3lerp(v3(0.008f, 0.008f, 0.01f), v3(0.30f, 0.28f, 0.25f), day);
    /* mist: blauwgrijze waas (overdag), donker 's nachts */
    V3 fogc = v3lerp(v3(0.03f, 0.034f, 0.045f), v3lerp(v3(0.50f, 0.57f, 0.66f), v3(0.6f, 0.62f, 0.65f), cl), day);
    fogc = v3lerp(fogc, v3(0.55f, 0.42f, 0.38f), dusk * 0.6f);
    L->fog_color = fogc;
    L->fog_density = W.fog * (day > 0.1f ? 1.0f : 1.6f);
    L->fog_falloff = 0.018f;
    L->night = 1.0f - smoothf(-0.05f, 0.12f, el);
    L->night = fmaxf(L->night, 0.55f * cl * W.rain);    /* bij donkere regen gaan lichten ook aan */
    L->sun_size = 0.025f;
    L->cloud = cl;
    L->wet = W.wet;
    L->rain = W.rain;
    L->night_sky = (1.0f - day) * (1.0f - cl);
}

int weather_rain_particles(RParticle *out, int max, V3 cam) {
    if (W.rain < 0.02f) return 0;
    int n = (int)(max * W.rain);
    /* druppels in een doos rond de camera; deterministisch uit de tijd (geen geheugen nodig) */
    for (int i = 0; i < n; i++) {
        unsigned h = (unsigned)i * 2654435761u;
        float fx = (float)(h & 1023) / 1023.0f, fz = (float)((h >> 10) & 1023) / 1023.0f;
        float ph = (float)((h >> 20) & 1023) / 1023.0f;
        float box = 18.0f;
        float x = floorf(cam.x / box) * box + fx * box;
        float z = floorf(cam.z / box) * box + fz * box;
        if (x - cam.x > box * 0.5f) x -= box;
        if (x - cam.x < -box * 0.5f) x += box;
        if (z - cam.z > box * 0.5f) z -= box;
        if (z - cam.z < -box * 0.5f) z += box;
        float fall = fmodf(W.t * 9.0f + ph * 14.0f, 14.0f);
        float y = cam.y + 8.0f - fall;
        RParticle *p = &out[i];
        p->pos[0] = x; p->pos[1] = y; p->pos[2] = z;
        p->size = 0.35f;
        p->vel[0] = p->vel[1] = p->vel[2] = 0;
        p->life = 1.0f;
        p->age = 0.0f;
        p->kind = 2.0f;
    }
    return n;
}
