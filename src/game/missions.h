/* Missies van v0.1.0 met korte cutscenes in de engine (camera, ondertitels, stemmen, scherptediepte):
 *  1 EERSTE RIT    - fietskoerier (tutorial): fiets pakken, pakket ophalen, op tijd bezorgen
 *  2 STRAATRACE    - race tegen 3 tegenstanders door de checkpoints
 *  3 ACHTERVOLGING - Rico vlucht met de auto; klemrijden tot zijn auto stuk is, binnen de tijd */
#ifndef SGB_MISSIONS_H
#define SGB_MISSIONS_H

#include "../render/renderer.h"

typedef struct {
    int active;          /* missie bezig (incl. cutscene) */
    int cutscene;        /* 1 = camera wordt door de missie gestuurd */
    V3 cam_pos, cam_at;  /* cutscene-camera */
    const char *speaker, *line;   /* ondertitel */
    const char *objective;
    float timer;         /* > 0: aftellen in beeld */
    int want_vehicle;    /* voertuig dat de speler moet gebruiken (-1 = geen) */
    int force_player_veh;/* zet de speler meteen in dit voertuig (race) */
} MissionView;

void missions_init(const char *voice_dir);
/* player_veh = voertuig van de speler (-1 = te voet); use = E */
void missions_update(float dt, V3 player, int player_veh, int use);
const MissionView *missions_view(void);
int  missions_particles(RParticle *out, int max);    /* gloeiende markeringen */
void missions_markers(V3 *out, int *colors, int *n, int max);   /* voor de kaart */
void missions_skip_cutscene(void);
int  missions_done_mask(void);
void missions_set_done_mask(int m);
const char *missions_result(void);                   /* "MISSIE GESLAAGD" e.d. (kort in beeld) */
/* voor screenshots: missie direct starten (bij index) */
void missions_debug_start(int idx);

#endif
