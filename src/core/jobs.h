/* Jobsysteem: werk op achtergrondthreads, zodat het venster nooit vastloopt.
 * job_push zet een taak in de rij; een JobGroup telt hoeveel taken nog bezig zijn. */
#ifndef SGB_JOBS_H
#define SGB_JOBS_H

#include <SDL.h>

typedef struct { SDL_atomic_t pending; } JobGroup;
typedef void (*JobFn)(void *arg);

void job_init(int threads);          /* 0 = aantal kernen - 1 (minimaal 1) */
void job_shutdown(void);
int  job_threads(void);
void job_push(JobGroup *g, JobFn fn, void *arg);
int  job_done(const JobGroup *g);    /* 1 als alle taken van de groep klaar zijn (blokkeert nooit) */
void job_wait(JobGroup *g);          /* helpt mee met werken tot de groep klaar is */

#endif
