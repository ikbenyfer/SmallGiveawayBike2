/* Testscène van mijlpaal 1 (wordt op een achtergrondthread gebouwd). */
#ifndef SGB_TESTSCENE_H
#define SGB_TESTSCENE_H

#include "../render/renderer.h"

void testscene_start(void);       /* start de bouw op een achtergrondthread */
int  testscene_ready(void);       /* klaar met bouwen? (blokkeert nooit) */
void testscene_upload(void);      /* naar de GPU (hoofdthread, na ready) */
int  testscene_lamp_count(void);
int  testscene_blocked(float x, float z, float r);
int  testscene_footprints(float *out, int max);   /* x, z, halve breedte, halve diepte per gebouw */   /* botst een cirkel met een gebouw? */
/* per frame: LOD-keuze en culling van de gebouwen (na upload) */
void testscene_update(const RCamera *cam, float shadow_dist);
/* tod: 0 = dag, 1 = schemer, 2 = nacht (vloeiend daartussen) */
void testscene_lighting(float tod, RLighting *L);
const RPointLight *testscene_lights(float night, int *n);

#endif
