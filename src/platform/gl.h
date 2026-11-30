/* OpenGL 3.3 core: typen en constanten uit SDL_opengl.h, functies via de eigen loader (gl.c). */
#ifndef SGB_GL_H
#define SGB_GL_H

#include <SDL.h>
#include <SDL_opengl.h>
#ifndef APIENTRY
#define APIENTRY
#endif
#include "gl_funcs.h"

/* Laadt alle functies uit gl_funcs.h. Geeft 0 terug (en schrijft welke ontbreekt) als iets mist. */
int gl_load(void);

/* Extensie aanwezig? (na gl_load) */
int gl_has_ext(const char *name);

#endif
