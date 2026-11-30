/* REAL NL: rijden door het echte Nederland (zoals in deel 1). De wereld bestaat uit tegels van 250 x 250 m
 * rond de speler (3 x 3 geladen, 5 x 5 vastgehouden). Bron per tegel: ingebouwd pakket (Heemskerk + Beverwijk)
 * -> eerder opgehaald (opslagmap/nl/) -> internet (3D BAG + PDOK TOP10NL). Laden en bouwen gebeurt in een eigen
 * thread; het uploaden is begrensd per frame, zodat het spel nooit hapert.
 * De NL-wereld ligt in spelcoordinaten rond (NL_OFX, NL_OFZ), ver van Big Giveaway City. */
#ifndef SGB_NLWORLD_H
#define SGB_NLWORLD_H

#include "../core/sgb_math.h"
#include "../render/renderer.h"

#define NL_OFX 20000.0f
#define NL_OFZ 20000.0f

void nl_init(const char *appdata);      /* na het laden van de assets (materialen) */
int  nl_pack_starts(void);
const char *nl_pack_start_name(int i);
void nl_begin_start(int i);              /* ingebouwd startpunt */
void nl_begin_postcode(const char *pc);  /* "1945AB": eerst het pakket, anders PDOK (op de achtergrond) */
void nl_end(void);
int  nl_active(void);
/* 1 = er is een startplek (tegel klaar): pos/yaw op een weg; 0 = nog bezig; -1 = mislukt (err) */
int  nl_spawn(V3 *pos, float *yaw, const char **err);
void nl_update(V3 player);               /* elke frame (hoofdthread): tegels aanvragen en uploaden */
void nl_prepare(const RCamera *cam);     /* grond onder de speler */
int  nl_blocked(float x, float z, float r);
const char *nl_street(float x, float z);
const char *nl_place(void);
int  nl_loading(void);                   /* aantal tegels dat nog laadt */
void nl_lights(RPointLight *out, int *n, int max, float night, V3 cam);
/* wegen in de buurt voor de kaarten: x0,z0,x1,z1,breedte,soort (0 auto, 1 fiets, 2 voet, 3 hoofdweg) */
int  nl_roads_near(float x, float z, float radius, float *out, int max);
int  nl_buildings_near(float x, float z, float radius, float *out, int max);   /* x0,z0,x1,z1 van gevelstukken */
void nl_stats(int *tiles, int *buildings, int *from_pack, int *from_cache, int *from_net);

#endif
