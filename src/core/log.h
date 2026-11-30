#ifndef SGB_LOG_H
#define SGB_LOG_H

/* Log naar stdout en naar <appdata>/log.txt (thread-safe). */
void log_open(const char *path);
void log_close(void);
void log_msg(const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

#endif
