/* Voertuigen: auto's, motor en fietsen. Arcade-rijmodel (gewicht, overhellen, remmen, driften),
 * schade (deuken in de carrosserie, krassen, ruiten die barsten en breken, panelen die loshangen of afvallen,
 * rook en vuur), lichten (koplampen, remlichten, knipperlichten, zwaailicht). */
#ifndef SGB_VEHICLES_H
#define SGB_VEHICLES_H

#include "../core/sgb_math.h"
#include "../render/renderer.h"

typedef struct {
    float throttle, brake, steer;   /* -1..1 */
    int handbrake, horn, lights_toggle, siren_toggle;
    float look_dx, look_dy;
} DriveInput;

void vehicles_init(void);
int  vehicles_spawn(const char *model, V3 pos, float yaw, const float paint[3]);
void vehicles_update(float dt);
void vehicles_drive(int id, const DriveInput *in, float dt);
void vehicles_prepare(const RCamera *cam, float night);
void vehicles_lights(RPointLight *out, int *n, int max, float night);
int  vehicles_nearest(V3 pos, float maxdist);
void vehicles_camera(int id, float dt, V3 *pos, V3 *at, float *fov_add);
V3   vehicles_pos(int id);
float vehicles_yaw(int id);
float vehicles_speed(int id);
const char *vehicles_type(int id);   /* "car", "motor", "bike" */
float vehicles_damage(int id);       /* 0..1 */
void vehicles_hit(int id, V3 world_point, V3 dir, float strength);   /* schade toebrengen (ook voor tests) */
int  vehicles_count(void);
void vehicles_teleport(int id, V3 pos, float yaw);
/* AI rijdt kinematisch over een pad: positie, richting en snelheid worden direct gezet */
void vehicles_set_ai(int id, V3 pos, float yaw, float speed, int braking);
void vehicles_set_siren(int id, int on);
V3   vehicles_velocity(int id);
int  vehicles_particles(const RParticle **p);
void vehicles_repair(int id, const float paint[3]);   /* BLOCK SPRAY */
int  vehicles_tune(int id, int level);   /* BLOCK CUSTOMS: level -1 = alleen opvragen */
float vehicles_slip(int id);           /* 0..1 zijwaarts schuiven (banden piepen) */
float vehicles_throttle_hint(int id);   /* rook, vuur, stof */

#endif
