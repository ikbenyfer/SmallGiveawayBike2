/* Verkeer en politie.
 * - Auto's rijden rechts op de rijstroken van de hoofdstraat (z) en de dwarsstraat (x), houden afstand,
 *   stoppen voor rood/oranje, slaan rechts of links af (links: voorrang aan tegemoetkomend verkeer).
 * - Verkeerslichten: één klok (gelijk aan de shader-tijd), noord-zuid en oost-west om de beurt.
 * - Politie: 1-3 sterren; politieauto's met zwaailicht achtervolgen de speler; buiten zicht blijven
 *   laat de sterren zakken. */
#ifndef SGB_TRAFFIC_H
#define SGB_TRAFFIC_H

#include "../core/sgb_math.h"

void traffic_init(int cars);
/* player_veh = voertuig van de speler (-1 = te voet) */
void traffic_update(float dt, float clock, V3 player_pos, int player_veh);
int  traffic_light_state(int axis, float clock);   /* 0 groen, 1 oranje, 2 rood; axis 0 = langs z, 1 = langs x */
void traffic_crime(int stars_add, V3 where);       /* misdaad gezien: sterren erbij */
int  traffic_stars(void);
float traffic_escape_progress(void);               /* 0..1: hoe ver je bent met ontsnappen */
int  traffic_is_ai(int vehicle);
void traffic_clear_stars(void);

#endif
