#ifndef SGB_NLNET_H
#define SGB_NLNET_H
/* blokkerend; 1 = gelukt (*out = malloc, met een 0 erachter; aanroeper geeft vrij) */
int nl_http_get(const char *url, char **out, long *len);
#endif
