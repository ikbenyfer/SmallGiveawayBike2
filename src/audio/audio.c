#include "audio.h"
#include "../core/log.h"
#include <SDL.h>
#include <stdlib.h>
#include <string.h>

#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"

#define RATE 48000
#define MAX_ONE 48

typedef struct { int type; float t, dur, gain, pan, p1, p2; unsigned seed; } OneShot;

static struct {
    SDL_AudioDeviceID dev;
    float master, sfx, amb, voice;
    /* motor */
    int eng;
    float rpm, thr, speed, eng_phase[6], eng_lp, eng_gain;
    float skid, skid_lp, skid_bp;
    /* ambient */
    float day, rain, traffic, indoor;
    float brown, rain_lp, siren_on, siren_ph, far_siren_t, far_siren_ph, bird_t;
    OneShot one[MAX_ONE];
    V3 lpos, lfwd;
    unsigned rng;
    /* stem */
    float *vbuf;
    drmp3_uint64 vlen;
    double vpos;
    unsigned vrate, vch;
} A;

static float frand(void) {
    A.rng = A.rng * 1664525u + 1013904223u;
    return (float)(A.rng >> 8) / 8388608.0f - 1.0f;
}

static float pan_of(V3 p) {
    V3 d = v3sub(p, A.lpos);
    V3 r = v3(-A.lfwd.z, 0, A.lfwd.x);   /* rechts in een y-omhoog-wereld: (-fz, fx) gespiegeld; teken maakt niet veel uit */
    float l = v3len(d);
    return l > 0.01f ? clampf(v3dot(d, r) / l, -1, 1) : 0.0f;
}

static float atten(V3 p) {
    float d = v3len(v3sub(p, A.lpos));
    return 1.0f / (1.0f + d * d * 0.004f);
}

static void add_one(int type, float dur, float gain, float pan, float p1, float p2) {
    SDL_LockAudioDevice(A.dev);
    for (int i = 0; i < MAX_ONE; i++) {
        if (A.one[i].type) continue;
        A.one[i] = (OneShot){type, 0, dur, gain, pan, p1, p2, A.rng ^ (unsigned)(i * 7919)};
        break;
    }
    SDL_UnlockAudioDevice(A.dev);
}

static void mix(void *ud, Uint8 *stream, int len) {
    (void)ud;
    float *out = (float *)stream;
    int n = len / (int)(sizeof(float) * 2);
    const float dt = 1.0f / RATE;
    for (int i = 0; i < n; i++) {
        float L = 0, R = 0;
        /* ---- motor: harmonischen op het toerental, plus ruis bij gas */
        if (A.eng != ENG_NONE && A.eng != ENG_BIKE) {
            float base = A.eng == ENG_MOTOR ? 38.0f + A.rpm * 190.0f : (A.eng == ENG_SPORT ? 34.0f + A.rpm * 175.0f : 28.0f + A.rpm * 135.0f);
            float s = 0;
            static const float harm[6] = {1.0f, 2.0f, 3.0f, 4.0f, 0.5f, 6.0f};
            static const float amp[6] = {0.5f, 0.35f, 0.2f, 0.12f, 0.3f, 0.05f};
            for (int h = 0; h < 6; h++) {
                A.eng_phase[h] += base * harm[h] * dt * (1.0f + 0.003f * h);
                if (A.eng_phase[h] > 1.0f) A.eng_phase[h] -= 1.0f;
                float ph = A.eng_phase[h];
                s += (ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph) * amp[h];   /* driehoek: rond geluid */
            }
            s += frand() * 0.15f * (0.3f + A.thr);
            A.eng_lp += (s - A.eng_lp) * (0.08f + 0.25f * A.rpm);
            float g = A.eng_gain * (0.35f + 0.65f * A.thr) * 0.32f;
            L += A.eng_lp * g;
            R += A.eng_lp * g;
        }
        /* ---- fiets: banden en ketting (ruis, met snelheid) */
        if (A.eng == ENG_BIKE && A.speed > 0.3f) {
            float s = frand() * 0.04f * clampf(A.speed / 10.0f, 0, 1);
            L += s; R += s;
        }
        /* ---- piepende banden: smalle band rond ~1,6 kHz */
        if (A.skid > 0.01f) {
            float nz = frand();
            A.skid_lp += (nz - A.skid_lp) * 0.35f;
            A.skid_bp += (A.skid_lp - A.skid_bp) * 0.2f;
            float s = (A.skid_lp - A.skid_bp) * A.skid * 0.9f;
            L += s * A.sfx; R += s * A.sfx;
        }
        /* ---- ambient: verkeersgerommel (bruine ruis), regen, sirenes in de verte */
        A.brown = A.brown * 0.996f + frand() * 0.02f;
        float amb = A.brown * 0.9f * A.traffic * (1.0f - 0.7f * A.indoor) * (0.6f + 0.4f * A.day);
        float rn = frand();
        A.rain_lp += (rn - A.rain_lp) * 0.6f;
        float rain = (rn - A.rain_lp) * 0.08f * A.rain * (1.0f - 0.6f * A.indoor);
        if (frand() > 0.9997f - 0.0006f * A.rain) rain += frand() * 0.25f * A.rain;   /* tikjes */
        L += (amb + rain) * A.amb;
        R += (amb + rain * 0.9f) * A.amb;
        if (A.far_siren_t > 0) {
            A.far_siren_t -= dt;
            A.far_siren_ph += (650.0f + 220.0f * sinf(A.far_siren_t * 2.4f)) * dt;
            float s = sinf(A.far_siren_ph * 6.2831f) * 0.025f * fminf(1.0f, A.far_siren_t) * (1.0f - A.indoor);
            L += s * A.amb * 0.7f; R += s * A.amb;
        }
        if (A.siren_on > 0.01f) {
            A.siren_ph += (700.0f + 300.0f * (fmodf(A.siren_ph * 0.0005f, 1.0f) < 0.5f ? 1.0f : 0.0f)) * dt;
            float s = sinf(A.siren_ph * 6.2831f) * 0.07f * A.siren_on;
            L += s * A.sfx; R += s * A.sfx;
        }
        /* ---- losse geluiden */
        for (int k = 0; k < MAX_ONE; k++) {
            OneShot *o = &A.one[k];
            if (!o->type) continue;
            float t = o->t, e = 1.0f - t / o->dur;
            float s = 0;
            if (o->type == 1) {        /* voetstap */
                float nz = frand();
                o->p2 += (nz - o->p2) * o->p1;
                s = o->p2 * e * e * e;
            } else if (o->type == 2) { /* schot: klap + dreun */
                s = (frand() * expf(-t * 40.0f) * 0.9f + sinf(t * 6.2831f * 70.0f) * expf(-t * 18.0f) * 0.7f) * (o->p1 > 0.5f ? 1.3f : 1.0f);
            } else if (o->type == 3) { /* botsing */
                s = (frand() * expf(-t * 12.0f) + sinf(t * 6.2831f * 45.0f) * expf(-t * 8.0f)) * 0.8f;
            } else if (o->type == 4) { /* vogel: korte stijgende fluit */
                float f = o->p1 * (1.0f + 0.6f * sinf(t * 40.0f)) * (1.0f + t * 2.0f);
                o->p2 += f * dt;
                s = sinf(o->p2 * 6.2831f) * sinf(e * 3.1415f) * 0.12f;
            }
            float gl = o->gain * (1.0f - 0.5f * fmaxf(o->pan, 0)), gr = o->gain * (1.0f + 0.5f * fminf(o->pan, 0));
            float vol = o->type == 4 ? A.amb : A.sfx;
            L += s * gl * vol;
            R += s * gr * vol;
            o->t += dt;
            if (o->t >= o->dur) o->type = 0;
        }
        /* ---- stem */
        if (A.vbuf && A.vpos < (double)A.vlen) {
            drmp3_uint64 idx = (drmp3_uint64)A.vpos;
            float v = A.vbuf[idx * A.vch];
            L += v * A.voice;
            R += v * A.voice;
            A.vpos += (double)A.vrate / RATE;
        }
        L *= A.master;
        R *= A.master;
        out[i * 2] = L > 1 ? 1 : (L < -1 ? -1 : L);
        out[i * 2 + 1] = R > 1 ? 1 : (R < -1 ? -1 : R);
    }
}

int audio_init(void) {
    memset(&A, 0, sizeof A);
    A.master = 0.8f; A.sfx = 1.0f; A.amb = 0.8f; A.voice = 1.0f;
    A.rng = 12345u;
    A.lfwd = v3(0, 0, 1);
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { log_msg("geen geluid: %s", SDL_GetError()); return 0; }
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = RATE;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = mix;
    A.dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!A.dev) { log_msg("geen audioapparaat: %s", SDL_GetError()); return 0; }
    SDL_PauseAudioDevice(A.dev, 0);
    log_msg("geluid: %d Hz stereo", have.freq);
    return 1;
}

void audio_shutdown(void) {
    if (A.dev) SDL_CloseAudioDevice(A.dev);
    free(A.vbuf);
    A.vbuf = NULL;
}

void audio_volume(float m, float s, float a, float v) {
    if (!A.dev) return;
    SDL_LockAudioDevice(A.dev);
    A.master = m; A.sfx = s; A.amb = a; A.voice = v;
    SDL_UnlockAudioDevice(A.dev);
}

void audio_listener(V3 p, V3 f) { A.lpos = p; A.lfwd = f; }

void audio_engine(int kind, float rpm, float thr, float speed) {
    if (!A.dev) return;
    SDL_LockAudioDevice(A.dev);
    A.eng = kind;
    A.rpm += (clampf(rpm, 0, 1) - A.rpm) * 0.3f;
    A.thr += (clampf(thr, 0, 1) - A.thr) * 0.3f;
    A.speed = speed;
    A.eng_gain += ((kind == ENG_NONE ? 0.0f : 1.0f) - A.eng_gain) * 0.2f;
    SDL_UnlockAudioDevice(A.dev);
}

void audio_skid(float a) { if (A.dev) { SDL_LockAudioDevice(A.dev); A.skid += (clampf(a, 0, 1) - A.skid) * 0.3f; SDL_UnlockAudioDevice(A.dev); } }

void audio_ambient(float day, float rain, float traffic, int indoor) {
    if (!A.dev) return;
    SDL_LockAudioDevice(A.dev);
    A.day = day; A.rain = rain; A.traffic = traffic;
    A.indoor += ((indoor ? 1.0f : 0.0f) - A.indoor) * 0.1f;
    SDL_UnlockAudioDevice(A.dev);
    /* af en toe een vogel (overdag, droog) of een sirene in de verte */
    A.bird_t -= 1.0f / 60.0f;
    if (A.bird_t <= 0) {
        A.bird_t = 1.5f + (frand() + 1.0f) * 4.0f;
        if (day > 0.5f && rain < 0.2f && !indoor) add_one(4, 0.18f + 0.1f * (frand() + 1), 0.8f, frand(), 2200.0f + 900.0f * frand(), 0);
    }
    if (A.far_siren_t <= 0 && frand() > 0.9992f) A.far_siren_t = 6.0f;
}

void audio_footstep(V3 p, int surf, float loud) {
    static const float lp[4] = {0.35f, 0.5f, 0.12f, 0.22f};
    if (A.dev) add_one(1, 0.09f, 0.35f * loud * atten(p), pan_of(p), lp[surf & 3], 0);
}

void audio_shot(V3 p, int heavy) { if (A.dev) add_one(2, 0.45f, 0.9f * atten(p) + 0.1f, pan_of(p), heavy ? 1.0f : 0.0f, 0); }
void audio_impact(V3 p, float s) { if (A.dev) add_one(3, 0.6f, clampf(s, 0.1f, 1.0f) * atten(p), pan_of(p), 0, 0); }
void audio_siren(int on) { A.siren_on = on ? 1.0f : 0.0f; }

int audio_voice(const char *path) {
    if (!A.dev) return 0;
    drmp3_config cfg;
    drmp3_uint64 frames = 0;
    float *buf = drmp3_open_file_and_read_pcm_frames_f32(path, &cfg, &frames, NULL);
    if (!buf) return 0;
    SDL_LockAudioDevice(A.dev);
    free(A.vbuf);
    A.vbuf = buf;
    A.vlen = frames;
    A.vpos = 0;
    A.vrate = cfg.sampleRate;
    A.vch = cfg.channels;
    SDL_UnlockAudioDevice(A.dev);
    return 1;
}

int audio_voice_playing(void) { return A.vbuf && A.vpos < (double)A.vlen; }
