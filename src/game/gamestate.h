/* Spelstand van de speler: geld, gezondheid, kleding, voortgang. Wordt opgeslagen in saveslots. */
#ifndef SGB_GAMESTATE_H
#define SGB_GAMESTATE_H

typedef struct {
    int cash;
    float health;          /* 0..100 */
    int missions_done;     /* bitmasker */
    int walk_style;
    int shirt_color, pants_color;
    float hour;
    int weather;
    int weapons[4], ammo[4];
} GameState;

extern GameState GS;

void gs_new(void);
int  gs_pay(int amount);             /* 1 = gelukt */
void gs_add_cash(int amount);
void gs_damage(float hp);
void gs_heal(float hp);
/* saveslots in de opslagmap: slot 1..3 */
int  gs_save(const char *appdata, int slot);
int  gs_load(const char *appdata, int slot);
int  gs_slot_exists(const char *appdata, int slot, char *info, int n);

#endif
