#include "anim.h"
#include "../render/renderer.h"
#include <stdio.h>
#include <string.h>

enum {
    B_PELVIS, B_SPINE1, B_SPINE2, B_SPINE3, B_NECK, B_HEAD,
    B_CLAV_L, B_UARM_L, B_FARM_L, B_HAND_L, B_CLAV_R, B_UARM_R, B_FARM_R, B_HAND_R,
    B_THIGH_L, B_CALF_L, B_FOOT_L, B_TOE_L, B_THIGH_R, B_CALF_R, B_FOOT_R, B_TOE_R,
    B_FING0, /* 15 vingerbotten per hand: L daarna R */
    B_COUNT = B_FING0 + 30
};

static const char *ROLE[B_FING0] = {
    "pelvis", "spine1", "spine2", "spine3", "neck", "head",
    "clav.L", "upperarm.L", "forearm.L", "hand.L", "clav.R", "upperarm.R", "forearm.R", "hand.R",
    "thigh.L", "calf.L", "foot.L", "toe.L", "thigh.R", "calf.R", "foot.R", "toe.R"};

static const char *FING[5] = {"thumb", "index", "middle", "ring", "pinky"};

/* stijlparameters: been-amplitude, knie, arm-amplitude, elleboog, voorover, op-en-neer, heupzwaai,
 * armen opzij, schouders op, stijfheid (0 = soepel, 1 = robot), pas-tempo */
typedef struct { float leg, knee, arm, elbow, lean, bounce, hip, arm_out, shrug, stiff, cadence; } Style;
static const Style STYLES[WS_COUNT] = {
    /* NORMAL   */ {0.42f, 0.55f, 0.32f, 0.25f, 0.03f, 0.030f, 0.05f, 0.00f, 0.00f, 0.0f, 1.00f},
    /* RELAXED  */ {0.36f, 0.45f, 0.22f, 0.18f, -0.02f, 0.022f, 0.07f, 0.02f, -0.02f, 0.0f, 0.88f},
    /* ATHLETIC */ {0.48f, 0.62f, 0.42f, 0.45f, 0.06f, 0.038f, 0.04f, 0.00f, 0.00f, 0.0f, 1.10f},
    /* SWAGGER  */ {0.40f, 0.50f, 0.45f, 0.20f, -0.04f, 0.040f, 0.16f, 0.10f, 0.04f, 0.0f, 0.85f},
    /* CATWALK  */ {0.44f, 0.40f, 0.20f, 0.12f, -0.03f, 0.020f, 0.22f, -0.03f, -0.02f, 0.0f, 0.95f},
    /* TOUGH    */ {0.40f, 0.48f, 0.28f, 0.35f, 0.05f, 0.025f, 0.06f, 0.16f, 0.06f, 0.0f, 0.92f},
    /* SNEAK    */ {0.34f, 0.85f, 0.18f, 0.70f, 0.22f, 0.012f, 0.03f, 0.05f, 0.03f, 0.0f, 0.75f},
    /* ROBOT    */ {0.36f, 0.10f, 0.30f, 0.05f, 0.00f, 0.000f, 0.00f, 0.00f, 0.00f, 1.0f, 0.95f},
    /* ZOMBIE   */ {0.26f, 0.35f, 0.05f, 0.10f, 0.18f, 0.030f, 0.12f, 0.06f, 0.05f, 0.0f, 0.60f},
};
static const char *SNAMES[WS_COUNT] = {"NORMAL", "RELAXED", "ATHLETIC", "SWAGGER", "CATWALK", "TOUGH", "SNEAK", "ROBOT", "ZOMBIE"};

const char *anim_style_name(int s) { return (s >= 0 && s < WS_COUNT) ? SNAMES[s] : "?"; }

void anim_rig(const AssetSkel *sk, AnimRig *rig) {
    memset(rig, 0, sizeof *rig);
    for (int i = 0; i < 64; i++) rig->b[i] = -1;
    if (!sk) return;
    for (int i = 0; i < B_FING0; i++) rig->b[i] = assets_bone(sk, ROLE[i]);
    for (int s = 0; s < 2; s++)
        for (int f = 0; f < 5; f++)
            for (int k = 0; k < 3; k++) {
                char nm[32];
                snprintf(nm, sizeof nm, "%s%d.%c", FING[f], k + 1, s == 0 ? 'L' : 'R');
                rig->b[B_FING0 + s * 15 + f * 3 + k] = assets_bone(sk, nm);
            }
    rig->ok = rig->b[B_PELVIS] >= 0 && rig->b[B_THIGH_L] >= 0;
}

void anim_step(AnimState *st, float dt) {
    const Style *S = &STYLES[st->style % WS_COUNT];
    float run = smoothf(2.2f, 4.0f, st->speed);
    st->blend_run += (run - st->blend_run) * (1.0f - expf(-dt * 6.0f));
    /* stapfrequentie: lopen ~1,9 Hz (cyclus = 2 stappen), rennen ~2,8 Hz */
    float stride = lerpf(1.45f, 2.6f, st->blend_run);
    float rate = st->speed > 0.05f ? st->speed / stride : 0.0f;
    st->phase += rate * dt * 2.0f * SGB_PI * (S->cadence * 0.3f + 0.7f);
    if (st->phase > 2.0f * SGB_PI) st->phase -= 2.0f * SGB_PI;
    st->time += dt;
}

/* lokale draaiing om de x-as (naar voren), y-as (om de botlengte) en z-as (opzij) */
static Quat rot3(float pitch, float twist, float roll) {
    Quat q = q_axis(v3(1, 0, 0), pitch);
    q = q_mul(q, q_axis(v3(0, 1, 0), twist));
    return q_mul(q, q_axis(v3(0, 0, 1), roll));
}

void anim_pose(const AssetSkel *sk, const AnimRig *rig, const AnimState *st, float *rows) {
    Quat add[ASSET_MAX_BONES];
    for (int i = 0; i < ASSET_MAX_BONES; i++) add[i] = q_ident();
    V3 root_off = v3(0, 0, 0);
    if (rig->ok) {
        const Style *S = &STYLES[st->style % WS_COUNT];
        float mv = smoothf(0.05f, 0.8f, st->speed);           /* 0 stil, 1 lopen */
        float run = st->blend_run;
        float ph = st->phase, s = sinf(ph), c = cosf(ph);
        if (S->stiff > 0.5f) { s = s > 0 ? fminf(s * 2.0f, 1.0f) : fmaxf(s * 2.0f, -1.0f); }
        float leg = (S->leg * (1 - run) + 0.75f * run) * mv;
        float arm = (S->arm * (1 - run) + 0.65f * run) * mv;
        float knee = (S->knee * (1 - run) + 1.3f * run) * mv;
        float lean = (S->lean * (1 - run) + 0.18f * run) * mv + 0.02f;
        float breath = sinf(st->time * 1.6f) * 0.025f * (1.0f - mv);
        /* armen omlaag uit de A-houding (34 graden opzij in het model) */
        float arm_down = 0.50f - S->arm_out;
        int B = B_COUNT;
        (void)B;
#define BI(r) rig->b[r]
#define ADD(r, q) do { if (BI(r) >= 0) add[BI(r)] = q_mul(add[BI(r)], (q)); } while (0)
        /* romp */
        ADD(B_PELVIS, rot3(0, S->hip * s * mv, S->hip * 0.4f * c * mv));
        ADD(B_SPINE1, rot3(lean * 0.4f + breath, -S->hip * 0.6f * s * mv, -st->turn * 0.05f));
        ADD(B_SPINE2, rot3(lean * 0.3f + breath, -0.08f * s * mv, 0));
        ADD(B_SPINE3, rot3(lean * 0.3f + breath * 0.5f, -0.05f * s * mv, 0));
        ADD(B_NECK, rot3(-lean * 0.5f, 0.04f * s * mv, 0));
        ADD(B_HEAD, rot3(-lean * 0.4f + 0.02f * sinf(st->time * 0.7f), 0.05f * s * mv + 0.08f * sinf(st->time * 0.31f) * (1 - mv), 0));
        /* benen: L en R in tegenfase */
        for (int side = 0; side < 2; side++) {
            float sg = side == 0 ? 1.0f : -1.0f;
            float sp = s * sg, cp = c * sg;
            int th = side == 0 ? B_THIGH_L : B_THIGH_R, ca = side == 0 ? B_CALF_L : B_CALF_R, ft = side == 0 ? B_FOOT_L : B_FOOT_R;
            float lift = fmaxf(0.0f, sinf(ph * 1.0f + (side ? SGB_PI : 0.0f) + 1.2f));
            float th_p = leg * sp + (st->air * 0.5f);
            float kn = -(knee * lift + 0.04f + st->air * 0.9f);
            ADD(th, rot3(th_p, 0, 0));
            ADD(ca, rot3(kn, 0, 0));
            ADD(ft, rot3(-th_p * 0.5f - kn * 0.4f + 0.05f * cp * mv, 0, 0));
            /* armen: tegenovergesteld aan het been aan dezelfde kant */
            int ua = side == 0 ? B_UARM_L : B_UARM_R, fa = side == 0 ? B_FARM_L : B_FARM_R, cl = side == 0 ? B_CLAV_L : B_CLAV_R;
            int hd = side == 0 ? B_HAND_L : B_HAND_R;
            float out = side == 0 ? -1.0f : 1.0f;     /* teken van "naar binnen draaien" verschilt per kant */
            float fall_out = st->fall * 1.1f;
            ADD(cl, rot3(0, 0, out * (S->shrug - 0.02f * s * sg * mv)));
            ADD(ua, rot3(-arm * sp, 0, out * (arm_down - fall_out)));
            ADD(fa, rot3(S->elbow * (1 - run) * 0.7f + 1.2f * run * mv + 0.15f + 0.25f * fmaxf(0.0f, -sp) * mv, 0, 0));
            ADD(hd, rot3(0.05f, 0, 0));
            /* vingers licht gekromd (rennen: vuist) */
            for (int f = 0; f < 5; f++)
                for (int k = 0; k < 3; k++) {
                    float curl = (f == 0 ? 0.15f : 0.25f + 0.1f * k) + run * (f == 0 ? 0.3f : 0.9f);
                    ADD(B_FING0 + side * 15 + f * 3 + k, rot3(0, 0, -out * curl));
                }
        }
#undef ADD
#undef BI
        float bounce = (S->bounce * (1 - run) + 0.06f * run) * mv;
        root_off = v3(0, -bounce * (1.0f - fabsf(c)) * 0.5f + bounce * 0.25f, 0);
    }
    /* hiërarchie doorlopen (ouders staan in glTF vóór de kinderen; voor de zekerheid meerdere rondes) */
    M4 world[ASSET_MAX_BONES];
    int done[ASSET_MAX_BONES] = {0};
    int left = sk->nbones;
    for (int pass = 0; pass < 8 && left > 0; pass++)
        for (int b = 0; b < sk->nbones; b++) {
            if (done[b]) continue;
            int p = sk->parent[b];
            if (p >= 0 && !done[p]) continue;
            V3 t = sk->rest_t[b];
            if (p < 0) t = v3add(t, root_off);
            M4 local = m4_trs_q(t, q_mul(sk->rest_r[b], add[b]), sk->rest_s[b]);
            world[b] = p >= 0 ? m4_mul(world[p], local) : m4_mul(sk->root_parent, local);
            done[b] = 1;
            left--;
        }
    for (int b = 0; b < R_MAX_BONES; b++) {
        float *o = rows + b * 12;
        M4 m = b < sk->nbones ? m4_mul(world[b], sk->ibm[b]) : m4_identity();
        for (int r = 0; r < 3; r++)
            for (int k = 0; k < 4; k++) o[r * 4 + k] = m.m[k * 4 + r];
    }
}
