/* Geluid: eigen mixer op SDL-audio. Alles wordt live gesynthetiseerd (geen gedownloade geluiden):
 * motor per toerental, banden die piepen, stadsambient per tijd en weer (verkeer, vogels, regen, sirenes in
 * de verte), voetstappen per ondergrond, schoten en inslagen. Stemmen (Kokoro, mp3) via dr_mp3. */
#ifndef SGB_AUDIO_H
#define SGB_AUDIO_H

#include "../core/sgb_math.h"

enum { SURF_ASPHALT, SURF_STONE, SURF_GRASS, SURF_WOOD };
enum { ENG_NONE, ENG_CAR, ENG_SPORT, ENG_MOTOR, ENG_BIKE };

int  audio_init(void);
void audio_shutdown(void);
void audio_volume(float master, float sfx, float ambient, float voice);
void audio_listener(V3 pos, V3 fwd);
/* motor van het voertuig van de speler: soort, toerental 0..1, gas 0..1, snelheid m/s */
void audio_engine(int kind, float rpm, float throttle, float speed);
void audio_skid(float amount);                     /* 0..1 */
void audio_ambient(float day, float rain, float traffic, int indoor);
void audio_footstep(V3 pos, int surface, float loud);
void audio_shot(V3 pos, int heavy);
void audio_impact(V3 pos, float strength);         /* botsing */
void audio_siren(int on);                          /* sirene van achtervolgende politie */
int  audio_voice(const char *path);                /* mp3 afspelen (stem); 1 = gestart */
int  audio_voice_playing(void);

#endif
