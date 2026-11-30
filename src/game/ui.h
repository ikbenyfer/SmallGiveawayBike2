/* Menu's en kaart: hoofdmenu (met de 3D-stad erachter), pauzemenu, SETTINGS (graphics los per effect, geluid,
 * besturing met vrij in te stellen toetsen, controller, loopstijl), saveslots, grote kaart (M) en minimap. */
#ifndef SGB_UI_H
#define SGB_UI_H

#include <SDL.h>
#include "../core/sgb_math.h"

enum { UI_NONE, UI_MAIN, UI_PAUSE, UI_SETTINGS, UI_MAP, UI_SAVE, UI_LOAD, UI_NL };
enum { UA_NONE, UA_NEW, UA_CONTINUE, UA_LOAD1, UA_LOAD2, UA_LOAD3, UA_SAVE1, UA_SAVE2, UA_SAVE3, UA_RESUME, UA_TO_MAIN, UA_QUIT,
       UA_NL_START, UA_NL_POSTCODE, UA_NL_LEAVE };

/* acties met vrij in te stellen toetsen */
enum { ACT_FWD, ACT_BACK, ACT_LEFT, ACT_RIGHT, ACT_RUN, ACT_SPRINT, ACT_JUMP, ACT_VEHICLE, ACT_USE, ACT_RELOAD, ACT_WEAPON,
       ACT_LIGHTS, ACT_SIREN, ACT_MAP, ACT_CAMERA, ACT_STYLE, ACT_COUNT };
extern SDL_Scancode BIND[ACT_COUNT];
extern const char *ACT_NAME[ACT_COUNT];

void ui_init(const char *appdata);
int  ui_mode(void);
void ui_open(int mode);
int  ui_key(SDL_Scancode sc);                 /* geeft UA_* terug */
int  ui_mouse(int x, int y, int click, int w, int h);
void ui_draw(int w, int h, V3 player, float player_yaw, const V3 *marks, const int *mcol, int nmarks);
void ui_minimap(int w, int h, V3 player, float yaw, const V3 *marks, const int *mcol, int nmarks);
void ui_settings_save(void);
float ui_deadzone(void);
/* REAL NL-scherm: gekozen startpunt (UA_NL_START) of getypte postcode (UA_NL_POSTCODE) */
int  ui_nl_choice(void);
const char *ui_nl_postcode(void);

#endif
