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

#endif
