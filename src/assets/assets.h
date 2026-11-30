/* Laden van de gebakken assets (data/textures, data/models) op achtergrondthreads.
 * De hoofdthread roept elke frame assets_upload_step() aan: die zet een paar klaargemaakte stukken
 * op de GPU, zodat het venster blijft reageren. */
#ifndef SGB_ASSETS_H
#define SGB_ASSETS_H

#include "../core/sgb_math.h"

#define ASSET_MAX_MODELS 96

#define ASSET_MAX_BONES 64
#define ASSET_HAIRS 10
#define ASSET_MAX_PARTS 16

/* Skelet van een geskind model (in glTF-ruimte: y omhoog, voorkant +z). */
typedef struct {
    int nbones;
    char name[ASSET_MAX_BONES][24];
    int parent[ASSET_MAX_BONES];       /* -1 = wortel */
    V3 rest_t[ASSET_MAX_BONES], rest_s[ASSET_MAX_BONES];
    Quat rest_r[ASSET_MAX_BONES];
    M4 ibm[ASSET_MAX_BONES];           /* inverse bind */
    M4 root_parent;                    /* transformatie boven de wortelbotten */
} AssetSkel;

typedef struct {
    char name[48];
    int human;           /* 1 = mens (geskind) */
    char sex;            /* 'm' of 'f' */
    float height;
    AssetSkel *skel;
    int hair[ASSET_HAIRS];               /* geskinde haar-meshes (-1 = kaal/ontbreekt) */
    int mesh[3];         /* renderer-mesh per LOD (-1 = ontbreekt) */
    int tris[3];
    V3 bmin, bmax;       /* in modelruimte (LOD0) */
    float radius;        /* bol om het midden van de doos */
    /* voertuigen: losse onderdelen (SHELL, HOOD, TRUNK, DOOR_FL, ..., GLASS, INTERIOR, WHEEL, SHELL_LOD1) */
    int vehicle;
    char vtype[8];                     /* car, motor, bike */
    float vdim[3];                     /* lengte, breedte, hoogte */
    float track, axle_f, axle_r, wheel_r, mass;
    int nparts;
    char part_name[ASSET_MAX_PARTS][16];
    int part_mesh[ASSET_MAX_PARTS];
    struct MeshData *part_cpu[ASSET_MAX_PARTS];   /* CPU-kopie (voor deuken) */
} AssetModel;

void assets_start(int quality);
float assets_progress(void);        /* 0..1 */
int  assets_upload_step(void);      /* 1 = alles staat op de GPU */
int  assets_model_count(void);
const AssetModel *assets_model(int i);
int  assets_find_model(const char *name);
int  assets_material(const char *name);   /* laag-index, -1 als onbekend */
int  assets_bone(const AssetSkel *sk, const char *name);   /* -1 als onbekend */
int  assets_part(const AssetModel *m, const char *name);   /* index of -1 */

#endif
