#include "vehicles.h"
#include "../assets/assets.h"
#include "../core/log.h"
#include "testscene.h"
#include "../audio/audio.h"
#include <SDL.h>
#include <stdlib.h>
#include <string.h>

#define MAX_VEH 48
#define MAX_PRIV 8
#define MAX_DEBRIS 24
#define NP ASSET_MAX_PARTS

typedef struct {
    int model, alive;
    V3 pos, vel;
    float yaw, yaw_rate, steer, wheel_rot, pitch, roll, lean, accel;
    int tune;                          /* BLOCK CUSTOMS 0..3 */
    float paint[3], dirt, damage, engine;
    int lights, brake_on, siren, ind;
    int priv;                         /* -1 of index in het privé-pakket (eigen meshes voor deuken) */
    int state[NP];                    /* 0 heel, 1 hangt, 2 eraf */
    float hp[NP], hang[NP];
    float smoke_t;
    int kinematic;                   /* deze frame door de AI gezet: niet nog eens verplaatsen */
} Veh;

typedef struct {
    int used, veh;
    int mesh[NP];                     /* eigen kopie per onderdeel */
    MeshData cpu[NP];
    int batch[NP];
} Priv;

typedef struct { int alive, batch; V3 pos, vel, spin; float ang[3]; float life; RInstance in; } Debris;

static struct {
    Veh v[MAX_VEH];
    int n;
    int shared[ASSET_MAX_MODELS][NP];   /* gedeelde batches per model/onderdeel (onbeschadigde voertuigen) */
    int wheel_batch[ASSET_MAX_MODELS];
    Priv priv[MAX_PRIV];
    Debris deb[MAX_DEBRIS];
    RInstance *tmp;
    RParticle part[512];
    int npart;
    int ready;
} VS;

static const AssetModel *M(const Veh *v) { return assets_model(v->model); }

static float ground_y(float x, float z) {
    float ax = fabsf(x), az = fabsf(z);
    if (z < -155 && z > -195 && ax < 30) return 0.12f;
    if (ax < 8.0f || az < 8.0f) return 0.03f;
    if (ax < 13.0f || az < 13.0f) return 0.15f;
    return 0.0f;
}

static int is_glass(const AssetModel *m, int p) { return strcmp(m->part_name[p], "GLASS") == 0; }
static int is_wheel(const AssetModel *m, int p) { return strcmp(m->part_name[p], "WHEEL") == 0; }
static int is_lod(const AssetModel *m, int p) { return strcmp(m->part_name[p], "SHELL_LOD1") == 0; }
static int lod_index(const AssetModel *m) { for (int p = 0; p < m->nparts; p++) if (is_lod(m, p)) return p; return -1; }
static int deformable(const AssetModel *m, int p) {
    const char *n = m->part_name[p];
    return !strncmp(n, "SHELL", 5) ? !is_lod(m, p) : (!strncmp(n, "HOOD", 4) || !strncmp(n, "TRUNK", 5) || !strncmp(n, "DOOR", 4) || !strncmp(n, "BUMPER", 6));
}
static int detachable(const AssetModel *m, int p) { return deformable(m, p) && strncmp(m->part_name[p], "SHELL", 5) != 0; }

void vehicles_init(void) {
    memset(&VS, 0, sizeof VS);
    for (int i = 0; i < assets_model_count(); i++) {
        const AssetModel *m = assets_model(i);
        for (int p = 0; p < NP; p++) VS.shared[i][p] = -1;
        VS.wheel_batch[i] = -1;
        if (!m || !m->vehicle) continue;
        for (int p = 0; p < m->nparts; p++) {
            if (m->part_mesh[p] < 0) continue;
            if (is_wheel(m, p)) VS.wheel_batch[i] = r_batch_dynamic(m->part_mesh[p], MAX_VEH * 4, R_PASS_ALL);
            else VS.shared[i][p] = r_batch_dynamic(m->part_mesh[p], MAX_VEH, is_glass(m, p) ? R_PASS_FORWARD : R_PASS_ALL);
        }
    }
    VS.tmp = (RInstance *)calloc(MAX_VEH * 4, sizeof(RInstance));
    for (int k = 0; k < MAX_PRIV; k++) VS.priv[k].used = 0;
    VS.ready = 1;
}

int vehicles_spawn(const char *model, V3 pos, float yaw, const float paint[3]) {
    int mi = assets_find_model(model);
    if (mi < 0 || VS.n >= MAX_VEH || !VS.ready) return -1;
    Veh *v = &VS.v[VS.n];
    memset(v, 0, sizeof *v);
    v->model = mi;
    v->alive = 1;
    v->pos = pos;
    v->pos.y = ground_y(pos.x, pos.z);
    v->yaw = yaw;
    v->engine = 1.0f;
    v->priv = -1;
    for (int p = 0; p < NP; p++) v->hp[p] = 1.0f;
    memcpy(v->paint, paint, sizeof v->paint);
    v->dirt = 0.15f;
    return VS.n++;
}

/* ------------------------------------------------------------------ hulpjes */
static V3 fwd_of(float yaw) { return v3(sinf(yaw), 0, cosf(yaw)); }
static V3 right_of(float yaw) { return v3(-cosf(yaw), 0, sinf(yaw)); }
static M4 veh_matrix(const Veh *v) {
    M4 m = m4_mul(m4_translate(v->pos), m4_rot_y(v->yaw));
    M4 tilt = m4_mul(m4_trs_q(v3(0, 0, 0), q_axis(v3(1, 0, 0), v->pitch), v3(1, 1, 1)),
                     m4_trs_q(v3(0, 0, 0), q_axis(v3(0, 0, 1), v->roll + v->lean), v3(1, 1, 1)));
    return m4_mul(m, tilt);
}
static V3 to_local(const Veh *v, V3 w) {
    V3 d = v3sub(w, v->pos);
    float c = cosf(v->yaw), s = sinf(v->yaw);
    return v3(c * d.x - s * d.z, d.y, s * d.x + c * d.z);
}
static V3 dir_local(const Veh *v, V3 d) {
    float c = cosf(v->yaw), s = sinf(v->yaw);
    return v3(c * d.x - s * d.z, d.y, s * d.x + c * d.z);
}

static void bbox(const MeshData *md, V3 *mn, V3 *mx) {
    *mn = v3(1e9f, 1e9f, 1e9f);
    *mx = v3(-1e9f, -1e9f, -1e9f);
    for (int i = 0; i < md->nv; i++) {
        const float *p = md->v[i].p;
        *mn = v3(fminf(mn->x, p[0]), fminf(mn->y, p[1]), fminf(mn->z, p[2]));
        *mx = v3(fmaxf(mx->x, p[0]), fmaxf(mx->y, p[1]), fmaxf(mx->z, p[2]));
    }
}

/* scharnier-transformatie van een hangend onderdeel (in voertuigruimte) */
static M4 hinge(const AssetModel *m, int p, float ang) {
    if (ang == 0.0f || !m->part_cpu[p]) return m4_identity();
    V3 mn, mx;
    bbox(m->part_cpu[p], &mn, &mx);
    const char *n = m->part_name[p];
    V3 piv;
    Quat q;
    if (!strncmp(n, "DOOR", 4)) {                 /* scharnier aan de voorkant, verticaal */
        float side = (mn.x + mx.x) > 0 ? 1.0f : -1.0f;
        piv = v3(side > 0 ? mx.x : mn.x, (mn.y + mx.y) * 0.5f, mx.z);
        q = q_axis(v3(0, 1, 0), -side * ang);
    } else if (!strncmp(n, "HOOD", 4)) {          /* motorkap klapt open aan de voorruit-kant */
        piv = v3(0, mx.y, mn.z);
        q = q_axis(v3(1, 0, 0), -ang);
    } else if (!strncmp(n, "TRUNK", 5)) {
        piv = v3(0, mx.y, mx.z);
        q = q_axis(v3(1, 0, 0), ang);
    } else {                                      /* bumper hangt aan één kant naar beneden */
        piv = v3(mx.x, mx.y, (mn.z + mx.z) * 0.5f);
        q = q_axis(v3(0, 0, 1), -ang * 0.5f);
    }
    return m4_mul(m4_translate(piv), m4_mul(m4_trs_q(v3(0, 0, 0), q, v3(1, 1, 1)), m4_translate(v3scale(piv, -1))));
}

static void recompute_normals(MeshData *md) {
    float *acc = (float *)calloc((size_t)md->nv * 3, sizeof(float));
    for (int i = 0; i + 2 < md->ni; i += 3) {
        float *a = md->v[md->idx[i]].p, *b = md->v[md->idx[i + 1]].p, *c = md->v[md->idx[i + 2]].p;
        V3 n = v3cross(v3(b[0] - a[0], b[1] - a[1], b[2] - a[2]), v3(c[0] - a[0], c[1] - a[1], c[2] - a[2]));
        for (int k = 0; k < 3; k++) {
            float *o = acc + md->idx[i + k] * 3;
            o[0] += n.x; o[1] += n.y; o[2] += n.z;
        }
    }
    for (int i = 0; i < md->nv; i++) {
        V3 n = v3norm(v3(acc[i * 3], acc[i * 3 + 1], acc[i * 3 + 2]));
        if (v3len(n) > 0.5f) { md->v[i].n[0] = n.x; md->v[i].n[1] = n.y; md->v[i].n[2] = n.z; }
    }
    free(acc);
}

static int get_priv(int id) {
    Veh *v = &VS.v[id];
    if (v->priv >= 0) return v->priv;
    const AssetModel *m = M(v);
    for (int k = 0; k < MAX_PRIV; k++) {
        Priv *pr = &VS.priv[k];
        if (pr->used) continue;
        pr->used = 1;
        pr->veh = id;
        for (int p = 0; p < NP; p++) { pr->mesh[p] = -1; pr->batch[p] = -1; }
        for (int p = 0; p < m->nparts; p++) {
            if (!deformable(m, p) || !m->part_cpu[p]) continue;
            md_copy(&pr->cpu[p], m->part_cpu[p]);
            pr->mesh[p] = r_mesh_add(&pr->cpu[p]);
            pr->batch[p] = r_batch_dynamic(pr->mesh[p], 1, R_PASS_ALL);
        }
        v->priv = k;
        return k;
    }
    return -1;   /* geen plek meer: dit voertuig kan nog wel krassen en barsten, maar geen deuken */
}

static void spawn_particle(V3 p, V3 vel, float size, float life, int fire) {
    if (VS.npart >= 512) return;
    RParticle *q = &VS.part[VS.npart++];
    q->pos[0] = p.x; q->pos[1] = p.y; q->pos[2] = p.z;
    q->size = size;
    q->vel[0] = vel.x; q->vel[1] = vel.y; q->vel[2] = vel.z;
    q->life = life;
    q->age = 0;
    q->kind = (float)fire;
}

void vehicles_hit(int id, V3 wp, V3 dir, float strength) {
    if (id < 0 || id >= VS.n || strength <= 0.02f) return;
    Veh *v = &VS.v[id];
    const AssetModel *m = M(v);
    strength = fminf(strength, 1.5f);
    if (strength > 0.08f) audio_impact(wp, strength);
    v->damage = fminf(1.0f, v->damage + strength * 0.22f);
    V3 lp = to_local(v, wp);
    V3 ld = v3norm(dir_local(v, dir));
    if (lp.z > m->vdim[0] * 0.2f) v->engine -= strength * 0.35f;   /* voorkant = motor */
    else v->engine -= strength * 0.08f;
    int k = strcmp(m->vtype, "car") == 0 ? get_priv(id) : -1;
    float R = 0.45f + 0.35f * strength;
    for (int p = 0; p < m->nparts; p++) {
        if (!deformable(m, p)) continue;
        V3 mn, mx;
        bbox(m->part_cpu[p], &mn, &mx);
        V3 cl = v3(clampf(lp.x, mn.x, mx.x), clampf(lp.y, mn.y, mx.y), clampf(lp.z, mn.z, mx.z));
        float dist = v3len(v3sub(cl, lp));
        if (dist < R) {
            v->hp[p] -= strength * (1.0f - dist / R) * 1.1f;
            if (detachable(m, p)) {
                if (v->hp[p] < 0.45f && v->state[p] == 0) { v->state[p] = 1; v->hang[p] = 0.15f + 0.3f * (0.45f - v->hp[p]); }
                if (v->hp[p] < 0.0f && v->state[p] < 2) {
                    /* eraf: wordt een los brokstuk */
                    v->state[p] = 2;
                    for (int d = 0; d < MAX_DEBRIS; d++) {
                        Debris *db = &VS.deb[d];
                        if (db->alive) continue;
                        memset(db, 0, sizeof *db);
                        db->alive = 1;
                        db->life = 30.0f;
                        V3 c = v3scale(v3add(mn, mx), 0.5f);
                        M4 vm = veh_matrix(v);
                        db->pos = m4_mulp(vm, c);
                        db->vel = v3add(v->vel, v3add(v3scale(dir, -strength * 3.0f), v3(0, 2.0f + strength * 2.0f, 0)));
                        db->spin = v3(strength * 4.0f, strength * 3.0f, strength * 2.0f);
                        db->ang[1] = v->yaw;
                        int mesh = (k >= 0 && VS.priv[k].mesh[p] >= 0) ? VS.priv[k].mesh[p] : m->part_mesh[p];
                        db->batch = r_batch_dynamic(mesh, 1, R_PASS_ALL);
                        db->in.albedo[0] = v->paint[0]; db->in.albedo[1] = v->paint[1]; db->in.albedo[2] = v->paint[2];
                        db->in.rough = v->dirt;
                        db->in.metal = v->damage;
                        db->in.pattern = 8.0f;
                        db->in.ao = 1.0f;
                        /* in modelruimte: het brokstuk draait om zijn eigen midden */
                        db->in.emis_color[0] = c.x; db->in.emis_color[1] = c.y; db->in.emis_color[2] = c.z;
                        break;
                    }
                }
            }
        }
        if (k < 0 || VS.priv[k].mesh[p] < 0) continue;
        /* deuk: vertices rond het inslagpunt duwen naar binnen (begrensd t.o.v. het origineel) */
        MeshData *md = &VS.priv[k].cpu[p];
        const MeshData *orig = m->part_cpu[p];
        int changed = 0;
        for (int i = 0; i < md->nv; i++) {
            float *q = md->v[i].p;
            V3 d = v3sub(v3(q[0], q[1], q[2]), lp);
            float dd = v3len(d);
            if (dd > R) continue;
            float w = (1.0f - dd / R);
            w = w * w;
            float push = strength * 0.16f * w;
            q[0] += ld.x * push;
            q[1] += ld.y * push * 0.5f;
            q[2] += ld.z * push;
            /* niet verder dan 22 cm van de oorspronkelijke vorm */
            V3 off = v3(q[0] - orig->v[i].p[0], q[1] - orig->v[i].p[1], q[2] - orig->v[i].p[2]);
            float ol = v3len(off);
            if (ol > 0.22f) {
                off = v3scale(off, 0.22f / ol);
                q[0] = orig->v[i].p[0] + off.x; q[1] = orig->v[i].p[1] + off.y; q[2] = orig->v[i].p[2] + off.z;
            }
            /* kleine kreukels */
            q[1] += (float)((i * 2654435761u) % 1000) / 1000.0f * 0.006f * w * strength;
            changed = 1;
        }
        if (changed) {
            recompute_normals(md);
            r_mesh_update(VS.priv[k].mesh[p], md);
        }
    }
    v->engine = fmaxf(v->engine, -0.2f);
    /* vonken/stof bij de klap */
    for (int i = 0; i < 6; i++)
        spawn_particle(wp, v3((float)(i % 3 - 1) * 1.5f, 1.0f + i * 0.3f, (float)(i / 3) * 1.2f - 0.6f), 0.25f, 0.8f, 0);
}

/* ------------------------------------------------------------------ rijden */
void vehicles_drive(int id, const DriveInput *in, float dt) {
    if (id < 0 || id >= VS.n) return;
    Veh *v = &VS.v[id];
    const AssetModel *m = M(v);
    int car = strcmp(m->vtype, "car") == 0, bike = strcmp(m->vtype, "bike") == 0;
    float wb = fmaxf(0.8f, m->axle_f - m->axle_r);
    V3 f = fwd_of(v->yaw), r = right_of(v->yaw);
    float vf = v3dot(v->vel, f), vr = v3dot(v->vel, r);
    float top = bike ? 11.0f : (car ? (strstr(m->name, "kestrel") ? 68.0f : 52.0f) : 58.0f);
    float acc_max = bike ? 3.5f : (car ? (strstr(m->name, "kestrel") ? 9.5f : 7.0f) : 8.5f);
    float eng = clampf(v->engine + 0.4f, 0.15f, 1.0f);
    top *= 1.0f + 0.08f * v->tune;
    acc_max *= 1.0f + 0.15f * v->tune;
    float a = 0;
    v->brake_on = 0;
    if (in->throttle > 0.05f) a += in->throttle * acc_max * eng * (1.0f - clampf(vf / top, 0, 1)) * (vf < -0.5f ? 2.5f : 1.0f);
    if (in->brake > 0.05f) {
        if (vf > 0.6f) { a -= in->brake * 11.0f; v->brake_on = 1; }
        else a -= in->brake * acc_max * 0.6f * (1.0f - clampf(-vf / 9.0f, 0, 1));
    }
    a -= (0.0009f * vf * fabsf(vf) + 0.08f * vf);
    if (in->handbrake) { a -= clampf(vf, -1, 1) * 4.0f; v->brake_on = 1; }
    vf += a * dt;
    /* zijwaarts: grip (driften met de handrem of bij hoge snelheid en veel sturen) */
    float grip = in->handbrake ? 1.3f : (car ? 7.5f : 12.0f);
    vr *= expf(-grip * dt);
    float sp = fabsf(vf);
    float max_steer = lerpf(0.62f, 0.14f, clampf(sp / 45.0f, 0, 1)) * (bike ? 0.8f : 1.0f);
    v->steer += (in->steer * max_steer - v->steer) * (1.0f - expf(-dt * 8.0f));
    float yr = vf / wb * tanf(v->steer);
    if (in->handbrake && car) yr *= 1.7f;
    v->yaw_rate += (yr - v->yaw_rate) * (1.0f - expf(-dt * (in->handbrake ? 3.0f : 9.0f)));
    v->yaw += v->yaw_rate * dt;
    f = fwd_of(v->yaw);
    r = right_of(v->yaw);
    /* bij driften blijft een deel van de snelheid opzij (het achtereind breekt uit) */
    if (in->handbrake && car) vr += -v->yaw_rate * sp * 0.04f;
    V3 old_vel = v->vel;
    v->vel = v3add(v3scale(f, vf), v3scale(r, vr));
    v->accel = a;
    float lat = v->yaw_rate * vf;
    if (car) {
        v->pitch += (clampf(-a * 0.006f, -0.06f, 0.06f) - v->pitch) * (1.0f - expf(-dt * 6.0f));
        v->roll += (clampf(-lat * 0.006f, -0.07f, 0.07f) - v->roll) * (1.0f - expf(-dt * 6.0f));
    } else {
        float lean = clampf(atanf(lat / 9.81f), -0.75f, 0.75f);
        v->lean += (-lean - v->lean) * (1.0f - expf(-dt * 5.0f));
    }
    if (in->lights_toggle) v->lights ^= 1;
    if (in->siren_toggle && strstr(m->name, "interceptor")) v->siren ^= 1;
    v->ind = in->steer < -0.5f ? 1 : (in->steer > 0.5f ? 2 : 0);
    (void)old_vel;
    v->dirt = fminf(0.9f, v->dirt + sp * dt * 0.00015f);
}

static void collide(int id, float dt) {
    Veh *v = &VS.v[id];
    const AssetModel *m = M(v);
    float hl = m->vdim[0] * 0.5f, hw = fmaxf(0.25f, m->vdim[1] * 0.5f);
    V3 f = fwd_of(v->yaw), r = right_of(v->yaw);
    static const float S[8][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int i = 0; i < 8; i++) {
        V3 p = v3add(v->pos, v3add(v3scale(f, S[i][0] * hl), v3scale(r, S[i][1] * hw)));
        if (!testscene_blocked(p.x, p.z, 0.05f)) continue;
        /* botsing: terugzetten en de snelheid in de richting van de muur weghalen */
        V3 n = v3norm(v3sub(v->pos, p));
        n.y = 0;
        n = v3norm(n);
        float vin = -v3dot(v->vel, n);
        if (vin > 0) {
            float impact = vin;
            v->vel = v3add(v->vel, v3scale(n, vin * 1.35f));
            v->vel = v3scale(v->vel, 0.75f);
            if (impact > 2.5f) vehicles_hit(id, v3add(p, v3(0, 0.55f, 0)), v3scale(n, 1.0f), (impact - 2.0f) / 14.0f);
        }
        v->pos = v3add(v->pos, v3scale(n, 0.05f + 0.6f * dt));
    }
    /* andere voertuigen */
    for (int j = 0; j < VS.n; j++) {
        if (j == id) continue;
        Veh *o = &VS.v[j];
        float rr = (m->vdim[0] + M(o)->vdim[0]) * 0.32f;
        V3 d = v3sub(v->pos, o->pos);
        d.y = 0;
        float dl = v3len(d);
        if (dl > rr || dl < 1e-3f) continue;
        V3 n = v3scale(d, 1.0f / dl);
        float rel = v3dot(v3sub(o->vel, v->vel), n);
        v->pos = v3add(v->pos, v3scale(n, (rr - dl) * 0.5f));
        o->pos = v3sub(o->pos, v3scale(n, (rr - dl) * 0.5f));
        if (rel > 0) {
            float mi = m->mass, mj = M(o)->mass;
            float jimp = rel * 1.3f / (1.0f / mi + 1.0f / mj);
            v->vel = v3add(v->vel, v3scale(n, jimp / mi));
            o->vel = v3sub(o->vel, v3scale(n, jimp / mj));
            if (rel > 2.5f) {
                V3 cp = v3add(o->pos, v3scale(n, dl * 0.5f));
                cp.y += 0.6f;
                vehicles_hit(id, cp, v3scale(n, -1), (rel - 2.0f) / 14.0f);
                vehicles_hit(j, cp, n, (rel - 2.0f) / 14.0f);
            }
        }
    }
}

void vehicles_update(float dt) {
    for (int i = 0; i < VS.n; i++) {
        Veh *v = &VS.v[i];
        /* uitrollen als niemand rijdt (vehicles_drive zet de snelheid zelf) */
        if (!v->kinematic) v->pos = v3add(v->pos, v3scale(v->vel, dt));
        else if (v->engine > 0.3f) v->vel = v3scale(v->vel, 1.0f);
        v->kinematic = 0;
        float gy = ground_y(v->pos.x, v->pos.z);
        v->pos.y += (gy - v->pos.y) * (1.0f - expf(-dt * 12.0f));
        collide(i, dt);
        float sp = v3dot(v->vel, fwd_of(v->yaw));
        v->wheel_rot += sp / fmaxf(0.1f, M(v)->wheel_r) * dt;
        /* rook en vuur bij motorschade */
        if (v->engine < 0.5f) {
            v->smoke_t -= dt;
            if (v->smoke_t <= 0) {
                const AssetModel *m = M(v);
                V3 hood = v3add(v->pos, v3add(v3scale(fwd_of(v->yaw), m->vdim[0] * 0.33f), v3(0, m->vdim[2] * 0.55f, 0)));
                int fire = v->engine < 0.12f;
                spawn_particle(hood, v3(0.3f * sinf(v->smoke_t * 7.0f), 1.2f, 0.2f), fire ? 0.5f : 0.7f, fire ? 1.0f : 3.0f, fire);
                if (fire) spawn_particle(hood, v3(0, 1.8f, 0), 0.9f, 2.5f, 0);
                v->smoke_t = v->engine < 0.12f ? 0.05f : 0.12f;
            }
        }
    }
    /* brokstukken: vallen, stuiteren en glijden */
    for (int d = 0; d < MAX_DEBRIS; d++) {
        Debris *db = &VS.deb[d];
        if (!db->alive) continue;
        db->vel.y -= 9.81f * dt;
        db->pos = v3add(db->pos, v3scale(db->vel, dt));
        float gy = ground_y(db->pos.x, db->pos.z) + 0.05f;
        if (db->pos.y < gy) {
            db->pos.y = gy;
            db->vel.y = -db->vel.y * 0.25f;
            db->vel.x *= 0.8f;
            db->vel.z *= 0.8f;
            db->spin = v3scale(db->spin, 0.7f);
        }
        for (int k = 0; k < 3; k++) db->ang[k] += (&db->spin.x)[k] * dt;
    }
    /* deeltjes */
    for (int i = 0; i < VS.npart;) {
        RParticle *q = &VS.part[i];
        q->age += dt;
        if (q->age >= q->life) { VS.part[i] = VS.part[--VS.npart]; continue; }
        for (int k = 0; k < 3; k++) q->pos[k] += q->vel[k] * dt;
        q->vel[1] += (q->kind > 0.5f ? 0.8f : 0.3f) * dt;
        q->size += dt * (q->kind > 0.5f ? 0.1f : 0.5f);
        i++;
    }
}

/* ------------------------------------------------------------------ tekenen */
void vehicles_prepare(const RCamera *cam, float night) {
    if (!VS.ready) return;
    int cnt[ASSET_MAX_MODELS][NP];
    int wcnt[ASSET_MAX_MODELS];
    memset(cnt, 0, sizeof cnt);
    memset(wcnt, 0, sizeof wcnt);
    static RInstance lists[ASSET_MAX_MODELS][NP][MAX_VEH];
    static RInstance wheels[ASSET_MAX_MODELS][MAX_VEH * 4];
    for (int i = 0; i < VS.n; i++) {
        Veh *v = &VS.v[i];
        const AssetModel *m = M(v);
        V3 rel = v3sub(v->pos, cam->pos);
        float dist = v3len(rel);
        if (dist > 350.0f) continue;
        Priv *pr0 = v->priv >= 0 ? &VS.priv[v->priv] : NULL;
        /* achter de camera en niet dichtbij: overslaan (schaduw van zo'n auto valt zelden in beeld) */
        V3 cf = v3(-cam->view.m[2], -cam->view.m[6], -cam->view.m[10]);
        if (!pr0 && dist > 18.0f && v3dot(rel, cf) < -6.0f) continue;
        int lodp = lod_index(m), far = !pr0 && dist > 45.0f && lodp >= 0;   /* ver weg: één eenvoudig model */
        M4 vm = veh_matrix(v);
        RInstance in;
        memset(&in, 0, sizeof in);
        in.albedo[0] = v->paint[0]; in.albedo[1] = v->paint[1]; in.albedo[2] = v->paint[2];
        in.rough = v->dirt;
        in.metal = v->damage;
        in.pattern = 8.0f;
        in.ao = 1.0f;
        in.emissive = (float)((v->lights || night > 0.5f ? 1 : 0) + (v->brake_on ? 2 : 0) + (v->ind == 1 ? 4 : 0) + (v->ind == 2 ? 8 : 0) + (v->siren ? 16 : 0));
        in.seed = (float)(i * 7 % 97);
        Priv *pr = v->priv >= 0 ? &VS.priv[v->priv] : NULL;
        for (int p = 0; p < m->nparts; p++) {
            if (is_wheel(m, p) || v->state[p] == 2) continue;
            if (far ? (p != lodp && strncmp(m->part_name[p], "BUMPER", 6) != 0) : is_lod(m, p)) continue;
            in.model = m4_mul(vm, hinge(m, p, v->state[p] == 1 ? v->hang[p] : 0.0f));
            if (pr && pr->batch[p] >= 0) { r_batch_update(pr->batch[p], &in, 1); continue; }
            if (cnt[v->model][p] < MAX_VEH) lists[v->model][p][cnt[v->model][p]++] = in;
        }
        /* wielen: draaien, voorwielen sturen, linkerkant gespiegeld */
        if (VS.wheel_batch[v->model] >= 0) {
            float wx[4] = {m->track, -m->track, m->track, -m->track};
            float wz[4] = {m->axle_f, m->axle_f, m->axle_r, m->axle_r};
            int nw = strcmp(m->vtype, "car") == 0 ? 4 : 2;
            for (int w = 0; w < nw; w++) {
                int wi = nw == 4 ? w : w * 2;
                float st = wi < 2 ? v->steer : 0.0f;
                M4 t = m4_translate(v3(wx[wi], m->wheel_r, wz[wi]));
                Quat q = q_mul(q_axis(v3(0, 1, 0), st + (wx[wi] < 0 ? SGB_PI : 0.0f)), q_axis(v3(1, 0, 0), (wx[wi] < 0 ? -1.0f : 1.0f) * v->wheel_rot));
                RInstance wi_in = in;
                wi_in.model = m4_mul(vm, m4_mul(t, m4_trs_q(v3(0, 0, 0), q, v3(1, 1, 1))));
                if (wcnt[v->model] < MAX_VEH * 4) wheels[v->model][wcnt[v->model]++] = wi_in;
            }
        }
    }
    for (int mi = 0; mi < assets_model_count(); mi++) {
        const AssetModel *m = assets_model(mi);
        if (!m || !m->vehicle) continue;
        for (int p = 0; p < m->nparts; p++)
            if (VS.shared[mi][p] >= 0) r_batch_update(VS.shared[mi][p], lists[mi][p], cnt[mi][p]);
        if (VS.wheel_batch[mi] >= 0) r_batch_update(VS.wheel_batch[mi], wheels[mi], wcnt[mi]);
    }
    for (int d = 0; d < MAX_DEBRIS; d++) {
        Debris *db = &VS.deb[d];
        if (!db->alive || db->batch < 0) continue;
        V3 c = v3(db->in.emis_color[0], db->in.emis_color[1], db->in.emis_color[2]);
        Quat q = q_mul(q_axis(v3(0, 1, 0), db->ang[1]), q_mul(q_axis(v3(1, 0, 0), db->ang[0]), q_axis(v3(0, 0, 1), db->ang[2])));
        RInstance in = db->in;
        in.emis_color[0] = in.emis_color[1] = in.emis_color[2] = 0;
        in.model = m4_mul(m4_translate(db->pos), m4_mul(m4_trs_q(v3(0, 0, 0), q, v3(1, 1, 1)), m4_translate(v3scale(c, -1))));
        r_batch_update(db->batch, &in, 1);
    }
}

int vehicles_particles(const RParticle **p) { *p = VS.part; return VS.npart; }

void vehicles_lights(RPointLight *out, int *n, int max, float night) {
    for (int i = 0; i < VS.n && *n < max; i++) {
        Veh *v = &VS.v[i];
        const AssetModel *m = M(v);
        V3 f = fwd_of(v->yaw);
        int lights_on = v->lights || night > 0.5f;
        if (lights_on && *n < max) {
            V3 p = v3add(v->pos, v3add(v3scale(f, m->vdim[0] * 0.5f + 4.0f), v3(0, 0.9f, 0)));
            RPointLight *l = &out[(*n)++];
            l->pos[0] = p.x; l->pos[1] = p.y; l->pos[2] = p.z;
            l->radius = 14.0f;
            l->color[0] = 1.0f; l->color[1] = 0.95f; l->color[2] = 0.85f;
            l->intensity = 70.0f;
        }
        if ((v->brake_on || lights_on) && *n < max) {
            V3 p = v3add(v->pos, v3add(v3scale(f, -m->vdim[0] * 0.5f - 0.6f), v3(0, 0.8f, 0)));
            RPointLight *l = &out[(*n)++];
            l->pos[0] = p.x; l->pos[1] = p.y; l->pos[2] = p.z;
            l->radius = 4.0f;
            l->color[0] = 1.0f; l->color[1] = 0.05f; l->color[2] = 0.03f;
            l->intensity = v->brake_on ? 20.0f : 5.0f;
        }
        if (v->siren && *n < max) {
            float t = fmodf((float)SDL_GetTicks() / 1000.0f * 1.6f, 1.0f);
            V3 p = v3add(v->pos, v3(0, m->vdim[2] + 0.4f, 0));
            RPointLight *l = &out[(*n)++];
            l->pos[0] = p.x; l->pos[1] = p.y; l->pos[2] = p.z;
            l->radius = 18.0f;
            l->color[0] = t < 0.5f ? 1.0f : 0.1f; l->color[1] = 0.1f; l->color[2] = t < 0.5f ? 0.1f : 1.0f;
            l->intensity = 60.0f;
        }
        if (v->engine < 0.12f && *n < max) {   /* vuur */
            V3 p = v3add(v->pos, v3add(v3scale(f, m->vdim[0] * 0.33f), v3(0, m->vdim[2] * 0.7f, 0)));
            RPointLight *l = &out[(*n)++];
            l->pos[0] = p.x; l->pos[1] = p.y; l->pos[2] = p.z;
            l->radius = 9.0f;
            l->color[0] = 1.0f; l->color[1] = 0.45f; l->color[2] = 0.1f;
            l->intensity = 40.0f + 20.0f * sinf((float)SDL_GetTicks() * 0.03f);
        }
    }
}

int vehicles_nearest(V3 pos, float maxd) {
    int best = -1;
    float bd = maxd;
    for (int i = 0; i < VS.n; i++) {
        float d = v3len(v3sub(VS.v[i].pos, pos));
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* achtervolgcamera: richting en afstand vloeiend (onafhankelijk van de framerate), iets verder weg en
 * lager bij hoge snelheid, en niet door gebouwen heen. *fov_add = extra beeldhoek bij snelheid. */
void vehicles_camera(int id, float dt, V3 *pos, V3 *at, float *fov_add) {
    Veh *v = &VS.v[id];
    const AssetModel *m = M(v);
    static V3 smooth_dir = {0, 0, 1};
    static float smooth_sp = 0, last_id = -1;
    if ((float)id != last_id) { smooth_dir = fwd_of(v->yaw); smooth_sp = 0; last_id = (float)id; }
    V3 f = fwd_of(v->yaw);
    float sp = v3len(v->vel);
    V3 want = sp > 2.0f ? v3norm(v3add(v3scale(f, 0.75f), v3scale(v3norm(v->vel), 0.25f))) : f;
    smooth_dir = v3norm(v3lerp(smooth_dir, want, 1.0f - expf(-dt * 4.0f)));
    smooth_sp += (sp - smooth_sp) * (1.0f - expf(-dt * 2.0f));
    int car = strcmp(m->vtype, "car") == 0;
    float k = clampf(smooth_sp / 50.0f, 0.0f, 1.0f);
    float dist = (car ? 6.3f : 4.2f) + k * 1.6f;
    float hgt = (car ? 2.25f : 1.9f) - k * 0.35f;
    V3 base = v3add(v->pos, v3(0, 1.0f, 0));
    V3 p = v3add(v3sub(v->pos, v3scale(smooth_dir, dist)), v3(0, hgt, 0));
    /* niet in een gebouw: stapjes vanaf de auto naar achteren */
    for (int s = 1; s <= 10; s++) {
        V3 q = v3lerp(base, p, s / 10.0f);
        if (testscene_blocked(q.x, q.z, 0.3f)) { p = v3lerp(base, p, (s - 1) / 10.0f); p.y = fmaxf(p.y, base.y + 0.6f); break; }
    }
    *pos = p;
    *at = v3add(v->pos, v3add(v3scale(smooth_dir, 4.0f + k * 3.0f), v3(0, 1.0f, 0)));
    if (fov_add) *fov_add = k * 0.16f;   /* tot ongeveer 9 graden wijder bij topsnelheid */
}

V3 vehicles_pos(int id) { return VS.v[id].pos; }
float vehicles_yaw(int id) { return VS.v[id].yaw; }
int vehicles_tune(int id, int level) {
    if (id < 0 || id >= VS.n) return 0;
    if (level >= 0) VS.v[id].tune = level > 3 ? 3 : level;
    return VS.v[id].tune;
}

float vehicles_speed(int id) { return v3dot(VS.v[id].vel, fwd_of(VS.v[id].yaw)); }
const char *vehicles_type(int id) { return M(&VS.v[id])->vtype; }
float vehicles_damage(int id) { return VS.v[id].damage; }
int vehicles_count(void) { return VS.n; }

void vehicles_teleport(int id, V3 pos, float yaw) {
    if (id < 0 || id >= VS.n) return;
    Veh *v = &VS.v[id];
    v->pos = pos;
    v->pos.y = ground_y(pos.x, pos.z);
    v->yaw = yaw;
    v->vel = v3(0, 0, 0);
}

void vehicles_set_ai(int id, V3 pos, float yaw, float speed, int braking) {
    if (id < 0 || id >= VS.n) return;
    Veh *v = &VS.v[id];
    if (v->engine < 0.05f) return;   /* kapot: blijft staan */
    float dy = yaw - v->yaw;
    while (dy > SGB_PI) dy -= 2 * SGB_PI;
    while (dy < -SGB_PI) dy += 2 * SGB_PI;
    v->steer = clampf(dy * 8.0f, -0.6f, 0.6f);
    v->pos.x = pos.x;
    v->pos.z = pos.z;
    v->yaw = yaw;
    v->vel = v3scale(fwd_of(yaw), speed);
    v->brake_on = braking;
    v->kinematic = 1;
}

void vehicles_set_siren(int id, int on) { if (id >= 0 && id < VS.n) VS.v[id].siren = on; }
V3 vehicles_velocity(int id) { return VS.v[id].vel; }

void vehicles_repair(int id, const float paint[3]) {
    if (id < 0 || id >= VS.n) return;
    Veh *v = &VS.v[id];
    const AssetModel *m = M(v);
    v->damage = 0;
    v->engine = 1.0f;
    v->dirt = 0.05f;
    if (paint) memcpy(v->paint, paint, sizeof v->paint);
    for (int p = 0; p < NP; p++) { v->state[p] = 0; v->hp[p] = 1.0f; v->hang[p] = 0; }
    if (v->priv >= 0) {
        Priv *pr = &VS.priv[v->priv];
        for (int p = 0; p < m->nparts; p++) {
            if (pr->mesh[p] < 0 || !m->part_cpu[p]) continue;
            memcpy(pr->cpu[p].v, m->part_cpu[p]->v, sizeof(Vtx) * (size_t)m->part_cpu[p]->nv);
            r_mesh_update(pr->mesh[p], &pr->cpu[p]);
        }
    }
}

float vehicles_slip(int id) {
    Veh *v = &VS.v[id];
    float sp = v3len(v->vel);
    return sp > 3.0f ? fabsf(v3dot(v->vel, right_of(v->yaw))) / sp : 0.0f;
}
float vehicles_throttle_hint(int id) { return clampf(VS.v[id].accel / 6.0f, 0, 1); }
