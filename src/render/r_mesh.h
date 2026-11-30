/* Meshdata op de CPU (kan op een achtergrondthread gebouwd worden) + eenvoudige vormen. */
#ifndef SGB_R_MESH_H
#define SGB_R_MESH_H

/* uv in meters (gedeeld door de herhaalmaat van het materiaal), t = tangent (w = teken bitangent),
 * mat = laag in de materiaal-array (-1 = materiaal/patroon van de instantie, 999 = raam met nep-kamer) */
typedef struct { float p[3], n[3], uv[2], t[4], mat, uv1[2], j[4], w[4]; } Vtx;   /* j/w: botten en gewichten (geskinde meshes) */

typedef struct MeshData {
    Vtx *v;
    unsigned *idx;
    int nv, ni, cap_v, cap_i;
} MeshData;

void md_free(MeshData *m);
void md_copy(MeshData *dst, const MeshData *src);
int  md_vertex(MeshData *m, float px, float py, float pz, float nx, float ny, float nz, float u, float v);
void md_tri(MeshData *m, unsigned a, unsigned b, unsigned c);

/* Eenheidsvormen (worden via de modelmatrix geschaald): */
void md_box(MeshData *m);                   /* -0.5..0.5 op alle assen */
void md_box_ground(MeshData *m);            /* x,z -0.5..0.5, y 0..1 (staat op de grond) */
void md_sphere(MeshData *m, int seg, int rings);   /* straal 1 */
void md_cylinder(MeshData *m, int seg);     /* straal 1, y 0..1 */
void md_plane(MeshData *m, int div);        /* x,z -0.5..0.5 op y = 0 */

#endif
