/* Procedurele animatie voor mensen: lopen, rennen, sprinten, stilstaan (ademen), springen en vallen,
 * met de 9 loopstijlen uit deel 1. Werkt op elk skelet uit tools/blender/humans.py (botten op naam).
 * Draaiingen worden in modelruimte opgegeven (y omhoog, voorkant +z, links +x), los van de botassen. */
#ifndef SGB_ANIM_H
#define SGB_ANIM_H

#include "../assets/assets.h"

enum { WS_NORMAL, WS_RELAXED, WS_ATHLETIC, WS_SWAGGER, WS_CATWALK, WS_TOUGH, WS_SNEAK, WS_ROBOT, WS_ZOMBIE, WS_COUNT };

typedef struct {
    float speed;        /* m/s over de grond */
    float phase;        /* loopcyclus (radialen), wordt door anim_step bijgewerkt */
    float air;          /* 0 = op de grond, 1 = in de lucht (springen/vallen) */
    float fall;         /* 0..1: vallen (armen uit) */
    float time;         /* voor ademen en knipperen */
    float turn;         /* draaisnelheid (rad/s), voor overhellen */
    int style;          /* WS_* */
    float blend_run;    /* intern: vloeiende overgang lopen <-> rennen */
    int ride;           /* 0 lopen, 1 fiets (trappen), 2 auto (zitten, handen aan het stuur), 3 motor */
    float pedal;        /* trapcyclus */
    float aim;          /* 0..1 richten (wapen) */
    int aim_two;        /* twee handen */
    float aim_pitch;    /* omhoog/omlaag richten */
} AnimState;

typedef struct {
    int ok;
    int b[64];          /* index per rol (zie anim.c) */
    V3 rest[64];        /* rustpositie van elk bot in modelruimte (uit de inverse bind) */
    int order[64];      /* ouders vóór kinderen */
} AnimRig;

const char *anim_style_name(int s);
void anim_rig(const AssetSkel *sk, AnimRig *rig);
void anim_step(AnimState *st, float dt);
/* Berekent de bot-matrices (R_MAX_BONES x 12 floats: rijen van 3x4, modelruimte x inverse bind). */
int anim_hand_r(const AnimRig *rig);   /* bot-index van de rechterhand (-1 = onbekend) */
void anim_pose(const AssetSkel *sk, const AnimRig *rig, const AnimState *st, float *rows);

#endif
