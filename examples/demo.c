/* demo.c - a small release dashboard, the one in the README's GIF.
 *
 * Type a release tag, then press Enter to deploy every service at once.
 * Each service goes through its steps in order (spool_sequence) on a worker
 * thread, all services run side by side (spool_batch), and the screen keeps
 * moving the whole time.
 *
 *   Tab         switch between the tag and the service list
 *   Up/Down     pick a service (its steps show on the right)
 *   Enter       deploy          q / Esc  quit
 *
 * The mouse works as well: click a service or the tag, scroll the log. */
#define SPOOL_IMPLEMENTATION
#include "../spool.h"

#include <limits.h>
#ifndef _WIN32
#  include <time.h>
#endif

#define NSERVICES 4
#define NSTEPS 4
#define LOG_LINES 40

static const char *const services[NSERVICES] = {"api", "web", "worker", "db"};
static const char *const steps[NSTEPS] = {"build", "test", "push", "roll out"};
static const int step_ms[NSERVICES] = {420, 620, 300, 760};

enum { MSG_STEP = 1 };
enum { TICK_SPINNER = 1 };
enum { FOCUS_TAG, FOCUS_LIST };

typedef struct {
    char tag[24];
    spool_input tag_in;
    spool_list list;
    spool_viewport log;
    spool_spinner spin;
    int focus;
    int width, height;
    int done[NSERVICES];      /* steps finished per service */
    int deploying;
    char deployed_tag[24];
    char lines[LOG_LINES][64];
    int nlines;
    char log_text[LOG_LINES * 64];
} Model;

typedef struct {
    spool_rect title, tag, list, details, log, overall, status;
} Layout;

static Layout layout(int w, int h) {
    Layout l;
    spool_rect r = {0, 0, 0, 0}, left, right;
    r.w = w;
    r.h = h;
    l.title = spool_cut_top(&r, 1);
    l.status = spool_cut_bottom(&r, 1);
    r = spool_rect_pad(r, 1, 1, 0, 1);
    l.overall = spool_cut_bottom(&r, 1);
    left = spool_cut_left(&r, spool_pct(r.w, 38));
    right = spool_rect_pad(r, 0, 0, 0, 1);
    l.tag = spool_cut_top(&left, 3);
    l.list = spool_cut_top(&left, NSERVICES + 2);
    l.details = left;
    l.log = right;
    return l;
}

/* Inside a panel: the border plus a column of padding on each side. */
static spool_rect inside(spool_rect panel) { return spool_rect_pad(panel, 1, 2, 1, 2); }

/* ---- the work: runs on worker threads ------------------------------------- */

typedef struct {
    int service, step;
} Step;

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

/* Pretends to do one step. Only touches its own data, never the model. */
static spool_msg run_step(void *data) {
    const Step *s = (const Step *)data;
    int waited;
    for (waited = 0; waited < step_ms[s->service] && !spool_cancelled(); waited += 20) sleep_ms(20);
    return spool_user_int(MSG_STEP, s->service * NSTEPS + s->step);
}

static spool_cmd step_cmd(int service, int step) {
    Step *s = (Step *)malloc(sizeof *s);
    if (!s) return SPOOL_NONE;
    s->service = service;
    s->step = step;
    return spool_cmd_fn(run_step, s, free);
}

/* One service: its steps in order. */
static spool_cmd deploy_service(int i) {
    return spool_sequence(NSTEPS, step_cmd(i, 0), step_cmd(i, 1), step_cmd(i, 2), step_cmd(i, 3));
}

/* ---- update ---------------------------------------------------------------- */

static void add_log(Model *m, const char *fmt, const char *a, const char *b) {
    int i;
    size_t n = 0;
    if (m->nlines == LOG_LINES) {
        memmove(m->lines[0], m->lines[1], sizeof m->lines[0] * (LOG_LINES - 1));
        m->nlines--;
    }
    snprintf(m->lines[m->nlines++], sizeof m->lines[0], fmt, a, b);
    for (i = 0; i < m->nlines; i++)
        n += (size_t)snprintf(m->log_text + n, sizeof m->log_text - n, "%s%s", i ? "\n" : "", m->lines[i]);
    /* Follow the end of the log. */
    m->log.offset = INT_MAX;
    spool_viewport_set_size(&m->log, m->log.width, m->log.height);
}

static void set_focus(Model *m, int focus) {
    m->focus = focus;
    m->tag_in.focused = focus == FOCUS_TAG;
}

static spool_cmd start_deploy(Model *m) {
    int i;
    if (m->deploying) return SPOOL_NONE;
    if (m->tag_in.len == 0) {
        add_log(m, "%s%s", "type a release tag first", "");
        set_focus(m, FOCUS_TAG);
        return SPOOL_NONE;
    }
    m->deploying = 1;
    memcpy(m->deployed_tag, m->tag, sizeof m->tag);
    for (i = 0; i < NSERVICES; i++) m->done[i] = 0;
    add_log(m, "deploying %s%s", m->tag, "");
    return spool_batch(NSERVICES + 1, spool_spinner_start(&m->spin), deploy_service(0),
                       deploy_service(1), deploy_service(2), deploy_service(3));
}

static int total_done(const Model *m) {
    int i, n = 0;
    for (i = 0; i < NSERVICES; i++) n += m->done[i];
    return n;
}

static spool_cmd update(Model *m, spool_msg msg) {
    Layout l = layout(m->width, m->height);
    switch (msg.type) {
    case SPOOL_MSG_INIT:
        return spool_mouse(SPOOL_MOUSE_CLICKS);
    case SPOOL_MSG_RESIZE:
        m->width = msg.size.width;
        m->height = msg.size.height;
        l = layout(m->width, m->height);
        spool_input_set_width(&m->tag_in, inside(l.tag).w);
        spool_list_set_height(&m->list, inside(l.list).h);
        spool_viewport_set_size(&m->log, inside(l.log).w, inside(l.log).h);
        return SPOOL_NONE;
    case SPOOL_MSG_USER:
        if (msg.user.kind == MSG_STEP) {
            int service = (int)msg.user.i / NSTEPS, step = (int)msg.user.i % NSTEPS;
            m->done[service] = step + 1;
            add_log(m, "%-7s %s ok", services[service], steps[step]);
            if (total_done(m) == NSERVICES * NSTEPS) {
                m->deploying = 0;
                spool_spinner_stop(&m->spin);
                add_log(m, "%s is live everywhere%s", m->deployed_tag, "");
            }
        }
        return SPOOL_NONE;
    case SPOOL_MSG_MOUSE:
        if (spool_input_mouse(&m->tag_in, inside(l.tag), msg)) set_focus(m, FOCUS_TAG);
        else if (spool_list_mouse(&m->list, spool_rect_pad(inside(l.list), 0, 0, 0, 2), msg))
            set_focus(m, FOCUS_LIST);
        else spool_viewport_mouse(&m->log, inside(l.log), msg);
        return SPOOL_NONE;
    case SPOOL_MSG_KEY:
        if (msg.key.code == SPOOL_KEY_ESC || (msg.key.code == 'c' && (msg.key.mods & SPOOL_MOD_CTRL)))
            return spool_quit();
        if (msg.key.code == 'q' && m->focus == FOCUS_LIST) return spool_quit();
        if (msg.key.code == SPOOL_KEY_TAB) {
            set_focus(m, m->focus == FOCUS_TAG ? FOCUS_LIST : FOCUS_TAG);
            return SPOOL_NONE;
        }
        if (msg.key.code == SPOOL_KEY_ENTER) return start_deploy(m);
        if (m->focus == FOCUS_TAG) spool_input_update(&m->tag_in, msg);
        else spool_list_update(&m->list, msg);
        return SPOOL_NONE;
    default:
        return spool_spinner_update(&m->spin, msg);
    }
}

/* ---- view ------------------------------------------------------------------ */

static spool_rect panel(spool_frame *f, spool_rect r, const char *title, int lit) {
    spool_style s = SPOOL_STYLE_DEFAULT;
    s.fg = lit ? SPOOL_CYAN : SPOOL_INDEX(8);
    return spool_box(f, r, SPOOL_BORDER_ROUNDED, s, title);
}

/* The mark in front of a service or step: done, working, or waiting. */
static void mark(const Model *m, spool_frame *f, int x, int y, int done, int working) {
    spool_style ok = SPOOL_STYLE_DEFAULT, dim = SPOOL_STYLE_DEFAULT, busy = SPOOL_STYLE_DEFAULT;
    ok.fg = SPOOL_GREEN;
    dim.attrs = SPOOL_DIM;
    busy.fg = SPOOL_YELLOW;
    if (done) spool_print_styled(f, x, y, ok, "\xE2\x9C\x93");          /* check mark */
    else if (working) spool_spinner_view(&m->spin, f, x, y, busy);
    else spool_print_styled(f, x, y, dim, "\xC2\xB7");                  /* middle dot */
}

static void view(const Model *m, spool_frame *f) {
    Layout l = layout(m->width, m->height);
    spool_style bold = SPOOL_STYLE_DEFAULT, dim = SPOOL_STYLE_DEFAULT, sel = SPOOL_STYLE_DEFAULT;
    spool_style bar = SPOOL_STYLE_DEFAULT, track = SPOOL_STYLE_DEFAULT;
    spool_rect r, title = l.title;
    int i, s = m->list.selected < 0 ? 0 : m->list.selected;
    char buf[64];

    bold.attrs = SPOOL_BOLD;
    dim.attrs = SPOOL_DIM;
    bar.fg = SPOOL_GREEN;
    track.bg = SPOOL_INDEX(8);

    spool_cut_left(&title, 1);
    spool_text(f, spool_cut_left(&title, 8), bold, SPOOL_ALIGN_LEFT, "release");
    spool_text(f, title, dim, SPOOL_ALIGN_RIGHT, "built with spool ");

    panel(f, l.tag, "Tag", m->focus == FOCUS_TAG);
    spool_input_view(&m->tag_in, f, inside(l.tag), SPOOL_STYLE_DEFAULT);

    panel(f, l.list, "Services", m->focus == FOCUS_LIST);
    r = inside(l.list);
    for (i = 0; i < NSERVICES && i < r.h; i++)
        mark(m, f, r.x, r.y + i, m->done[i] == NSTEPS, m->deploying && m->done[i] < NSTEPS);
    sel.attrs = SPOOL_REVERSE;
    if (m->focus == FOCUS_LIST) sel.fg = SPOOL_CYAN;
    spool_list_view(&m->list, f, spool_rect_pad(r, 0, 0, 0, 2), SPOOL_STYLE_DEFAULT, sel);

    panel(f, l.details, services[s], 0);
    r = inside(l.details);
    for (i = 0; i < NSTEPS && i < r.h; i++) {
        int working = m->deploying && m->done[s] == i;
        mark(m, f, r.x, r.y + i, m->done[s] > i, working);
        spool_print_styled(f, r.x + 2, r.y + i, m->done[s] > i || working ? SPOOL_STYLE_DEFAULT : dim,
                           steps[i]);
    }
    if (r.h > NSTEPS + 1)
        spool_progress(f, spool_cut_bottom(&r, 1), (double)m->done[s] / NSTEPS, bar, track,
                       SPOOL_PROGRESS_PERCENT);

    panel(f, l.log, "Log", 0);
    r = inside(l.log);
    spool_viewport_view(&m->log, f, r, dim);
    if (!m->deploying && m->deployed_tag[0] && m->nlines > 0 && r.h > 0 &&
        m->log.offset == spool_text_lines(m->log_text, r.w) - (m->nlines < r.h ? m->nlines : r.h)) {
        /* Once everything is out, the last line in green (the log follows its
         * end, and the lines are short enough not to wrap). */
        spool_style ok = SPOOL_STYLE_DEFAULT;
        ok.fg = SPOOL_GREEN;
        spool_print_styled(f, r.x, r.y + (m->nlines < r.h ? m->nlines : r.h) - 1, ok,
                           m->lines[m->nlines - 1]);
    }

    r = l.overall;
    snprintf(buf, sizeof buf, " %d/%d steps", total_done(m), NSERVICES * NSTEPS);
    spool_text(f, spool_cut_right(&r, 12), dim, SPOOL_ALIGN_RIGHT, buf);
    spool_progress(f, r, (double)total_done(m) / (NSERVICES * NSTEPS), bar, track,
                   SPOOL_PROGRESS_PERCENT);

    spool_print_styled(f, 1, l.status.y, dim,
                       "tab switch  \xE2\x86\x91\xE2\x86\x93 pick  enter deploy  esc quit");
}

SPOOL_DEFINE(Model, update, view)

int main(void) {
    Model m;
    memset(&m, 0, sizeof m);
    m.tag_in = spool_input_make(m.tag, sizeof m.tag);
    m.tag_in.placeholder = "e.g. v1.4.0";
    m.list = spool_list_make(services, NSERVICES);
    m.log = spool_viewport_make(m.log_text);
    m.spin = spool_spinner_make(TICK_SPINNER, SPOOL_SPINNER_DOTS);
    set_focus(&m, FOCUS_TAG);
    return SPOOL_RUN(&m, update, view);
}
