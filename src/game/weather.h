/* Tijd en weer: een doorlopende dag/nacht-cyclus (zonnebaan, maan) en weertypes met geleidelijke overgangen.
 * Zonnig, bewolkt, mist en regen. Regen maakt de straten nat (plassen); daarna drogen ze langzaam op. */
#ifndef SGB_WEATHER_H
#define SGB_WEATHER_H

#include "../render/renderer.h"

enum { WX_SUNNY, WX_CLOUDY, WX_FOG, WX_RAIN, WX_COUNT };

void weather_init(float hour, int wx);
void weather_update(float dt);
void weather_set_hour(float hour);      /* direct (sneltoetsen, shots) */
void weather_set(int wx, int instant);
void weather_run_clock(int on);         /* tijd laten lopen (1 spelminuut per seconde) */
float weather_hour(void);
int  weather_type(void);
const char *weather_name(int wx);
void weather_lighting(RLighting *L);
/* regendruppels rond de camera (als deeltjes); geeft het aantal */
int  weather_rain_particles(RParticle *out, int max, V3 cam);

#endif
