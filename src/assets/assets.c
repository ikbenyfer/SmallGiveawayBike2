#include "assets.h"
#include "../core/jobs.h"
#include "../core/log.h"
#include "../core/util.h"
#include "../render/renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stb_image.h"
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

#define MAX_MATS 64

typedef struct {
    char name[32];
    float tile;
    unsigned char *px[3];   /* albedo, normal, orm (RGBA8, size x size) */
    int ok, uploaded;
} Mat;

typedef struct {
    char name[48];
    MeshData md[3];
    MeshData hair[ASSET_HAIRS];
    AssetSkel *skel;
    int human;
    int npart;
    char pname[ASSET_MAX_PARTS][16];
    MeshData part[ASSET_MAX_PARTS];
    int ok, uploaded;
} ModelJob;

static struct {
    int quality, size;
    Mat mat[MAX_MATS];
    int nmat;
    unsigned char *detail;
    int detail_size;
    ModelJob mj[ASSET_MAX_MODELS];
    AssetModel model[ASSET_MAX_MODELS];
    int nmodel;
    JobGroup jobs;
    int mats_begun, mats_done, upl_models;
    SDL_atomic_t done_units;
    int total_units;
} A;

/* ------------------------------------------------------------------ textures */
static unsigned char *load_rgba(const char *rel, int want) {
    char p[1024];
    int w, h, c;
    unsigned char *px = stbi_load(util_path(rel, p, sizeof p), &w, &h, &c, 4);
    if (!px) { log_msg("texture ontbreekt: %s", p); return NULL; }
    /* halveren tot de gewenste maat (lagere kwaliteit = minder videogeheugen) */
    while (w > want && w == h && w % 2 == 0) {
        int nw = w / 2;
        unsigned char *o = (unsigned char *)malloc((size_t)nw * nw * 4);
        for (int y = 0; y < nw; y++)
            for (int x = 0; x < nw; x++)
                for (int k = 0; k < 4; k++) {
                    int s = px[((2 * y) * w + 2 * x) * 4 + k] + px[((2 * y) * w + 2 * x + 1) * 4 + k] +
                            px[((2 * y + 1) * w + 2 * x) * 4 + k] + px[((2 * y + 1) * w + 2 * x + 1) * 4 + k];
                    o[(y * nw + x) * 4 + k] = (unsigned char)((s + 2) / 4);
                }
        stbi_image_free(px);
        px = o;
        w = h = nw;
    }
    if (w != want || h != want) {
        log_msg("texture %s heeft de verkeerde maat (%dx%d, verwacht %d)", rel, w, h, want);
        free(px);
        return NULL;
    }
    return px;
}

static void job_mat(void *arg) {
    Mat *m = (Mat *)arg;
    static const char *suf[3] = {"_a", "_n", "_m"};
    char rel[128];
    m->ok = 1;
    for (int i = 0; i < 3; i++) {
        snprintf(rel, sizeof rel, "data/textures/%s%s.png", m->name, suf[i]);
        m->px[i] = load_rgba(rel, A.size);
        if (!m->px[i]) m->ok = 0;
    }
    SDL_AtomicAdd(&A.done_units, 1);
}

static void job_detail(void *u) {
    (void)u;
    char p[1024];
    int w, h, c;
    A.detail = stbi_load(util_path("data/textures/detail_n.png", p, sizeof p), &w, &h, &c, 4);
    A.detail_size = A.detail && w == h ? w : 0;
    SDL_AtomicAdd(&A.done_units, 1);
}

int assets_material(const char *name) {
    for (int i = 0; i < A.nmat; i++)
        if (strcmp(A.mat[i].name, name) == 0) return i;
    return -1;
}

/* ------------------------------------------------------------------ modellen (glTF) */
static void add_tangents(MeshData *md, int v0) {
    int nv = md->nv - v0;
    float *acc = (float *)calloc((size_t)nv * 7, sizeof(float));   /* t.xyz, b.xyz */
    for (int i = 0; i + 2 < md->ni; i += 3) {
        unsigned ia = md->idx[i], ib = md->idx[i + 1], ic = md->idx[i + 2];
        if ((int)ia < v0 || (int)ib < v0 || (int)ic < v0) continue;
        Vtx *a = &md->v[ia], *b = &md->v[ib], *c = &md->v[ic];
        float e1[3] = {b->p[0] - a->p[0], b->p[1] - a->p[1], b->p[2] - a->p[2]};
        float e2[3] = {c->p[0] - a->p[0], c->p[1] - a->p[1], c->p[2] - a->p[2]};
        float du1 = b->uv[0] - a->uv[0], dv1 = b->uv[1] - a->uv[1];
        float du2 = c->uv[0] - a->uv[0], dv2 = c->uv[1] - a->uv[1];
        float det = du1 * dv2 - du2 * dv1;
        if (fabsf(det) < 1e-12f) continue;
        float r = 1.0f / det;
        float t[3], bt[3];
        for (int k = 0; k < 3; k++) {
            t[k] = (e1[k] * dv2 - e2[k] * dv1) * r;
            bt[k] = (e2[k] * du1 - e1[k] * du2) * r;
        }
        unsigned ids[3] = {ia, ib, ic};
        for (int j = 0; j < 3; j++) {
            float *o = acc + (ids[j] - (unsigned)v0) * 7;
            for (int k = 0; k < 3; k++) { o[k] += t[k]; o[3 + k] += bt[k]; }
        }
    }
    for (int i = 0; i < nv; i++) {
        Vtx *v = &md->v[v0 + i];
        float *o = acc + i * 7;
        V3 n = v3(v->n[0], v->n[1], v->n[2]);
        V3 t = v3(o[0], o[1], o[2]);
        t = v3sub(t, v3scale(n, v3dot(n, t)));
        if (v3len(t) < 1e-8f) t = v3norm(v3cross(fabsf(n.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0), n));
        t = v3norm(t);
        V3 b = v3(o[3], o[4], o[5]);
        float w = v3dot(v3cross(n, t), b) < 0 ? -1.0f : 1.0f;
        v->t[0] = t.x; v->t[1] = t.y; v->t[2] = t.z; v->t[3] = w;
    }
    free(acc);
}

/* materialen van voertuigen: speciale lagen 970 + index (de shader kent ze) */
static int vehicle_mat(const char *n) {
    static const char *VM[] = {"carpaint", "glass_car", "chrome", "rubber", "plastic_black", "interior", "light_head",
                               "light_tail", "light_ind", "light_red", "light_blue", "light_taxi", "plate", "rim_dark",
                               "disc", "caliper", "giveaway_box", "metal_engine", "lamp_glass", "light_amber", "light_green",
                               "gun_metal", "gun_dark", "gun_grip", "gun_wood", "gun_glass"};
    for (int q = 0; q < (int)(sizeof VM / sizeof VM[0]); q++)
        if (strcmp(n, VM[q]) == 0) return q;
    return -1;
}

static int read_mesh(cgltf_mesh *mesh, const float *world, MeshData *md, int skinned) {
    for (cgltf_size pi = 0; pi < mesh->primitives_count; pi++) {
        cgltf_primitive *pr = &mesh->primitives[pi];
        if (pr->type != cgltf_primitive_type_triangles) continue;
        cgltf_accessor *pos = NULL, *nrm = NULL, *tc = NULL, *tc1 = NULL, *jn = NULL, *wt = NULL;
        for (cgltf_size ai = 0; ai < pr->attributes_count; ai++) {
            cgltf_attribute *at = &pr->attributes[ai];
            if (at->type == cgltf_attribute_type_position) pos = at->data;
            else if (at->type == cgltf_attribute_type_normal) nrm = at->data;
            else if (at->type == cgltf_attribute_type_texcoord && at->index == 0) tc = at->data;
            else if (at->type == cgltf_attribute_type_texcoord && at->index == 1) tc1 = at->data;
            else if (at->type == cgltf_attribute_type_joints && at->index == 0) jn = at->data;
            else if (at->type == cgltf_attribute_type_weights && at->index == 0) wt = at->data;
        }
        if (!pos) continue;
        float layer = -1.0f;
        if (pr->material && pr->material->name) {
            if (strcmp(pr->material->name, "window") == 0) layer = 999.0f;
            else if (strcmp(pr->material->name, "body") == 0) layer = 998.0f;
            else if (strcmp(pr->material->name, "eye") == 0) layer = 997.0f;
            else if (vehicle_mat(pr->material->name) >= 0) layer = 970.0f + (float)vehicle_mat(pr->material->name);
            else {
                int l = assets_material(pr->material->name);
                layer = (float)l;
            }
        }
        int v0 = md->nv;
        for (cgltf_size i = 0; i < pos->count; i++) {
            float p[3] = {0}, n[3] = {0, 1, 0}, uv[2] = {0, 0};
            cgltf_accessor_read_float(pos, i, p, 3);
            if (nrm) cgltf_accessor_read_float(nrm, i, n, 3);
            if (tc) cgltf_accessor_read_float(tc, i, uv, 2);
            /* wereldtransformatie van de node toepassen (niet bij geskinde meshes: daar doen de botten dat) */
            float wp[3], wn[3];
            for (int k = 0; k < 3; k++) {
                if (skinned) { wp[k] = p[k]; wn[k] = n[k]; continue; }
                wp[k] = world[k] * p[0] + world[4 + k] * p[1] + world[8 + k] * p[2] + world[12 + k];
                wn[k] = world[k] * n[0] + world[4 + k] * n[1] + world[8 + k] * n[2];
            }
            V3 nn = v3norm(v3(wn[0], wn[1], wn[2]));
            int vi = md_vertex(md, wp[0], wp[1], wp[2], nn.x, nn.y, nn.z, uv[0], uv[1]);
            Vtx *vx = &md->v[vi];
            vx->mat = layer;
            if (tc1) cgltf_accessor_read_float(tc1, i, vx->uv1, 2);
            if (jn && wt) {
                cgltf_uint jj[4] = {0, 0, 0, 0};
                float ww[4] = {1, 0, 0, 0};
                cgltf_accessor_read_uint(jn, i, jj, 4);
                cgltf_accessor_read_float(wt, i, ww, 4);
                float sum = ww[0] + ww[1] + ww[2] + ww[3];
                if (sum < 1e-6f) { ww[0] = 1; sum = 1; }
                for (int k = 0; k < 4; k++) { vx->j[k] = (float)jj[k]; vx->w[k] = ww[k] / sum; }
            }
        }
        if (pr->indices) {
            for (cgltf_size i = 0; i + 2 < pr->indices->count; i += 3)
                md_tri(md, (unsigned)(v0 + cgltf_accessor_read_index(pr->indices, i)),
                       (unsigned)(v0 + cgltf_accessor_read_index(pr->indices, i + 1)),
                       (unsigned)(v0 + cgltf_accessor_read_index(pr->indices, i + 2)));
        } else {
            for (cgltf_size i = 0; i + 2 < pos->count; i += 3)
                md_tri(md, (unsigned)(v0 + i), (unsigned)(v0 + i + 1), (unsigned)(v0 + i + 2));
        }
        add_tangents(md, v0);
    }
    return md->nv > 0;
}

static void job_model(void *arg) {
    ModelJob *mj = (ModelJob *)arg;
    char rel[160], path[1024];
    snprintf(rel, sizeof rel, "data/models/%s.glb", mj->name);
    util_path(rel, path, sizeof path);
    cgltf_options opt;
    memset(&opt, 0, sizeof opt);
    cgltf_data *data = NULL;
    if (cgltf_parse_file(&opt, path, &data) != cgltf_result_success || cgltf_load_buffers(&opt, data, path) != cgltf_result_success) {
        log_msg("model niet geladen: %s", path);
        if (data) cgltf_free(data);
        SDL_AtomicAdd(&A.done_units, 1);
        return;
    }
    if (data->skins_count > 0) {
        cgltf_skin *sk = &data->skins[0];
        AssetSkel *S = (AssetSkel *)calloc(1, sizeof(AssetSkel));
        S->nbones = (int)(sk->joints_count < ASSET_MAX_BONES ? sk->joints_count : ASSET_MAX_BONES);
        S->root_parent = m4_identity();
        for (int b = 0; b < S->nbones; b++) {
            cgltf_node *j = sk->joints[b];
            snprintf(S->name[b], sizeof S->name[b], "%s", j->name ? j->name : "");
            S->parent[b] = -1;
            for (int q = 0; q < S->nbones; q++)
                if (j->parent == sk->joints[q]) S->parent[b] = q;
            if (S->parent[b] < 0 && j->parent) cgltf_node_transform_world(j->parent, S->root_parent.m);
            S->rest_t[b] = j->has_translation ? v3(j->translation[0], j->translation[1], j->translation[2]) : v3(0, 0, 0);
            S->rest_s[b] = j->has_scale ? v3(j->scale[0], j->scale[1], j->scale[2]) : v3(1, 1, 1);
            Quat r = {0, 0, 0, 1};
            if (j->has_rotation) { r.x = j->rotation[0]; r.y = j->rotation[1]; r.z = j->rotation[2]; r.w = j->rotation[3]; }
            S->rest_r[b] = r;
            S->ibm[b] = m4_identity();
            if (sk->inverse_bind_matrices) cgltf_accessor_read_float(sk->inverse_bind_matrices, (cgltf_size)b, S->ibm[b].m, 16);
        }
        mj->skel = S;
    }
    for (cgltf_size ni = 0; ni < data->nodes_count; ni++) {
        cgltf_node *nd = &data->nodes[ni];
        if (!nd->mesh || !nd->name) continue;
        float world[16];
        cgltf_node_transform_world(nd, world);
        int skinned = nd->skin != NULL;
        if (strncmp(nd->name, "HAIR", 4) == 0) {
            int h = atoi(nd->name + 4);
            if (h >= 0 && h < ASSET_HAIRS) read_mesh(nd->mesh, world, &mj->hair[h], skinned);
            continue;
        }
        int lod = -1;
        if (strncmp(nd->name, "LOD", 3) == 0) lod = nd->name[3] - '0';
        if (lod < 0 || lod > 2) {
            if (mj->npart < ASSET_MAX_PARTS) {   /* benoemd onderdeel (voertuigen) */
                snprintf(mj->pname[mj->npart], 16, "%s", nd->name);
                read_mesh(nd->mesh, world, &mj->part[mj->npart], skinned);
                mj->npart++;
            }
            continue;
        }
        read_mesh(nd->mesh, world, &mj->md[lod], skinned);
    }
    /* voertuig: SHELL telt als LOD0 voor de doos */
    if (mj->md[0].nv == 0)
        for (int i = 0; i < mj->npart; i++)
            if (strcmp(mj->pname[i], "SHELL") == 0) md_copy(&mj->md[0], &mj->part[i]);
    cgltf_free(data);
    mj->ok = mj->md[0].nv > 0;
    SDL_AtomicAdd(&A.done_units, 1);
}

/* ------------------------------------------------------------------ start / upload */
void assets_start(int quality) {
    memset(&A, 0, sizeof A);
    A.quality = quality;
    A.size = quality <= Q_LOW ? 512 : 1024;
    char p[1024];
    char *txt = util_read_file(util_path("data/textures/materials.txt", p, sizeof p), NULL);
    if (txt) {
        char *line = strtok(txt, "\n");
        while (line && A.nmat < MAX_MATS) {
            Mat *m = &A.mat[A.nmat];
            if (sscanf(line, "%31s %f", m->name, &m->tile) == 2) A.nmat++;
            line = strtok(NULL, "\n");
        }
        free(txt);
    } else log_msg("data/textures/materials.txt ontbreekt: geen materialen");
    for (int i = 0; i < A.nmat; i++) job_push(&A.jobs, job_mat, &A.mat[i]);
    job_push(&A.jobs, job_detail, NULL);
    A.total_units = A.nmat + 1;

    txt = util_read_file(util_path("data/models/buildings.txt", p, sizeof p), NULL);
    if (txt) {
        char *line = strtok(txt, "\n");
        while (line && A.nmodel < ASSET_MAX_MODELS) {
            ModelJob *mj = &A.mj[A.nmodel];
            if (sscanf(line, "%47s", mj->name) == 1) A.nmodel++;
            line = strtok(NULL, "\n");
        }
        free(txt);
    } else log_msg("data/models/buildings.txt ontbreekt: geen gebouwen");
    txt = util_read_file(util_path("data/models/props.txt", p, sizeof p), NULL);
    if (txt) {
        char *line = strtok(txt, "\n");
        while (line && A.nmodel < ASSET_MAX_MODELS) {
            ModelJob *mj = &A.mj[A.nmodel];
            if (sscanf(line, "%47s", mj->name) == 1) A.nmodel++;
            line = strtok(NULL, "\n");
        }
        free(txt);
    }
    txt = util_read_file(util_path("data/models/weapons.txt", p, sizeof p), NULL);
    if (txt) {
        char *line = strtok(txt, "\n");
        while (line && A.nmodel < ASSET_MAX_MODELS) {
            ModelJob *mj = &A.mj[A.nmodel];
            if (sscanf(line, "%47s", mj->name) == 1) A.nmodel++;
            line = strtok(NULL, "\n");
        }
        free(txt);
    }
    txt = util_read_file(util_path("data/models/humans.txt", p, sizeof p), NULL);
    if (txt) {
        char *line = strtok(txt, "\n");
        while (line && A.nmodel < ASSET_MAX_MODELS) {
            ModelJob *mj = &A.mj[A.nmodel];
            AssetModel *am = &A.model[A.nmodel];
            char sx[4] = "m", bd[16];
            float hh = 1.75f;
            if (sscanf(line, "%47s %3s %15s %f", mj->name, sx, bd, &hh) >= 1) {
                mj->human = 1;
                am->human = 1;
                am->sex = sx[0];
                am->height = hh;
                A.nmodel++;
            }
            line = strtok(NULL, "\n");
        }
        free(txt);
    }
    txt = util_read_file(util_path("data/models/vehicles.txt", p, sizeof p), NULL);
    if (txt) {
        char *line = strtok(txt, "\n");
        while (line && A.nmodel < ASSET_MAX_MODELS) {
            ModelJob *mj = &A.mj[A.nmodel];
            AssetModel *am = &A.model[A.nmodel];
            int wr = 330, mass = 1300;
            if (sscanf(line, "%47s %7s %f %f %f %f %f %f %d %d", mj->name, am->vtype, &am->vdim[0], &am->vdim[1], &am->vdim[2],
                       &am->track, &am->axle_f, &am->axle_r, &wr, &mass) >= 8) {
                am->vehicle = 1;
                am->wheel_r = wr / 1000.0f;
                am->mass = (float)mass;
                A.nmodel++;
            }
            line = strtok(NULL, "\n");
        }
        free(txt);
    }
    for (int i = 0; i < A.nmodel; i++) {
        memcpy(A.model[i].name, A.mj[i].name, sizeof A.model[i].name);
        for (int l = 0; l < 3; l++) A.model[i].mesh[l] = -1;
        for (int l = 0; l < ASSET_HAIRS; l++) A.model[i].hair[l] = -1;
        job_push(&A.jobs, job_model, &A.mj[i]);
    }
    A.total_units += A.nmodel;
    log_msg("assets: %d materialen (%dx%d), %d modellen worden geladen", A.nmat, A.size, A.size, A.nmodel);
}

float assets_progress(void) {
    if (A.total_units == 0) return 1.0f;
    float loaded = (float)SDL_AtomicGet(&A.done_units) / A.total_units;
    float up = (float)(A.mats_done + A.upl_models) / (A.nmat + A.nmodel + 1);
    return 0.7f * loaded + 0.3f * up;
}

int assets_upload_step(void) {
    if (!job_done(&A.jobs)) return 0;   /* eerst alles decoderen (op de achtergrond) */
    double t0 = util_time();
    if (!A.mats_begun) {
        if (A.nmat > 0) r_mat_begin(A.nmat, A.size);
        if (A.detail) r_set_detail(A.detail, A.detail_size);
        A.mats_begun = 1;
    }
    /* per frame maximaal ~8 ms uploaden, zodat het laadscherm vloeiend blijft */
    while (A.mats_done < A.nmat && util_time() - t0 < 0.008) {
        Mat *m = &A.mat[A.mats_done];
        if (m->ok) r_mat_layer(A.mats_done, m->px[0], m->px[1], m->px[2]);
        for (int i = 0; i < 3; i++) { free(m->px[i]); m->px[i] = NULL; }
        A.mats_done++;
        if (A.mats_done == A.nmat) {
            float tiles[MAX_MATS];
            for (int i = 0; i < A.nmat; i++) tiles[i] = A.mat[i].tile > 0 ? A.mat[i].tile : 1.0f;
            r_mat_finish(tiles, A.nmat, assets_material("glass"));
            r_mat_special(assets_material("hair"), assets_material("skin"), assets_material("cotton"), assets_material("denim"), assets_material("leather"));
            r_mat_leaves(assets_material("leaves"));
        }
    }
    if (A.mats_done < A.nmat) return 0;
    while (A.upl_models < A.nmodel && util_time() - t0 < 0.008) {
        ModelJob *mj = &A.mj[A.upl_models];
        AssetModel *am = &A.model[A.upl_models];
        if (mj->ok) {
            V3 mn = v3(1e9f, 1e9f, 1e9f), mx = v3(-1e9f, -1e9f, -1e9f);
            for (int i = 0; i < mj->md[0].nv; i++) {
                const float *p = mj->md[0].v[i].p;
                mn = v3(fminf(mn.x, p[0]), fminf(mn.y, p[1]), fminf(mn.z, p[2]));
                mx = v3(fmaxf(mx.x, p[0]), fmaxf(mx.y, p[1]), fmaxf(mx.z, p[2]));
            }
            am->bmin = mn;
            am->bmax = mx;
            am->radius = v3len(v3sub(mx, mn)) * 0.5f;
            for (int l = 0; l < 3; l++) {
                MeshData *md = &mj->md[l > 0 && mj->md[l].nv == 0 ? l - 1 : l];
                if (md->nv > 0) {
                    am->mesh[l] = r_mesh_add(md);
                    am->tris[l] = md->ni / 3;
                    if (mj->skel) r_mesh_set_skinned(am->mesh[l]);
                }
            }
            for (int h = 0; h < ASSET_HAIRS; h++)
                if (mj->hair[h].nv > 0) { am->hair[h] = r_mesh_add(&mj->hair[h]); r_mesh_set_skinned(am->hair[h]); }
            am->skel = mj->skel;
            am->nparts = mj->npart;
            for (int q = 0; q < mj->npart; q++) {
                memcpy(am->part_name[q], mj->pname[q], 16);
                am->part_mesh[q] = r_mesh_add(&mj->part[q]);
                if (am->vehicle) {   /* CPU-kopie bewaren voor deuken */
                    am->part_cpu[q] = (MeshData *)calloc(1, sizeof(MeshData));
                    *am->part_cpu[q] = mj->part[q];
                    memset(&mj->part[q], 0, sizeof(MeshData));
                }
            }
        }
        for (int q = 0; q < mj->npart; q++) md_free(&mj->part[q]);
        for (int l = 0; l < 3; l++) md_free(&mj->md[l]);
        for (int h = 0; h < ASSET_HAIRS; h++) md_free(&mj->hair[h]);
        A.upl_models++;
    }
    if (A.upl_models < A.nmodel) return 0;
    if (A.detail) { stbi_image_free(A.detail); A.detail = NULL; }
    return 1;
}

int assets_model_count(void) { return A.nmodel; }
const AssetModel *assets_model(int i) { return (i >= 0 && i < A.nmodel) ? &A.model[i] : NULL; }

int assets_find_model(const char *name) {
    for (int i = 0; i < A.nmodel; i++)
        if (strcmp(A.model[i].name, name) == 0) return i;
    return -1;
}

int assets_bone(const AssetSkel *sk, const char *name) {
    if (!sk) return -1;
    for (int i = 0; i < sk->nbones; i++)
        if (strcmp(sk->name[i], name) == 0) return i;
    return -1;
}

int assets_part(const AssetModel *m, const char *name) {
    if (!m) return -1;
    for (int i = 0; i < m->nparts; i++)
        if (strcmp(m->part_name[i], name) == 0) return i;
    return -1;
}
