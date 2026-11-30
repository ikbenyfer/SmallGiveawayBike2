/* Laden van de gebakken assets (data/textures, data/models) op achtergrondthreads.
 * De hoofdthread roept elke frame assets_upload_step() aan: die zet een paar klaargemaakte stukken
 * op de GPU, zodat het venster blijft reageren. */
#ifndef SGB_ASSETS_H
#define SGB_ASSETS_H

#include "../core/sgb_math.h"

#define ASSET_MAX_MODELS 64

typedef struct {
    char name[48];
    int mesh[3];         /* renderer-mesh per LOD (-1 = ontbreekt) */
    int tris[3];
    V3 bmin, bmax;       /* in modelruimte (LOD0) */
    float radius;        /* bol om het midden van de doos */
} AssetModel;

void assets_start(int quality);
float assets_progress(void);        /* 0..1 */
int  assets_upload_step(void);      /* 1 = alles staat op de GPU */
int  assets_model_count(void);
const AssetModel *assets_model(int i);
int  assets_find_model(const char *name);
int  assets_material(const char *name);   /* laag-index, -1 als onbekend */

#endif
