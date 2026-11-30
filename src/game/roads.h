/* Wegennet van Big Giveaway City: rechte straten langs z (as 0) of langs x (as 1), elk 16 m breed
 * (2 rijstroken + parkeerstrook), stoepen op 8..13 m van de middellijn. Kruisingen ontstaan waar een
 * straat van de ene as de andere raakt. Gebruikt door de stad (testscene), het verkeer en de kaarten. */
#ifndef SGB_ROADS_H
#define SGB_ROADS_H

typedef struct {
    int axis;          /* 0 = loopt langs z (x = c), 1 = loopt langs x (z = c) */
    float c;           /* positie van de middellijn */
    float a0, a1;      /* begin en eind langs de straat */
    const char *name;
} Road;

extern const Road ROADS[];
extern const int NROADS;

/* eerstvolgende kruising op straat r vanaf positie 'along' in richting dir (+1/-1);
 * geeft de index van de kruisende straat (of -1) en zet *at op de positie langs straat r */
int roads_next_cross(int r, float along, int dir, float *at);
/* ligt (x, z) op een rijbaan? */
int roads_on_road(float x, float z, float margin);

/* wijken (voor kaart en inrichting) */
#define DOCKS_Z    (-276.0f)   /* water ten zuiden hiervan (Prize Docks) */
#define PARK_X0    75.0f       /* Bonus Park */
#define PARK_X1    150.0f
#define PARK_Z0    48.0f
#define PARK_Z1    212.0f

#endif
