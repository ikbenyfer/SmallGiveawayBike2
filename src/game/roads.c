#include "roads.h"
#include <math.h>

/* Old Giveaway (midden) + de ring eromheen:
 *            z = 260  JACKPOT AVENUE
 *   x=-200 |            x=0 (MAIN)           | x=200
 *  RAFFLE  |  JACKPOT        |  BONUS PARK   | FREEBIE
 *  ROAD    |  CASINO         |               | HEIGHTS AVE
 *          |-------- z = 0 GIVEAWAY STREET --|
 *          |  RAFFLE ROW     |  FREEBIE      |
 *          |                 |  HEIGHTS      |
 *            z = -240  DOCK ROAD  (daarachter Prize Docks en het water) */
const Road ROADS[] = {
    {0, 0.0f, -165.0f, 345.0f, "MAIN STREET"},
    {1, 0.0f, -200.0f, 200.0f, "GIVEAWAY STREET"},
    {0, -200.0f, -240.0f, 260.0f, "RAFFLE ROAD"},
    {0, 200.0f, -240.0f, 260.0f, "FREEBIE HEIGHTS AVE"},
    {1, -240.0f, -200.0f, 200.0f, "DOCK ROAD"},
    {1, 260.0f, -200.0f, 200.0f, "JACKPOT AVENUE"},
};
const int NROADS = (int)(sizeof ROADS / sizeof ROADS[0]);

int roads_next_cross(int r, float along, int dir, float *at) {
    const Road *R = &ROADS[r];
    int best = -1;
    float bd = 1e9f;
    for (int q = 0; q < NROADS; q++) {
        const Road *Q = &ROADS[q];
        if (Q->axis == R->axis) continue;
        if (R->c < Q->a0 - 1.0f || R->c > Q->a1 + 1.0f) continue;   /* raakt deze straat niet */
        if (Q->c < R->a0 - 1.0f || Q->c > R->a1 + 1.0f) continue;
        float d = (Q->c - along) * (float)dir;
        if (d > -3.0f && d < bd) { bd = d; best = q; }
    }
    if (best >= 0 && at) *at = ROADS[best].c;
    return best;
}

int roads_on_road(float x, float z, float m) {
    for (int r = 0; r < NROADS; r++) {
        const Road *R = &ROADS[r];
        float across = R->axis == 0 ? x : z, along = R->axis == 0 ? z : x;
        if (fabsf(across - R->c) < 8.0f + m && along > R->a0 - 8.0f && along < R->a1 + 8.0f) return 1;
    }
    return 0;
}
