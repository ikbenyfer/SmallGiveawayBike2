/* Wapens (eigen ontwerpen): Hollis P9 (pistool), Vektor 45 (SMG), Ranger AR (geweer), Brakk 12 (shotgun).
 * Richten (rechtermuisknop), schieten (links), herladen (R), wisselen (Q/scrollwiel). Hitscan met mondingsvuur,
 * inslagen en terugslag. Kopen bij BLOCK ARMS. */
#ifndef SGB_WEAPONS_H
#define SGB_WEAPONS_H

#include "../render/renderer.h"

enum { WP_PISTOL, WP_SMG, WP_RIFLE, WP_SHOTGUN, WP_COUNT };

typedef struct {
    const char *model, *name;
    int price, ammo_price, damage, mag, pellets, two_handed;
    float rate, spread, range;
} WeaponDef;

extern const WeaponDef WEAPONS[WP_COUNT];

void weapons_init(void);
/* aiming/firing/reload: invoer; cam_pos/cam_dir: richtlijn van de camera */
void weapons_update(float dt, int aiming, int firing, int reload, V3 cam_pos, V3 cam_dir, V3 player_pos);
void weapons_prepare(void);                 /* wapen in de hand tekenen */
void weapons_lights(RPointLight *out, int *n, int max);
int  weapons_particles(RParticle *out, int max);
void weapons_give(int w, int ammo);
int  weapons_owned(int w);
void weapons_next(int dir);
int  weapons_current(void);                 /* -1 = geen */
void weapons_ammo(int *mag, int *reserve);
float weapons_recoil(void);                 /* camera-schok */
void weapons_export(int *owned, int *ammo);
void weapons_import(const int *owned, const int *ammo);

#endif
