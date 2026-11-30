#define SGB_GL_NO_DEFINES
#include "gl.h"
#include "../core/log.h"
#include <string.h>

#define SGB_GL_DEF(n) SGBPFN_##n sgb_##n;
SGB_GL_LIST(SGB_GL_DEF)
#undef SGB_GL_DEF

int gl_load(void) {
    int ok = 1;
#define SGB_GL_LOAD(n) \
    sgb_##n = (SGBPFN_##n)SDL_GL_GetProcAddress(#n); \
    if (!sgb_##n) { log_msg("GL-functie ontbreekt: %s", #n); ok = 0; }
    SGB_GL_LIST(SGB_GL_LOAD)
#undef SGB_GL_LOAD
    return ok;
}

int gl_has_ext(const char *name) {
    GLint n = 0;
    sgb_glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (GLint i = 0; i < n; i++) {
        const char *e = (const char *)sgb_glGetStringi(GL_EXTENSIONS, (GLuint)i);
        if (e && strcmp(e, name) == 0) return 1;
    }
    return 0;
}
