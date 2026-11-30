/* Winkels uit deel 1, nu met eigen interieur: BLOCK ARMS, GIVEAWAY BURGER, DRIP, BLING, BLOCK GYM,
 * GIVEAWAY MART (kassa overvallen), BLOCK SPRAY (drive-in: spuiten, repareren, politie kwijt),
 * GIVEAWAY BANK (kluis kraken), GIVEAWAY AUTO (autodealer), BIKE SHOP, JOUW HUIS (slapen, opslaan)
 * en BLOCK CUSTOMS (drive-in: motor opvoeren).
 * Je loopt naar de deur (E), binnen staat een verkoper achter de toonbank; bij de toonbank opent het menu. */
#ifndef SGB_SHOPS_H
#define SGB_SHOPS_H

#include "../core/sgb_math.h"

enum { SH_ARMS, SH_BURGER, SH_DRIP, SH_BLING, SH_GYM, SH_MART, SH_SPRAY, SH_BANK, SH_DEALER, SH_BIKES, SH_HOME, SH_CUSTOMS, SH_COUNT };

typedef struct {
    const char *name;
    V3 door;            /* buiten, op de stoep */
    float door_yaw;     /* richting naar de winkel */
    V3 room;            /* midden van het interieur (ver buiten de stad) */
    float r, g, b;      /* huiskleur (bord, accenten) */
    const char *icon;   /* letter op de (mini)kaart */
} ShopDef;

extern const ShopDef SHOPS[SH_COUNT];

void shops_init(void);                         /* verkopers neerzetten */
/* elke frame: geeft een hint-tekst terug (of NULL); 'use' = E ingedrukt; in_vehicle = rijdt de speler */
const char *shops_update(float dt, V3 player, int use, int in_vehicle, int vehicle_id);
int  shops_menu_open(void);
void shops_menu_key(int digit);                /* 1..9 = keuze, 0 = sluiten */
const char *shops_menu_text(void);             /* meerdere regels, '\n' gescheiden */
const char *shops_message(void);               /* korte melding (gekocht, te weinig geld...) */
int  shops_inside(void);                       /* -1 = buiten */
int  shops_sprint_bonus(void);
int  shops_drive_in(int i);                    /* SPRAY en CUSTOMS: erin rijden */
int  shops_take_save_request(void);            /* 1 = speler wil opslaan (thuis) */

#endif
