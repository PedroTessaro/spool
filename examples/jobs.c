/* jobs.c - slow work on background threads.
 *
 * b runs four fake jobs at once with spool_batch, s runs them one after
 * another with spool_sequence, q quits (even in the middle of a run).
 *
 * Each job sleeps for a while, as if it were downloading or resizing
 * something. The functions run on worker threads, so the spinner keeps
 * turning and keys keep working while they sleep. They only see their own
 * data, never the model: the result comes back as a message. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"

#ifndef _WIN32
#  include <time.h>
#endif

#define NJOBS 4

static const char *const names[NJOBS] = {"fetch index", "resize images", "parse feed",
                                         "warm cache"};
static const int durations[NJOBS] = {1200, 400, 900, 200}; /* milliseconds */

enum { MSG_JOB_DONE = 1 };
enum { IDLE, RUNNING, DONE };

typedef struct {
    int state[NJOBS];
    int place[NJOBS];      /* 1 = finished first */
    int finished;
    int running;           /* a run is in progress */
    const char *mode;      /* "at once" or "in order" */
    spool_spinner spin;
} Model;

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
#endif
}

/* Runs on a worker thread. data is the job's index, packed in the pointer
 * so there is nothing to free. */
static spool_msg job(void *data) {
    int i = (int)(intptr_t)data, waited;
    for (waited = 0; waited < durations[i]; waited += 20) {
        if (spool_cancelled()) break; /* the program is quitting: stop early */
        sleep_ms(20);
    }
    return spool_user_int(MSG_JOB_DONE, i);
}

static spool_cmd job_cmd(int i) { return spool_cmd_fn(job, (void *)(intptr_t)i, NULL); }

static spool_cmd start(Model *m, int in_order) {
    int i;
    for (i = 0; i < NJOBS; i++) {
        m->state[i] = RUNNING;
        m->place[i] = 0;
    }
    m->finished = 0;
    m->running = 1;
    m->mode = in_order ? "in order" : "at once";
    if (in_order)
        return spool_batch(2, spool_spinner_start(&m->spin),
                           spool_sequence(NJOBS, job_cmd(0), job_cmd(1), job_cmd(2), job_cmd(3)));
    return spool_batch(2, spool_spinner_start(&m->spin),
                       spool_batch(NJOBS, job_cmd(0), job_cmd(1), job_cmd(2), job_cmd(3)));
}

static spool_cmd update(Model *m, spool_msg msg) {
    switch (msg.type) {
    case SPOOL_MSG_KEY:
        if (msg.key.code == 'q' || (msg.key.code == 'c' && (msg.key.mods & SPOOL_MOD_CTRL)))
            return spool_quit();
        if (!m->running && msg.key.code == 'b') return start(m, 0);
        if (!m->running && msg.key.code == 's') return start(m, 1);
        break;
    case SPOOL_MSG_USER:
        if (msg.user.kind == MSG_JOB_DONE) {
            int i = (int)msg.user.i;
            m->state[i] = DONE;
            m->place[i] = ++m->finished;
            if (m->finished == NJOBS) {
                m->running = 0;
                spool_spinner_stop(&m->spin);
            }
        }
        break;
    default:
        return spool_spinner_update(&m->spin, msg);
    }
    return SPOOL_NONE;
}

static const char *ordinal(int n) {
    static const char *const words[] = {"", "1st", "2nd", "3rd", "4th"};
    return n >= 1 && n <= 4 ? words[n] : "";
}

static void view(const Model *m, spool_frame *f) {
    spool_style title = SPOOL_STYLE_DEFAULT, hint = SPOOL_STYLE_DEFAULT, ok = SPOOL_STYLE_DEFAULT;
    int i;
    title.attrs = SPOOL_BOLD;
    hint.attrs = SPOOL_DIM;
    ok.fg = SPOOL_BRIGHT_GREEN;

    spool_print_styled(f, 2, 1, title, "Jobs");
    if (m->mode) spool_printf(f, 8, 1, "(%s)", m->mode);
    for (i = 0; i < NJOBS; i++) {
        int y = 3 + i;
        if (m->state[i] == RUNNING) spool_spinner_view(&m->spin, f, 2, y, SPOOL_STYLE_DEFAULT);
        if (m->state[i] == DONE) spool_print_styled(f, 2, y, ok, "\xE2\x9C\x93"); /* check mark */
        spool_print(f, 4, y, names[i]);
        spool_printf(f, 20, y, "%.1f s", durations[i] / 1000.0);
        if (m->state[i] == DONE) spool_printf(f, 28, y, "done %s", ordinal(m->place[i]));
        else if (m->state[i] == RUNNING) spool_print_styled(f, 28, y, hint, "working");
    }
    spool_print_styled(f, 2, 3 + NJOBS + 1, hint,
                       m->running ? "q: quit" : "b: all at once   s: one after another   q: quit");
}

SPOOL_DEFINE(Model, update, view)

int main(void) {
    Model model;
    memset(&model, 0, sizeof model);
    model.spin = spool_spinner_make(1, SPOOL_SPINNER_DOTS);
    return SPOOL_RUN(&model, update, view);
}
