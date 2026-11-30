/* Mensen in de wereld: de speler (third person / first person) en voetgangers.
 * Elk personage: lichaamstype (glb), kapsel, huidtint, kleding (shirt/broek/schoenen), oogkleur, loopstijl. */
#ifndef SGB_PEOPLE_H
#define SGB_PEOPLE_H

#include "../core/sgb_math.h"
#include "../render/renderer.h"

typedef struct {
    float move_x, move_z;    /* -1..1 (vooruit = +z) t.o.v. de camera */
    int run, sprint, jump;
    float look_dx, look_dy;  /* muis */
    int aim, aim_two;         /* richten met een wapen */
} PlayerInput;

void people_init(int pedestrians);
void people_update(float dt, const PlayerInput *in);
void people_prepare(const RCamera *cam);      /* LOD, culling, bot-matrices: vóór r_render */
/* camera achter (of in) de speler */
void people_camera(int first_person, V3 *pos, V3 *at);
void people_place_player(V3 pos, float yaw, int style, int idle);
int  people_player_style(void);
void people_set_player_style(int s);
V3   people_player_pos(void);
int  people_count(void);
/* speler zit op/in een voertuig: positie van de heupen-basis en richting; ride = AnimState.ride (0 = uitstappen) */
void people_set_ride(int ride, V3 pos, float yaw, float speed, float lean);
/* een voertuig (positie, snelheid, halve lengte): voetgangers schrikken/rennen weg; geeft het aantal aangereden mensen */
int  people_vehicle_threat(V3 pos, V3 vel, float half_len);

int  people_hit_test(V3 p, float r);          /* index (> 0) van een geraakte voetganger, 0 = niemand */
void people_shot(int idx, V3 dir, float dmg);
int  people_near(V3 p, float r);
V3   people_player_hand_pos(void);
M4   people_player_hand_matrix(void);
int  people_player_visible(void);
V3   people_aim_dir(void);                    /* richting van de camera (voor schieten) */
void people_spawn_static(V3 pos, float yaw, int seed);   /* stilstaand persoon (verkoper) */
/* vijand: loopt naar de speler, richt en schiet (schade aan de speler); neer na een treffer */
int  people_spawn_hostile(V3 pos, int seed);
int  people_hostiles_left(void);
void people_clear_hostiles(void);

#endif
