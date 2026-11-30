#include "log.h"
#include <SDL.h>
#include <stdarg.h>
#include <stdio.h>

static FILE *g_log;
static SDL_mutex *g_mtx;

void log_open(const char *path) {
    if (!g_mtx) g_mtx = SDL_CreateMutex();
    g_log = fopen(path, "w");
}

void log_close(void) {
    if (g_log) fclose(g_log);
    g_log = NULL;
}

void log_msg(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (g_mtx) SDL_LockMutex(g_mtx);
    double t = SDL_GetTicks() / 1000.0;
    printf("[%8.3f] %s\n", t, buf);
    fflush(stdout);
    if (g_log) { fprintf(g_log, "[%8.3f] %s\n", t, buf); fflush(g_log); }
    if (g_mtx) SDL_UnlockMutex(g_mtx);
}
