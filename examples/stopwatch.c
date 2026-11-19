/* stopwatch.c - timers with spool_tick.
 *
 * Space starts/pauses, r resets, q quits.
 *
 * spool_tick fires once, so the program re-arms it on every tick. Pausing
 * just stops re-arming. One subtlety: a tick scheduled before a pause may
 * still arrive after a quick resume, which would start a second chain of
 * ticks. Each run therefore gets a "generation" number, passed as the tick's
 * kind, and ticks from an older generation are ignored. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"

#define INTERVAL_MS 31

typedef struct {
    int running;
    int generation;     /* bumped on every start; stale ticks are ignored */
    int synced;         /* got the first tick of this run (for its time) */
    uint64_t last_ms;   /* time of the previous tick */
    uint64_t elapsed_ms;
} Model;

static spool_cmd update(Model *m, spool_msg msg) {
    switch (msg.type) {
    case SPOOL_MSG_KEY:
        if (msg.key.code == 'q' || (msg.key.code == 'c' && (msg.key.mods & SPOOL_MOD_CTRL)))
            return spool_quit();
        if (msg.key.code == 'r') {
            m->elapsed_ms = 0;
        } else if (msg.key.code == ' ') {
            m->running = !m->running;
            if (m->running) {
                /* A tick after 0 ms just tells us the current time. */
                m->generation++;
                m->synced = 0;
                return spool_tick(0, m->generation);
            }
        }
        break;
    case SPOOL_MSG_TICK:
        if (!m->running || msg.tick.kind != m->generation) break; /* stale */
        if (m->synced) m->elapsed_ms += msg.tick.time_ms - m->last_ms;
        m->synced = 1;
        m->last_ms = msg.tick.time_ms;
        return spool_tick(INTERVAL_MS, m->generation);
    default:
        break;
    }
    return SPOOL_NONE;
}

static void view(const Model *m, spool_frame *f) {
    spool_style big = SPOOL_STYLE_DEFAULT, hint = SPOOL_STYLE_DEFAULT;
    unsigned long t = (unsigned long)m->elapsed_ms;
    big.attrs = SPOOL_BOLD;
    big.fg = m->running ? SPOOL_BRIGHT_GREEN : SPOOL_BRIGHT_YELLOW;
    hint.attrs = SPOOL_DIM;

    spool_print(f, 2, 1, "Stopwatch");
    {
        char buf[32];
        snprintf(buf, sizeof buf, "%02lu:%02lu.%02lu", t / 60000, (t / 1000) % 60, (t / 10) % 100);
        spool_print_styled(f, 2, 3, big, buf);
    }
    spool_print_styled(f, 2, 5, hint, m->running ? "running" : "paused ");
    spool_print_styled(f, 2, 7, hint, "space: start/pause   r: reset   q: quit");
}

SPOOL_DEFINE(Model, update, view)

int main(void) {
    Model model = {0};
    return SPOOL_RUN(&model, update, view);
}
