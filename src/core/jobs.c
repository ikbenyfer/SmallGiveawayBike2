#include "jobs.h"
#include "log.h"

#define JOB_QUEUE 1024
#define JOB_MAXT 32

typedef struct { JobFn fn; void *arg; JobGroup *g; } Job;

static Job q[JOB_QUEUE];
static int q_head, q_tail, q_count;
static SDL_mutex *q_mtx;
static SDL_cond *q_cond;
static SDL_Thread *thr[JOB_MAXT];
static int n_thr;
static int quit;

static int pop(Job *out) {
    if (q_count == 0) return 0;
    *out = q[q_head];
    q_head = (q_head + 1) % JOB_QUEUE;
    q_count--;
    return 1;
}

static void run(Job *j) {
    j->fn(j->arg);
    if (j->g) SDL_AtomicAdd(&j->g->pending, -1);
}

static int worker(void *unused) {
    (void)unused;
    for (;;) {
        Job j;
        SDL_LockMutex(q_mtx);
        while (!quit && q_count == 0) SDL_CondWait(q_cond, q_mtx);
        if (quit && q_count == 0) { SDL_UnlockMutex(q_mtx); break; }
        pop(&j);
        SDL_UnlockMutex(q_mtx);
        run(&j);
    }
    return 0;
}

void job_init(int threads) {
    if (threads <= 0) threads = SDL_GetCPUCount() - 1;
    if (threads < 1) threads = 1;
    if (threads > JOB_MAXT) threads = JOB_MAXT;
    q_mtx = SDL_CreateMutex();
    q_cond = SDL_CreateCond();
    for (int i = 0; i < threads; i++) {
        char name[16];
        SDL_snprintf(name, sizeof name, "job%d", i);
        thr[n_thr] = SDL_CreateThread(worker, name, NULL);
        if (thr[n_thr]) n_thr++;
    }
    log_msg("jobsysteem: %d threads", n_thr);
}

void job_shutdown(void) {
    SDL_LockMutex(q_mtx);
    quit = 1;
    SDL_CondBroadcast(q_cond);
    SDL_UnlockMutex(q_mtx);
    for (int i = 0; i < n_thr; i++) SDL_WaitThread(thr[i], NULL);
    n_thr = 0;
}

int job_threads(void) { return n_thr; }

void job_push(JobGroup *g, JobFn fn, void *arg) {
    if (g) SDL_AtomicAdd(&g->pending, 1);
    Job j = {fn, arg, g};
    SDL_LockMutex(q_mtx);
    if (q_count == JOB_QUEUE || n_thr == 0) {   /* rij vol: zelf uitvoeren */
        SDL_UnlockMutex(q_mtx);
        run(&j);
        return;
    }
    q[q_tail] = j;
    q_tail = (q_tail + 1) % JOB_QUEUE;
    q_count++;
    SDL_CondSignal(q_cond);
    SDL_UnlockMutex(q_mtx);
}

int job_done(const JobGroup *g) { return SDL_AtomicGet((SDL_atomic_t *)&g->pending) == 0; }

void job_wait(JobGroup *g) {
    while (!job_done(g)) {
        Job j;
        int got;
        SDL_LockMutex(q_mtx);
        got = pop(&j);
        SDL_UnlockMutex(q_mtx);
        if (got) run(&j);
        else SDL_Delay(0);
    }
}
