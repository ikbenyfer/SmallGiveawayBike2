#ifndef SGB_UTIL_H
#define SGB_UTIL_H

#include <stddef.h>

/* Leest een heel bestand (met afsluitende 0). Vrijgeven met free(). NULL als het niet lukt. */
char *util_read_file(const char *path, size_t *len);
/* Map van de exe, met afsluitende slash. */
const char *util_base_path(void);
/* Pad naast de exe: util_path("shaders/x.frag") */
const char *util_path(const char *rel, char *buf, size_t n);
/* Map aanmaken (bestaat hij al, dan niets). */
void util_mkdir(const char *path);
/* Werkgeheugen van dit proces in MB. */
double util_ram_mb(void);
/* Hoge-resolutie tijd in seconden. */
double util_time(void);

#endif
